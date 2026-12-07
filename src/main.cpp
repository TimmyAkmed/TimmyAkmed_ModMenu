// TimmyAkmed's Mod Menu
// Copyright (C) 2025-2026 TimmyAkmed
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License version 3 as published by the Free Software Foundation.
// This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
// without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// See the LICENSE file for details.
//
// Tomb Raider I-III Remastered Practice Menu - TimmyAkmed's Mod Menu
// Loaded as a winmm.dll proxy next to tomb123.exe. Hooks SwapBuffers (OpenGL)
// and draws a Dear ImGui window. Toggle with the Insert key.
#include <windows.h>
#include <GL/gl.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <map>
#include <mutex>
#include <atomic>
#include <thread>
#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#include "imgui_internal.h"
#include "ui_api.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_win32.h"

extern "C" void* winmm_real[];
extern "C" const char* const winmm_names[];
extern "C" const int winmm_count;

static FILE* g_log = nullptr;
static std::string g_modDir;
static void Log(const char* fmt, ...) {
    if (!g_log) return;
    va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
    fputc('\n', g_log); fflush(g_log);
}
#include "text.inc"   // custom texts; from here on snprintf formats can be swapped

// ---------------------------------------------------------------- game data
// Offsets for tomb123.exe MD5 33be5ae3fc33dc87ccbeb1f595d7f8b8 ("Patch 4 Update 2"); per-game ones in games.inc
namespace Off {
#ifdef TR456
    // tomb456.exe (Tomb Raider IV-VI Remastered): int, 0=TR4 1=TR5 2=TR6
    const uintptr_t ExeActiveGame = 0x17B3AC;
    // ITEM fields (TR4/TR5 ITEM_INFO, 0x24C8 bytes)
    const int Room = 0x1C, State = 0x12, Speed = 0x22, Fall = 0x24, Hp = 0x26;
    const int X = 0x60, Y = 0x64, Z = 0x68, RotY = 0x6E, Flags = 0x1820;
    const size_t ItemSize = 0x24C8, RoomSize = 0x130;
    const int RoomFlags = 0x6C;                // bit 0 = water
#else
    const uintptr_t ExeActiveGame = 0xE4BD8;   // int, 0=TR1 1=TR2 2=TR3
    // ITEM fields
    const int Room = 0x1C, State = 0x12, Speed = 0x22, Fall = 0x24, Hp = 0x26;
    const int X = 0x58, Y = 0x5C, Z = 0x60, RotY = 0x66, Flags = 0x1E4;
    const size_t ItemSize = 0xE50, RoomSize = 0xA8;
    const int RoomFlags = 0x66;
#endif
}

template <typename T> static bool SafeRead(uintptr_t addr, T& out) {
    SIZE_T n = 0;
    return addr && ReadProcessMemory(GetCurrentProcess(), (LPCVOID)addr, &out, sizeof(T), &n) && n == sizeof(T);
}
#include "games.inc"

