// ======================================================================
// Practice saves (v0.3, all three games since v1.0)
// How it works (Patch 4 Update 2):
//  * tomb123.exe keeps the whole savegame.dat in memory at exe+0x1119D0.
//    TR2's 32 slots start at +0x72004, 0x3800 bytes each.
//  * tomb2.dll asks the exe for slot data through a table of functions
//    (exe+0x263A80 = SaveSlot(slot, data), exe+0x263A88 = GetSlotPtr(slot)).
//  * Loading: we hook GetSlotPtr. When a practice load is armed and the call
//    comes from the dll's load code (return address tomb2+0x2460C), we hand
//    back our own save data instead of the slot's. The game then loads it
//    exactly like a normal save. The list of slots on screen is untouched.
//  * Adding: we hook SaveSlot. When a capture is armed, the save the game
//    just built is written to practice_saves\ and the real slot is NOT touched.
//  * Save/load are triggered directly between frames (no F5/F9 menus), see below.
// ======================================================================
#include <string>
#include <vector>
#include <algorithm>

#ifdef TR456
// TR4-6 (tomb456.exe): same scheme. savegame.dat image at exe+0x1A8B70 (version 0x28),
// 32 slots per game of 0xA470 bytes from +0x2004. Host table: SaveSlot at exe+0x585648,
// GetSlotPtr at exe+0x585650. A slot is the dll's whole savegame struct.
namespace Sv {
    const uintptr_t ExeSaveBuf = 0x1A8B70;
    const uintptr_t SlotsBase  = 0x2004;
    const size_t    SlotSize   = 0xA470;
    const int       NumSlots   = 32;
    const uintptr_t ExeTblSaveSlot = 0x585648, ExeTblGetSlot = 0x585650;
    const uintptr_t ExeFnSaveSlot  = 0x10C0,   ExeFnGetSlot  = 0x11B0;
    const int OffNum = 0x4;
}
#else
namespace Sv {
    const uintptr_t ExeSaveBuf = 0x1119D0;   // savegame.dat image, int version first (0x3B)
    const uintptr_t SlotsBase  = 0x2004;     // TR1 slot 0; each game has 32 slots (0x70000 bytes)
    const size_t    SlotSize   = 0x3800;
    const int       NumSlots   = 32;
    const uintptr_t ExeTblSaveSlot = 0x263A80, ExeTblGetSlot = 0x263A88;
    const uintptr_t ExeFnSaveSlot  = 0x1040,   ExeFnGetSlot  = 0x1120;
    const int OffNum = 0x8;
}
#endif

static std::vector<PracticeSave> g_practice;
static std::string g_saveDir, g_dataDir;
static std::string DataDir() { return g_dataDir; }
// v8.2: every kind of file sits in one folder per game: <base>\TR1\, TR2\, TR3\ (TR4-6 in that mod).
static std::string GameFolder(const std::string& base, int game) {
    if (game < 0 || game > 2) game = 0;
    std::string d = base + kGames[game].shortName + "\\";
    CreateDirectoryA(base.c_str(), nullptr); CreateDirectoryA(d.c_str(), nullptr);
    return d;
}
static const char* const kTrainDir = "My Training Scenarios";   // v8.2: was "Tricks"
static std::vector<uint8_t> g_pendingBlob(Sv::SlotSize);
static volatile bool g_loadArmed = false, g_captureArmed = false;
static std::string g_pendingName, g_status;
static double g_armedAt = 0, g_statusAt = 0;
static int g_selected = -1;
static char g_renameBuf[128] = "", g_newName[128] = "";
static bool g_hooksOk = false, g_onlyThisLevel = false;
static int g_confirmDelete = -1;
static bool g_refreshName = true;

typedef void*(*GetSlotPtr_t)(int);
typedef int(*SaveSlot_t)(int, void*);
static GetSlotPtr_t g_origGetSlot = nullptr;
static SaveSlot_t g_origSaveSlot = nullptr;

