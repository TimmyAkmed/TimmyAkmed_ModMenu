// ======================================================================
// Tomb Raider VI (Angel of Darkness), first port: read Lara's state, set health.
// See games456.inc for where the addresses come from.
// ======================================================================
static uintptr_t Tr6Player() { uintptr_t p = 0; return SafeRead(GB() + G().tr6Player, p) ? p : 0; }
static uintptr_t Tr6Char(uintptr_t pl) { uintptr_t c = 0; return pl && SafeRead(pl + 0x1F0, c) ? c : 0; }
// The loaded map: LoadMap(path, name, slot) copies path to map+0 and the name (upper case) to
// map+0x80; the current map struct pointer is tomb6+0x4CC6198.
static const char* Tr6MapFile() {
    static char m[32]; m[0] = 0; uintptr_t mp = 0;
    if (!SafeRead(GB() + G().tr6Map, mp) || !mp ||
        !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(mp + 0x80), m, sizeof m - 1, nullptr)) m[0] = 0;
    m[sizeof m - 1] = 0;
    for (char* c = m; *c; ++c) if ((unsigned char)*c < 32 || (unsigned char)*c > 126) { *c = 0; break; }
    return m;
}
static const char* Tr6MapName() {
    static char out[96]; const char* f = Tr6MapFile();
    if (!f[0]) return "?";
    const char* t = Tr6MapTitle(f);
    if (t) snprintf(out, sizeof out, "%s", t); else snprintf(out, sizeof out, "%s", f);
    return out;
}
static bool Tr6InGame() { const char* f = Tr6MapFile(); return _stricmp(f, "FRONTEND") != 0 && Tr6Player(); }
// Health: life points are a float, 100 = full (shown x10 so the menu's 0-1000 scale fits).
static bool Tr6GetHp(float& hp) { uintptr_t c = Tr6Char(Tr6Player()); return c && SafeRead(c + 0xD64, hp); }
static void Tr6SetHp(int v) {
    if (v < 1) v = 1; if (v > 1000) v = 1000;
    uintptr_t c = Tr6Char(Tr6Player()); float hp = 0;
    if (c && SafeRead(c + 0xD64, hp) && hp > 0) SafeWrite<float>(c + 0xD64, v / 10.0f);
}
// Facing and camera, worked out on the game's own frame (Tr6Angles from Tr6Frame).
//  Lara: tomb6+0x1C40(actor, out) = her forward axis (what GetAngleToDirection uses), from the
//        rotation quaternion at actor+0x50.
//  Camera: position tomb6+0x2FC4D0 and look-at point tomb6+0x2FC4E0 (x, y, z, w floats; z up).
// Angles: 0 = +Y, 90 = +X (seen from above, clockwise), like the map's "north up".
static volatile float g_tr6Yaw = 0, g_tr6CamYaw = 0, g_tr6CamPitch = 0;
static volatile bool g_tr6YawOk = false, g_tr6CamOk = false;
static float Deg(float r) { float d = r * 57.2957795f; return d < 0 ? d + 360 : d; }
static void Tr6Angles() {
    uintptr_t b = GB(), pl = Tr6Player();
    g_tr6YawOk = false; g_tr6CamOk = false;
    if (!pl || !Tr6InGame()) return;
    alignas(16) float f[4] = {};
    ((void(*)(uintptr_t, float*))(b + 0x1C40))(pl, f);
    if (f[0] * f[0] + f[1] * f[1] > 1e-6f) { g_tr6Yaw = Deg(atan2f(f[0], f[1])); g_tr6YawOk = true; }
    float c[4], tg[4];
    if (SafeRead(b + 0x2FC4D0, c) && SafeRead(b + 0x2FC4E0, tg)) {
        float dx = tg[0] - c[0], dy = tg[1] - c[1], dz = tg[2] - c[2], h = sqrtf(dx * dx + dy * dy);
        if (h > 1e-3f || fabsf(dz) > 1e-3f) { g_tr6CamYaw = Deg(atan2f(dx, dy)); float p = atan2f(dz, h) * 57.2957795f; g_tr6CamPitch = p; g_tr6CamOk = true; }
    }
    // check log: while Lara moves, her heading from the position change should match her facing
    static float px = 0, py = 0; static int n = 0; static ULONGLONG last = 0;
    float x = 0, y = 0; SafeRead(pl + 0x40, x); SafeRead(pl + 0x44, y);
    if (++n >= 10) {
        float mx = x - px, my = y - py; ULONGLONG now = GetTickCount64();
        if (mx * mx + my * my > 400 && now - last > 5000) {
            last = now;
            Log("TR6 angles: moving %.1f, facing %.1f, camera %.1f (pitch %.1f), cam pos %.0f %.0f %.0f vs Lara %.0f %.0f",
                Deg(atan2f(mx, my)), (float)g_tr6Yaw, (float)g_tr6CamYaw, (float)g_tr6CamPitch, c[0], c[1], c[2], x, y);
        }
        px = x; py = y; n = 0;
    }
}
// Diagnostics: what the menu reads, every 10 s while TR6 runs.
static void Tr6Frame() {
    Tr6Angles();
    static ULONGLONG last = 0; ULONGLONG now = GetTickCount64();
    if (now - last < 10000) return;
    last = now;
    uintptr_t pl = Tr6Player(), ch = Tr6Char(pl), mp = 0; float hp = -1, x = 0, y = 0, z = 0; uint32_t fr = 0; uint8_t lv = 0;
    SafeRead(GB() + G().tr6Map, mp); SafeRead(GB() + G().tr6Timer, fr); SafeRead(GB() + G().level, lv);
    uint16_t st = 0; if (ch) { SafeRead(ch + 0xD64, hp); SafeRead(ch + 0xD72, st); }
    if (pl) { SafeRead(pl + 0x40, x); SafeRead(pl + 0x44, y); SafeRead(pl + 0x48, z); }
    Log("TR6: map %p '%s', level %d, frames %u, player %p, char %p, life %.2f, pos %.2f %.2f %.2f",
        (void*)mp, Tr6MapFile(), lv, fr, (void*)pl, (void*)ch, hp, x, y, z);
}

