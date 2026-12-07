// ======================================================================
// 3D level map (v8.1, TR1-3). The floors of every room (from the rooms' sector grids, as
// for the free camera), what each sector triggers (floor data, as for the trigger map),
// the enemies alive and the items still lying in the level. The rooms and triggers are
// read once per level (and again every few seconds: flip maps change rooms); the items,
// enemies and trigger states every call.
// ======================================================================
#ifdef TR456
static const MapData* MapGet() { return nullptr; }
static ImTextureID MapAtlasTex(const std::shared_ptr<const LvLevel>&) { return (ImTextureID)0; }
static void MapTeleport(int, int, int, int) {}
static void MapFireTrigger(int, int, int) {}
#else
static MapData g_map; static double g_mapAt = 0; static uintptr_t g_mapRooms = 0;
static bool MapIsDoor(uintptr_t fd, uint16_t index) {
    if (!fd || !index) return false;
    int16_t w[16] = {}; if (!ReadWords(fd + index * 2, w, 16)) return false;
    for (int i = 0, guard = 0; guard < 6 && i < 14; ++guard) {
        uint16_t t = (uint16_t)w[i++]; int fn = t & 0x1F;
        if (fn == 1) return true;
        if (fn == 2 || fn == 3 || (fn >= 7 && fn <= 18)) i++; else break;
        if (t & 0x8000) break;
    }
    return false;
}
// ---- the level file (real room geometry and textures), found and read on a worker thread
namespace MapLv {
    static std::mutex mu; static std::shared_ptr<const LvLevel> ready; static int readyGame = -1, readyLevel = -1;
    static volatile int busy = 0; static int game = -1, level = -1, state = 0;   // state 0 loading, 1 ready, 2 not found
    struct Sig { int x, z, nx, nz; };
}
static const char* const kLvNames1[] = {"GYM", "LEVEL1", "LEVEL2", "LEVEL3A", "LEVEL3B", "LEVEL4", "LEVEL5", "LEVEL6", "LEVEL7A", "LEVEL7B",
    "LEVEL8A", "LEVEL8B", "LEVEL8C", "LEVEL10A", "LEVEL10B", "LEVEL10C", "UB\\EGYPT", "UB\\CAT", "UB\\END", "UB\\END2"};
static const char* const kLvNames2[] = {"ASSAULT", "WALL", "BOAT", "VENICE", "OPERA", "RIG", "PLATFORM", "UNWATER", "KEEL", "LIVING", "DECK",
    "SKIDOO", "MONASTRY", "CATACOMB", "ICECAVE", "EMPRTOMB", "FLOATING", "XIAN", "HOUSE"};
static const char* const kLvNames3[] = {"HOUSE", "JUNGLE", "TEMPLE", "QUADCHAS", "TONYBOSS", "SHORE", "CRASH", "RAPIDS", "TRIBOSS", "ROOFS",
    "SEWER", "TOWER", "OFFICE", "NEVADA", "COMPOUND", "AREA51", "ANTARC", "MINES", "CITY", "CHAMBER", "STPAUL"};