// ---------------------------------------------------------------- overlay
typedef BOOL(WINAPI* SwapBuffers_t)(HDC);
static SwapBuffers_t g_origSwap = nullptr;
static bool g_init = false, g_failed = false, g_keyPrev = false;
static bool g_menuOpen = false;      // Insert: interactive menu (mouse on, game input blocked)
static bool g_showInfo = true;       // info panel visible while the menu is closed
static bool g_lockHp = false;        // keep HP at g_hpTarget
static int  g_hpTarget = 1000;
static WNDPROC g_origWndProc = nullptr;
typedef BOOL(WINAPI* SetCursorPos_t)(int, int);
static SetCursorPos_t g_origSetCursorPos = nullptr;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static bool IsMouseMsg(UINT m) { return m >= WM_MOUSEFIRST && m <= WM_MOUSELAST; }
static LRESULT CALLBACK HookedWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_init && g_menuOpen) {
        ImGui_ImplWin32_WndProcHandler(h, msg, wp, lp);
        // Block game input while the menu is open. Key-ups still reach the game so
        // no key stays "stuck" (e.g. if you were running when you opened the menu).
        if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_CHAR || msg == WM_SYSCHAR || IsMouseMsg(msg))
            return 0;
        if (msg == WM_INPUT) return DefWindowProcA(h, msg, wp, lp);
        if (msg == WM_SETCURSOR) { SetCursor(nullptr); return TRUE; }
    }
    return CallWindowProcA(g_origWndProc, h, msg, wp, lp);
}
// Modern controls: the game reads the mouse with GetCursorPos and re-centres it with
// SetCursorPos every frame, turning the camera by the difference. While the menu is
// open we skip the re-centre and report the centre back, so the camera stays still.
typedef BOOL(WINAPI* GetCursorPos_t)(LPPOINT);
static GetCursorPos_t g_origGetCursorPos = nullptr;
static volatile LONG g_centerX = 0, g_centerY = 0; static volatile bool g_centerSet = false;
static bool FreecamOn();
static volatile bool g_replayAim = false;   // v8.2: a cursor during a replay (RIGHT CLICK held)
static BOOL WINAPI HookedSetCursorPos(int x, int y) {
    g_centerX = x; g_centerY = y; g_centerSet = true;
    if (g_menuOpen || FreecamOn() || g_replayAim) return TRUE;   // the free camera moves the mouse itself
    return g_origSetCursorPos(x, y);
}
// Put the mouse back where the game expects it, so closing the menu doesn't jerk the camera.
static void RecenterGameMouse() { if (g_centerSet && g_origSetCursorPos) g_origSetCursorPos(g_centerX, g_centerY); }
static bool FlyMouse(LPPOINT p);
static BOOL WINAPI HookedGetCursorPos(LPPOINT p) {
    if (p && FlyMouse(p)) return TRUE;
    if ((g_menuOpen || FreecamOn() || g_replayAim) && g_centerSet && p) { p->x = g_centerX; p->y = g_centerY; return TRUE; }
    return g_origGetCursorPos ? g_origGetCursorPos(p) : GetCursorPos(p);
}
static bool HookIat(HMODULE mod, const char* dll, const char* func, void* hook, void** orig);
static HWND g_hwnd = nullptr;
typedef void(APIENTRY* glBindFramebuffer_t)(GLenum, GLuint);
static glBindFramebuffer_t p_glBindFramebuffer = nullptr;
typedef void(APIENTRY* glBindSampler_t)(GLuint, GLuint);
typedef void(APIENTRY* glActiveTexture_t)(GLenum);
static glBindSampler_t p_glBindSampler = nullptr;
static glActiveTexture_t p_glActiveTexture = nullptr;
#define GL_SAMPLER_BINDING 0x8919
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_TEXTURE0 0x84C0
#define GL_FRAMEBUFFER 0x8D40
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_MAJOR_VERSION 0x821B
#define GL_MINOR_VERSION 0x821C
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#define GL_SAMPLE_ALPHA_TO_COVERAGE 0x809E
#define GL_SAMPLE_COVERAGE 0x80A0
#define GL_RASTERIZER_DISCARD 0x8C89
#define GL_CLIP_DISTANCE0 0x3000
#define GL_MULTISAMPLE 0x809D

// Render states the game may leave on (the Remastered renderer does) that
// would darken or hide our panel. We switch them off and restore them after.
static const GLenum kStates[] = {
    GL_FRAMEBUFFER_SRGB, GL_COLOR_LOGIC_OP, GL_SAMPLE_ALPHA_TO_COVERAGE, GL_SAMPLE_COVERAGE,
    GL_RASTERIZER_DISCARD, GL_POLYGON_OFFSET_FILL, GL_MULTISAMPLE,
    GL_CLIP_DISTANCE0, GL_CLIP_DISTANCE0 + 1, GL_CLIP_DISTANCE0 + 2, GL_CLIP_DISTANCE0 + 3,
    GL_CLIP_DISTANCE0 + 4, GL_CLIP_DISTANCE0 + 5, GL_CLIP_DISTANCE0 + 6, GL_CLIP_DISTANCE0 + 7};
static const char* kStateNames[] = {"SRGB", "LOGIC_OP", "ALPHA_TO_COV", "SAMPLE_COV", "RAST_DISCARD",
    "POLY_OFFSET", "MULTISAMPLE", "CLIP0", "CLIP1", "CLIP2", "CLIP3", "CLIP4", "CLIP5", "CLIP6", "CLIP7"};