// ---------------------------------------------------------------- practice saves
// tomb6.dll, from its quick save / quick load (F5/F9 handler at tomb6+0x1BF134):
//   CanQuickSave()        tomb6+0x1A1B50  (no cutscene, state machine idle, Lara controllable)
//   save:  byte 0x2E36CE = 1; 0xAF3C0(); 0xC85D0(); 0xC8B90(); SaveGameBuild(_, buf) 0x1A0E40;
//          0xAF740(); byte 0x2E36CE = 0.  SaveGameBuild ends with host SaveSlot(buf[0x11], buf),
//          which our SaveSlot hook turns into the practice save file.
//   load:  LoadSaveHeader(_, slot) 0x1A0D00 reads host GetSlotPtr(slot): checks "TOMB", +0x11C,
//          copies the level state (+0x360: size, data) to 0x5598460 and the stats back; then the
//          game state byte 0x2E2C39 = 3 makes the main loop rebuild the level from it.
namespace Tr6Sv {
    const uintptr_t Loading = 0x2E2C3A, CanSave = 0x1A1B50, Build = 0x1A0E40, LoadHdr = 0x1A0D00, State = 0x2E2C39, Saving = 0x2E36CE;
    const uintptr_t Pre1 = 0xAF3C0, Pre2 = 0xC85D0, Pre3 = 0xC8B90, Post = 0xAF740;
}
static std::vector<uint8_t> g_tr6Buf(Sv::SlotSize);
static int g_tr6LoadFrames = 0; static bool g_tr6SawLoading = false;
static bool g_tr6LoadPending = false;   // a practice load is under way
static void CompareFrame6();
static void* Tr6ServeBlob(int) { return g_pendingBlob.data(); }
static bool Tr6BlobOk(const uint8_t* b) {
    uint64_t n = *(const uint64_t*)(b + 0x360);
    return *(const uint32_t*)b == 0x424D4F54 && *(const uint32_t*)(b + 0x11C) != 0 && n < Sv::SlotSize && 0x368 + n <= Sv::SlotSize;
}
static void Tr6InvFrame();
static void Tr6TrigFrame();
static void Tr6EnemyFrame();
static void Tr6LogInventory();
// EndLoad (Pawn native, tomb6+0x2AC80 -> 0x1AB880) keeps the level picture up for 120 frames
// (or until a key) whenever BeginLoad stored a picture name, and BeginLoad stores it even with
// loading screens off. For a fast practice load its "is there a picture?" test is turned into
// "never": je +0x300 at tomb6+0x1AB8D5 becomes jmp.
static bool g_tr6EndLoadPatched = false;
static void Tr6PatchEndLoad(bool on) {
    if (on == g_tr6EndLoadPatched) return;
    static const uint8_t orig[6] = {0x0F, 0x84, 0x00, 0x03, 0x00, 0x00}, skip[6] = {0xE9, 0x01, 0x03, 0x00, 0x00, 0x90};
    uint8_t* p = (uint8_t*)(GB() + 0x1AB8D5);
    if (memcmp(p, on ? orig : skip, 6) != 0) { Log("  TR6: EndLoad code isn't what we expect, loading picture left alone"); return; }
    DWORD old; VirtualProtect(p, 6, PAGE_EXECUTE_READWRITE, &old);
    memcpy(p, on ? skip : orig, 6);
    VirtualProtect(p, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), p, 6);
    g_tr6EndLoadPatched = on;
}
static void Tr6PracticeFrame() {
    uintptr_t b = GB();
    if (!g_loadScreenSaved && g_tr6EndLoadPatched) Tr6PatchEndLoad(false);
    Tr6InvFrame();
    Tr6TrigFrame();
    Tr6EnemyFrame();
    Tr6LogInventory();
    ProcessTeleport();
    if (g_tr6LoadPending) {   // wait until the load has finished: loading screens back on, Compare starts
        // byte 0x2E2C3A is set while a map loads (state 3 sets it, the map loader clears it when done)
        uint8_t st = 0, loading = 0; SafeRead(b + Tr6Sv::State, st); SafeRead(b + Tr6Sv::Loading, loading);
        if (loading) g_tr6SawLoading = true;
        ++g_tr6LoadFrames;
        bool playing = (g_tr6SawLoading || g_tr6LoadFrames > 30) && !loading && st == 0 && Tr6InGame() && g_tr6LoadFrames > 5 &&
                       ((bool(*)())(b + Tr6Sv::CanSave))();   // Lara is controllable again: the load (and EndLoad) is over
        if (g_tr6LoadFrames > 1200 || playing) {
            Log("  TR6 load done after %d frames", g_tr6LoadFrames);
            RestoreLoadScreens(false);
            Tr6PatchEndLoad(false);
            g_tr6LoadPending = false;
            CompareOnLoaded();
        }
    } else CompareFrame6();
    if (g_wantLevel) {   // level select: what the script native LoadLevel(…, map) does
        int l = g_wantLevel; g_wantLevel = 0;
        uint8_t st = 0; SafeRead(b + Tr6Sv::State, st);
        if (st != 0 || g_tr6LoadPending) Status("Level select: the game is busy (loading or in a menu). Try again in a moment.");
        else {
            uintptr_t host = 0; SafeRead(b + G().hostPtr, host);
            if (host) for (int i = 0; i <= 3; ++i) ((void(*)(int, int))*(uintptr_t*)(host + 0x268))(0, i);   // stop sounds
            static char name[32]; snprintf(name, sizeof name, "%s", kTr6Files[l]);
            Log("  TR6 level select: LoadMap(DATA\\MAPS\\, %s)", name);
            ((void(*)(const char*, const char*))(b + 0xB9850))((const char*)(b + 0x262290), name);
            if (*(uint8_t*)(b + Tr6Sv::Loading)) { ((void(*)(int))(b + 0xC8C30))(0); *(uint8_t*)(b + Tr6Sv::Loading) = 0; }
            Log("  TR6 level select: now on map %s", Tr6MapFile());
        }
    }
    if (g_wantSave) {
        g_wantSave = false;
        float hp = 0;
        if (!Tr6InGame()) Status("Save state: go into a level first.");
        else if (!Tr6GetHp(hp) || hp <= 0) Status("Save state: Lara is dead.");
        else if (!((bool(*)())(b + Tr6Sv::CanSave))()) Status("Save state: can't save right now (cutscene, menu or loading). Try again in a moment.");
        else {
            memset(g_tr6Buf.data(), 0, g_tr6Buf.size());   // slot byte (+0x11) = 0
            g_captureArmed = true;
            *(uint8_t*)(b + Tr6Sv::Saving) = 1;
            ((void(*)())(b + Tr6Sv::Pre1))(); ((void(*)())(b + Tr6Sv::Pre2))(); ((void(*)())(b + Tr6Sv::Pre3))();
            ((int(*)(void*, void*))(b + Tr6Sv::Build))(nullptr, g_tr6Buf.data());
            ((void(*)())(b + Tr6Sv::Post))();
            *(uint8_t*)(b + Tr6Sv::Saving) = 0;
            Log("  TR6 save: map %s, frames %llu, level data %llu bytes", Tr6MapFile(),
                (unsigned long long)*(uint64_t*)(g_tr6Buf.data() + 8), (unsigned long long)*(uint64_t*)(g_tr6Buf.data() + 0x360));
            if (g_captureArmed) { g_captureArmed = false; Status("Save failed: the game didn't produce save data."); }
        }
    }
    if (g_wantLoad) {
        g_wantLoad = false;
        uint8_t st = 0; SafeRead(b + Tr6Sv::State, st);
        if (!Tr6InGame()) Status("Load: go into a level first.");
        else if (st != 0) Status("Load: the game is busy (loading or in a menu). Try again in a moment.");
        else if (!Tr6BlobOk(g_pendingBlob.data())) Status("Load failed: that file isn't a Tomb Raider VI save.");
        else {
            // hand the game our save through its own "get slot" call, just for this one read
            uintptr_t* slotFn = (uintptr_t*)(*(uintptr_t*)(b + G().hostPtr) + 0xD0);
            uintptr_t old = *slotFn; *slotFn = (uintptr_t)Tr6ServeBlob;
            int r = ((int(*)(void*, int))(b + Tr6Sv::LoadHdr))(nullptr, 0);
            *slotFn = old;
            if (r != 0) Status("Load failed: the game refused the save.");
            else {
                // like -noload: the game skips its loading screen when host+0x514 is 0
                if (g_fastLoad && !g_loadScreenSaved) { g_loadScreenOld = *LoadScreensFlag(); *LoadScreensFlag() = 0; g_loadScreenSaved = true; Tr6PatchEndLoad(true); }
                g_tr6LoadFrames = 0; g_tr6SawLoading = false; g_tr6LoadPending = true;
                *(uint8_t*)(b + Tr6Sv::State) = 3;
                Status("Loaded: " + g_pendingName);
                Log("  TR6 practice load: %s (fast load %d, picture skip %d)", g_pendingName.c_str(), (int)g_fastLoad, (int)g_tr6EndLoadPatched);
            }
        }
    }
}