static double Now() { return GetTickCount64() / 1000.0; }
static std::vector<ActivityLine> g_activity;
static bool g_statusHud = true;   // false: menu footer / activity only, not the in-game HUD (Compare)
// v1.0: Status() is also called from the download / share threads, so the text and the activity
// list are guarded by a lock; the menu reads copies.
static std::mutex g_statusMx;
static void StatusSet(const std::string& s, bool hud) {
    SYSTEMTIME t; GetLocalTime(&t); char w[16]; snprintf(w, sizeof w, "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);
    {
        std::lock_guard<std::mutex> lk(g_statusMx);
        g_status = s; g_statusAt = Now(); g_statusHud = hud;
        g_activity.push_back({w, s}); if (g_activity.size() > 60) g_activity.erase(g_activity.begin());
    }
    Log("%s", s.c_str());
}
static void Status(const std::string& s) { StatusSet(s, true); }
static void StatusCmp(const std::string& s) { StatusSet(s, false); }
static uintptr_t ExeBase() { return (uintptr_t)GetModuleHandleA(nullptr); }

static const uint8_t* GameSlot(int i) {
    uintptr_t buf = ExeBase() + Sv::ExeSaveBuf;
    if (*(int*)buf != 0x3B) return nullptr;
    return (const uint8_t*)(buf + Sv::SlotsBase + (g_gameIdx * Sv::NumSlots + i) * Sv::SlotSize);
}
static int  BlobLevel(const uint8_t* b) { return G().levelIsByte ? (int)b[G().blobLevel] : *(const int16_t*)(b + G().blobLevel); }
static uint32_t BlobTime(const uint8_t* b) {
    if (IsTR6()) return (uint32_t)(*(const uint64_t*)(b + G().blobTime) / 2);   // 60/s frames -> 30/s ticks
    return *(const uint32_t*)(b + G().blobTime);
}
// TR6 saves don't say which map they are from in a way we can read, so practice save files
// get a trailer after the save data: "TR6M" + the map file name (32 bytes).
#ifdef TR456
static const char* Tr6MapFile();
#endif
static int TrailerLevel(FILE* f) {
#ifdef TR456
    char t[36] = {};
    if (fread(t, 1, 36, f) == 36 && memcmp(t, "TR6M", 4) == 0) { t[35] = 0; return Tr6MapIndex(t + 4); }
#endif
    (void)f; return -1;
}
#ifdef TR456
static const char* Tr6MapName();
#endif
static const char* LevelName(int l) {
#ifdef TR456
    if (IsTR6() && (l < 0 || l >= G().numLevels)) return "Unknown map";
#endif
    return (l >= 0 && l < G().numLevels) ? G().levels[l] : "?";
}
static std::string SaveExt() { return G().ext; }
static std::string Sanitize(std::string s) {
    for (char& c : s) if (strchr("\\/:*?\"<>|", c) || c < 32) c = '_';
    while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
    return s.empty() ? std::string("save") : s;
}
static std::string FmtTime(uint32_t ticks) {
    char b[32]; uint32_t s = ticks / 30;
    snprintf(b, sizeof b, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60); return b;
}

static void RefreshPractice() {
    g_practice.clear();
    if (!g_dataDir.empty()) g_saveDir = GameFolder(g_dataDir + "Savestates\\", g_gameIdx);   // v8.2: this game's save states
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((g_saveDir + "*" + SaveExt()).c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            PracticeSave p; p.path = g_saveDir + fd.cFileName;
            p.name = fd.cFileName; p.name.resize(p.name.size() - SaveExt().size());
            p.written = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
            FILE* f = fopen(p.path.c_str(), "rb");
            if (f) {
                std::vector<uint8_t> b(Sv::SlotSize);
                if (fread(b.data(), 1, b.size(), f) == b.size()) {
                    p.level = IsTR6() ? TrailerLevel(f) : BlobLevel(b.data()); p.time = BlobTime(b.data());
                }
                fclose(f);
            }
            g_practice.push_back(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(g_practice.begin(), g_practice.end(), [](const PracticeSave& a, const PracticeSave& b) {
        return a.level != b.level ? a.level < b.level : a.name < b.name; });
}

static bool WriteBlob(const std::string& name, const void* data) {
    std::string base = Sanitize(name), path = g_saveDir + base + SaveExt();
    for (int n = 2; GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; ++n)
        path = g_saveDir + base + " (" + std::to_string(n) + ")" + SaveExt();
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, Sv::SlotSize, f) == Sv::SlotSize;
#ifdef TR456
    if (ok && IsTR6()) { char t[36] = {'T', 'R', '6', 'M'}; strncpy(t + 4, Tr6MapFile(), 31); ok = fwrite(t, 1, 36, f) == 36; }
#endif
    fclose(f);
    RefreshPractice();
    return ok;
}

// --------------------------------------------------------------- hooks
// The game reads the slot TWICE when loading: once in the level runner and once
// more in the main gameflow loop (which is what picks the level to load). So the
// override stays on for every load-path call until the new level's first frame.
static int g_loadServed = 0;
static void* HookedGetSlot(int slot) {
    uintptr_t ret = (uintptr_t)__builtin_return_address(0);
    if (g_loadArmed && ret != GB() + G().slotListRet) {
        if (g_loadServed++ == 0) Status("Loaded: " + g_pendingName);
        Log("  slot data request (slot %d, from %s+0x%llX) -> practice save", slot, G().dll, (unsigned long long)(ret - GB()));
        return g_pendingBlob.data();
    }
    return g_origGetSlot(slot);
}
static bool SnapSaveHook(void* data);
static int HookedSaveSlot(int slot, void* data) {
    if (SnapSaveHook(data)) return kIsTR456 ? 0 : 1;
    if (g_captureArmed) {
        g_captureArmed = false;
        bool ok = WriteBlob(g_pendingName, data);
        Status(ok ? "Practice save added: " + g_pendingName : "Could not write the practice save file!");
        return kIsTR456 ? 0 : 1;  // the real slot is left untouched (TR4-6: 0 so the slot list isn't marked used)
    }
    return g_origSaveSlot(slot, data);
}

static bool PatchPtr(uintptr_t at, uintptr_t expect, void* hook, void** orig) {
    if (*(uintptr_t*)at != expect) return false;
    DWORD old; VirtualProtect((void*)at, 8, PAGE_READWRITE, &old);
    *orig = (void*)*(uintptr_t*)at; *(uintptr_t*)at = (uintptr_t)hook;
    VirtualProtect((void*)at, 8, old, &old);
    return true;
}
static void UpdateGame();
static bool g_exeHooksOk = false;
static void InitPractice() {
    char p[MAX_PATH]; GetModuleFileNameA(nullptr, p, MAX_PATH);
    *(strrchr(p, '\\') + 1) = 0;
    // v6.0: everything the mod keeps lives in one folder, one sub-folder per kind, easy to share:
    //   TimmyAkmed Mod Menu\Savestates   practice save states
    //   TimmyAkmed Mod Menu\Setups       one folder per setup (start save, inputs, thumbnail)
    //   TimmyAkmed Mod Menu\Tricks       one folder per trick (start save, finish line)
    g_dataDir = std::string(p) + "TimmyAkmed Mod Menu\\";
    CreateDirectoryA(g_dataDir.c_str(), nullptr);
    {   // v8.2: "Tricks" is now "My Training Scenarios"
        std::string oldT = g_dataDir + "Tricks", newT = g_dataDir + kTrainDir;
        if (GetFileAttributesA(oldT.c_str()) != INVALID_FILE_ATTRIBUTES) {
            if (GetFileAttributesA(newT.c_str()) == INVALID_FILE_ATTRIBUTES && MoveFileA(oldT.c_str(), newT.c_str())) Log("Renamed Tricks to %s", kTrainDir);
            else {   // both there: move the files over
                WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((oldT + "\\*").c_str(), &fd); CreateDirectoryA(newT.c_str(), nullptr);
                if (h != INVALID_HANDLE_VALUE) { do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) MoveFileA((oldT + "\\" + fd.cFileName).c_str(), (newT + "\\" + fd.cFileName).c_str()); } while (FindNextFileA(h, &fd)); FindClose(h); }
                RemoveDirectoryA(oldT.c_str());
            }
        }
    }
    for (const char* sub : {"Savestates", "Setups", kTrainDir}) CreateDirectoryA((g_dataDir + sub).c_str(), nullptr);
    g_saveDir = g_dataDir + "Savestates\\";
    {   // move the save states from the old practice_saves folder
        std::string old = std::string(p) + "practice_saves\\"; WIN32_FIND_DATAA fd; int n = 0;
        HANDLE h = FindFirstFileA((old + "*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && MoveFileA((old + fd.cFileName).c_str(), (g_saveDir + fd.cFileName).c_str())) ++n; }
            while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        if (RemoveDirectoryA(old.c_str()) || n) Log("Moved %d save states from practice_saves to %s", n, g_saveDir.c_str());
    }
    {   // v8.2: save states into their game's folder (told apart by the extension: .tr1save, .tr2save...)
        int n = 0;
        for (int gi = 0; gi < 3; ++gi) {
            WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((g_saveDir + "*" + kGames[gi].ext).c_str(), &fd);
            if (h == INVALID_HANDLE_VALUE) continue;
            std::string to = GameFolder(g_saveDir, gi);
            do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::string src = g_saveDir + fd.cFileName, dst = to + fd.cFileName;
                for (int k = 2; GetFileAttributesA(dst.c_str()) != INVALID_FILE_ATTRIBUTES; ++k) { std::string st = fd.cFileName; st = st.substr(0, st.size() - strlen(kGames[gi].ext)); dst = to + st + " (" + std::to_string(k) + ")" + kGames[gi].ext; }
                if (MoveFileA(src.c_str(), dst.c_str())) ++n; } } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        if (n) Log("Moved %d save states into their game folders", n);
    }
    RefreshPractice();   // tricks and setups from before v6.0 copy their start saves from this list
#ifdef TR456
    // TR4-6 loads by copying the save into the dll's savegame struct ourselves (like the
    // game's quick load), so only SaveSlot is hooked.
    uintptr_t exe = ExeBase();
    bool b = PatchPtr(exe + Sv::ExeTblSaveSlot, exe + Sv::ExeFnSaveSlot, (void*)HookedSaveSlot, (void**)&g_origSaveSlot);
    g_exeHooksOk = b;
    Log("Practice saves: dir %s, SaveSlot hook %d, save image version 0x%X", g_saveDir.c_str(), b, *(int*)(exe + Sv::ExeSaveBuf));
#else
    uintptr_t exe = ExeBase();
    bool a = PatchPtr(exe + Sv::ExeTblGetSlot, exe + Sv::ExeFnGetSlot, (void*)HookedGetSlot, (void**)&g_origGetSlot);
    bool b = PatchPtr(exe + Sv::ExeTblSaveSlot, exe + Sv::ExeFnSaveSlot, (void*)HookedSaveSlot, (void**)&g_origSaveSlot);
    g_exeHooksOk = a && b;
    Log("Practice saves: dir %s, GetSlot hook %d, SaveSlot hook %d, save image version 0x%X",
        g_saveDir.c_str(), a, b, *(int*)(exe + Sv::ExeSaveBuf));
#endif
    UpdateGame();
}

// --------------------------------------------------------------- direct save / load
// We hook the game's per-frame Control() function (tomb2+0xCA90). Between two
// frames we can safely:
//  * SAVE: call CreateSaveGameInfo(0) (tomb2+0x61270) then the "save to slot"
//    routine (tomb2+0x253C0). Our SaveSlot hook catches the data -> file.
//  * LOAD: make Control() return as if the passport "Load" had been chosen.
//    The game's own level runner then asks for the slot data (GetSlotPtr hook
//    -> our data) and restarts the level from it, exactly like a normal load.
typedef int(*Control_t)(int, int);
typedef void(*CreateSaveInfo_t)(int);
typedef void(*SaveToSlot_t)(int);
static Control_t g_controlTramp[3] = {};
// Loading screen: tomb2 shows the level picture and fades it in (255 in steps of
// 16 per frame) before loading, then fades it out over the first frames of play.
// It only does that when host+0x314 is non-zero, so for practice loads we turn
// that off for the duration of the load, and clear the fade value afterwards.
#ifdef TR456
static const uintptr_t HostLoadScreens = 0x514;   // tomb456.exe: 1, or 0 with -noload (level picture + ~2 s wait)
#else
static const uintptr_t HostLoadScreens = 0x314;
#endif
static int* LoadScreensFlag() { return (int*)(*(uintptr_t*)(GB() + G().hostPtr) + HostLoadScreens); }
static bool g_fastLoad = true, g_loadScreenSaved = false;
static int  g_loadScreenOld = 0;
static volatile bool g_wantSave = false, g_wantLoad = false;

static void ProcessGiveRequest();
static void RecordLaraSpot();
static void ProcessSpawn();
static void ProcessTeleport();
static void ProcessTriggerRequests();
static void RecorderTick();
static void ProcessQwop();
static void ToggleRecorder();
static void ChaosBeforeFrame(int demo);
static void ChaosAfterFrame(int demo);
static void ChaosStop(const char* why);
static void CompareOnLoaded(); static void SpeedrunFrame(); static void StartKitFrame(); static void FlyFrame(); static void FlyCamera();
static volatile int g_kitLevel = 0, g_kitFrom = -1;   // level select: give earlier levels' pickups once level g_kitLevel runs
static void CompareFrame();
static bool CompareRunning();
extern volatile bool g_sawTitle;
// Undo the "no loading screen" switch once the practice load is done/cancelled.
static void RestoreLoadScreens(bool clearFade) {
    if (!g_loadScreenSaved) return;
    *LoadScreensFlag() = g_loadScreenOld; g_loadScreenSaved = false;
    if (clearFade) *(int*)(GB() + G().loadFade) = 0;
}
// Make the game's level runner (or title code) think the passport "Load game"
// was chosen on slot 0. Our GetSlot hook then hands it the practice save.
static void ArmLoadNow() {
    uintptr_t b = GB();
    g_loadArmed = true; g_loadServed = 0; g_sawTitle = false;
    if (g_fastLoad && !g_loadScreenSaved) {
        g_loadScreenOld = *LoadScreensFlag();
        *LoadScreensFlag() = 0; g_loadScreenSaved = true;
    }
    *(int16_t*)(b + G().invChosen) = G().passportOption;
    *(int*)(b + G().passportMode) = 0;
    *(int*)(b + G().passportSlot) = 0;
    *(int*)(b + G().deadFlag) = 0;
}
// ---------------------------------------------------------------- level select (v3.4)
// TR1-3: the passport's "New game" choice (mode 1) makes the level runner return
// START_GAME | (slot + 1), on the title screen and in a level alike, so we pick it with
// slot = level - 1. Before that, the target level's start info (the inventory Lara
// enters a level with) is set to what a new game gives: we run the game's own
// ModifyStartInfo(1) and copy the result, then clear the level's statistics.
static volatile int g_wantLevel = 0;
// ---------------------------------------------------------------- game switch (v8.1, TR1-3)
// The header's TR1 / TR2 / TR3. Another game: the launcher's SetNextGame (host table +0x10),
// then its "quit?" check (host table +0x80, polled by the game's level loop, inventory loop and
// command loop) answers yes until the launcher has moved on: the running game leaves run()
// the same way it does when the window closes, and the launcher (tomb123.exe) starts the next
// game, on its main menu. The same game: the passport's "Exit to title" (mode 2) ends the level.
static volatile int g_wantGame = -1; static double g_wantGameAt = 0;
// v8.2: the player loaded another save / level / game: the UI thread ends Compare and Training
static volatile bool g_stopModesReq = false;
#ifndef TR456
static const uintptr_t kExeHost = 0x2639E0, kExeQuitFn = 0x81D0, kExeCurGame = 0xE4BD8, kExeSetNext = 0x7FE0;
typedef int(*HostQuit_t)();
static HostQuit_t g_hostQuitOrig = nullptr;
static volatile int g_switchTo = -1; static volatile double g_switchAt = 0;
static int HostQuitHook() {
    int t = g_switchTo;
    if (t >= 0) {
        uintptr_t e = (uintptr_t)GetModuleHandleA(nullptr);
        if (*(volatile int*)(e + kExeCurGame) != t && Now() - g_switchAt < 30) return 1;
        g_switchTo = -1;
    }
    return g_hostQuitOrig ? g_hostQuitOrig() : 0;
}
static bool HostQuitHooked() {
    uintptr_t e = (uintptr_t)GetModuleHandleA(nullptr); if (!e) return false;
    uintptr_t* slot = (uintptr_t*)(e + kExeHost + 0x80);
    if (*slot == (uintptr_t)&HostQuitHook) return true;
    if (*slot != e + kExeQuitFn) { Log("  game switch: launcher table not as expected"); return false; }
    g_hostQuitOrig = (HostQuit_t)*slot;
    DWORD old; if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return false;
    *slot = (uintptr_t)&HostQuitHook;
    VirtualProtect(slot, 8, old, &old);
    Log("  game switch: launcher quit check hooked");
    return true;
}
static void RequestGame(int g) {
    if (g < 0 || g > 2) return;
    g_stopModesReq = true;
    uintptr_t e = (uintptr_t)GetModuleHandleA(nullptr);
    int cur = *(volatile int*)(e + kExeCurGame);
    if (g != cur) {
        if (!HostQuitHooked()) { Status("Switching games isn't available in this game version."); return; }
        ((void(*)(int))(e + kExeSetNext))(g);
        g_switchAt = Now(); g_switchTo = g;
        Log("  game switch: %s -> %s", GameTag(cur), GameTag(g));
        return;
    }
    g_wantGameAt = Now(); g_wantGame = g;   // this game: back to its title screen
}
static void ArmExitToTitle() {
    uintptr_t b = GB();
    *(int16_t*)(b + G().invChosen) = G().passportOption;
    *(int*)(b + G().passportMode) = 2;
    *(int*)(b + G().deadFlag) = 0;
    Log("  exit to title");
}
#else
static void RequestGame(int) {}
#endif
#ifndef TR456
struct StartInfoDef { uintptr_t msi, base; int stride, statsOff, statsLen, flagsOff, count; };
static const StartInfoDef kStartInfo[3] = {
    {0x384A0, 0x4C4E0C, 0x30, 0x10, 0x1C, 0x2C, 20},    // TR1 (+ Unfinished Business)
    {0x60ED0, 0x4F9FEC, 0x30, 0x14, 0x18, 0x2C, 24},    // TR2 (+ Golden Mask)
    {0x9C460, 0x55DE60, 0x40, 0x1C, 0x20, 0x3C, 27},    // TR3 (+ Lost Artifact)
};
static int LevelSelectCount() { return kStartInfo[g_gameIdx].count; }
// v8.2: the outfit each level starts with. The games set the outfit (launcher host +0x2F8) when
// Lara is set up, but only on the first level of an area: the others keep the last one, so a
// level started from the level select wore the outfit of the level played before. These are the
// games' own values, carried forward through each area. Left alone when the host's outfit mode
// (+0x2F4) is 4, as the games do.
static const int8_t kLvOutfit1[20] = {2, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1};
static const int8_t kLvOutfit2[24] = {4, 3,3,3,3,3,3, 5,5,5,5, 6,6,6,6, 3,3,3, 7, 6,6,6,6,14};
static const int8_t kLvOutfit3[27] = {8, 3,3,3,3, 10,10,10,10, 11,11,11,11, 9,9,9, 12,12,12,12,12, 3,3,9,11,11,11};
static void SetLevelOutfit(int lvl) {
    const int8_t* t = g_gameIdx == 0 ? kLvOutfit1 : g_gameIdx == 1 ? kLvOutfit2 : kLvOutfit3;
    int n = g_gameIdx == 0 ? 20 : g_gameIdx == 1 ? 24 : 27;
    if (lvl < 0 || lvl >= n) return;
    uintptr_t host = 0; if (!SafeRead(GB() + G().hostPtr, host) || !host) return;
    int mode = 0; if (!SafeRead(host + 0x2F4, mode)) return;
    if (g_gameIdx > 0 && mode == 4) return;
    *(int*)(host + 0x2F8) = t[lvl];
}
static void ArmLevelStart(int lvl) {
    const StartInfoDef& d = kStartInfo[g_gameIdx]; uintptr_t b = GB();
    SetLevelOutfit(lvl);
    uint8_t* e1 = (uint8_t*)(b + d.base + d.stride);
    uint8_t* en = (uint8_t*)(b + d.base + (uintptr_t)lvl * d.stride);
    uint8_t bak[0x40], fresh[0x40];
    memcpy(bak, e1, d.stride);
    ((void(*)(int))(b + d.msi))(1);                   // new-game defaults into level 1's entry
    memcpy(fresh, e1, d.stride); memcpy(e1, bak, d.stride);
    memcpy(en, fresh, d.stride);
    memset(en + d.statsOff, 0, d.statsLen);
    *(uint16_t*)(en + d.flagsOff) |= 1;               // "available"
    *(int16_t*)(b + G().invChosen) = G().passportOption;
    *(int*)(b + G().passportMode) = 1;
    *(int*)(b + G().passportSlot) = lvl - 1;
    *(int*)(b + G().deadFlag) = 0;
    if (*(int*)(b + G().invMode) == 5) *(int*)(b + G().invMode) = 0;   // 5 = "restart level" passport
    Log("  level select: starting level %d (%s) with new-game items", lvl, G().levels[lvl]);
    g_kitFrom = ReadLevel(); g_kitLevel = lvl;
}
#endif
#ifdef TR456
// TR4/TR5: gfLevelComplete = N ends the level and the game loads level N next (what an
// END LEVEL trigger does). gfInitialiseGame = 1 makes that start behave like a new game:
// the inventory is not carried over and Lara gets the default kit. Set by "exit to title" too.
// On the title screen, Control()'s return value is the title result: 3 = "new game", which
// starts level gfLevelComplete. TR4's Times Exclusive (levels 39-40) runs with a flag on
// (savegame+0x18, and the title's copy); left on, a base-game level ends in the credits.
static const uintptr_t kLvlComplete[2] = {0x661004, 0x65AAD0}, kInitGame[2] = {0x1B8D64, 0x1AEA8C};
static int LevelSelectCount() { return IsTR6() ? 0 : G().numLevels; }
static void ArmLevelStart(int lvl) {
    uintptr_t b = GB();
    if (g_gameIdx == 0) { int te = lvl >= 39 ? 1 : 0; *(int*)(b + 0x68F178) = te; *(int*)(b + 0x1BC448) = te; }
    *(uint8_t*)(b + kInitGame[g_gameIdx]) = 1;
    *(uint8_t*)(b + kLvlComplete[g_gameIdx]) = (uint8_t)lvl;
    Log("  level select: starting level %d (%s) as a new game%s", lvl, G().levels[lvl], ReadLevel() == 0 ? " from the title screen" : "");
}
#endif
static bool g_load456 = false;   // TR4-6: a practice load is under way (Compare starts on its first frame)
static volatile uint32_t g_lvlStartGT = 0, g_lvlLastGT = 0; static volatile int g_lvlTimeLevel = -1;
#ifdef TR456
static void Tr6Frame();
static void Tr6PracticeFrame();
#endif
static bool FreecamOn(); static void FcWriteCamera(bool gameThread); static bool SetupSlowSkip();
static void SetupApplyPendingScheme(); static void SetupSnapFrame();
static int ControlCommon(int nframes, int demo) {
#ifdef TR456
    if (g_gameIdx == 2) {           // TR6: void per-frame update, the arguments are junk
        Tr6Frame();
        Tr6PracticeFrame();
        ((void(*)())g_controlTramp[2])();
        return 0;
    }
    // TR4/TR5 Control takes only the frame count: the game's main loop leaves junk in the second
    // register, so "demo" was sometimes non-zero (e.g. in Coastal Ruins room 146) and the mod
    // skipped its per-frame work for seconds, which froze the ghost
    demo = 0;
    {   // level time: GameTimer minus its value when this level started (or a save was loaded)
        uint32_t gt = 0; SafeRead(GB() + G().gameTimer, gt); int lv = ReadLevel();
        if (lv != g_lvlTimeLevel || gt < g_lvlLastGT || gt > g_lvlLastGT + 90) { g_lvlTimeLevel = lv; g_lvlStartGT = gt; }
        g_lvlLastGT = gt;
    }
    if (g_loadScreenSaved && !demo) RestoreLoadScreens(false);   // first frame after a practice load
    if (g_load456 && !demo) { g_load456 = false; CompareOnLoaded(); }
    if (g_wantLevel) {
        int l = g_wantLevel; g_wantLevel = 0; ArmLevelStart(l);
        if (ReadLevel() == 0) return 3;   // title screen: answer "new game"
    }
    if (!demo) CompareFrame();
    ProcessGiveRequest();
    RecordLaraSpot();
    ProcessTeleport();
    ProcessTriggerRequests();
    if (g_wantSave) {
        g_wantSave = false;
        if (ReadLevel() == 0) Status("Save state: go into a level first.");
        else {
            // what the game's quick save does: build the savegame struct, then "save to slot 0";
            // our SaveSlot hook takes the data and leaves the slot alone
            g_captureArmed = true;
            ((CreateSaveInfo_t)(GB() + G().createSaveInfo))(0);
            ((int(*)(int))(GB() + G().saveToSlot))(0);
            if (g_captureArmed) { g_captureArmed = false; Status("Save failed: the game didn't produce save data."); }
        }
    }
    if (g_wantLoad && !demo) {
        g_wantLoad = false;
        if (ReadLevel() == 0) Status("Load: go into a level first.");
        else {
            // what the game's quick load does: copy the save into the savegame struct and end the
            // level with "load game" (2); the level runner restarts the level from it
            SetupApplyPendingScheme();   // v8.2: after a replay takeover, the player's controls come back with the load
            memcpy((void*)(GB() + G().saveGame), g_pendingBlob.data(), Sv::SlotSize);
            if (g_fastLoad && !g_loadScreenSaved) {   // like -noload: no level picture, no fake wait
                g_loadScreenOld = *LoadScreensFlag(); *LoadScreensFlag() = 0; g_loadScreenSaved = true;
            }
            Status("Loaded: " + g_pendingName);
            Log("  practice load: %s", g_pendingName.c_str());
            g_load456 = true;
            return 2;
        }
    }
    // When the game falls behind (heavy rooms), one call runs several ticks. During a Compare
    // attempt run them one by one so every tick is timed and recorded (the ghost would freeze and jump).
    if (!demo && nframes > 1 && CompareRunning()) {
        static int logged = 0; if (logged < 3) { ++logged; Log("  Compare: game running %d ticks per frame, splitting them", nframes); }
        for (int i = 0; i < nframes; ++i) {
            if (i) CompareFrame();
            int r = g_controlTramp[g_gameIdx](1, demo);
            if (r) return r;
        }
        return 0;
    }
    return g_controlTramp[g_gameIdx](nframes, demo);
#endif
    uintptr_t b = GB();
    ChaosBeforeFrame(demo);
    if (!demo) { StartKitFrame(); FlyFrame(); CompareFrame(); SpeedrunFrame(); }
    ProcessGiveRequest();
    RecordLaraSpot();
    ProcessSpawn();
    ProcessTeleport();
    ProcessTriggerRequests();
    if (!demo) SetupSnapFrame();   // v8.2: replay snapshots (jumping on the progress bar)
    RecorderTick();
    ProcessQwop();
    if (g_loadArmed && g_loadServed > 0) {
        g_loadArmed = false; Log("  new level running, load override off");
        CompareOnLoaded();
        RestoreLoadScreens(true);
    }
    if (g_wantSave) {
        g_wantSave = false;
        g_captureArmed = true;
        ((CreateSaveInfo_t)(b + G().createSaveInfo))(0);
        ((SaveToSlot_t)(b + G().saveToSlot))(0);
        if (g_captureArmed) { g_captureArmed = false; Status("Save failed: the game didn't produce save data."); }
    }
    if (g_wantLoad) {
        g_wantLoad = false;
        SetupApplyPendingScheme();   // v8.2: after a replay takeover, the player's controls come back with the load
        ArmLoadNow();
        return 1;  // end the level loop now; the level runner performs the load
    }
#ifndef TR456
    if (g_wantLevel) {
        int l = g_wantLevel; g_wantLevel = 0;
        ArmLevelStart(l);
        return 1;  // the level runner reads the passport choice and starts the level
    }
    if (g_wantGame >= 0 && !demo) {
        uint8_t title = 0; if (G().title) SafeRead(GB() + G().title, title);
        int g = g_wantGame; g_wantGame = -1;
        if (Now() - g_wantGameAt < 15 && !title && g == g_gameIdx) { ArmExitToTitle(); return 1; }   // the level runner goes to the title screen
    }
#endif
    if (FreecamOn()) { FcWriteCamera(true); return 0; }   // free camera: the game stands still, the mod sets the view
    SetupSlowSkip();                                        // setup replay with SPACE held: the frame clock runs at half speed
    int r = g_controlTramp[g_gameIdx](nframes, demo);
    if (r == 0) { ChaosAfterFrame(demo); FlyCamera(); }
    return r;
}
template <int I> static int HookedControlT(int nframes, int demo) { g_gameIdx = I; return ControlCommon(nframes, demo); }

// ---------------------------------------------------------------- title screen loads (v0.9)
// On the title screen the game sits in the inventory loop instead of Control().
// Its per-frame step (G().invFrame, nframes) ends the loop when it returns
// non-zero. When a load is requested we end the loop with the passport's
// "Load game" chosen; the title code then fetches the slot (our GetSlot hook
// hands it the practice save) and starts it.
typedef int(*InvFrame_t)(int);
// v8.2: ending the inventory loop from here skips the passport's closing animation, so it stayed
// open: the next inventory showed it zoomed in. Put the passport item back as the game leaves it
// when it closes (its starting values in the dll: closed model, frame 0, no examine pose).
static void PassportReset() {
#ifndef TR456
    static const uintptr_t kItem[3] = {0xE3B30, 0x115400, 0x16A0C0};
    static const int16_t kClosed[3] = {81, 133, 158};
    static const int16_t kInit[28] = {0, 30, 0, 0, 14, 1, 1, 0, 4640, 0, -4320, 0, 0, 0, 0, 0, 0, 0, 0, 0, 384, 0, 0, 0, 0x13, 0, 0x13, 0};
    uintptr_t it = GB() + kItem[g_gameIdx];
    int16_t obj = 0; if (!SafeRead(it + 8, obj) || (obj != kClosed[g_gameIdx] && obj != G().passportOption)) return;
    int16_t v[28]; memcpy(v, kInit, sizeof v); v[0] = kClosed[g_gameIdx];
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)(it + 8), v, sizeof v, nullptr);
    int one = 1; WriteProcessMemory(GetCurrentProcess(), (LPVOID)(it + 0xCC0), &one, 4, nullptr);