const int kNumStates = sizeof(kStates) / sizeof(kStates[0]);
static unsigned g_lastStateMask = 0xFFFFFFFF;

static void InitPractice();
static void UiInit(float displayH);
static void LoadMarks();
static void LoadLatestPractice();
static void CompareStart();
static bool CompareOn();
static void SwapCompareRoute();
static void TickAutoReload();
static void TickStartOnClose();
static void InitOverlay(HDC hdc) {
    g_hwnd = WindowFromDC(hdc);
    GLint maj = 0, min = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &maj);
    glGetIntegerv(GL_MINOR_VERSION, &min);
    Log("GL version %d.%d, hwnd %p, GL_VERSION=%s", maj, min, g_hwnd, (const char*)glGetString(GL_VERSION));
    p_glBindFramebuffer = (glBindFramebuffer_t)wglGetProcAddress("glBindFramebuffer");
    p_glBindSampler = (glBindSampler_t)wglGetProcAddress("glBindSampler");
    p_glActiveTexture = (glActiveTexture_t)wglGetProcAddress("glActiveTexture");
    Log("glBindSampler %s", p_glBindSampler ? "available" : "missing");
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    InitPractice();   // before UiInit: tricks and setups live in its data folder
    { RECT rc{}; GetClientRect(g_hwnd, &rc); UiInit((float)std::max<LONG>(rc.bottom - rc.top, 600)); }
    if (!ImGui_ImplWin32_Init(g_hwnd)) { Log("ImGui Win32 init failed"); g_failed = true; return; }
    const char* glsl = (maj > 4 || (maj == 4 && min >= 1)) ? "#version 410 core" : "#version 130";
    if (!ImGui_ImplOpenGL3_Init(glsl)) { Log("ImGui OpenGL3 init failed"); g_failed = true; return; }
    Log("Overlay initialised with %s", glsl);
    g_origWndProc = (WNDPROC)SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)HookedWndProc);
    Log("WndProc hook %s", g_origWndProc ? "installed" : "FAILED");
    LoadMarks();
    g_init = true;
}

static void FmtIgt(char* buf, size_t n, uint32_t ticks) {
    uint32_t cs = (uint32_t)((ticks % 30) * 100 / 30), s = ticks / 30;
    snprintf(buf, n, "%u:%02u:%02u.%02u", s / 3600, s / 60 % 60, s % 60, cs);
}

template <typename T> static bool SafeWrite(uintptr_t addr, T v) {
    SIZE_T n = 0;
    return addr && WriteProcessMemory(GetCurrentProcess(), (LPVOID)addr, &v, sizeof(T), &n) && n == sizeof(T);
}

static void SetHp(uintptr_t lara, int v) {
    if (v < 1) v = 1; if (v > 1000) v = 1000;
    SafeWrite<int16_t>(lara + Off::Hp, (int16_t)v);
}

#include "practice.inc"
#ifdef TR456
#include "tr6.inc"
#else
// TR1-3 build: the TR6 pages are never shown, these only keep the shared UI compiling
static int g_tr6SpotR = 300;
static std::vector<Tr6Item> Tr6Inventory() { return {}; }
static std::vector<Tr6Item> Tr6AllItems() { return {}; }
static void Tr6Give(int, int, int) {} static void Tr6SetCount(int, int) {} static void Tr6RemoveItem(int) {}
static std::vector<Tr6Enemy> Tr6Enemies() { return {}; }
static void Tr6EnemyCmd(int, int) {} static void Tr6TriggerCmd(int, int) {}
static bool Tr6TriggerMap(Tr6TrigView&, float) { return false; }
#endif
#include "items.inc"
#include "spawn.inc"
#include "teleport.inc"
#include "chaos.inc"
#include "trigmap.inc"
#include "compare.inc"
#include "recorder.inc"
#include "triggers.inc"
#include "freecam.inc"
#include "map3d.inc"