// ---------------------------------------------------------------- inventory
// Inventory banks at tomb6+0x5595400, 0x1000 bytes each (128 entries of 0x20), the current
// character's bank number is the byte at tomb6+0x5598400. Entry: +0 u16 in use, +2 u16 item id,
// +4 u32 type (2 item, 3 weapon, 4 health, 7 ammo), +8 u32 item-def number, +0x18 u32 count.
// AddItem(id, type) is tomb6+0xCCF60 (count + 1, or a new entry). Item definitions come from
// DATA\INVENT.DB; most item ids are also their string number in TEXT\EN\TEXT_EN.TXT.
namespace Tr6Inv { const uintptr_t Banks = 0x5595400, Bank = 0x5598400, Add = 0xCCF60; }
static uintptr_t Tr6InvBase() {
    uint8_t bank = 0; SafeRead(GB() + Tr6Inv::Bank, bank);
    if (bank > 2) bank = 0;
    return GB() + Tr6Inv::Banks + (uintptr_t)bank * 0x1000;
}
static std::map<int, std::string>& Tr6Text() {
    static std::map<int, std::string> t; static bool loaded = false;
    if (loaded) return t;
    loaded = true;
    char p[MAX_PATH]; GetModuleFileNameA(nullptr, p, MAX_PATH); *(strrchr(p, '\\') + 1) = 0;
    FILE* f = fopen((std::string(p) + "6\\TEXT\\EN\\TEXT_EN.TXT").c_str(), "rb");
    if (!f) { Log("TR6: TEXT_EN.TXT not found, item names will be numbers"); return t; }
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        char* c = line; int id = 0; bool dig = false;
        while (*c >= '0' && *c <= '9') { id = id * 10 + (*c++ - '0'); dig = true; }
        if (!dig || *c != ':') continue;
        std::string s(c + 1); while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (!t.count(id)) t[id] = s;
    }
    fclose(f);
    Log("TR6: %d strings loaded for item names", (int)t.size());
    return t;
}
// Names as the game shows them (from testing); the game doesn't take them from the item number.
static const char* Tr6KnownItem(int id) {
    switch (id) {
    case 145: return "Poison Antidote";   case 146: return "Health Pills";   case 149: return "Large Health Pack";
    case 518: return "Small Health Pack"; case 362: return "Top Part Of Fax"; case 54: return "Crowbar";
    case 58: return "Antique Doubloons";  case 491: return "Apartment Key";  case 87: return "Diamond Ring";
    case 112: return "Vintage Cognac";    case 82: return "Hip Flask";       case 92: return "Sports Watch";
    case 507: return "Scrap Of Paper";    case 361: return "Map Of Sewers Around Louvre"; case 360: return "Map Of Archaeological Dig";
    }
    return nullptr;
}
// Item definitions (DATA\INVENT.DB, loaded by the game): table pointer tomb6+0x2E36B0, count
// tomb6+0x561D1EC, 0x20 bytes each: +4 item id, +8 name key whose low 16 bits are the item's
// string number. The game's strings (TEXT\<lang>\TEXT_<lang>.TXT) are char* at tomb6+0x4D46C40[n].
static int Tr6ItemTextId(int id) {
    uintptr_t tbl = 0; int n = 0;
    if (!SafeRead(GB() + 0x2E36B0, tbl) || !tbl || !SafeRead(GB() + 0x561D1EC, n) || n <= 0 || n > 4096) return -1;
    for (int i = 0; i < n; ++i) {
        int rid = 0, key = 0;
        if (!SafeRead(tbl + i * 0x20 + 4, rid)) return -1;
        if (rid == id && SafeRead(tbl + i * 0x20 + 8, key)) return key & 0xFFFF;
    }
    return -1;
}
static std::string Tr6String(int n) {
    uintptr_t p = 0; char s[160] = {};
    if (n > 0 && n < 0x8000 && SafeRead(GB() + 0x4D46C40 + (uintptr_t)n * 8, p) && p &&
        ReadProcessMemory(GetCurrentProcess(), (LPCVOID)p, s, sizeof s - 1, nullptr) && s[0]) {
        for (char* c = s; *c; ++c) if (*c == '\r' || *c == '\n') { *c = 0; break; }
        return s;
    }
    auto& t = Tr6Text(); auto it = t.find(n);
    return it != t.end() ? it->second : std::string();
}
static std::string Tr6ItemName(int id) {
    std::string s = Tr6String(Tr6ItemTextId(id));
    if (!s.empty() && s != "?" && s.find("DO NOT USE") == std::string::npos) return s;
    if (const char* k = Tr6KnownItem(id)) return k;
    return "Item #" + std::to_string(id);
}
// Every item the game defines, with the type it's given as (from the game's new-game kit:
// weapons type 3, ammo type 7; health by name; everything else type 2).
static int Tr6GuessType(int id, const std::string& name) {
    static const int weap[] = {0x120, 0x11B, 0x110, 0x10C, 0x126, 0x12B, 0x129, 0x264, 0x266};
    static const int ammo[] = {0x122, 0x11C, 0x11A, 0x10D, 0x127, 0x12C, 0x12A, 0x265};
    for (int w : weap) if (w == id) return 3;
    for (int a : ammo) if (a == id) return 7;
    if (id == 0x91 || id == 0x95 || id == 0x206 || id == 146) return 4;
    for (const char* k : {"Health", "Pills", "Bandage", "Antidote"}) if (name.find(k) != std::string::npos) return 4;
    for (const char* k : {"Clip", "Ammo", "Battery", "Darts"}) if (name.find(k) != std::string::npos) return 7;
    return 2;
}
static std::vector<Tr6Item> Tr6AllItems() {
    std::vector<Tr6Item> v;
    uintptr_t tbl = 0; int n = 0;
    if (!GameReady() || !IsTR6() || !SafeRead(GB() + 0x2E36B0, tbl) || !tbl || !SafeRead(GB() + 0x561D1EC, n) || n <= 0 || n > 4096) return v;
    for (int i = 0; i < n; ++i) {
        int rid = 0; if (!SafeRead(tbl + i * 0x20 + 4, rid)) break;
        bool dup = false; for (auto& e : v) if (e.id == rid) dup = true;
        if (dup) continue;
        Tr6Item it; it.id = rid; it.name = Tr6ItemName(rid);
        if (it.name.rfind("Item #", 0) == 0) continue;
        it.type = Tr6GuessType(rid, it.name);
        v.push_back(it);
    }
    std::sort(v.begin(), v.end(), [](const Tr6Item& a, const Tr6Item& b) { return a.type != b.type ? a.type < b.type : a.name < b.name; });
    return v;
}
static std::vector<Tr6Item> Tr6Inventory() {
    std::vector<Tr6Item> v;
    if (!GameReady() || !IsTR6() || !Tr6InGame()) return v;
    uintptr_t base = Tr6InvBase();
    for (int i = 0; i < 128; ++i) {
        uint8_t e[0x20];
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(base + i * 0x20), e, sizeof e, nullptr)) break;
        if (!*(uint16_t*)e) continue;
        Tr6Item it; it.slot = i; it.id = *(uint16_t*)(e + 2); it.type = *(int*)(e + 4); it.count = *(int*)(e + 0x18);
        it.name = Tr6ItemName(it.id);
        v.push_back(it);
    }
    return v;
}
// Changes are made on the game's own frame (Tr6PracticeFrame).
struct Tr6InvReq { int op, slot, id, type, n; };   // op 0 set count, 1 remove, 2 give
static std::mutex g_tr6InvMx; static std::vector<Tr6InvReq> g_tr6InvReqs;
static void Tr6SetCount(int slot, int n) { std::lock_guard<std::mutex> l(g_tr6InvMx); g_tr6InvReqs.push_back({0, slot, 0, 0, n}); }
static void Tr6RemoveItem(int slot) { std::lock_guard<std::mutex> l(g_tr6InvMx); g_tr6InvReqs.push_back({1, slot, 0, 0, 0}); }
static void Tr6Give(int id, int type, int n) { std::lock_guard<std::mutex> l(g_tr6InvMx); g_tr6InvReqs.push_back({2, 0, id, type, n}); }
static void Tr6InvFrame() {
    std::vector<Tr6InvReq> q;
    { std::lock_guard<std::mutex> l(g_tr6InvMx); q.swap(g_tr6InvReqs); }
    if (q.empty() || !Tr6InGame()) return;
    uintptr_t base = Tr6InvBase();
    for (auto& r : q) {
        uintptr_t e = base + (uintptr_t)(r.slot & 127) * 0x20;
        if (r.op == 0 && *(uint16_t*)e && r.n >= 1) *(int*)(e + 0x18) = r.n > 999 ? 999 : r.n;
        else if (r.op == 1 && *(uint16_t*)e) {
            Log("  TR6 inventory: removed %s", Tr6ItemName(*(uint16_t*)(e + 2)).c_str());
            *(int*)(e + 0x18) = 0; *(uint16_t*)e = 0;
        } else if (r.op == 2) {
            for (int k = 0; k < r.n && k < 99; ++k) ((void*(*)(int, int))(GB() + Tr6Inv::Add))(r.id, r.type);
            Log("  TR6 inventory: gave %d x %s (id %d, type %d)", r.n, Tr6ItemName(r.id).c_str(), r.id, r.type);
        }
    }
}
// What Lara carries, once per map, so item ids can be named later.
static void Tr6LogInventory() {
    static std::string lastMap;
    if (!Tr6InGame() || lastMap == Tr6MapFile()) return;
    lastMap = Tr6MapFile();
    std::string s;
    for (auto& it : Tr6Inventory()) s += "  [" + std::to_string(it.id) + " t" + std::to_string(it.type) + " x" + std::to_string(it.count) + " " + it.name + "]";
    Log("TR6 inventory in %s:%s", lastMap.c_str(), s.c_str());
}