#endif
}
static InvFrame_t g_invFrameTramp[3] = {};
template <int I> static int HookedInvFrameT(int nframes) {
    g_gameIdx = I;
    if (g_wantLoad && *(int*)(GB() + G().invMode) == 1) {
        g_wantLoad = false;
        Log("  title screen: starting load of %s", g_pendingName.c_str());
        ArmLoadNow(); PassportReset();
        return 1;
    }
    {   // v8.2: in a level's inventory (passport, items...): loads and game switches work from here too
        int im = *(int*)(GB() + G().invMode);
        if (g_wantLoad && im != 1 && ReadLevel() > 0) {
            g_wantLoad = false;
            Log("  inventory: starting load of %s", g_pendingName.c_str());
            SetupApplyPendingScheme();
            ArmLoadNow(); PassportReset();
            return 1;
        }
#ifndef TR456
        if (g_wantLevel && im != 1 && ReadLevel() > 0) {   // level select from the inventory too
            int l = g_wantLevel; g_wantLevel = 0;
            Log("  inventory: starting level %d", l);
            ArmLevelStart(l); PassportReset();
            return 1;
        }
        if (im != 1 && (g_switchTo >= 0 || g_wantGame == I)) {   // another game (or this one's title): leave through "Exit to title"
            g_wantGame = -1; ArmExitToTitle(); PassportReset(); return 1;
        }
#endif
    }
#ifndef TR456
    if (g_wantLevel && *(int*)(GB() + G().invMode) == 1) {
        int l = g_wantLevel; g_wantLevel = 0;
        ArmLevelStart(l); PassportReset();
        return 1;
    }
    if (g_wantGame >= 0 && *(int*)(GB() + G().invMode) == 1) g_wantGame = -1;   // already on the title screen
#endif
    return g_invFrameTramp[I](nframes);
}

