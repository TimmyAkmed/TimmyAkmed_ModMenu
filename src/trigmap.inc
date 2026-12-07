// ======================================================================
// Camera angle + trigger map (v1.2).
// Camera: GAME_VECTOR pos at G().camera, target at +0x10 (x, y, z ints).
// Trigger map: the current room's sectors, read from the level's floor data
// (rooms array G().roomsPtr, 0xA8 each: +0x10 FLOOR_INFO*, +0x28 x, +0x30 z,
// +0x3C sectors along z, +0x3E sectors along x; FLOOR_INFO 12 bytes:
// +0 floor data index, +8 pit room, +9 floor height/256).
// ======================================================================
static bool ReadCamera(float& yaw, float& pitch) {
    uintptr_t c = GB() + G().camera; int p[3], t[3];
    if (!G().camera || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)c, p, 12, nullptr) ||
        !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(c + 0x10), t, 12, nullptr)) return false;
    double dx = t[0] - p[0], dy = t[1] - p[1], dz = t[2] - p[2];
    if (dx == 0 && dz == 0 && dy == 0) return false;
    yaw = (float)(atan2(dx, dz) * 180.0 / 3.14159265358979);
    if (yaw < 0) yaw += 360;
    pitch = (float)(-atan2(dy, sqrt(dx * dx + dz * dz)) * 180.0 / 3.14159265358979);   // y grows downwards in TR
    return true;
}

// Trigger kinds shown on the map.
struct SecInfo { uint8_t kind = SK_Floor; bool death = false, climb = false, oneshot = false; int timer = 0;
                 std::vector<std::pair<int, int>> actions; };   // (action type, parameter)
struct RoomMap { int key = -1; int rx = 0, rz = 0, nx = 0, nz = 0; std::vector<SecInfo> sec; std::vector<uint8_t> qwop; };
static RoomMap g_rmap;