// ---------------------------------------------------------------- quick spot / bookmarks
// SetPosition (Pawn native, tomb6+0x2F960) writes actor+0x40 (x, y, z, w) and the same into the
// physics body [[actor+0x208]+0x60]+0x200. The actor's 4x4 matrix starts at +0x10, so rows
// +0x10/+0x20/+0x30 are her orientation; they're only restored if they look like one (unit rows).
// Bookmark fields for TR6: x/y/z hold the float bits, anim[0..4], speed, fall, gravity, roty hold
// the 9 orientation floats, room = 1 when the orientation was captured.
static uintptr_t Tr6Body(uintptr_t pl) {
    uintptr_t a = 0, body = 0;
    return pl && SafeRead(pl + 0x208, a) && a && SafeRead(a + 0x60, body) ? body : 0;
}
static int* Tr6RotSlot(Bookmark& m, int i) {
    int* s[9] = {&m.anim[0], &m.anim[1], &m.anim[2], &m.anim[3], &m.anim[4], &m.speed, &m.fall, &m.gravity, &m.roty};
    return s[i];
}
static bool Tr6CaptureMark(Bookmark& m) {
    uintptr_t pl = Tr6Player();
    if (!Tr6InGame() || !pl) return false;
    m.game = g_gameIdx; m.level = ReadLevel();
    float p[3], r[9];
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x40), p, sizeof p, nullptr)) return false;
    memcpy(&m.x, &p[0], 4); memcpy(&m.y, &p[1], 4); memcpy(&m.z, &p[2], 4);
    m.room = 0;
    if (ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x10), r, 12, nullptr) &&
        ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x20), r + 3, 12, nullptr) &&
        ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x30), r + 6, 12, nullptr)) {
        bool unit = true;
        for (int i = 0; i < 3; ++i) { float l = r[i * 3] * r[i * 3] + r[i * 3 + 1] * r[i * 3 + 1] + r[i * 3 + 2] * r[i * 3 + 2]; if (l < 0.9f || l > 1.1f) unit = false; }
        if (unit) { m.room = 1; for (int i = 0; i < 9; ++i) memcpy(Tr6RotSlot(m, i), &r[i], 4); }
        Log("TR6 mark: pos %.2f %.2f %.2f, rows %.2f %.2f %.2f | %.2f %.2f %.2f | %.2f %.2f %.2f -> orientation %s",
            p[0], p[1], p[2], r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], unit ? "kept" : "skipped");
    }
    return true;
}
static bool Tr6ApplyMark(const Bookmark& mc) {
    Bookmark m = mc;
    uintptr_t pl = Tr6Player(); float hp = 0;
    if (!Tr6InGame() || !pl) return false;
    if (m.game != g_gameIdx) { Status(std::string("That spot is in ") + GameLong(m.game) + "."); return false; }
    if (ReadLevel() != m.level) { Status(std::string("That spot is in ") + LevelName(m.level) + "."); return false; }
    if (!Tr6GetHp(hp) || hp <= 0) { Status("Lara is dead: can't teleport."); return false; }
    float p[3]; memcpy(&p[0], &m.x, 4); memcpy(&p[1], &m.y, 4); memcpy(&p[2], &m.z, 4);
    SafeWrite<float>(pl + 0x40, p[0]); SafeWrite<float>(pl + 0x44, p[1]); SafeWrite<float>(pl + 0x48, p[2]);
    if (uintptr_t body = Tr6Body(pl)) { SafeWrite<float>(body + 0x200, p[0]); SafeWrite<float>(body + 0x204, p[1]); SafeWrite<float>(body + 0x208, p[2]); }
    if (m.room == 1)
        for (int i = 0; i < 9; ++i) { float f; memcpy(&f, Tr6RotSlot(m, i), 4); SafeWrite<float>(pl + 0x10 + (i / 3) * 0x10 + (i % 3) * 4, f); }
    Log("Teleport (TR6) to %.2f %.2f %.2f", p[0], p[1], p[2]);
    return true;
}

