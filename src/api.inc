// ======================================================================
// Game-side implementation of the functions the menu UI uses (ui_api.h).
// ======================================================================
static Snap ReadSnap() {
    Snap s;
    s.activeGame = ActiveGameIdx();
    s.versionOk = GameReady();
    if (!s.versionOk) return s;
    uintptr_t b = GB(), lara = 0; uint8_t title = 0;
    const GameDef& d = G();
    s.level = ReadLevel();
#ifdef TR456
    if (IsTR6()) {
        s.tr6 = true; s.hasTotal = true;
        uint32_t fr = 0; SafeRead(b + d.tr6Timer, fr); s.total = s.igt = fr / 2;   // 60 fps frames -> 30/s ticks
        s.title = !Tr6InGame();
        uintptr_t pl = Tr6Player(); float hp = 0;
        if (!s.title && pl && Tr6GetHp(hp) && SafeRead(pl + 0x40, s.fx)) {
            SafeRead(pl + 0x44, s.fy); SafeRead(pl + 0x48, s.fz);
            s.lara = true; s.hp = (int)(hp * 10 + 0.5f);
            s.facing = g_tr6Yaw; s.camOk = g_tr6CamOk; s.camYaw = g_tr6CamYaw; s.camPitch = g_tr6CamPitch;
            s.x = (int)s.fx; s.y = (int)s.fy; s.z = (int)s.fz;
        }
        s.enemiesLeft = -1; s.itemsLeft = -1;
        return s;
    }
    SafeRead(b + d.gameTimer, s.total); s.hasTotal = true;
    s.igt = s.total;                        // TR4-6 keep no per-level timer: the game total stands in
    SafeRead(b + d.laraItem, lara);
    s.title = s.level == 0;
    s.camOk = ReadCamera(s.camYaw, s.camPitch);
    int16_t hp4 = 0;
    if (lara && SafeRead(lara + Off::Hp, hp4) && SafeRead(lara + Off::X, s.x)) {
        int16_t room = 0, state = 0, speed = 0, fall = 0, roty = 0;
        s.lara = true; s.hp = hp4;
        SafeRead(lara + Off::Y, s.y); SafeRead(lara + Off::Z, s.z);
        SafeRead(lara + Off::Room, room); SafeRead(lara + Off::State, state);
        SafeRead(lara + Off::Speed, speed); SafeRead(lara + Off::Fall, fall); SafeRead(lara + Off::RotY, roty);
        s.room = room; s.state = state; s.speed = speed; s.fall = fall; s.facing = (uint16_t)roty * 360.0f / 65536.0f;
        uintptr_t st = b + d.stats; uint16_t kills = 0; uint8_t secrets = 0, medis = 0;   // whole-game totals
        SafeRead(st + 0x4, s.dist); SafeRead(st + 0x8, s.ammo); SafeRead(st + 0xC, s.hits);
        SafeRead(st + 0x14, kills); SafeRead(st + 0x16, secrets); SafeRead(st + 0x17, medis);
        s.kills = kills; s.secrets = secrets; s.medis = medis; s.pickups = 0;
        s.enemiesLeft = CountEnemiesLeft(); s.itemsLeft = (int)ListLevelPickups().size();
    }
    return s;
#endif
    SafeRead(b + d.stats, s.igt);
    SafeRead(b + d.title, title); SafeRead(b + d.laraItem, lara);
    s.title = title != 0;
    uint64_t total = s.igt;
    if (d.perLevelTimer) {
        // TR3 lets you pick the order of its middle chapters, so add every other level's time
        int upTo = g_gameIdx == 2 ? d.numLevels : s.level;
        for (int l = 1; l < upTo && l < d.numLevels; ++l) { if (l == s.level) continue; uint32_t lt = 0; SafeRead(b + d.perLevelTimer + l * d.perLevelStride, lt); total += lt; }
        s.total = (uint32_t)total;
    } else s.total = 0;
    s.hasTotal = d.perLevelTimer != 0;
    int16_t hp = 0, room = 0, state = 0, speed = 0, fall = 0, roty = 0;
    if (lara && SafeRead(lara + Off::Hp, hp) && SafeRead(lara + Off::X, s.x)) {
        s.lara = true; s.hp = hp;
        SafeRead(lara + Off::Y, s.y); SafeRead(lara + Off::Z, s.z);
        SafeRead(lara + Off::Room, room); SafeRead(lara + Off::State, state);
        SafeRead(lara + Off::Speed, speed); SafeRead(lara + Off::Fall, fall); SafeRead(lara + Off::RotY, roty);
        s.room = room; s.state = state; s.speed = speed; s.fall = fall; s.facing = (uint16_t)roty * 360.0f / 65536.0f;
        uintptr_t st = b + d.stats; uint16_t secrets = 0; uint8_t pickups = 0, medis = 0;
        SafeRead(st + 0x4, s.ammo); SafeRead(st + 0x8, s.hits); SafeRead(st + 0xC, s.kills);
        SafeRead(st + 0x10, s.dist); SafeRead(st + 0x14, secrets); SafeRead(st + 0x16, pickups); SafeRead(st + 0x17, medis);
        for (int i = 0; i < 16; ++i) s.secrets += (secrets >> i) & 1;
        s.pickups = pickups; s.medis = medis;
        s.camOk = ReadCamera(s.camYaw, s.camPitch);
        s.enemiesLeft = CountEnemiesLeft(); s.itemsLeft = (int)ListLevelPickups().size();
    }
    return s;
}
// What the UI needs to know about the running game.
static const char* GameShort() { return G().shortName; }
static int NumLevels() { return G().numLevels; }
static std::vector<WeaponInfo> GameWeapons() {
    std::vector<WeaponInfo> v;
    for (int i = 0; i < G().numWeapons; ++i) v.push_back({G().weapons[i].name, G().weapons[i].weapon, G().weapons[i].ammo});
    return v;
}
static int MediObj(bool large) { return large ? G().largeMedi : G().smallMedi; }
static int FlaresObj() { return G().flares; }
static std::string ModDir() { return g_modDir; }
static bool PracticeAvailable() { return g_hooksOk; }
static bool PracticeBusy() { return g_loadArmed || g_captureArmed || g_wantLoad || g_wantSave || g_wantLevel; }
static std::string PendingText() {
    return std::string((g_wantLoad || g_loadArmed) ? "Loading: " : "Saving: ") + g_pendingName;
}
static void CancelPending() {
    g_wantLoad = g_wantSave = false; g_loadArmed = g_captureArmed = false;
    RestoreLoadScreens(false);
    Status("Cancelled.");
}
static void LoadPractice(int i) {
    if (i < 0 || i >= (int)g_practice.size()) return;
    std::vector<uint8_t> b;
    if (ReadBlobFile(g_practice[i].path, b)) { g_stopModesReq = true; StartLoad(b, g_practice[i].name); } else Status("Could not read " + g_practice[i].path);
}
static bool RenamePractice(int i, const std::string& name) {
    if (i < 0 || i >= (int)g_practice.size()) return false;
    std::string np = g_saveDir + Sanitize(name) + SaveExt();
    if (np == g_practice[i].path) return true;
    if (MoveFileA(g_practice[i].path.c_str(), np.c_str())) { Status("Renamed to " + Sanitize(name) + "."); RefreshPractice(); return true; }
    Status("Rename failed (that name is already used?)"); return false;
}
static void DeletePractice(int i) {
    if (i < 0 || i >= (int)g_practice.size()) return;
    std::string n = g_practice[i].name;
    DeleteFileA(g_practice[i].path.c_str()); Status("Deleted " + n + "."); RefreshPractice();
}
static std::vector<GameSlotInfo> ListGameSlots() {
    std::vector<GameSlotInfo> v;
    if (IsTR6()) return v;   // TR6 game slots: their map isn't known yet
    for (int i = 0; i < Sv::NumSlots; ++i) {
        const uint8_t* s = GameSlot(i);
        if (!s || *(const int*)s == 0) continue;
        v.push_back({i, BlobLevel(s), *(const int*)(s + Sv::OffNum), BlobTime(s)});
    }
    return v;
}
static void LoadGameSlot(int i) {
    const uint8_t* s = GameSlot(i); if (!s || *(const int*)s == 0) return;
    char nm[160]; snprintf(nm, sizeof nm, "Slot %d - %s", i + 1, LevelName(BlobLevel(s)));
    g_stopModesReq = true; StartLoad(std::vector<uint8_t>(s, s + Sv::SlotSize), nm);
}
static void CopyGameSlot(int i) {
    const uint8_t* s = GameSlot(i); if (!s || *(const int*)s == 0) return;
    char pn[160]; snprintf(pn, sizeof pn, "%s (slot %d)", LevelName(BlobLevel(s)), i + 1);
    Status(WriteBlob(pn, s) ? std::string("Copied to practice saves: ") + pn : "Copy failed");
}
static void CopyAllGameSlots() {
    int n = 0;
    for (int i = 0; i < Sv::NumSlots; ++i) {
        const uint8_t* s = GameSlot(i);
        if (!s || *(const int*)s == 0) continue;
        char pn[160]; snprintf(pn, sizeof pn, "%s (slot %d)", LevelName(BlobLevel(s)), i + 1);
        if (WriteBlob(pn, s)) ++n;
    }
    Status("Copied " + std::to_string(n) + " game saves to practice saves.");
}
static void OpenPath(int which) {
    std::string p = which == 0 ? g_modDir : which == 1 ? g_saveDir : which == 3 ? g_dataDir : g_modDir + "trr_modmenu.log";
    ShellExecuteA(nullptr, "open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
static void SetHpNow(int v) {
#ifdef TR456
    if (IsTR6()) { if (GameReady()) Tr6SetHp(v); return; }
#endif
    uintptr_t lara = 0; int16_t hp = 0;
    if (!GameReady() || !SafeRead(GB() + G().laraItem, lara) || !SafeRead(lara + Off::Hp, hp) || hp <= 0) return;
    SetHp(lara, v);
}
static void RequestGive(int req) { g_giveRequest = req; }
static void RequestGiveObj(int obj, int times) { g_giveObj = obj; g_giveTimes = times; g_giveRequest = 5; }
static void RequestSpawn(int obj, int dist, int count) { g_spawnDist = dist; g_spawnCount = count; g_spawnObj = obj; }
static int SpawnedCount() { return (int)g_spawned.size(); }
static std::vector<ActivityLine> Activity() { std::lock_guard<std::mutex> lk(g_statusMx); return g_activity; }
static std::string HudStatus() { std::lock_guard<std::mutex> lk(g_statusMx); return g_statusHud ? ((!g_status.empty() && Now() - g_statusAt < 6) ? g_status : std::string()) : std::string(); }
static std::string CurrentStatus() { std::lock_guard<std::mutex> lk(g_statusMx); return (!g_status.empty() && Now() - g_statusAt < 6) ? g_status : std::string(); }
static std::vector<Bookmark>& Bookmarks() { return g_marks; }
static void RequestMark(const std::string& name) { g_markName = name; g_markReq = 1; }
static void RequestTeleport(int i) { g_tpReq = i; }
static void RenameBookmark(int i, const std::string& n) {
    if (i < 0 || i >= (int)g_marks.size()) return;
    g_marks[i].name = n; for (char& c : g_marks[i].name) if (c == '|' || c == '\n') c = ' ';
    SaveMarks(); Status("Renamed to " + g_marks[i].name + ".");
}
static void DeleteBookmark(int i) {
    if (i < 0 || i >= (int)g_marks.size()) return;
    std::string n = g_marks[i].name; g_marks.erase(g_marks.begin() + i); SaveMarks(); Status("Deleted " + n + ".");
}
static bool QuickSpotSet() { return g_quickSet; }
static void CloseMenu() { g_menuOpen = false; ImGui::GetIO().MouseDrawCursor = false; RecenterGameMouse(); }
static void OpenMenu() { if (g_menuOpen) return; g_menuOpen = true; g_refreshName = true; ImGui::GetIO().MouseDrawCursor = true; ReleaseCapture(); }

// Save-state hotkey: like the "Save state" button, named after the level.
static void HotkeySaveState() {
    if (!GameReady() || PracticeBusy() || !g_hooksOk) return;
    Snap s = ReadSnap();
    if (s.title || !s.lara) { Status("Save state: go into a level first."); return; }
    StartCapture(LevelName(s.level));
}
// END hotkey: load the newest practice save of the running game.
static void LoadLatestPractice() {
    if (!GameReady() || PracticeBusy() || !g_hooksOk) return;
    WIN32_FIND_DATAA fd; std::string best; FILETIME bt{};
    HANDLE h = FindFirstFileA((g_saveDir + "*" + SaveExt()).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) { Status("No practice save yet: save a state first."); return; }
    do {
        if (best.empty() || CompareFileTime(&fd.ftLastWriteTime, &bt) > 0) { best = fd.cFileName; bt = fd.ftLastWriteTime; }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::vector<uint8_t> b;
    std::string name = best.substr(0, best.size() - SaveExt().size());
    if (ReadBlobFile(g_saveDir + best, b)) { g_stopModesReq = true; StartLoad(b, name); } else Status("Could not read " + best);
}

// ---- game version: the exe has no version resource, so builds are told apart by the
// link time stamped in the exe header. Known builds get a name, others show their date.
struct KnownBuild { uint32_t stamp; const char* name; };
#ifdef TR456
static const KnownBuild kBuilds[] = { {0x68C12FEB, "19 September 2025 patch, build 19923088"} };
#else
static const KnownBuild kBuilds[] = { {0x689F9D6D, "15 August 2025 patch, build 19617537"} };
#endif
static uint32_t ExeStamp() {
    uintptr_t b = (uintptr_t)GetModuleHandleA(nullptr); if (!b) return 0;
    auto dos = (const IMAGE_DOS_HEADER*)b;
    return ((const IMAGE_NT_HEADERS*)(b + dos->e_lfanew))->FileHeader.TimeDateStamp;
}
static std::string GameVersionText() {
    static std::string cached;
    if (!cached.empty()) return cached;
    uint32_t st = ExeStamp(); const char* name = nullptr;
    for (auto& k : kBuilds) if (k.stamp == st) name = k.name;
    time_t t = (time_t)st; struct tm tmv; gmtime_s(&tmv, &t);
    char d[32]; strftime(d, sizeof d, "%d %b %Y", &tmv);
    char b[128];
    if (name) snprintf(b, sizeof b, "%s", name);
    else snprintf(b, sizeof b, "Unknown build (exe dated %s)", d);
    cached = b; Log("Game version: %s, exe stamp 0x%08X", b, st);
    return cached;
}

// ---- level select
static std::string LevelSelectName(int l) {
    if (l <= 0 || l >= LevelSelectCount()) return "?";
    return G().levels[l];
}
static void RequestLevelStart(int l) {
    if (!GameReady() || PracticeBusy() || !g_hooksOk || l <= 0 || l >= LevelSelectCount()) return;
#ifdef TR456
#endif
    g_cmpPending = false;
    if (g_cmpRunning) { g_cmpRunning = false; }
    g_stopModesReq = true;
    Status("Starting " + LevelSelectName(l) + "...");
    g_wantLevel = l;
}

// ---- live input bits (v4.0): the game's own INPUT word, so any keyboard or pad binding shows.
// TR1-3 only for now. Returns false when unknown. Logs the first changes so wrong addresses show up.
static bool GameInputBits(uint32_t& out) {
    out = 0;
    if (kIsTR456 || !GameReady()) return false;
    if (!SafeRead(GB() + kInputVar[g_gameIdx], out)) return false;
    static uint32_t last = 0; static int logged = 0;
    if (out != last && logged < 40) { Log("Input %s: %08X", G().shortName, out); ++logged; }
    last = out;
    return true;
}

// ---- control scheme + the player's own bindings (v5.2, TR1-3 launcher tomb123.exe).
// Settings flags dword at exe+0x2641C4: bit 1 = Modern controls. Two binding sets of 14 entries
// (input bit, key, pad button) at exe+0x2641F8, 0xA8 bytes each: set 0 Tank, set 1 Modern.
// Key / button states: one byte per key at exe+0x264070. Left stick at exe+0x264360 / +0x264364.
// Checked against the code that reads them (exe+0x17F0) so another exe version just turns this off.
static uintptr_t CtlExe() {
    static uintptr_t base = 0; static int ok = -1;
    if (ok < 0) {
        base = (uintptr_t)GetModuleHandleA(nullptr);
        static const uint8_t sig[] = {0x44,0x8b,0x0d,0xcd,0x29,0x26,0x00,0x45,0x33,0xc0,0x41,0x8b,0xc1,0x48,0xd1,0xe8,0x83,0xe0,0x01,0x48,0x69,0xd0,0xa8,0x00,0x00,0x00};
        uint8_t b[sizeof sig] = {};
        ok = !kIsTR456 && base && ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(base + 0x17F0), b, sizeof b, nullptr) && !memcmp(b, sig, sizeof sig);
        Log("Controls: bindings %s", ok ? "found" : "not found (other game version)");
    }
    return ok ? base : 0;
}
// 0 = Tank, 1 = Modern, -1 = unknown.
static int ControlScheme() {
    uintptr_t e = CtlExe(); uint32_t f = 0;
    if (!e || !SafeRead(e + 0x2641C4, f)) return -1;
    return (f >> 1) & 1;
}
static bool ToggleControlScheme() {
    uintptr_t e = CtlExe(); uint32_t f = 0;
    if (!e || !SafeRead(e + 0x2641C4, f)) { Status("Couldn't find the control setting in this game version."); return false; }
    f ^= 2;
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)(e + 0x2641C4), &f, 4, nullptr);
    Status((f & 2) ? "Controls: Modern." : "Controls: Tank.");
    Log("Controls switched to %s", (f & 2) ? "Modern" : "Tank");
    return true;
}
// What the player is holding, as the game's input bits, read through the bindings of the scheme in use.
static bool LogicalInputs(uint32_t& out, int& scheme) {
    out = 0; scheme = -1;
    uintptr_t e = CtlExe(); if (!e || !GameReady()) return false;
    uint32_t f = 0; uint8_t ks[0x80] = {}; struct Bind { uint32_t bit, key, pad; } bd[14];
    if (!SafeRead(e + 0x2641C4, f) || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(e + 0x264070), ks, sizeof ks, nullptr)) return false;
    scheme = (f >> 1) & 1;
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(e + 0x2641F8 + scheme * 0xA8), bd, sizeof bd, nullptr)) return false;
    // like the game: each held key / button gives the first binding that uses it. An unbound
    // action holds key 0, which is also LEFT, so checking every binding lit FLARE with LEFT.
    // The array holds 0x75 keys (0x00-0x74); 0x75 means "not bound" and its byte is already the
    // game's copy of last frame's LEFT. Reading it is what lit FLARE with LEFT.
    for (uint32_t k = 0; k < 0x75; ++k) if (ks[k])
        for (auto& b : bd) if (b.key == k || b.pad == k) { out |= b.bit; break; }
    int sx = 0, sy = 0; SafeRead(e + 0x264360, sx); SafeRead(e + 0x264364, sy);
    if (sx > 0x20 && sx < 0x400) out |= 8; else if (sx < -0x20 && sx > -0x400) out |= 4;
    if (sy > 0x20 && sy < 0x400) out |= 1; else if (sy < -0x20 && sy > -0x400) out |= 2;
    return true;
}