static bool ReadWords(uintptr_t at, int16_t* out, int n) {
    while (n > 0 && !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, out, n * 2, nullptr)) n /= 2;
    return n > 0;
}
static SecInfo ParseSector(uintptr_t fd, uint16_t index, int8_t floor) {
    SecInfo s;
    if ((uint8_t)floor == 0x81) s.kind = SK_Wall;          // NO_HEIGHT: solid
    if (!index || !fd) return s;
    int16_t w[96] = {}; if (!ReadWords(fd + index * 2, w, 96)) return s;
    int i = 0;
    for (int guard = 0; guard < 16 && i < 90; ++guard) {
        uint16_t t = (uint16_t)w[i++]; int fn = t & 0x1F; bool end = t & 0x8000;
        switch (fn) {
        case 1: if (s.kind == SK_Floor) s.kind = SK_Door; i++; break;           // portal to another room
        case 2: case 3: i++; break;                                              // slopes
        case 4: {                                                                // trigger
            int type = (t >> 8) & 0x7F;
            uint16_t setup = (uint16_t)w[i++];
            s.timer = setup & 0xFF; s.oneshot = setup & 0x100;
            static const uint8_t kinds[] = {SK_Trigger, SK_Pad, SK_Switch, SK_Key, SK_Pickup, SK_Heavy, SK_Antipad, SK_Combat,
                                            SK_Dummy, SK_Anti, SK_Heavy, SK_Anti};
            s.kind = type < 12 ? kinds[type] : SK_Other;
            for (int g2 = 0; g2 < 32 && i < 94; ++g2) {
                uint16_t a = (uint16_t)w[i++]; int act = (a >> 10) & 0xF; bool e = a & 0x8000;
                s.actions.push_back({act, a & 0x3FF});
                if (act == 1 || (kIsTR456 && act == 12)) { uint16_t a2 = (uint16_t)w[i++]; e = a2 & 0x8000; }   // camera (TR4-6 also flyby): extra word
                if (e) break;
            }
            break; }
        case 5: s.death = true; break;                                           // lava / death
        case 6: s.climb = true; break;
        default: if (fn >= 7 && fn <= 18) i++; break;                            // TR3 triangulated floors
        }
        if (end) break;
    }
    if (s.death && (s.kind == SK_Floor || s.kind == SK_Door)) s.kind = SK_Death;
    return s;
}
// Square at world x,z: floor and ceiling (clicks), whether the floor is sloped, following
// room portals sideways (walls) and up (sky rooms) for the real ceiling.
// floor -127 = wall, -128 = outside every room we could reach.
struct WSq { int floor = -128, ceil = 0; bool slope = false, pit = false, water = false; };
static bool RawSq(int room, int wx, int wz, uint8_t* f) {
    uintptr_t b = GB(), rooms = 0; uint16_t count = 0;
    if (!SafeRead(b + G().roomsPtr, rooms) || !rooms) return false;
    SafeRead(b + G().roomCount, count);
    if (room < 0 || room >= count) return false;
    uintptr_t r = rooms + (uintptr_t)room * Off::RoomSize, floors = 0; int rx = 0, rz = 0; int16_t nz = 0, nx = 0;
    if (!SafeRead(r + 0x10, floors) || !floors || !SafeRead(r + 0x28, rx) || !SafeRead(r + 0x30, rz) || !SafeRead(r + 0x3C, nz) || !SafeRead(r + 0x3E, nx)) return false;
    int xx = (wx - rx) >> 10, zz = (wz - rz) >> 10;
    if (xx < 0 || zz < 0 || xx >= nx || zz >= nz) return false;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(floors + (uintptr_t)(xx * nz + zz) * 12), f, 12, nullptr) != 0;
}
static WSq WorldSq(int room, int wx, int wz, int hops = 3) {
    WSq q; uintptr_t fd = 0;
    if (!SafeRead(GB() + G().floorData, fd)) return q;
    uint8_t f[12]; if (!RawSq(room, wx, wz, f)) return q;
    int h = (int8_t)f[9]; uint16_t idx = *(uint16_t*)f;
    int16_t w[16] = {}; bool haveFd = idx && ReadWords(fd + idx * 2, w, 16);
    if (h == -127) {                                            // a wall square that may be a portal into another room
        if (haveFd && hops > 0)
            for (int i = 0, g = 0; g < 6 && i < 14; ++g) {
                uint16_t t = (uint16_t)w[i]; int fn = t & 0x1F;
                if (fn == 1) return WorldSq((uint16_t)w[i + 1], wx, wz, hops - 1);
                if (t & 0x8000 || fn == 4) break;
                i += (fn == 2 || fn == 3 || (fn >= 7 && fn <= 18)) ? 2 : 1;
            }
        q.floor = -127; return q;
    }
    q.floor = h; q.ceil = (int8_t)f[0xB]; q.pit = f[8] != 0xFF;     // floor is a portal down: no real floor here
    { uintptr_t rooms = 0; uint16_t fl = 0;                      // room flags +0x66, bit 0 = water
      if (SafeRead(GB() + G().roomsPtr, rooms) && rooms && SafeRead(rooms + (uintptr_t)room * Off::RoomSize + Off::RoomFlags, fl)) q.water = fl & 1; }
    if (haveFd)
        for (int i = 0, g = 0; g < 6 && i < 14; ++g) {
            uint16_t t = (uint16_t)w[i]; int fn = t & 0x1F;
            if (fn == 2 && w[i + 1] != 0) q.slope = true;                       // floor slope = ramp
            if (fn == 7 || fn == 8 || (fn >= 11 && fn <= 14)) q.slope = true;    // TR3 floor triangles
            if (t & 0x8000 || fn == 4) break;
            i += (fn == 1 || fn == 2 || fn == 3 || (fn >= 7 && fn <= 18)) ? 2 : 1;
        }
    for (int k = 0, sky = f[0xA]; k < 3 && sky != 0xFF; ++k) {   // open ceiling: the real one is in the room above
        uint8_t u[12]; if (!RawSq(sky, wx, wz, u)) break;
        q.ceil = (int8_t)u[0xB]; sky = u[0xA];
    }
    return q;
}
static int WorldFloor(int room, int wx, int wz, int hops = 3) { return WorldSq(room, wx, wz, hops).floor; }
// (Re)build the map of a room when Lara changes room or level.
static const RoomMap* CurrentRoomMap(int room) {
    uintptr_t b = GB(), rooms = 0, fd = 0; uint16_t count = 0;
    if (!G().roomsPtr || !SafeRead(b + G().roomsPtr, rooms) || !rooms || !SafeRead(b + G().floorData, fd)) return nullptr;
    SafeRead(b + G().roomCount, count);
    if (room < 0 || room >= count) return nullptr;
    int key = g_gameIdx * 100000 + ReadLevel() * 1000 + room;
    uintptr_t r = rooms + (uintptr_t)room * Off::RoomSize;
    uintptr_t floors = 0; int rx = 0, rz = 0; int16_t nz = 0, nx = 0;
    if (!SafeRead(r + 0x10, floors) || !floors || !SafeRead(r + 0x28, rx) || !SafeRead(r + 0x30, rz) ||
        !SafeRead(r + 0x3C, nz) || !SafeRead(r + 0x3E, nx) || nx <= 0 || nz <= 0 || nx > 128 || nz > 128) return nullptr;
    static uintptr_t lastFloors = 0;
    if (g_rmap.key == key && lastFloors == floors) return &g_rmap;
    lastFloors = floors;
    RoomMap m; m.key = key; m.rx = rx; m.rz = rz; m.nx = nx; m.nz = nz; m.sec.resize(nx * nz);
    std::vector<uint8_t> raw((size_t)nx * nz * 12);
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)floors, raw.data(), raw.size(), nullptr)) return nullptr;
    for (int xx = 0; xx < nx; ++xx)
        for (int zz = 0; zz < nz; ++zz) {
            const uint8_t* f = raw.data() + (size_t)(xx * nz + zz) * 12;
            m.sec[xx * nz + zz] = ParseSector(fd, *(const uint16_t*)f, (int8_t)f[9]);
        }
    // QWOP spots (v2.5): two flat squares 1 click apart (a straight step, no ramps, no floor
    // portals, no water) where the step meets a wall corner: a wall beside one square but not
    // beside the other. A wall is solid, or a floor 4+ clicks above the lower square of the
    // step. Both squares of the step are marked. Neighbours across room portals are read
    // from the next room.
    m.qwop.assign(nx * nz, 0);
    auto good = [](const WSq& q) { return q.floor > -127 && !q.slope && !q.pit && !q.water; };
    for (int xx = 0; xx < nx; ++xx)
        for (int zz = 0; zz < nz; ++zz) {
            if ((int8_t)raw[(size_t)(xx * nz + zz) * 12 + 9] == -127) continue;   // wall or side portal
            int wx = rx + xx * 1024 + 512, wz = rz + zz * 1024 + 512;
            WSq me = WorldSq(room, wx, wz); if (!good(me)) continue;
            int f = me.floor;
            auto Q = [&](int dx, int dz) { return WorldSq(room, wx + dx * 1024, wz + dz * 1024); };
            static const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (auto& dd : d) {
                WSq n = Q(dd[0], dd[1]);
                if (!good(n) || abs(f - n.floor) != 1) continue;
                int low = std::max(f, n.floor);                          // y grows down: the lower square
                auto wall = [&](int dx, int dz) { int g = Q(dx, dz).floor; return g <= -127 || low - g >= 4; };
                int px = dd[1], pz = dd[0];
                if (wall(px, pz) != wall(dd[0] + px, dd[1] + pz) || wall(-px, -pz) != wall(dd[0] - px, dd[1] - pz)) { m.qwop[xx * nz + zz] = 2; break; }
            }
        }
    g_rmap = std::move(m);
    return &g_rmap;
}
static const char* SecKindName(int k) {
    static const char* n[] = {"Floor", "Wall", "Room portal", "Death floor", "Trigger", "Pad", "Switch", "Keyhole", "Pickup",
                              "Heavy trigger", "Anti-pad", "Combat trigger", "Dummy", "Anti-trigger", "Special"};
    return k >= 0 && k <= SK_Other ? n[k] : "?";
}
static std::string ActionText(int act, int p) {
    char b[64];
    switch (act) {
    case 0: snprintf(b, sizeof b, "item %d (%s)", p, [&] {
        uint8_t* it = CxItem(p); int16_t o = it ? *(int16_t*)(it + 0x10) : -1;
        static std::string nm; nm = o >= 0 ? PrettyObjName(o) : "?"; return nm.c_str(); }()); break;
    case 1: snprintf(b, sizeof b, "camera %d", p); break;
    case 2: snprintf(b, sizeof b, "current %d", p); break;
    case 3: snprintf(b, sizeof b, "flip map %d", p); break;
    case 4: snprintf(b, sizeof b, "flip on %d", p); break;
    case 5: snprintf(b, sizeof b, "flip off %d", p); break;
    case 6: snprintf(b, sizeof b, "look at item %d", p); break;
    case 7: snprintf(b, sizeof b, "END LEVEL"); break;
    case 8: snprintf(b, sizeof b, "music %d", p); break;
    case 9: snprintf(b, sizeof b, "effect %d", p); break;
    case 10: snprintf(b, sizeof b, "SECRET %d", p); break;
    case 11: if (kIsTR456) { snprintf(b, sizeof b, "body bag %d", p); break; } snprintf(b, sizeof b, "action %d:%d", act, p); break;
    case 12: if (kIsTR456) { snprintf(b, sizeof b, "flyby %d", p); break; } snprintf(b, sizeof b, "action %d:%d", act, p); break;
    case 13: if (kIsTR456) { snprintf(b, sizeof b, "cutscene %d", p); break; } snprintf(b, sizeof b, "action %d:%d", act, p); break;
    default: snprintf(b, sizeof b, "action %d:%d", act, p); break;
    }
    return b;
}
// What the UI needs: the map around Lara.
static bool TriggerMap(TrigMapView& v) {
    if (!GameReady()) return false;
    uintptr_t lara = 0; if (!SafeRead(GB() + G().laraItem, lara) || !lara) return false;
    int16_t room = 0; int x = 0, z = 0; int16_t ry = 0;
    SafeRead(lara + 0x1C, room); SafeRead(lara + Off::X, x); SafeRead(lara + Off::Z, z); SafeRead(lara + Off::RotY, ry);
    const RoomMap* m = CurrentRoomMap(room); if (!m) return false;
    v.nx = m->nx; v.nz = m->nz; v.room = room;
    v.kinds.resize(m->sec.size()); v.qwop = m->qwop;
    for (size_t i = 0; i < m->sec.size(); ++i) v.kinds[i] = m->sec[i].kind | (m->sec[i].death ? 0x80 : 0) | (m->sec[i].climb ? 0x40 : 0);
    v.laraX = (x - m->rx) / 1024.0f; v.laraZ = (z - m->rz) / 1024.0f; v.laraYaw = (uint16_t)ry * 360.0f / 65536.0f;
    v.camOk = ReadCamera(v.camYaw, v.camPitch);
    int sx = (int)floorf(v.laraX), sz = (int)floorf(v.laraZ);
    v.here.clear();
    if (sx >= 0 && sx < m->nx && sz >= 0 && sz < m->nz) {
        const SecInfo& s = m->sec[sx * m->nz + sz];
        v.hereKind = s.kind;
        if (s.kind >= SK_Trigger) {
            char b[96]; snprintf(b, sizeof b, "%s%s%s", SecKindName(s.kind), s.oneshot ? " \xC2\xB7 one shot" : "",
                                 s.timer ? (" \xC2\xB7 timer " + std::to_string(s.timer) + "s").c_str() : "");
            v.here.push_back(b);
            for (auto& a : s.actions) v.here.push_back("\xE2\x86\x92 " + ActionText(a.first, a.second));
        } else v.here.push_back(s.death ? "Death floor" : SecKindName(s.kind));
    }
    return true;
}