// ---------------------------------------------------------------- trigger map
// The loaded map keeps one node list per node type at map+0x2008730 (14 lists of {u32 count,
// pad, ptr}); list 3 is NL_TRIGGER (type names at tomb6+0x25F6E0). Entries are 0x10 bytes
// {u32 hash, u32, node*}. Trigger node: +0x40 position (x, y, z; z is up), box +0x1D0 min /
// +0x1E0 max offsets from it, +0x8C bit 0 enabled, +0x1F0 non-zero = rotated box.
// The game tests an actor's position (z raised by the float at tomb6+0x26CD28) against it.
static bool Tr6TriggerMap(Tr6TrigView& v, float range) {
    uintptr_t b = GB(), map = 0, arr = 0, pl = Tr6Player(); uint32_t n = 0;
    if (!pl || !Tr6InGame() || !SafeRead(b + G().tr6Map, map) || !map) return false;
    if (!SafeRead(map + 0x2008730 + 3 * 0x10, n) || !SafeRead(map + 0x2008738 + 3 * 0x10, arr) || !arr || n > 20000) return false;
    float lift = 0; SafeRead(b + 0x26CD28, lift);
    SafeRead(pl + 0x40, v.lx); SafeRead(pl + 0x44, v.ly); SafeRead(pl + 0x48, v.lz);
    v.total = (int)n; v.range = range; v.boxes.clear();
    v.yaw = g_tr6Yaw; v.yawOk = g_tr6YawOk; v.camYaw = g_tr6CamYaw; v.camOk = g_tr6CamOk;
    float lzt = v.lz + lift;
    for (uint32_t i = 0; i < n; ++i) {
        uintptr_t node = 0; if (!SafeRead(arr + i * 0x10 + 8, node) || !node) continue;
        float p[3], mn[3], mx[3]; uint32_t fl = 0, rot = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x40), p, 12, nullptr) ||
            !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x1D0), mn, 12, nullptr) ||
            !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x1E0), mx, 12, nullptr)) continue;
        SafeRead(node + 0x8C, fl); SafeRead(node + 0x1F0, rot);
        Tr6TrigBox t; t.idx = (int)i;
        t.x0 = p[0] + mn[0]; t.x1 = p[0] + mx[0]; t.y0 = p[1] + mn[1]; t.y1 = p[1] + mx[1]; t.z0 = p[2] + mn[2]; t.z1 = p[2] + mx[2];
        if (!(t.x1 > t.x0 && t.y1 > t.y0 && t.z1 > t.z0) || t.x1 - t.x0 > 1e6f) continue;
        if (t.x1 < v.lx - range || t.x0 > v.lx + range || t.y1 < v.ly - range || t.y0 > v.ly + range) continue;
        t.active = fl & 1; t.oriented = rot != 0;
        t.inside = v.lx > t.x0 && v.lx < t.x1 && v.ly > t.y0 && v.ly < t.y1 && lzt > t.z0 && lzt < t.z1;
        v.boxes.push_back(t);
    }
    static std::string logged;   // once per map: what was found, to check the layout
    if (logged != Tr6MapFile()) {
        logged = Tr6MapFile();
        Log("TR6 triggers in %s: %u in the list, %d near Lara (lift %.1f)", logged.c_str(), n, (int)v.boxes.size(), lift);
        for (size_t k = 0; k < v.boxes.size() && k < 5; ++k) { auto& t = v.boxes[k];
            Log("   #%d x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f %s%s", t.idx, t.x0, t.x1, t.y0, t.y1, t.z0, t.z1, t.active ? "on" : "off", t.oriented ? " rotated" : ""); }
    }
    return true;
}
// Trigger #i of the current map as a world box (false if it doesn't exist).
static bool Tr6TrigBoxAt(int i, Tr6TrigBox& t) {
    uintptr_t b = GB(), map = 0, arr = 0, node = 0; uint32_t n = 0;
    if (i < 0 || !SafeRead(b + G().tr6Map, map) || !map) return false;
    if (!SafeRead(map + 0x2008730 + 3 * 0x10, n) || !SafeRead(map + 0x2008738 + 3 * 0x10, arr) || !arr || n > 20000 || (uint32_t)i >= n) return false;
    if (!SafeRead(arr + i * 0x10 + 8, node) || !node) return false;
    float p[3], mn[3], mx[3];
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x40), p, 12, nullptr) ||
        !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x1D0), mn, 12, nullptr) ||
        !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x1E0), mx, 12, nullptr)) return false;
    t.idx = i; t.x0 = p[0] + mn[0]; t.x1 = p[0] + mx[0]; t.y0 = p[1] + mn[1]; t.y1 = p[1] + mx[1]; t.z0 = p[2] + mn[2]; t.z1 = p[2] + mx[2];
    return t.x1 > t.x0 && t.y1 > t.y0 && t.z1 > t.z0 && t.x1 - t.x0 < 1e6f;
}
static bool Tr6LaraIn(const Tr6TrigBox& t) {
    uintptr_t pl = Tr6Player(); float x = 0, y = 0, z = 0, lift = 0;
    if (!pl || !SafeRead(pl + 0x40, x) || !SafeRead(pl + 0x44, y) || !SafeRead(pl + 0x48, z)) return false;
    SafeRead(GB() + 0x26CD28, lift); z += lift;
    return x > t.x0 && x < t.x1 && y > t.y0 && y < t.y1 && z > t.z0 && z < t.z1;
}
static bool Tr6LaraInTrigger(int i) { Tr6TrigBox t; return Tr6TrigBoxAt(i, t) && Tr6LaraIn(t); }
// The smallest trigger Lara is standing in, or -1.
static int Tr6TriggerUnderLara() {
    uintptr_t map = 0, arr = 0; uint32_t n = 0;
    if (!Tr6InGame() || !SafeRead(GB() + G().tr6Map, map) || !map) return -1;
    if (!SafeRead(map + 0x2008730 + 3 * 0x10, n) || n > 20000) return -1;
    int best = -1; float bestVol = 0;
    for (uint32_t i = 0; i < n; ++i) {
        Tr6TrigBox t; if (!Tr6TrigBoxAt((int)i, t) || !Tr6LaraIn(t)) continue;
        float v = (t.x1 - t.x0) * (t.y1 - t.y0) * (t.z1 - t.z0);
        if (best < 0 || v < bestVol) { best = (int)i; bestVol = v; }
    }
    return best;
}

