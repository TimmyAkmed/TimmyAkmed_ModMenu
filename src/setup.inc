// ======================================================================
// Learn Setup (v5.5, TR1-3): record what the player does from a practice save, tick by
// tick, and play it back from the same save.
// Every game tick the game calls the launcher's input function (API table at exe+0x2639E0,
// slot +0x48: rcx = an input block, returns the game's input bits). We put our own function
// in that slot: recording keeps the bits and the block, playback hands back the recorded ones.
// So both Tank and Modern controls (sticks, camera) play back the same way.
// ======================================================================
typedef uint32_t (*InputFn_t)(void*, int);
static InputFn_t g_inputOrig = nullptr;
static std::mutex g_suMx;
static std::vector<SetupFrame> g_suRec, g_suPlay;
static const int kSuMaxTicks = 30 * 90;   // v8.1: a recording stops at 1:30
static volatile int g_suMode = 0, g_suTick = 0;
static int g_suScheme = -1, g_suOldScheme = -1; static uint32_t g_suShown = 0;
static std::string g_suSave;
static volatile bool g_suTakeover = false;
static volatile int g_suSeek = -1;
static volatile int g_suResume = 0;         // v8.2: tick of the snapshot being loaded          // v8.2: fast-forward the replay to this tick
static volatile int g_suPendScheme = -1;    // v8.2: after a takeover, the player's own controls come back once no key is held   // v8.2: "Take over from there": a key pressed during a replay hands control back