#include "api.inc"
#include "setup.inc"
#include "speedrun.inc"
#include "fly.inc"
#include "community.inc"
#include "ui.inc"

static void ApplyHpLock() {
    if (!GameReady()) return;
#ifdef TR456
    if (IsTR6()) { float hp = 0; if (Tr6GetHp(hp) && hp > 0 && (int)(hp * 10 + 0.5f) != g_hpTarget) Tr6SetHp(g_hpTarget); return; }
#endif
    uintptr_t lara = 0; int16_t hp = 0;
    if (SafeRead(GB() + G().laraItem, lara) && lara && SafeRead(lara + Off::Hp, hp) && hp > 0 && hp != g_hpTarget)
        SetHp(lara, g_hpTarget);
}

static BOOL WINAPI HookedSwapBuffers(HDC hdc) {
    if (!g_init && !g_failed) InitOverlay(hdc);
    if (g_init) {
        UpdateGame();
        {   // hotkeys (remappable on the Misc page); none fire while a key is being remapped
            static bool prev[Keys::Count] = {};
            bool edge[Keys::Count] = {};
            bool capturing = KeyCaptureTick();
            for (int i = 0; i < Keys::Count; ++i) {
                int k = Keys::vk[i]; bool d = k && (GetAsyncKeyState(k) & 0x8000) != 0;
                edge[i] = d && !prev[i] && !capturing && Keys::capturing < 0; prev[i] = d;
            }
            bool fg = GetForegroundWindow() == g_hwnd;
            if (edge[Keys::Menu] && fg) {
                g_menuOpen = !g_menuOpen;
                if (g_menuOpen) g_refreshName = true;
                ImGui::GetIO().MouseDrawCursor = g_menuOpen;
                if (g_menuOpen) ReleaseCapture(); else RecenterGameMouse();
            }
            if (fg && !g_menuOpen && Ui::hotkeys && !FreecamOn()) {
                if (edge[Keys::Swap] && CompareOn()) SwapCompareRoute();
                if (edge[Keys::Mark]) g_markReq = 2;
                if (edge[Keys::SetupRec] && !kIsTR456) SetupKey();
                if (edge[Keys::Fly] && !kIsTR456) FlyToggle();
                if (edge[Keys::Load]) { if (SpeedrunLoadKey()) {} else if (SetupLoadKey()) {} else if (PracticingTrick()) TrainerRestart(); else if (CompareOn()) CompareStart(); else LoadLatestPractice(); }
                if (edge[Keys::Back]) g_tpReq = -2;
                if (edge[Keys::Save]) HotkeySaveState();
            }
            if (fg && !kIsTR456 && Ui::recorder && edge[Keys::Record]) ToggleRecorder();
            if (fg && !kIsTR456 && edge[Keys::Scheme] && Keys::capturing < 0) ToggleControlScheme();
            {   // Compare setup: ENTER marks the finish line (menu closed)
                static bool prevEnter = false;
                bool d = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
                if (d && !prevEnter && fg && !g_menuOpen && !capturing && Keys::capturing < 0 && !FreecamOn()) { if (SpeedrunBusy()) {} else if (SetupEnter()) {} else if (CmpWiz::step) CmpWizEnter(); else if (PracticingTrick()) StopPracticing(); else if (CompareOn()) CompareLeave(); }
                prevEnter = d;
                static bool prevBack = false;   // BACKSPACE: leave a setup playback / cancel creating one
                bool bk = (GetAsyncKeyState(VK_BACK) & 0x8000) != 0;
                if (bk && !prevBack && fg && !g_menuOpen && !capturing && Keys::capturing < 0 && !FreecamOn()) { if (SpeedrunBack()) {} else SetupBack(); }
                prevBack = bk;
            }
        }
        if (g_lockHp) ApplyHpLock();
        TickSequence();
        TickAutoReload(); TickStartOnClose();
        if (SetupThumbWanted()) {   // setup thumbnail: the game's frame, before the overlay is drawn on it
            RECT rc; int W = 0, H = 0; if (g_hwnd && GetClientRect(g_hwnd, &rc)) { W = rc.right; H = rc.bottom; }
            if (W > 16 && H > 16 && p_glBindFramebuffer) {
                GLint rfb = 0, pal = 4; glGetIntegerv(0x8CAA /*GL_READ_FRAMEBUFFER_BINDING*/, &rfb); glGetIntegerv(GL_PACK_ALIGNMENT, &pal);
                p_glBindFramebuffer(0x8CA8 /*GL_READ_FRAMEBUFFER*/, 0); glReadBuffer(GL_BACK); glPixelStorei(GL_PACK_ALIGNMENT, 1);
                std::vector<uint8_t> full((size_t)W * H * 3); glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, full.data());
                glPixelStorei(GL_PACK_ALIGNMENT, pal); p_glBindFramebuffer(0x8CA8, (GLuint)rfb);
                int tw = 192, th = std::max(1, tw * H / W); std::vector<uint8_t> t((size_t)tw * th * 3);
                for (int y = 0; y < th; ++y) for (int x = 0; x < tw; ++x) {      // box average, top row first
                    int x0 = x * W / tw, x1 = std::max(x0 + 1, (x + 1) * W / tw), y0 = y * H / th, y1 = std::max(y0 + 1, (y + 1) * H / th);
                    uint32_t c[3] = {}, n = 0;
                    for (int yy = y0; yy < y1; yy += 2) for (int xx = x0; xx < x1; xx += 2) { const uint8_t* q = &full[((size_t)(H - 1 - yy) * W + xx) * 3]; c[0] += q[0]; c[1] += q[1]; c[2] += q[2]; ++n; }
                    for (int k = 0; k < 3; ++k) t[((size_t)y * tw + x) * 3 + k] = (uint8_t)(c[k] / std::max(1u, n));
                }
                SetupThumbTaken(std::move(t), tw, th);
            } else SetupThumbTaken({}, 0, 0);
        }
        if (g_menuOpen || Ui::hudShow || Ui::trigShow || RecorderOn() || CompareOn() || CmpWiz::step || FreecamOn() || PracticingTrick() || SetupUiActive() || SpeedrunUiActive() || g_srState == 4 || (Ui::inpShow && Ui::inpAlways) || g_ghost.calibrate || g_cmpRunning || g_restartAt > 0 || g_loadArmed || g_captureArmed || g_wantLoad || g_wantSave || Ui::wasOpen) {
            GLint fbo = 0; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
            if (p_glBindFramebuffer && fbo != 0) p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
            GLboolean saved[kNumStates]; unsigned mask = 0;
            for (int i = 0; i < kNumStates; ++i) {
                saved[i] = glIsEnabled(kStates[i]);
                if (saved[i]) { mask |= 1u << i; glDisable(kStates[i]); }
            }
            GLboolean cmask[4]; glGetBooleanv(GL_COLOR_WRITEMASK, cmask);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            // A sampler object left on texture unit 0 (e.g. with mipmap filtering)
            // makes our font texture sample as black. Unbind it while we draw.
            GLint activeTex = GL_TEXTURE0, sampler0 = 0;
            if (p_glBindSampler && p_glActiveTexture) {
                glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTex);
                p_glActiveTexture(GL_TEXTURE0);
                glGetIntegerv(GL_SAMPLER_BINDING, &sampler0);
                p_glBindSampler(0, 0);
                p_glActiveTexture((GLenum)activeTex);
            }
            if (sampler0) mask |= 1u << 31;
            if (mask != g_lastStateMask) {  // log state changes (e.g. classic <-> remastered)
                char buf[256] = ""; for (int i = 0; i < kNumStates; ++i) if (mask & (1u << i)) { strcat(buf, kStateNames[i]); strcat(buf, " "); }
                if (mask & (1u << 31)) strcat(buf, "SAMPLER_ON_UNIT0 ");
                Log("Game left enabled: %s| colormask %d%d%d%d | fbo %d", buf, cmask[0], cmask[1], cmask[2], cmask[3], fbo);
                g_lastStateMask = mask;
            }
            if (UiBeforeNewFrame()) { ImGui_ImplOpenGL3_DestroyFontsTexture(); ImGui_ImplOpenGL3_CreateFontsTexture(); }
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame(); TxPoll();
            UiDraw(g_menuOpen);
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glColorMask(cmask[0], cmask[1], cmask[2], cmask[3]);
            if (sampler0 && p_glBindSampler && p_glActiveTexture) {
                GLint at = GL_TEXTURE0; glGetIntegerv(GL_ACTIVE_TEXTURE, &at);
                p_glActiveTexture(GL_TEXTURE0); p_glBindSampler(0, (GLuint)sampler0); p_glActiveTexture((GLenum)at);
            }
            for (int i = 0; i < kNumStates; ++i) if (saved[i]) glEnable(kStates[i]);
            if (p_glBindFramebuffer && fbo != 0) p_glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo);
        }
    }
    return g_origSwap(hdc);
}