// Detour `target` to `hook` with a 14-byte absolute jump; `steal` bytes
// (whole instructions, position independent) move to a trampoline.
static void* Detour(uint8_t* target, int steal, void* hook) {
    uint8_t* tramp = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return nullptr;
    memcpy(tramp, target, steal);
    tramp[steal] = 0xFF; tramp[steal + 1] = 0x25; *(uint32_t*)(tramp + steal + 2) = 0;   // jmp [rip+0]
    *(uint64_t*)(tramp + steal + 6) = (uint64_t)(target + steal);
    DWORD old; VirtualProtect(target, steal, PAGE_EXECUTE_READWRITE, &old);
    target[0] = 0xFF; target[1] = 0x25; *(uint32_t*)(target + 2) = 0;
    *(uint64_t*)(target + 6) = (uint64_t)hook;
    for (int i = 14; i < steal; ++i) target[i] = 0x90;
    VirtualProtect(target, steal, old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, steal);
    return tramp;
}
static bool IsOurJump(const uint8_t* p) { return p[0] == 0xFF && p[1] == 0x25 && *(const uint32_t*)(p + 2) == 0; }

// The game dlls are loaded when a game is started from the launcher and may be
// unloaded/reloaded when switching games, so hooks are (re)installed lazily.
static bool g_gameHooks[3] = {}, g_titleHooks[3] = {};
static uintptr_t g_hookedBase[3] = {};
static int g_lastLoggedGame = -2;
static void* const kControlHooks[3] = {(void*)&HookedControlT<0>, (void*)&HookedControlT<1>, (void*)&HookedControlT<2>};
static void* const kInvHooks[3] = {(void*)&HookedInvFrameT<0>, (void*)&HookedInvFrameT<1>, (void*)&HookedInvFrameT<2>};
static void InstallGameHooks(int i) {
    const GameDef& d = kGames[i];
    uintptr_t b = (uintptr_t)GetModuleHandleA(d.dll);
    if (!b) { g_gameHooks[i] = g_titleHooks[i] = false; g_hookedBase[i] = 0; return; }
    if (!d.control) { g_gameHooks[i] = g_titleHooks[i] = false; return; }   // game not supported yet
    uint8_t* c = (uint8_t*)(b + d.control);
    uint8_t* f = (uint8_t*)(b + d.invFrame);
    // Already ours (same module still loaded)?
    if (g_hookedBase[i] == b && IsOurJump(c)) return;
    g_hookedBase[i] = b; g_gameHooks[i] = g_titleHooks[i] = false;
    int steal = d.controlSteal ? d.controlSteal : 15;
    if (memcmp(c, d.controlBytes, steal) == 0) {
        g_controlTramp[i] = (Control_t)Detour(c, steal, kControlHooks[i]);
        g_gameHooks[i] = g_controlTramp[i] != nullptr;
    }
    if (d.invFrame && memcmp(f, d.invFrameBytes, d.invFrameSteal) == 0) {
        g_invFrameTramp[i] = (InvFrame_t)Detour(f, d.invFrameSteal, kInvHooks[i]);
        g_titleHooks[i] = g_invFrameTramp[i] != nullptr;
    }
    Log("%s loaded at %p: Control hook %d, title hook %d", d.dll, (void*)b, g_gameHooks[i], g_titleHooks[i]);
}
// Called every frame from SwapBuffers: follow the running game.
static void UpdateGame() {
    int a = ActiveGameIdx();
    if (a >= 0) {
        InstallGameHooks(a);
        if (a != g_gameIdx || g_lastLoggedGame != a) {
            g_gameIdx = a;
            if (g_lastLoggedGame != a) { Log("Active game: %s", G().shortName); g_lastLoggedGame = a; }
            g_hooksOk = g_exeHooksOk && g_gameHooks[a];
            RefreshPractice();
        }
        g_hooksOk = g_exeHooksOk && g_gameHooks[a];
        uint8_t title = 0;
        if (g_gameHooks[a] && G().title && SafeRead(GB() + G().title, title) && title) { g_sawTitle = true; ChaosStop(" (back to the title screen)."); }
    }
}
// True when the running game is one we know and the per-frame hook is in.
static bool GameReady() { return ActiveGameIdx() == g_gameIdx && GB() && g_gameHooks[g_gameIdx]; }