static void SetScheme(int sc) {
    uintptr_t e = CtlExe(); uint32_t f = 0;
    if (!e || sc < 0 || !SafeRead(e + 0x2641C4, f)) return;
    f = (f & ~2u) | (sc ? 2u : 0u);
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)(e + 0x2641C4), &f, 4, nullptr);
}
// v8.2: while a replay plays, the input block the game would have had without it (the launcher may only
// update what changed, so playback's values would otherwise stay "held" once the player takes over).
static uint8_t g_suLive[0x30]; static bool g_suLiveOk = false;
// v8.2: a replay is taken over only by a game key: not SPACE (slow motion), ENTER, BACKSPACE, ESC, TAB,
// the F keys or any of the mod's own keys. Nothing held on the keyboard = a pad: that takes over too.
static bool ModKeyVk(int vk);
static bool TakeoverKeyHeld() {
    bool any = false;
    for (int vk = 0x08; vk <= 0xFE; ++vk) {
        if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) continue;   // the left / right versions are checked
        if (!(GetAsyncKeyState(vk) & 0x8000)) continue;
        any = true;
        if (!ModKeyVk(vk)) return true;
    }
    return !any;
}
static uint32_t SetupInputFn(void* blk, int n) {
    int m = g_suMode;
    if (m == 4) { if (g_suLiveOk) memcpy(blk, g_suLive, sizeof g_suLive); }
    uint32_t r = g_inputOrig ? g_inputOrig(blk, n) : 0;
    if (m == 4) { memcpy(g_suLive, blk, sizeof g_suLive); g_suLiveOk = true; } else g_suLiveOk = false;
    if (m == 2) {
        SetupFrame f; f.ret = r; memcpy(f.pad, blk, sizeof f.pad);
        int sc; LogicalInputs(f.shown, sc);
        std::lock_guard<std::mutex> lk(g_suMx);
        if (g_suRec.size() < (size_t)kSuMaxTicks) g_suRec.push_back(f);
        g_suTick = (int)g_suRec.size();
    } else if (m == 4) {
        bool mouseDown = (GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON) | GetAsyncKeyState(VK_MBUTTON)) & 0x8000;
        if (g_suTakeover && !g_menuOpen && g_suTick > 2 && !mouseDown) {   // v8.2: a movement / action key takes over from the replay
            uint32_t live = 0; int sc = -1;
            if (LogicalInputs(live, sc) && live && TakeoverKeyHeld()) { g_suMode = 6; g_suShown = 0; return r; }
        }
        std::lock_guard<std::mutex> lk(g_suMx);
        if (g_suTick < (int)g_suPlay.size()) {
            const SetupFrame& f = g_suPlay[g_suTick++];
            memcpy(blk, f.pad, sizeof f.pad); r = f.ret; g_suShown = f.shown;
        }
        if (g_suTick >= (int)g_suPlay.size()) { g_suMode = 5; g_suShown = 0; }
    }
    return r;
}
// Game thread, every frame: put our function in the slot (once the launcher has filled it in).
static bool SetupHookInput() {
    uintptr_t e = CtlExe(); if (!e) return false;
    uintptr_t slot = e + 0x263A28, cur = 0;
    if (!SafeRead(slot, cur) || !cur) return false;
    if (cur == (uintptr_t)&SetupInputFn) return true;
    if (cur < e || cur > e + 0x70000) { static int w = 0; if (!w++) Log("  setup: input slot holds %p, not hooked", (void*)cur); return false; }
    g_inputOrig = (InputFn_t)cur;
    uintptr_t mine = (uintptr_t)&SetupInputFn; DWORD old;
    if (!VirtualProtect((LPVOID)slot, 8, PAGE_READWRITE, &old)) return false;
    *(uintptr_t*)slot = mine; VirtualProtect((LPVOID)slot, 8, old, &old);
    Log("  setup: input function hooked (was %p)", (void*)cur);
    return true;
}
// Loads a save file (a practice save or a setup's own copy of its start save).
static bool SetupLoadPath(const std::string& path, const std::string& name) {
    if (PracticeBusy()) return false;
    std::vector<uint8_t> b;
    if (path.empty() || !ReadBlobFile(path, b)) { Status("The setup's start save is missing."); return false; }
    StartLoad(b, name); return true;
}
// First frame of a recording, shrunk: the setup's thumbnail. Taken on the render thread.
static std::vector<uint8_t> g_suThumb; static int g_suThumbW = 0, g_suThumbH = 0; static bool g_suThumbDone = true;
static bool g_thumbReq = false;   // a thumbnail asked for by something else (a trick's first attempt)
static bool SetupThumbWanted() { return !g_suThumbDone && ((g_suMode == 2 && g_suTick >= 3) || g_thumbReq); }
static void RequestThumb() { g_suThumb.clear(); g_suThumbDone = false; g_thumbReq = true; }
static bool ThumbReady() { return g_suThumbDone; }
static void SetupThumbTaken(std::vector<uint8_t>&& rgb, int w, int h) { g_thumbReq = false; g_suThumb = std::move(rgb); g_suThumbW = w; g_suThumbH = h; g_suThumbDone = true; }
static bool SetupTakeThumb(std::vector<uint8_t>& rgb, int& w, int& h) { rgb = g_suThumb; w = g_suThumbW; h = g_suThumbH; return !rgb.empty(); }
// Called on the first frame of a loaded save.
static void SetupOnLoaded() {
    SetupApplyPendingScheme();
    if (g_suMode == 1) { std::lock_guard<std::mutex> lk(g_suMx); g_suRec.clear(); g_suTick = 0; g_suMode = 2; }
    else if (g_suMode == 3) { g_suTick = g_suResume; g_suResume = 0; g_suShown = 0; g_suMode = 4; }
    else if (g_suMode == 2 || g_suMode == 4 || g_suMode == 5) { // some other save was loaded
        if (g_suMode != 2) SetScheme(g_suOldScheme);
        g_suMode = 0;
    }
}
static bool SetupRecStart(const std::string& path, const std::string& name) {
    if (!SetupHookInput()) { Status("Input recording isn't available in this game version."); return false; }
    g_suSave = name; g_suMode = 1; g_suThumb.clear(); g_suThumbDone = false;
    if (!SetupLoadPath(path, name)) { g_suMode = 0; return false; }
    return true;
}
static void SetupRecStop(std::vector<SetupFrame>& out, int& scheme) {
    std::lock_guard<std::mutex> lk(g_suMx);
    out = g_suRec; scheme = ControlScheme(); g_suMode = 0;
}
// v8.2: while a replay plays, a save of the game every half second (in memory). Clicking the progress
// bar loads the nearest one at or before that moment, so the jump lands right there.
struct SuSnap { int tick = 0; std::vector<uint8_t> blob; bool hasCam = false; uint8_t cam[32] = {}; };
static std::vector<SuSnap> g_suSnaps;                 // by tick (g_suMx)
static volatile bool g_snapArmed = false; static std::vector<uint8_t> g_snapBuf;
static volatile bool g_suCamPending = false; static uint8_t g_suCam[32];
static std::vector<std::pair<int, uint32_t>> g_suMarks;   // ticks where a non-movement key goes down
static bool SnapSaveHook(void* data) {
    if (!g_snapArmed) return false;
    g_snapArmed = false; g_snapBuf.assign((const uint8_t*)data, (const uint8_t*)data + Sv::SlotSize); return true;
}
static void SetupSnapFrame() {   // game thread, once per frame
#ifndef TR456
    uintptr_t cam = G().camera ? GB() + G().camera : 0;
    if (g_suCamPending && g_suMode == 4) { g_suCamPending = false; if (cam) WriteProcessMemory(GetCurrentProcess(), (LPVOID)cam, g_suCam, sizeof g_suCam, nullptr); }
    if (g_suMode != 4 || g_suSeek >= 0 || g_captureArmed || g_wantSave || g_wantLoad || g_loadArmed) return;
    int t = g_suTick;
    {   std::lock_guard<std::mutex> lk(g_suMx);
        for (auto& sn : g_suSnaps) if (abs(sn.tick - t) < 15) return; }
    SuSnap sn; sn.tick = t;
    if (cam && ReadProcessMemory(GetCurrentProcess(), (LPCVOID)cam, sn.cam, sizeof sn.cam, nullptr)) sn.hasCam = true;
    g_snapBuf.clear(); g_snapArmed = true;
    ((CreateSaveInfo_t)(GB() + G().createSaveInfo))(0);
    ((int(*)(int))(GB() + G().saveToSlot))(0);
    g_snapArmed = false;
    if (g_snapBuf.size() != Sv::SlotSize) return;
    sn.blob = g_snapBuf;
    std::lock_guard<std::mutex> lk(g_suMx);
    auto it = std::lower_bound(g_suSnaps.begin(), g_suSnaps.end(), t, [](const SuSnap& a, int v) { return a.tick < v; });
    g_suSnaps.insert(it, std::move(sn));
#endif
}
// UI thread: show the replay at this tick.
static void SetupJump(int target) {
    if (g_suMode != 4 || PracticeBusy()) return;
    int cur = g_suTick;
    if (target >= cur && target - cur <= 20) { g_suSeek = target; return; }   // a few frames ahead: just run them
    const SuSnap* best = nullptr;
    std::lock_guard<std::mutex> lk(g_suMx);
    for (auto& sn : g_suSnaps) if (sn.tick <= target && (!best || sn.tick > best->tick)) best = &sn;
    if (!best || (target > cur && best->tick <= cur)) { g_suSeek = target; return; }   // not played that far yet: run there
    memcpy(g_pendingBlob.data(), best->blob.data(), Sv::SlotSize);
    g_pendingName = g_suSave; g_armedAt = Now();
    g_suResume = best->tick; g_suCamPending = best->hasCam; memcpy(g_suCam, best->cam, sizeof g_suCam);
    g_suSeek = target > best->tick ? target : -1;
    g_suMode = 3; g_suShown = 0;
    g_wantLoad = true;
}
static std::vector<std::pair<int, uint32_t>> SetupMarks() { std::lock_guard<std::mutex> lk(g_suMx); return g_suMarks; }
static bool SetupPlay(const std::string& path, const std::string& name, const std::vector<SetupFrame>& frames, int scheme) {
    if (frames.empty()) return false;
    if (!SetupHookInput()) { Status("Input playback isn't available in this game version."); return false; }
    {   std::lock_guard<std::mutex> lk(g_suMx); g_suPlay = frames; g_suTick = 0; g_suResume = 0; g_suCamPending = false;
        g_suSnaps.clear(); g_suMarks.clear();
        const uint32_t kKeys = 0x10 | 0x20 | 0x40 | 0x80 | 0x200 | 0x1000 | 0x80000 | 0x2000000 | 0x20000000 | 0x40000000;
        uint32_t prev = 0;
        for (size_t i = 0; i < frames.size(); ++i) { uint32_t now = frames[i].shown & kKeys, down = now & ~prev; if (down) g_suMarks.push_back({(int)i, down}); prev = now; } }
    g_suOldScheme = g_suPendScheme >= 0 ? (int)g_suPendScheme : ControlScheme(); g_suPendScheme = -1; g_suScheme = scheme; SetScheme(scheme);
    g_suSave = name; g_suMode = 3;
    if (!SetupLoadPath(path, name)) { g_suMode = 0; SetScheme(g_suOldScheme); return false; }
    {   SuSnap s0; s0.tick = 0; s0.blob.assign(g_pendingBlob.begin(), g_pendingBlob.end());   // its start save is the first snapshot
        std::lock_guard<std::mutex> lk(g_suMx); g_suSnaps.push_back(std::move(s0)); }
    return true;
}
static void SetupStop() {
    int m = g_suMode;
    if (m >= 3) SetScheme(g_suOldScheme);
    g_suMode = 0; g_suShown = 0; g_suSeek = -1;
}
// v8.2: the player took over. Switching the controls back in the middle of a level leaves the game
// with a held direction (Lara keeps running), so the replay's controls stay until the next load.
static void SetupTakeoverStop() {
    g_suMode = 0; g_suShown = 0; g_suSeek = -1;
    if (g_suOldScheme >= 0 && g_suOldScheme != g_suScheme) g_suPendScheme = g_suOldScheme;
    Log("  replay takeover at tick %d (replay controls %d, yours %d)", (int)g_suTick, g_suScheme, g_suOldScheme);
}
static void SetupApplyPendingScheme() {   // a load starts (or a new level began): the player's own controls again
    if (g_suPendScheme < 0 || g_suMode >= 3) return;
    SetScheme(g_suPendScheme); Log("  controls back to %s", g_suPendScheme ? "Modern" : "Tank"); g_suPendScheme = -1;
}
static int PendingSchemeBack() { return g_suPendScheme; }
static void SetupSchemeTick() {}
static void SetupSeekTo(int tick) { g_suSeek = tick; }
// v8.2: during a replay, RIGHT CLICK held gives a cursor (to click the progress bar). Render thread.
static volatile bool g_replayAimClick = false;
static bool ReplayAimTick(bool viewing, bool& click) {
    static bool prevL = true;
    bool fg = GetForegroundWindow() == g_hwnd;
    bool R = viewing && fg;   // v8.2: the cursor is there for the whole replay
    bool L = fg && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    click = R && L && !prevL; prevL = L; g_replayAimClick = R && L;
    if (R != g_replayAim) { g_replayAim = R; ImGui::GetIO().MouseDrawCursor = R || g_menuOpen; if (!R && !g_menuOpen) RecenterGameMouse(); }
    if (g_menuOpen && !ImGui::GetIO().MouseDrawCursor) ImGui::GetIO().MouseDrawCursor = true;   // v8.2: the menu always keeps its cursor
    if (R) {
        ClipCursor(nullptr);
        POINT cp; if (g_origGetCursorPos ? g_origGetCursorPos(&cp) : GetCursorPos(&cp)) { if (g_hwnd) ScreenToClient(g_hwnd, &cp); ImGui::GetIO().AddMousePosEvent((float)cp.x, (float)cp.y); }
    }
    return R;
}
static bool SetupSeeking() { return g_suSeek >= 0; }
static SetupRun SetupState() {
    SetupRun r; r.mode = g_suMode; r.tick = g_suTick; r.scheme = g_suScheme; r.shown = g_suShown;
    std::lock_guard<std::mutex> lk(g_suMx); r.total = (int)(r.mode >= 3 ? g_suPlay.size() : g_suRec.size());
    return r;
}