// Patch tomb123.exe's import table entry for GDI32!SwapBuffers.
static bool HookIat(HMODULE mod, const char* dll, const char* func, void* hook, void** orig) {
    auto base = (uint8_t*)mod;
    auto dos = (IMAGE_DOS_HEADER*)base;
    auto nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; ++imp) {
        if (_stricmp((char*)(base + imp->Name), dll) != 0) continue;
        auto names = (IMAGE_THUNK_DATA*)(base + imp->OriginalFirstThunk);
        auto addrs = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++addrs) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto ibn = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (strcmp((char*)ibn->Name, func) != 0) continue;
            if ((void*)addrs->u1.Function == hook) return true;      // still ours
            DWORD old;
            VirtualProtect(&addrs->u1.Function, sizeof(void*), PAGE_READWRITE, &old);
            *orig = (void*)addrs->u1.Function;
            addrs->u1.Function = (ULONG_PTR)hook;
            VirtualProtect(&addrs->u1.Function, sizeof(void*), old, &old);
            return true;
        }
    }
    return false;
}

// Some launchers (tomb456.exe's copy protection) fill the import table again after
// our DllMain ran, which silently removes the hooks. Keep checking and put them back.
static void InstallIatHooks(bool log) {
    HMODULE exe = GetModuleHandleA(nullptr);
    void* prevSwap = (void*)g_origSwap;
    bool a = HookIat(exe, "GDI32.dll", "SwapBuffers", (void*)HookedSwapBuffers, (void**)&g_origSwap);
    bool b = HookIat(exe, "USER32.dll", "SetCursorPos", (void*)HookedSetCursorPos, (void**)&g_origSetCursorPos);
    bool c = HookIat(exe, "USER32.dll", "GetCursorPos", (void*)HookedGetCursorPos, (void**)&g_origGetCursorPos);
    if (log) Log("SwapBuffers hook %d, SetCursorPos hook %d, GetCursorPos hook %d", a, b, c);
    else if ((void*)g_origSwap != prevSwap) Log("Import table was rewritten by the game: hooks put back");
}
static DWORD WINAPI HookWatch(LPVOID) {
    for (;;) { Sleep(250); InstallIatHooks(false); }
}
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    char path[MAX_PATH];
    GetModuleFileNameA(inst, path, MAX_PATH);
    char* slash = strrchr(path, '\\');
    if (slash) { slash[1] = 0; g_modDir = path; strcpy(slash + 1, "trr_modmenu.log"); }
    g_log = fopen(path, "w");
    #ifdef TR456
    Log("TimmyAkmed's Mod Menu (TR4-6) loading");
#else
    Log("TimmyAkmed's Mod Menu (TR1-3) loading");
#endif

    char sys[MAX_PATH];
    GetSystemDirectoryA(sys, MAX_PATH);
    strcat(sys, "\\winmm.dll");
    HMODULE real = LoadLibraryA(sys);
    if (!real) { Log("Could not load real winmm.dll from %s", sys); return FALSE; }
    int missing = 0;
    for (int i = 0; i < winmm_count; ++i) {
        winmm_real[i] = (void*)GetProcAddress(real, winmm_names[i]);
        if (!winmm_real[i]) ++missing;
    }
    Log("Real winmm loaded (%d exports not found)", missing);

    InstallIatHooks(true);
    CreateThread(nullptr, 0, HookWatch, nullptr, 0, nullptr);
    return TRUE;
}