static void TickSequence() {
    // A request that never got picked up (e.g. made on the title screen) expires.
    if ((g_wantLoad || g_wantSave) && Now() - g_armedAt > 20) {
        g_wantLoad = g_wantSave = false; Status("Cancelled: go into a level first.");
    }
    if (g_loadArmed && Now() - g_armedAt > 20) {
        g_loadArmed = false; Status("Load didn't start.");
        RestoreLoadScreens(false);
    }
}

extern std::vector<uint8_t> g_lastBlob; extern std::string g_lastName;
static void StartLoad(const std::vector<uint8_t>& blob, const std::string& name) {
    memcpy(g_pendingBlob.data(), blob.data(), Sv::SlotSize);
    if (&blob != &g_lastBlob) { g_lastBlob = blob; g_lastName = name; }
    g_pendingName = name; g_armedAt = Now(); g_wantLoad = true;
    g_menuOpen = false; ImGui::GetIO().MouseDrawCursor = false;
    Status("Loading " + name + "...");
}
static void StartCapture(const std::string& name) {
    g_pendingName = name; g_armedAt = Now(); g_wantSave = true;
    Status("Saving " + name + "...");
}
static bool ReadBlobFile(const std::string& path, std::vector<uint8_t>& out) {
    out.assign(Sv::SlotSize, 0);
    FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
    bool ok = fread(out.data(), 1, out.size(), f) == out.size(); fclose(f); return ok;
}