// ---------------------------------------------------------------- trigger commands (minimap clicks)
// Triggers are map nodes of type 3; their message handler is tomb6+0x1377B0(node, msg, a, b, c, d)
// (the per-type table at tomb6+0x25F750). Message 4 = fire (what the game sends when an actor walks
// in, a = the actor's reference from tomb6+0x176C30), 5 = enable. Bit 0 of node+0x8C is "enabled";
// the game disables a one-shot trigger by clearing it.
static std::mutex g_tr6TrgMx; static std::vector<std::pair<int, int>> g_tr6TrgReqs;   // (trigger #, 0 fire 1 enable 2 disable)
static void Tr6TriggerCmd(int idx, int what) { std::lock_guard<std::mutex> l(g_tr6TrgMx); g_tr6TrgReqs.push_back({idx, what}); }
static uintptr_t Tr6TrigNode(int i) {
    uintptr_t map = 0, arr = 0, node = 0; uint32_t n = 0;
    if (i < 0 || !SafeRead(GB() + G().tr6Map, map) || !map) return 0;
    if (!SafeRead(map + 0x2008730 + 3 * 0x10, n) || !SafeRead(map + 0x2008738 + 3 * 0x10, arr) || !arr || (uint32_t)i >= n || n > 20000) return 0;
    return SafeRead(arr + i * 0x10 + 8, node) ? node : 0;
}
static void Tr6TrigFrame() {
    std::vector<std::pair<int, int>> q;
    { std::lock_guard<std::mutex> l(g_tr6TrgMx); q.swap(g_tr6TrgReqs); }
    uintptr_t b = GB();
    for (auto& r : q) {
        uintptr_t node = Tr6TrigNode(r.first); int type = -1;
        if (!node || !Tr6InGame() || !SafeRead(node + 0x88, type) || type != 3) { Status("That trigger isn't there any more."); continue; }
        auto handler = (int(*)(uintptr_t, int, int, int, int, int))(b + 0x1377B0);
        char m[80];
        if (r.second == 0) {
            int ref = ((int(*)(uintptr_t))(b + 0x176C30))(Tr6Player());
            handler(node, 4, ref, 0, 0, 0);
            snprintf(m, sizeof m, "Trigger #%d fired.", r.first);
        } else if (r.second == 1) {
            handler(node, 5, 0, 0, 0, 0);
            snprintf(m, sizeof m, "Trigger #%d enabled.", r.first);
        } else {
            *(volatile uint32_t*)(node + 0x8C) &= ~1u;
            snprintf(m, sizeof m, "Trigger #%d disabled.", r.first);
        }
        uint32_t fl = 0; SafeRead(node + 0x8C, fl);
        Log("  TR6 trigger #%d: %s (now %s)", r.first, r.second == 0 ? "fire" : r.second == 1 ? "enable" : "disable", fl & 1 ? "enabled" : "disabled");
        Status(m);
    }
}