// ---- small file helpers for the mod data folder (v6.0)
static bool FileThere(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static void MakeDir(const std::string& p) { CreateDirectoryA(p.c_str(), nullptr); }
static bool CopyTo(const std::string& from, const std::string& to) { return CopyFileA(from.c_str(), to.c_str(), FALSE) != 0; }
static bool MoveTo(const std::string& from, const std::string& to) { return MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) != 0; }
static std::vector<std::string> ListDirs(const std::string& dir) {
    std::vector<std::string> v; WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return v;
    do { if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..")) v.push_back(fd.cFileName); }
    while (FindNextFileA(h, &fd));
    FindClose(h); std::sort(v.begin(), v.end()); return v;
}
// First file in dir whose name starts with prefix ("start" -> "start.tr2save"), "" if none.
static std::string FindStart(const std::string& dir, const char* prefix) {
    WIN32_FIND_DATAA fd; std::string r;
    HANDLE h = FindFirstFileA((dir + prefix + ".*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) { r = dir + fd.cFileName; FindClose(h); }
    return r;
}
static void DeleteFolder(const std::string& dir) {
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((dir + "*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileA((dir + fd.cFileName).c_str()); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir.c_str());
}
// A new folder under parent named after name ("Name", "Name (2)"...), with its trailing backslash.
static std::string NewFolder(const std::string& parent, const std::string& name) {
    std::string base = Sanitize(name), p = parent + base;
    for (int n = 2; FileThere(p); ++n) p = parent + base + " (" + std::to_string(n) + ")";
    MakeDir(p); return p + "\\";
}
// ---- one-file setups and tricks (v6.1)
// A .tsetup / .ttrick file holds every file of a setup or trick: "TMPK", version, count, then
// per file {u16 name length, name, u32 size, bytes}. The mod unpacks them into Cache\ to use them.
static std::vector<std::string> ListFiles(const std::string& dir, const char* pattern) {
    std::vector<std::string> v; WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + pattern).c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(fd.cFileName); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return v;
}
static bool PackFolder(const std::string& dir, const std::string& file) {
    std::vector<std::string> names = ListFiles(dir, "*");
    std::string tmp = file + ".tmp";
    FILE* o = fopen(tmp.c_str(), "wb"); if (!o) return false;
    uint32_t hd[3] = {0x4B504D54u, 1, (uint32_t)names.size()};   // "TMPK"
    bool ok = fwrite(hd, 4, 3, o) == 3;
    for (auto& n : names) {
        FILE* f = fopen((dir + n).c_str(), "rb"); if (!f) { ok = false; break; }
        std::vector<uint8_t> b; uint8_t buf[65536]; size_t r;
        while ((r = fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + r);
        fclose(f);
        uint16_t nl = (uint16_t)n.size(); uint32_t sz = (uint32_t)b.size();
        ok = ok && fwrite(&nl, 2, 1, o) == 1 && fwrite(n.data(), 1, nl, o) == nl && fwrite(&sz, 4, 1, o) == 1 && (sz == 0 || fwrite(b.data(), 1, sz, o) == sz);
    }
    ok = (fclose(o) == 0) && ok;
    if (!ok) { DeleteFileA(tmp.c_str()); return false; }
    return MoveFileExA(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}
static bool UnpackFile(const std::string& file, const std::string& dir) {
    FILE* f = fopen(file.c_str(), "rb"); if (!f) return false;
    uint32_t hd[3] = {};
    bool ok = fread(hd, 4, 3, f) == 3 && hd[0] == 0x4B504D54u && hd[1] == 1 && hd[2] <= 64;
    for (uint32_t i = 0; ok && i < hd[2]; ++i) {
        uint16_t nl = 0; uint32_t sz = 0; std::string n;
        ok = fread(&nl, 2, 1, f) == 1 && nl > 0 && nl < 128; if (!ok) break;
        n.resize(nl); ok = fread(&n[0], 1, nl, f) == nl && fread(&sz, 4, 1, f) == 1 && sz <= (64u << 20); if (!ok) break;
        if (n.find_first_of("\\/:*?\"<>|") != std::string::npos || n[0] == '.') { ok = false; break; }   // plain file names only
        std::vector<uint8_t> b(sz); ok = sz == 0 || fread(b.data(), 1, sz, f) == sz; if (!ok) break;
        FILE* o = fopen((dir + n).c_str(), "wb"); if (!o) { ok = false; break; }
        if (sz) fwrite(b.data(), 1, sz, o); fclose(o);
    }
    fclose(f); return ok;
}
// A free file name in dir: "Name.ext", "Name (2).ext"...
static std::string NewPackPath(const std::string& dir, const std::string& name, const char* ext) {
    std::string base = Sanitize(name), p = dir + base + ext;
    for (int n = 2; FileThere(p); ++n) p = dir + base + " (" + std::to_string(n) + ")" + ext;
    return p;
}
// Renames a pack after name. Returns its new path, or the old one when it can't be renamed.
static std::string RenamePack(const std::string& file, const std::string& name, const char* ext) {
    size_t sl = file.rfind('\\'); if (sl == std::string::npos) return file;
    std::string dir = file.substr(0, sl + 1), want = dir + Sanitize(name) + ext;
    if (_stricmp(want.c_str(), file.c_str()) == 0) return MoveFileA(file.c_str(), want.c_str()) ? want : file;
    std::string p = NewPackPath(dir, name, ext);
    return MoveFileA(file.c_str(), p.c_str()) ? p : file;
}
static std::string StemOf(const std::string& f) { size_t d = f.rfind('.'); return d == std::string::npos ? f : f.substr(0, d); }
static std::string CacheDir(const char* kind) {   // Cache\Setups\ or Cache\Tricks\, emptied at each start
    std::string c = DataDir() + "Cache\\";
    if (CreateDirectoryA(c.c_str(), nullptr)) SetFileAttributesA(c.c_str(), FILE_ATTRIBUTE_HIDDEN);
    c += kind; c += "\\"; CreateDirectoryA(c.c_str(), nullptr);
    return c;
}
static void ClearCache(const char* kind) {
    std::string c = CacheDir(kind);
    for (auto& d : ListDirs(c)) DeleteFolder(c + d + "\\");
}
// Setup thumbnails as textures for the menu (render thread). 0 = none.
static std::map<std::string, GLuint> g_thumbCache;
static ImTextureID ThumbTexture(const std::string& file) {
    auto& cache = g_thumbCache;
    auto it = cache.find(file); if (it != cache.end()) return (ImTextureID)(intptr_t)it->second;
    GLuint tex = 0;
    FILE* f = fopen(file.c_str(), "rb");
    if (f) {
        uint32_t hd[3] = {}; std::vector<uint8_t> px;
        if (fread(hd, 4, 3, f) == 3 && hd[0] == 0x424D4854u && hd[1] && hd[2] && hd[1] <= 512 && hd[2] <= 512) {
            px.resize((size_t)hd[1] * hd[2] * 3);
            if (fread(px.data(), 1, px.size(), f) == px.size()) {
                GLint prevTex = 0, prevAlign = 4; glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex); glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevAlign);
                glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, hd[1], hd[2], 0, GL_RGB, GL_UNSIGNED_BYTE, px.data());
                glPixelStorei(GL_UNPACK_ALIGNMENT, prevAlign); glBindTexture(GL_TEXTURE_2D, prevTex);
            }
        }
        fclose(f);
    }
    cache[file] = tex;
    return (ImTextureID)(intptr_t)tex;
}
static void ForgetThumb(const std::string& file) {   // the file changed or went away: drop its texture
    auto it = g_thumbCache.find(file); if (it == g_thumbCache.end()) return;
    if (it->second) glDeleteTextures(1, &it->second);
    g_thumbCache.erase(it);
}