static bool MapLvMatches(const LvLevel& L, const std::vector<MapLv::Sig>& sig) {
    if (L.rooms.size() != sig.size() || sig.empty()) return false;
    size_t same = 0;
    for (size_t i = 0; i < sig.size(); ++i) { const LvRoom& r = L.rooms[i]; if (r.x == sig[i].x && r.z == sig[i].z && r.nx == sig[i].nx && r.nz == sig[i].nz) ++same; }
    return same * 10 >= sig.size() * 8;
}
static void MapLvFind(int game, int level, std::vector<MapLv::Sig> sig) {
    char exe[MAX_PATH] = {}; GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string dir = exe; size_t sl = dir.find_last_of("\\/"); dir = dir.substr(0, sl + 1) + std::to_string(game + 1) + "\\DATA\\";
    const char* ext = game == 0 ? ".PHD" : ".TR2";
    std::vector<std::string> tries;
    const char* const* names = game == 0 ? kLvNames1 : game == 1 ? kLvNames2 : kLvNames3;
    int nn = game == 0 ? 20 : game == 1 ? 19 : 21;
    if (level >= 0 && level < nn) tries.push_back(dir + names[level] + ext);
    auto scan = [&](const std::string& d) {
        WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((d + "*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return;
        do {
            std::string n = fd.cFileName; if (n == "." || n == "..") continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (d == dir) { WIN32_FIND_DATAA f2; HANDLE h2 = FindFirstFileA((d + n + "\\*").c_str(), &f2);
                if (h2 != INVALID_HANDLE_VALUE) { do { std::string m = f2.cFileName; if (m.size() > 4 && _stricmp(m.c_str() + m.size() - 4, ext) == 0) tries.push_back(d + n + "\\" + m); } while (FindNextFileA(h2, &f2)); FindClose(h2); } } continue; }
            if (n.size() > 4 && _stricmp(n.c_str() + n.size() - 4, ext) == 0) tries.push_back(d + n);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    };
    scan(dir);
    std::shared_ptr<LvLevel> found;
    for (size_t i = 0; i < tries.size() && !found; ++i) {
        if (i > 0 && tries[i] == tries[0]) continue;
        LvLevel head; if (!LvLoad(tries[i], head, true) || !MapLvMatches(head, sig)) continue;
        auto full = std::make_shared<LvLevel>(); if (LvLoad(tries[i], *full) && full->game == game) found = full;
    }
    Log(found ? "  map: level file %s" : "  map: no level file matches (%s)", found ? found->path.c_str() : dir.c_str());
    std::lock_guard<std::mutex> lk(MapLv::mu);
    MapLv::ready = found; MapLv::readyGame = game; MapLv::readyLevel = level; MapLv::busy = 0;
}
static void MapLoadRooms() {
    MapData& m = g_map; m.rooms.clear(); m.trigs.clear();
    const bool other = g_mapOtherFlip;
    uintptr_t b = GB(), rooms = 0, fd = 0; uint16_t count = 0;
    if (!G().roomsPtr || !SafeRead(b + G().roomsPtr, rooms) || !rooms || !SafeRead(b + G().roomCount, count) || !count || count > 2048) return;
    SafeRead(b + G().floorData, fd);
    std::vector<uint8_t> alt(count, 0);
    for (int i = 0; i < count; ++i) { int16_t fr = -1; SafeRead(rooms + (uintptr_t)i * Off::RoomSize + 0x64, fr); if (fr >= 0 && fr < count) alt[fr] = 1; }
    m.rooms.resize(count);
    std::vector<std::vector<int8_t>> memFloor(count); std::vector<int16_t> memVerts(count, -1);
    for (int i = 0; i < count; ++i) {   // each room's sector floors and vertex count as the game has them now (to tell which flip version it holds)
        uintptr_t r = rooms + (uintptr_t)i * Off::RoomSize, floors = 0, data = 0; int16_t nz = 0, nx = 0;
        if (SafeRead(r, data) && data) SafeRead(data, memVerts[i]);
        if (!SafeRead(r + 0x10, floors) || !floors || !SafeRead(r + 0x3C, nz) || !SafeRead(r + 0x3E, nx) || nx <= 0 || nz <= 0 || nx > 128 || nz > 128) continue;
        std::vector<uint8_t> raw((size_t)nx * nz * 12);
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)floors, raw.data(), raw.size(), nullptr)) continue;
        memFloor[i].resize((size_t)nx * nz); for (size_t k = 0; k < memFloor[i].size(); ++k) memFloor[i][k] = (int8_t)raw[k * 12 + 9];
    }
    for (int i = 0; i < count; ++i) {
        uintptr_t r = rooms + (uintptr_t)i * Off::RoomSize, floors = 0; MapRoom& mr = m.rooms[i];
        if (other && !alt[i]) { int16_t fr = -1; SafeRead(r + 0x64, fr); if (fr >= 0 && fr < count) r = rooms + (uintptr_t)fr * Off::RoomSize; }
        int16_t nz = 0, nx = 0; uint16_t fl = 0;
        if (alt[i] || !SafeRead(r + 0x10, floors) || !floors || !SafeRead(r + 0x28, mr.rx) || !SafeRead(r + 0x30, mr.rz) ||
            !SafeRead(r + 0x3C, nz) || !SafeRead(r + 0x3E, nx) || nx <= 0 || nz <= 0 || nx > 128 || nz > 128) { mr.nx = mr.nz = 0; continue; }
        SafeRead(r + Off::RoomFlags, fl); mr.water = fl & 1;
        mr.nx = nx; mr.nz = nz; int n = nx * nz;
        std::vector<uint8_t> raw((size_t)n * 12);
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)floors, raw.data(), raw.size(), nullptr)) { mr.nx = mr.nz = 0; continue; }
        mr.floor.resize(n); mr.ceil.resize(n); mr.kind.assign(n, 0); mr.door.assign(n, 0); mr.trig.assign(n, -1);
        for (int k = 0; k < n; ++k) {
            const uint8_t* f = raw.data() + (size_t)k * 12; uint16_t index = *(const uint16_t*)f;
            mr.floor[k] = (int8_t)f[9]; mr.ceil[k] = (int8_t)f[11];
            if (!index) continue;
            if (mr.floor[k] == -127) { mr.door[k] = MapIsDoor(fd, index); continue; }
            SecInfo si = ParseSector(fd, index, mr.floor[k]);
            mr.kind[k] = si.death ? SK_Death : si.kind;
            if (si.kind >= SK_Trigger && si.kind != SK_Door) {
                MapTrig t; t.room = i; t.sx = k / nz; t.sz = k % nz; t.kind = si.kind; t.oneshot = si.oneshot;
                std::string txt = SecKindName(si.kind); if (si.oneshot) txt += " (once)";
                for (auto& a : si.actions) { txt += "\n  "; txt += ActionText(a.first, a.second); if (a.first == 0) t.targets.push_back(a.second); }
                t.text = txt;
                mr.trig[k] = (int16_t)m.trigs.size(); m.trigs.push_back(std::move(t));
            }
        }
    }
    // which file room to draw in each room: its version as the game has it now (or the other one)
    m.meshOf.assign(count, -1); m.hasFlips = false;
    const LvLevel* L = m.lv.get();
    if (L && L->rooms.size() == count) {
        auto score = [&](int i, int f) {
            const LvRoom& R = L->rooms[f]; int sc = 0;
            if (memVerts[i] == R.nverts) sc += 100000;
            if (memFloor[i].size() == R.floor.size()) for (size_t k = 0; k < R.floor.size(); ++k) if (memFloor[i][k] == R.floor[k]) ++sc;
            return sc;
        };
        std::vector<uint8_t> fileAlt(count, 0);
        for (int i = 0; i < count; ++i) { int a = L->rooms[i].alt; if (a >= 0 && a < count) { fileAlt[a] = 1; m.hasFlips = true; } }
        for (int i = 0; i < count; ++i) {
            if (fileAlt[i]) continue;
            int a = L->rooms[i].alt;
            if (a < 0 || a >= count) { m.meshOf[i] = i; continue; }
            bool flippedNow = score(i, a) > score(i, i);
            m.meshOf[i] = (flippedNow != other) ? a : i;
        }
    }
}
// The map, refreshed; nullptr outside a level.
static const MapData* MapGet() {
    if (kIsTR456 || !GameReady()) return nullptr;
    uintptr_t b = GB(), lara = 0, rooms = 0; if (!SafeRead(b + G().laraItem, lara) || !lara) return nullptr;
    SafeRead(b + G().roomsPtr, rooms);
    int lv = ReadLevel();
    static bool lastOther = false; bool reload = false;
    if (lv != g_map.level || rooms != g_mapRooms || Now() - g_mapAt > 5 || lastOther != g_mapOtherFlip) reload = true;
    if (lv != g_map.level || g_gameIdx != MapLv::game) {   // a new level: find its file
        MapLv::game = g_gameIdx; MapLv::level = lv; MapLv::state = 0; g_map.lv.reset(); g_mapOtherFlip = false;
    }
    if (MapLv::state == 0 && !MapLv::busy) {
        bool have = false;
        {   std::lock_guard<std::mutex> lk(MapLv::mu);
            if (MapLv::readyGame == MapLv::game && MapLv::readyLevel == MapLv::level) { have = true; g_map.lv = MapLv::ready; MapLv::state = MapLv::ready ? 1 : 2; reload = true; } }
        if (!have) {   // start looking (the rooms' corners and sizes tell the right file)
            uint16_t cnt = 0; SafeRead(b + G().roomCount, cnt);
            std::vector<MapLv::Sig> sig;
            for (int i = 0; rooms && i < cnt && i < 2048; ++i) { uintptr_t r = rooms + (uintptr_t)i * Off::RoomSize; MapLv::Sig q{}; int16_t nz = 0, nx = 0;
                SafeRead(r + 0x28, q.x); SafeRead(r + 0x30, q.z); SafeRead(r + 0x3C, nz); SafeRead(r + 0x3E, nx); q.nx = nx; q.nz = nz; sig.push_back(q); }
            MapLv::busy = 1; int gm = MapLv::game, lvl = MapLv::level;
            std::thread([gm, lvl, sig]() { MapLvFind(gm, lvl, sig); }).detach();
        }
    }
    g_map.lvState = MapLv::state;
    if (reload) {
        g_map.level = lv; g_mapRooms = rooms; g_mapAt = Now(); lastOther = g_mapOtherFlip;
        MapLoadRooms();
    }
    if (g_map.rooms.empty()) return nullptr;
    int x = 0, y = 0, z = 0; int16_t ry = 0, room = 0;
    SafeRead(lara + Off::X, x); SafeRead(lara + Off::Y, y); SafeRead(lara + Off::Z, z); SafeRead(lara + Off::RotY, ry); SafeRead(lara + 0x1C, room);
    g_map.pose = ReadPose(lara, nullptr);   // her model, as she is now
    g_map.lara[0] = (float)x; g_map.lara[1] = (float)y; g_map.lara[2] = (float)z; g_map.laraYaw = ry * 3.14159265f / 32768.0f; g_map.laraRoom = room;
    // trigger states: done once every item it switches on is active (or done)
    for (auto& t : g_map.trigs) {
        if (t.targets.empty()) { t.state = 0; continue; }
        bool all = true;
        for (int p : t.targets) { uint8_t* it = CxItem(p); uint16_t fl = 0; if (!it || !SafeRead((uintptr_t)it + 0x1E4, fl)) { all = false; break; } if (((fl >> 1) & 3) == 0) all = false; }
        t.state = all ? 2 : 1;
    }
    // enemies alive and items still lying around
    g_map.things.clear();
    int16_t laraNum = -1; SafeRead(b + G().laraNum, laraNum);
    std::vector<int> v; CxCandidates(v);
    for (int i : v) {
        uint8_t* it = CxItem(i); if (!it || i == laraNum) continue;
        int16_t obj = 0, hp = 0, rm = 0; uint16_t fl = 0; int ix = 0, iy = 0, iz = 0;
        if (!SafeRead((uintptr_t)it + 0x10, obj) || !SafeRead((uintptr_t)it + 0x26, hp) || !SafeRead((uintptr_t)it + 0x1C, rm) ||
            !SafeRead((uintptr_t)it + 0x1E4, fl) || !SafeRead((uintptr_t)it + Off::X, ix) || !SafeRead((uintptr_t)it + Off::Y, iy) || !SafeRead((uintptr_t)it + Off::Z, iz)) continue;
        if (rm < 0 || rm == 255) continue;
        bool hidden = ((fl >> 1) & 3) == 3;
        MapThing t; t.idx = i; t.obj = obj; t.x = (float)ix; t.y = (float)iy; t.z = (float)iz;
        if (CxIsEnemy(it, i, laraNum) && hp > 0 && (!hidden || g_gameIdx != 0)) { t.kind = 1; const char* n = EnemyName(obj); t.name = n ? n : PrettyObjName(obj); if (hidden) t.name += " (not in yet)"; }
        else if (IsPickup(obj) && !hidden) { t.kind = 2; t.name = PickupName(obj); }
        else continue;
        g_map.things.push_back(std::move(t));
    }
    return &g_map;
}
// The level's texture pages as one GL texture (render thread); made once per level file.
static ImTextureID MapAtlasTex(const std::shared_ptr<const LvLevel>& L) {
    static std::shared_ptr<const LvLevel> last; static GLuint tex = 0;   // kept alive: a new level never gets the same pointer
    if (!L || L->atlas.empty()) return (ImTextureID)0;
    if (L != last) {
        if (tex) { glDeleteTextures(1, &tex); tex = 0; }
        GLint prevTex = 0, prevAlign = 4; glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex); glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevAlign);
        glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);   // clamp to edge
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, L->aw, L->ah, 0, GL_RGBA, GL_UNSIGNED_BYTE, L->atlas.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, prevAlign); glBindTexture(GL_TEXTURE_2D, prevTex);
        last = L;
    }
    return (ImTextureID)(intptr_t)tex;
}
// v8.2: from the map: Lara onto a tile (the game thread does it, like a trigger's "go there")
static void MapTeleport(int room, int sx, int sz, int y) {
    std::lock_guard<std::mutex> lk(g_trigMx);
    g_trigReq = TrigRef{room, sx, sz, 0, y}; g_trigGoReq = true;
}
static void MapFireTrigger(int room, int sx, int sz) {
    const auto& list = LevelTriggers();
    for (size_t i = 0; i < list.size(); ++i) if (list[i].room == room && list[i].sx == sx && list[i].sz == sz) { FireTrigger((int)i); Status("Trigger fired (room " + std::to_string(room) + ")."); return; }
    Status("That trigger couldn't be found.");
}
#endif