// ---------------------------------------------------------------- enemies
// Characters are map nodes of type 2 (NL_CHARLOC, node list 2). Node+0x1E0 is the class id from
// DATA\ACTOR.DB (table pointer tomb6+0x3ADB08, count +0x3ADB24, 0x24-byte entries: +0 id, +4 health,
// +8 kind (1 player, 2 extra, 3 enemy, 4 other), +0x10 name[16]). Node+0x1F0 is the character data
// (0xF90 bytes, health float at +0xD64), created by message 15 (tomb6+0x14DBD0 sends 15 then 0, as at
// map load). Node+0x8C bit 0 is "active"; tomb6+0x153B30 is the script's mapAddNodeToActiveList.
static uintptr_t Tr6CharNode(int i) {
    uintptr_t map = 0, arr = 0, node = 0; uint32_t n = 0;
    if (i < 0 || !SafeRead(GB() + G().tr6Map, map) || !map) return 0;
    if (!SafeRead(map + 0x2008730 + 2 * 0x10, n) || !SafeRead(map + 0x2008738 + 2 * 0x10, arr) || !arr || (uint32_t)i >= n || n > 20000) return 0;
    return SafeRead(arr + i * 0x10 + 8, node) ? node : 0;
}
static uintptr_t Tr6ClassOf(int id) {
    uintptr_t tbl = 0; int n = 0, cid = 0;
    if (!SafeRead(GB() + 0x3ADB08, tbl) || !tbl || !SafeRead(GB() + 0x3ADB24, n) || n <= 0 || n > 1000) return 0;
    for (int k = 0; k < n; ++k) if (SafeRead(tbl + k * 0x24, cid) && cid == id) return tbl + k * 0x24;
    return 0;
}
static std::vector<Tr6Enemy> Tr6Enemies() {
    std::vector<Tr6Enemy> v;
    uintptr_t map = 0, pl = Tr6Player(); uint32_t n = 0;
    if (!pl || !Tr6InGame() || !SafeRead(GB() + G().tr6Map, map) || !map || !SafeRead(map + 0x2008730 + 2 * 0x10, n) || n > 20000) return v;
    float lp[3] = {}; ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x40), lp, 12, nullptr);
    for (uint32_t i = 0; i < n; ++i) {
        uintptr_t node = Tr6CharNode((int)i); if (!node || node == pl) continue;
        int cid = 0, kind = 0, hp0 = 0; SafeRead(node + 0x1E0, cid);
        uintptr_t cls = Tr6ClassOf(cid); if (!cls || !SafeRead(cls + 8, kind) || kind != 3) continue;
        Tr6Enemy e; e.idx = (int)i; e.kind = kind;
        char nm[17] = {}; ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(cls + 0x10), nm, 16, nullptr); e.name = nm;
        SafeRead(cls + 4, hp0); e.maxHp = (float)hp0;
        uintptr_t ch = 0; e.hasChar = SafeRead(node + 0x1F0, ch) && ch; if (e.hasChar) SafeRead(ch + 0xD64, e.hp);
        uint32_t fl = 0; SafeRead(node + 0x8C, fl); e.active = fl & 1;
        float p[3] = {}; ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x40), p, 12, nullptr);
        e.dist = sqrtf((p[0] - lp[0]) * (p[0] - lp[0]) + (p[1] - lp[1]) * (p[1] - lp[1]) + (p[2] - lp[2]) * (p[2] - lp[2]));
        v.push_back(e);
    }
    std::sort(v.begin(), v.end(), [](const Tr6Enemy& a, const Tr6Enemy& b) { return a.dist < b.dist; });
    return v;
}
static std::mutex g_tr6EnMx; static std::vector<std::pair<int, int>> g_tr6EnReqs;   // (node #, 0 bring here 1 kill)
static void Tr6EnemyCmd(int idx, int what) { std::lock_guard<std::mutex> l(g_tr6EnMx); g_tr6EnReqs.push_back({idx, what}); }
static void Tr6LogChar(const char* when, int idx, uintptr_t node) {
    uintptr_t ch = 0, list = 0; uint32_t fl = 0, fl2 = 0; float hp = -999, p[3] = {};
    SafeRead(node + 0x1F0, ch); SafeRead(node + 0x8C, fl); SafeRead(node + 0x1FC, fl2); SafeRead(node + 0x30, list);
    uint16_t st = 0; if (ch) { SafeRead(ch + 0xD64, hp); SafeRead(ch + 0xD72, st); }
    ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x40), p, 12, nullptr);
    int16_t room = -1, room2 = -1; SafeRead(node + 0x9C, room); SafeRead(node + 0x9E, room2);
    Log("  TR6 enemy #%d %s: char %p hp %.1f state %u flags %08X/%08X list %p rooms %d/%d pos %.0f %.0f %.0f", idx, when, (void*)ch, hp, (unsigned)st, fl, fl2, (void*)list, room, room2, p[0], p[1], p[2]);
}
// Node+0x9E is the node's room (short). Rooms are [map + 0x1A0 + room * 8]; each keeps a list of its
// nodes per type at room + (type + 0xF) * 0x10 ({head, tail}; node+0 prev, +8 next, +0x30 its list,
// +0x8C bit 0x1000 = in no list; tomb6+0x1490B0 unlinks). The game updates and draws the nodes of the
// rooms around Lara, so an enemy moved to her has to join her room's list.
static void Tr6MoveToLaraRoom(uintptr_t node, uintptr_t pl) {
    uintptr_t map = 0, room = 0, plList = 0; int16_t r = -1, e = -1; int type = 2;
    SafeRead(GB() + G().tr6Map, map); SafeRead(pl + 0x9E, r); SafeRead(node + 0x9E, e); SafeRead(pl + 0x30, plList); SafeRead(node + 0x88, type);
    if (map && r >= 0) SafeRead(map + 0x1A0 + r * 8, room);
    uintptr_t list = room ? room + (uintptr_t)(type + 0xF) * 0x10 : 0;
    Log("  TR6 rooms: Lara %d, enemy %d; Lara's list %p, her room's list %p", r, e, (void*)plList, (void*)list);
    if (!list) return;
    ((void(*)(uintptr_t))(GB() + 0x1490B0))(node);
    *(int16_t*)(node + 0x9E) = r;
    *(uint32_t*)(node + 0x8C) &= ~0x1000u;
    *(uintptr_t*)(node + 0x30) = list;
    uintptr_t* L = (uintptr_t*)list; uintptr_t* N = (uintptr_t*)node;
    N[1] = 0;
    if (!L[0]) { L[0] = L[1] = node; N[0] = 0; }
    else { N[0] = L[1]; ((uintptr_t*)L[1])[1] = node; L[1] = node; }
}
static void Tr6EnemyFrame() {
    std::vector<std::pair<int, int>> q;
    { std::lock_guard<std::mutex> l(g_tr6EnMx); q.swap(g_tr6EnReqs); }
    uintptr_t b = GB(), pl = Tr6Player();
    for (auto& r : q) {
        uintptr_t node = Tr6CharNode(r.first); int type = -1, cid = 0, hp0 = 0;
        if (!node || !pl || !Tr6InGame() || !SafeRead(node + 0x88, type) || type != 2) { Status("That enemy isn't there any more."); continue; }
        SafeRead(node + 0x1E0, cid); uintptr_t cls = Tr6ClassOf(cid); if (cls) SafeRead(cls + 4, hp0);
        char nm[17] = "Enemy"; if (cls) ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(cls + 0x10), nm, 16, nullptr);
        Tr6LogChar(r.second ? "kill, before" : "bring, before", r.first, node);
        uintptr_t ch = 0; SafeRead(node + 0x1F0, ch);
        if (r.second == 2) {   // take Lara to the enemy (stops a little short of it, on her side)
            float e[3], l[3], hp = 0;
            if (!Tr6GetHp(hp) || hp <= 0) { Status("Lara is dead: can't teleport."); continue; }
            ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(node + 0x40), e, 12, nullptr);
            ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x40), l, 12, nullptr);
            float dx = l[0] - e[0], dy = l[1] - e[1], d = sqrtf(dx * dx + dy * dy);
            float p[3] = {e[0], e[1], e[2]};
            if (d > 1) { p[0] += dx / d * 200; p[1] += dy / d * 200; }
            SafeWrite<float>(pl + 0x40, p[0]); SafeWrite<float>(pl + 0x44, p[1]); SafeWrite<float>(pl + 0x48, p[2]);
            if (uintptr_t body = Tr6Body(pl)) { SafeWrite<float>(body + 0x200, p[0]); SafeWrite<float>(body + 0x204, p[1]); SafeWrite<float>(body + 0x208, p[2]); }
            Status(std::string("Lara is next to ") + nm + ".");
        } else if (r.second == 1) {
            if (ch) ((void(*)(uintptr_t, int, int, int))(b + 0x2CD0))(node, 0, 0, 0);   // what the script's KillActor does
            Status(std::string(nm) + (ch ? " killed." : " hasn't appeared yet."));
        } else {
            if (!ch) { ((void(*)(uintptr_t))(b + 0x14DBD0))(node); SafeRead(node + 0x1F0, ch); }
            if (!ch) { Status(std::string("Couldn't create ") + nm + "."); Tr6LogChar("bring, no char", r.first, node); continue; }
            float hp = 0; SafeRead(ch + 0xD64, hp);
            if (hp <= 0) { Status(std::string(nm) + " is dead: bringing enemies back to life isn't supported yet."); continue; }
            float lp[3]; ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x40), lp, 12, nullptr);
            float yr = (g_tr6YawOk ? g_tr6Yaw : 0) * 3.14159265f / 180, d = 250;
            float p[3] = {lp[0] + sinf(yr) * d, lp[1] + cosf(yr) * d, lp[2]};
            SafeWrite<float>(node + 0x40, p[0]); SafeWrite<float>(node + 0x44, p[1]); SafeWrite<float>(node + 0x48, p[2]);
            { uintptr_t a = 0; SafeRead(node + 0x208, a); Log("  TR6 enemy body: controller %p, body %p", (void*)a, (void*)Tr6Body(node)); }
            if (uintptr_t body = Tr6Body(node)) { SafeWrite<float>(body + 0x200, p[0]); SafeWrite<float>(body + 0x204, p[1]); SafeWrite<float>(body + 0x208, p[2]); }
            *(volatile uint32_t*)(node + 0x8C) |= 1u;
            *(volatile uint32_t*)(node + 0x1FC) |= 0x20u;   // "in play": the game only updates / draws characters with it
            Tr6MoveToLaraRoom(node, pl);
            Status(std::string(nm) + " is in front of Lara.");
        }
        Tr6LogChar("after", r.first, node);
    }
}