// Game thread, once per game frame: while a replay plays and SPACE is held, the game runs at
// half speed. Same way as the game's own Dev Mode slow motion: the launcher's frame clock turns
// real time into game ticks at 30 per second (exe+0x7DE8: mov r9d, 30). We set that rate to 15
// and restart the clock (exe+0x7EA0, what Dev Mode calls), so the game keeps drawing every frame
// smoothly, only time moves slower.
static volatile bool g_suSlow = false;
static bool SetTickRate(int rate) {
    uintptr_t e = CtlExe(); if (!e) return false;
    uint8_t* p = (uint8_t*)(e + 0x7DE8);
    uint8_t b[6]; if (!ReadProcessMemory(GetCurrentProcess(), p, b, 6, nullptr) || b[0] != 0x41 || b[1] != 0xB9 || b[3] || b[4] || b[5] || (b[2] != 30 && b[2] != 15 && b[2] != 240)) {
        static int w = 0; if (!w++) Log("  setup: frame clock not found, no slow motion"); return false; }
    if (b[2] == rate) return true;
    DWORD old; if (!VirtualProtect(p + 2, 1, PAGE_EXECUTE_READWRITE, &old)) return false;
    p[2] = (uint8_t)rate; VirtualProtect(p + 2, 1, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 6);
    uint8_t sig[4]; if (ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(e + 0x7EA0), sig, 4, nullptr) && sig[0] == 0x48 && sig[1] == 0x83 && sig[2] == 0xEC && sig[3] == 0x38)
        ((void (*)())(e + 0x7EA0))();   // restart the clock from now, so the rate change doesn't skip time
    return true;
}
static bool SetupSlowSkip() {
    int m = g_suMode;
    if (g_suSeek >= 0 && (m == 0 || m >= 5 || (m == 4 && g_suTick >= g_suSeek))) g_suSeek = -1;
    bool seek = g_suSeek >= 0 && m == 4;
    bool slow = !seek && m == 4 && GetForegroundWindow() == g_hwnd && !g_menuOpen && (GetAsyncKeyState(VK_SPACE) & 0x8000);
    static int rate = 30; int want = seek ? 240 : slow ? 15 : 30;
    if (want != rate) { if (SetTickRate(want)) rate = want; else if (SetTickRate(30)) rate = 30; }
    g_suSlow = rate == 15;
    return false;
}
static bool SetupSlow() { return g_suSlow && g_suMode == 4; }
