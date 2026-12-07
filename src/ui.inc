// ======================================================================
// Menu UI (v0.7): dark / antique-gold theme, sidebar pages, HUD.
// Only talks to the game through the small set of functions listed in
// ui_api.h, so it can also be rendered off-line for screenshots.
// ======================================================================
#include <cmath>
#include <cfloat>
#include <map>
#include <functional>
#include <algorithm>
#include <set>
#include <vector>
#include <string>
#include <tuple>
#include "imgui_internal.h"
#include "text.inc"

extern "C" const unsigned char font_inter_regular[], font_inter_regular_end[];
extern "C" const unsigned char font_inter_medium[], font_inter_medium_end[];
extern "C" const unsigned char font_inter_semibold[], font_inter_semibold_end[];
extern "C" const unsigned char font_inter_bold[], font_inter_bold_end[];

#ifdef TR456
#define TK_VERSION "v1.0"
#else
#define TK_VERSION "v1.0"
#endif

namespace Ui {
    // settings (saved to trr_modmenu.ini)
    float userScale = 1.0f, menuOpacity = 0.96f; bool animations = true;
    bool hudShow = true, hudTimer = true, hudTotal = true, hudHp = true, hudPos = true, hudStats = false, hudSpeed = false;
    float hudOpacity = 0.88f; int hudCorner = 0;
    int spawnDist = 2, spawnCount = 1; bool hotkeys = true;
    bool hudCamera = true, trigShow = false, qwopShow = true; int trigCorner = 1, trigSize = 1;
    bool recorder = false;                 // state recorder button + hotkey (off by default)
    bool inpShow = true, inpAlways = false; float inpX = 0.02f, inpY = 0.72f, inpScale = 1.0f;   // input display
    bool cmpBar = true;                    // Compare timer bar at the top of the screen
    bool wasEditInputs = false;
    // runtime
    float scale = 1, baseScale = 1;
    int page = 0, prevPage = -1; bool minimized = false;
    float openAnim = 0, pageAnim = 1, selY = -1;
    bool rebuildFonts = false, resetPos = true, wasOpen = false;
    ImFont *fReg = nullptr, *fMed = nullptr, *fSemi = nullptr, *fBold = nullptr, *fTitle = nullptr,
           *fSmall = nullptr, *fSmallB = nullptr, *fBig = nullptr, *fHuge = nullptr,
           *fHead = nullptr, *fVal = nullptr, *fBtnS = nullptr, *fBrand = nullptr;   // v8: card titles, stat values, small buttons, brand
    ImVec2 hdrPos; float hdrW = 0, hdrH = 0;   // v8: the page title row, for things drawn at its right
    char newName[128] = "", renameBuf[128] = "";
    int renameIdx = -1, confirmDel = -1; bool renameFocus = false;
    bool onlyCurLevel = false, showSlots = false;
    int spawnSel = 0; char markName[96] = ""; int markRename = -1, markDel = -1; bool markFocus = false; char markBuf[96] = "";
    std::map<int, bool> groupOpen;
    std::map<int, float> groupAnim;
}

// ---------------------------------------------------------------- palette
namespace Pal {
    const ImVec4 Bg      (0.063f, 0.067f, 0.075f, 1);   // #101113
    const ImVec4 Panel   (0.082f, 0.086f, 0.094f, 1);   // #151618 sidebar
    const ImVec4 Card    (0.106f, 0.110f, 0.122f, 1);   // #1B1C1F
    const ImVec4 Card2   (0.129f, 0.133f, 0.149f, 1);   // #212226
    const ImVec4 Line    (0.165f, 0.169f, 0.188f, 1);   // #2A2B30
    const ImVec4 Gold    (0.769f, 0.604f, 0.333f, 1);   // #C49A55
    const ImVec4 GoldHi  (0.855f, 0.698f, 0.427f, 1);   // #DAB26D
    const ImVec4 GoldLo  (0.553f, 0.431f, 0.243f, 1);   // #8D6E3E
    const ImVec4 Text    (0.929f, 0.902f, 0.855f, 1);   // #EDE6DA
    const ImVec4 Text2   (0.698f, 0.678f, 0.643f, 1);   // #B2ADA4
    const ImVec4 Dim     (0.502f, 0.490f, 0.467f, 1);   // #807D77
    const ImVec4 Red     (0.820f, 0.353f, 0.306f, 1);   // #D15A4E
    const ImVec4 Amber   (0.851f, 0.643f, 0.255f, 1);   // #D9A441
    const ImVec4 Green   (0.533f, 0.690f, 0.459f, 1);   // #88B075
}
static inline float S(float v) { return v * Ui::scale; }
static inline ImU32 U32(const ImVec4& c, float a = 1.0f) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * a * ImGui::GetStyle().Alpha)); }
static inline ImVec4 A(const ImVec4& c, float a) { return ImVec4(c.x, c.y, c.z, c.w * a); }
static float Approach(float cur, float target, float speed) {
    if (!Ui::animations) return target;
    float dt = ImGui::GetIO().DeltaTime; if (dt > 0.1f) dt = 0.1f;
    float r = cur + (target - cur) * (1.0f - expf(-speed * dt));
    return fabsf(r - target) < 0.001f ? target : r;
}
static float AnimFloat(const char* key, float target, float speed, float init = -1) {
    ImGuiStorage* st = ImGui::GetStateStorage(); ImGuiID id = ImGui::GetID(key);
    float v = st->GetFloat(id, init < 0 ? target : init); v = Approach(v, target, speed); st->SetFloat(id, v); return v;
}


// ---------------------------------------------------------------- remappable keys
namespace Keys {
    enum { Menu, Mark, Load, Swap, Save, Record, Back, Scheme, SetupRec, Fly, Count };
    int vk[Count] = {VK_INSERT, VK_HOME, VK_END, VK_PRIOR, VK_F6, VK_F9, VK_NEXT, VK_F3, VK_F2, VK_F7};
    static const char* ini[Count] = {"key_menu", "key_mark", "key_load", "key_swap", "key_save", "key_record", "key_back", "key_scheme", "key_setup", "key_fly"};
    static const char* what[Count] = {"Open / close the menu", "Mark quick spot", "Load latest practice save",
                                      "Swap Compare route", "Save current state", "Start / stop the state recorder",
                                      "Back to quick spot", "Switch Tank / Modern controls", "Start / stop recording a setup or glitch (Learn)", "Fly mode on / off"};
    volatile int capturing = -1;           // index of the key being remapped, -1 = none
}
static bool ModKeyVk(int vk) {
    if (vk == VK_SPACE || vk == VK_RETURN || vk == VK_BACK || vk == VK_ESCAPE || vk == VK_TAB || (vk >= VK_F1 && vk <= VK_F24)) return true;
    for (int i = 0; i < Keys::Count; ++i) if (Keys::vk[i] == vk) return true;
    return false;
}
static std::string KeyName(int vk) {
    switch (vk) {
    case 0: return "None";
    case VK_INSERT: return "INSERT"; case VK_DELETE: return "DELETE"; case VK_HOME: return "HOME"; case VK_END: return "END";
    case VK_PRIOR: return "PAGE UP"; case VK_NEXT: return "PAGE DOWN"; case VK_LEFT: return "LEFT"; case VK_RIGHT: return "RIGHT";
    case VK_UP: return "UP"; case VK_DOWN: return "DOWN"; case VK_SPACE: return "SPACE"; case VK_TAB: return "TAB";
    case VK_RETURN: return "ENTER"; case VK_PAUSE: return "PAUSE"; case VK_SCROLL: return "SCROLL LOCK"; case VK_CAPITAL: return "CAPS LOCK";
    case VK_XBUTTON1: return "MOUSE 4"; case VK_XBUTTON2: return "MOUSE 5"; case VK_MBUTTON: return "MIDDLE MOUSE";
    case VK_LSHIFT: return "LEFT SHIFT"; case VK_RSHIFT: return "RIGHT SHIFT"; case VK_LCONTROL: return "LEFT CTRL"; case VK_RCONTROL: return "RIGHT CTRL";
    case VK_LMENU: return "LEFT ALT"; case VK_RMENU: return "RIGHT ALT";
    }
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "NUM " + std::to_string(vk - VK_NUMPAD0);
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::string(1, (char)vk);
    char b[64] = {}; UINT sc = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    if (sc && GetKeyNameTextA((LONG)(sc << 16), b, sizeof b) > 0) { for (char* p = b; *p; ++p) *p = (char)toupper((unsigned char)*p); return b; }
    char h[16]; snprintf(h, sizeof h, "KEY %d", vk); return h;
}
// Called every frame from the render thread while a key is being remapped.
// ESC cancels, BACKSPACE clears (except the menu key). Returns true while capturing.
static bool KeyCaptureTick() {
    int i = Keys::capturing; if (i < 0) return false;
    static bool armed = false, held[256] = {};
    if (!armed) { for (int k = 0; k < 256; ++k) held[k] = (GetAsyncKeyState(k) & 0x8000) != 0; armed = true; return true; }
    for (int k = 3; k < 256; ++k) {
        if (k == VK_LBUTTON || k == VK_RBUTTON || k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU) continue;
        bool d = (GetAsyncKeyState(k) & 0x8000) != 0;
        if (d && !held[k]) {
            if (k == VK_ESCAPE) {}
            else if (k == VK_BACK) { if (i != Keys::Menu) Keys::vk[i] = 0; }
            else {
                for (int j = 0; j < Keys::Count; ++j) if (j != i && Keys::vk[j] == k) Keys::vk[j] = 0;   // one action per key
                Keys::vk[i] = k;
            }
            Keys::capturing = -1; armed = false; return true;
        }
        held[k] = d;
    }
    return true;
}

// ---------------------------------------------------------------- card layout
// Every card can be folded by clicking its title, and the cards of a page can be
// dragged into any order by their title. Both are saved to the ini.
namespace Lay {
    struct Item { std::string key; std::function<void()> fn; };
    static std::vector<Item> items;
    static std::map<std::string, std::vector<std::string>> order;   // page -> section keys
    static std::set<std::string> closed;                            // "page/card"
    static std::string curSec;                                      // section being drawn
    static bool dirty = false;
}
static std::string PageKey();
static std::string JoinKeys(const std::vector<std::string>& v) { std::string r; for (auto& k : v) { if (!r.empty()) r += ','; r += k; } return r; }
static std::vector<std::string> SplitKeys(const char* t) {
    std::vector<std::string> r; std::string cur;
    for (const char* c = t; ; ++c) {
        if (!*c || *c == ',' || *c == '\r' || *c == '\n') { if (!cur.empty()) r.push_back(cur); cur.clear(); if (!*c || *c == '\r' || *c == '\n') break; }
        else cur += *c;
    }
    return r;
}

// ---------------------------------------------------------------- settings
static std::string IniPath() { return ModDir() + "trr_modmenu.ini"; }
static void UiSaveSettings() {
    FILE* f = fopen(IniPath().c_str(), "w"); if (!f) return;
    fprintf(f, "scale=%.2f\nopacity=%.2f\nanimations=%d\nhud=%d\nhud_timer=%d\nhud_total=%d\nhud_hp=%d\nhud_pos=%d\nhud_stats=%d\nhud_speed=%d\n"
               "hud_opacity=%.2f\nhud_corner=%d\nfast_load=%d\nspawn_dist=%d\nspawn_count=%d\npage=%d\nhotkeys=%d\n",
        Ui::userScale, Ui::menuOpacity, Ui::animations, Ui::hudShow, Ui::hudTimer, Ui::hudTotal, Ui::hudHp, Ui::hudPos,
        Ui::hudStats, Ui::hudSpeed, Ui::hudOpacity, Ui::hudCorner, g_fastLoad, Ui::spawnDist, Ui::spawnCount, Ui::page, Ui::hotkeys);
    fprintf(f, "auto_reload=%d\nauto_reload_dmg=%d\nauto_reload_delay=%d\ntrn_dmg=%d\ntrn_restart=%d\ntrn_limit=%d\ntrn_delay=%d\n"
               "ghost=%d\nghost_src=%d\nghost_fov=%.1f\n", g_autoReload.on, g_autoReload.onDamage, g_autoReload.delayMs,
        g_trnOpt.failOnDamage, g_trnOpt.autoRestart, g_trnOpt.timeLimit, g_trnOpt.delayMs, g_ghost.on, g_ghost.source, g_ghost.fov);
    for (int i = 0; i < Keys::Count; ++i) fprintf(f, "%s=%d\n", Keys::ini[i], Keys::vk[i]);
    fprintf(f, "recorder=%d\nsu_takeover=%d\n", Ui::recorder, g_suTakeover ? 1 : 0);
    fprintf(f, "inp_show=%d\ninp_always=%d\ninp_x=%.4f\ninp_y=%.4f\ninp_scale=%.2f\ncmp_bar=%d\n", Ui::inpShow, Ui::inpAlways, Ui::inpX, Ui::inpY, Ui::inpScale, Ui::cmpBar);
    fprintf(f, "card_closed=%s\n", JoinKeys(std::vector<std::string>(Lay::closed.begin(), Lay::closed.end())).c_str());
    for (auto& o : Lay::order) if (!o.second.empty()) fprintf(f, "card_order_%s=%s\n", o.first.c_str(), JoinKeys(o.second).c_str());
    fprintf(f, "hud_camera=%d\ntrig_map=%d\ntrig_corner=%d\ntrig_size=%d\nqwop_spots=%d\n", Ui::hudCamera, Ui::trigShow, Ui::trigCorner, Ui::trigSize, Ui::qwopShow);
    const ChaosCfg& c = g_chaos;
    fprintf(f, "chaos_armed=%d\nchaos_spawn=%d\nchaos_spawn_every=%d\nchaos_spawn_max=%d\nchaos_enemy_speed_on=%d\nchaos_enemy_speed=%d\n"
               "chaos_tp=%d\nchaos_tp_every=%d\nchaos_lara=%d\nchaos_lara_every=%d\nchaos_moon=%d\nchaos_moon_pct=%d\n"
               "chaos_gifts=%d\nchaos_gift_every=%d\nchaos_tough=%d\nchaos_tough_pct=%d\n",
        c.armed, c.spawnOn, c.spawnEvery, c.spawnMax, c.enemySpeedOn, c.enemySpeed, c.tpOn, c.tpEvery, c.laraSpeedOn, c.laraEvery,
        c.moonOn, c.moonPct, c.giftsOn, c.giftEvery, c.toughOn, c.toughPct);
    fclose(f);
}
static void UiLoadSettings() {
    FILE* f = fopen(IniPath().c_str(), "r"); if (!f) return;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "card_", 5)) {
            const char* eq = strchr(line, '='); if (!eq) continue;
            std::string key(line, eq - line);
            if (key == "card_closed") { auto v = SplitKeys(eq + 1); Lay::closed = std::set<std::string>(v.begin(), v.end()); }
            else if (!key.compare(0, 11, "card_order_")) Lay::order[key.substr(11)] = SplitKeys(eq + 1);
            continue;
        }
        char k[64]; float v;
        if (sscanf(line, "%63[^=]=%f", k, &v) != 2) continue;
        std::string s = k; bool b = v != 0;
        if (s == "scale") Ui::userScale = std::min(1.5f, std::max(0.75f, v));
        else if (s == "opacity") Ui::menuOpacity = std::min(1.0f, std::max(0.6f, v));
        else if (s == "animations") Ui::animations = b;
        else if (s == "hud") Ui::hudShow = b;
        else if (s == "hud_timer") Ui::hudTimer = b;
        else if (s == "hud_total") Ui::hudTotal = b;
        else if (s == "hud_hp") Ui::hudHp = b;
        else if (s == "hud_pos") Ui::hudPos = b;
        else if (s == "hud_stats") Ui::hudStats = b;
        else if (s == "hud_speed") Ui::hudSpeed = b;
        else if (s == "hud_opacity") Ui::hudOpacity = std::min(1.0f, std::max(0.3f, v));
        else if (s == "hud_corner") Ui::hudCorner = ((int)v) & 3;
        else if (s == "fast_load") g_fastLoad = b;
        else if (s == "spawn_dist") Ui::spawnDist = std::min(5, std::max(1, (int)v));
        else if (s == "spawn_count") Ui::spawnCount = std::min(5, std::max(1, (int)v));
        else if (s == "hotkeys") Ui::hotkeys = b;
        else if (s == "recorder") Ui::recorder = b;
        else if (s == "inp_show") Ui::inpShow = b;
        else if (s == "inp_always") Ui::inpAlways = b;
        else if (s == "inp_x") Ui::inpX = std::min(0.98f, std::max(0.0f, v));
        else if (s == "inp_y") Ui::inpY = std::min(0.98f, std::max(0.0f, v));
        else if (s == "inp_scale") Ui::inpScale = std::min(2.0f, std::max(0.5f, v));
        else if (s == "cmp_bar") Ui::cmpBar = b;
        else if (s.rfind("key_", 0) == 0) {
            for (int i = 0; i < Keys::Count; ++i)
                if (s == Keys::ini[i]) { int k = (int)v; if (k >= 0 && k < 256 && (k || i != Keys::Menu)) Keys::vk[i] = k; }
        }
        else if (s == "hud_camera") Ui::hudCamera = b;
        else if (s == "auto_reload") g_autoReload.on = b;
        else if (s == "auto_reload_dmg") g_autoReload.onDamage = b;
        else if (s == "auto_reload_delay") g_autoReload.delayMs = std::min(3000, std::max(0, (int)v));
        else if (s == "trn_dmg") g_trnOpt.failOnDamage = b;
        else if (s == "su_takeover") g_suTakeover = b;
        else if (s == "trn_restart") g_trnOpt.autoRestart = b;
        else if (s == "trn_limit") g_trnOpt.timeLimit = std::min(180, std::max(0, (int)v));
        else if (s == "trn_delay") g_trnOpt.delayMs = std::min(3000, std::max(0, (int)v));
        else if (s == "ghost") g_ghost.on = b;
        else if (s == "ghost_src") g_ghost.source = std::min(2, ((int)v) & 3);
        else if (s == "ghost_fov") g_ghost.fov = std::min(110.0f, std::max(50.0f, v));
        else if (s == "trig_map") Ui::trigShow = b;
        else if (s == "qwop_spots") Ui::qwopShow = b;
        else if (s == "trig_corner") Ui::trigCorner = ((int)v) & 3;
        else if (s == "trig_size") Ui::trigSize = std::min(2, std::max(0, (int)v));
        else if (s == "page") Ui::page = std::min(15, std::max(0, (int)v));
        else if (s.compare(0, 6, "chaos_") == 0) {
            ChaosCfg& c = g_chaos; int iv = std::max(0, std::min(1000, (int)v));
            if (s == "chaos_armed") c.armed = b; else if (s == "chaos_spawn") c.spawnOn = b;
            else if (s == "chaos_spawn_every") c.spawnEvery = std::max(5, iv); else if (s == "chaos_spawn_max") c.spawnMax = std::max(1, iv);
            else if (s == "chaos_enemy_speed_on") c.enemySpeedOn = b; else if (s == "chaos_enemy_speed") c.enemySpeed = std::max(10, iv);
            else if (s == "chaos_tp") c.tpOn = b; else if (s == "chaos_tp_every") c.tpEvery = std::max(5, iv);
            else if (s == "chaos_lara") c.laraSpeedOn = b; else if (s == "chaos_lara_every") c.laraEvery = std::max(5, iv);
            else if (s == "chaos_moon") c.moonOn = b; else if (s == "chaos_moon_pct") c.moonPct = std::max(10, std::min(100, iv));
            else if (s == "chaos_gifts") c.giftsOn = b; else if (s == "chaos_gift_every") c.giftEvery = std::max(5, iv);
            else if (s == "chaos_tough") c.toughOn = b; else if (s == "chaos_tough_pct") c.toughPct = std::max(10, iv);
        }
    }
    fclose(f);
}

// ---------------------------------------------------------------- fonts & style
static void UiLoadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x2013, 0x2014, 0x2018, 0x201D, 0x2022, 0x2022, 0x2026, 0x2026,
                                      0x2190, 0x2193, 0x25B2, 0x25BC, 0 };
    auto add = [&](const unsigned char* b, const unsigned char* e, float px) {
        ImFontConfig c; c.FontDataOwnedByAtlas = false; c.OversampleH = 2; c.OversampleV = 2; c.PixelSnapH = false;
        return io.Fonts->AddFontFromMemoryTTF((void*)b, (int)(e - b), px * Ui::scale, &c, ranges);
    };
    // v8: sizes follow the design pages (CSS px x 1.21, Inter's line height per em)
    Ui::fReg   = add(font_inter_regular,  font_inter_regular_end,  15.7f);   // first = default (13px)
    Ui::fMed   = add(font_inter_medium,   font_inter_medium_end,   15.7f);   // 13px body
    Ui::fSemi  = add(font_inter_semibold, font_inter_semibold_end, 15.7f);   // 13px buttons
    Ui::fSmall = add(font_inter_medium,   font_inter_medium_end,   14.0f);   // 11.5px captions
    Ui::fSmallB= add(font_inter_semibold, font_inter_semibold_end, 13.3f);   // 11px labels, keys
    Ui::fTitle = add(font_inter_bold,     font_inter_bold_end,     26.6f);   // 22px page title
    Ui::fBold  = add(font_inter_bold,     font_inter_bold_end,     19.4f);   // 16px
    Ui::fBig   = add(font_inter_semibold, font_inter_semibold_end, 26.6f);   // 22px times
    Ui::fHuge  = add(font_inter_bold,     font_inter_bold_end,     29.0f);   // 24px health
    Ui::fHead  = add(font_inter_semibold, font_inter_semibold_end, 17.0f);   // 14px card titles
    Ui::fVal   = add(font_inter_semibold, font_inter_semibold_end, 18.2f);   // 15px stat values
    Ui::fBtnS  = add(font_inter_semibold, font_inter_semibold_end, 14.5f);   // 12px small buttons
    Ui::fBrand = add(font_inter_bold,     font_inter_bold_end,     17.0f);   // 14px brand
    io.FontDefault = Ui::fReg;
}
static void UiApplyStyle() {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    s.WindowPadding = ImVec2(0, 0); s.WindowRounding = 14; s.WindowBorderSize = 1;
    s.ChildRounding = 12; s.ChildBorderSize = 1; s.PopupRounding = 8; s.PopupBorderSize = 1;
    s.FramePadding = ImVec2(9, 7.15f); s.FrameRounding = 7; s.FrameBorderSize = 1;
    s.ItemSpacing = ImVec2(10, 10); s.ItemInnerSpacing = ImVec2(6, 6);
    s.ScrollbarSize = 8; s.ScrollbarRounding = 8; s.GrabMinSize = 14; s.GrabRounding = 7;
    s.TabRounding = 7; s.SelectableTextAlign = ImVec2(0, 0.5f); s.WindowMinSize = ImVec2(10, 10);
    s.AntiAliasedLines = s.AntiAliasedFill = true; s.SeparatorTextBorderSize = 1; s.DisabledAlpha = 0.45f;
    s.ScaleAllSizes(Ui::scale);
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = Pal::Text;               c[ImGuiCol_TextDisabled] = Pal::Dim;
    c[ImGuiCol_WindowBg] = Pal::Bg;             c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(0.09f, 0.094f, 0.105f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(0.212f, 0.216f, 0.239f, 1);        c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);   // #36373d
    c[ImGuiCol_FrameBg] = ImVec4(0.082f, 0.086f, 0.094f, 1);        // #151618, text fields
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.10f, 0.104f, 0.114f, 1);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.11f, 0.114f, 0.124f, 1);
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_TitleBgCollapsed] = Pal::Bg;
    c[ImGuiCol_MenuBarBg] = Pal::Panel;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(0.23f, 0.23f, 0.25f, 1);
    c[ImGuiCol_ScrollbarGrabHovered] = Pal::GoldLo; c[ImGuiCol_ScrollbarGrabActive] = Pal::Gold;
    c[ImGuiCol_CheckMark] = Pal::Gold;
    c[ImGuiCol_SliderGrab] = Pal::Gold;         c[ImGuiCol_SliderGrabActive] = Pal::GoldHi;
    c[ImGuiCol_Button] = ImVec4(0.153f, 0.157f, 0.176f, 1);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.18f, 0.184f, 0.204f, 1);
    c[ImGuiCol_ButtonActive] = ImVec4(0.19f, 0.194f, 0.214f, 1);
    c[ImGuiCol_Header] = A(Pal::Gold, 0.14f);   c[ImGuiCol_HeaderHovered] = A(Pal::Gold, 0.10f);
    c[ImGuiCol_HeaderActive] = A(Pal::Gold, 0.22f);
    c[ImGuiCol_Separator] = Pal::Line;          c[ImGuiCol_SeparatorHovered] = Pal::GoldLo; c[ImGuiCol_SeparatorActive] = Pal::Gold;
    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0); c[ImGuiCol_ResizeGripHovered] = A(Pal::Gold, 0.3f); c[ImGuiCol_ResizeGripActive] = Pal::Gold;
    c[ImGuiCol_TableHeaderBg] = Pal::Card2;     c[ImGuiCol_TableBorderStrong] = Pal::Line; c[ImGuiCol_TableBorderLight] = A(Pal::Line, 0.6f);
    c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.015f);
    c[ImGuiCol_TextSelectedBg] = A(Pal::Gold, 0.35f);
    c[ImGuiCol_NavHighlight] = Pal::Gold;
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.5f);
}
static void LoadTricks(); static void LoadSetups();
static void UiInit(float displayH) {
    UiLoadSettings();
    g_trnOpt.autoRestart = false;   // v6.5: no automatic restart, END starts the next attempt
    LoadTricks(); LoadSetups();
    Ui::baseScale = displayH > 900 ? displayH / 900.0f : 1.0f;
    Ui::scale = Ui::baseScale * Ui::userScale;
    UiLoadFonts(); UiApplyStyle();
}
// Call before NewFrame. Returns true if the font texture must be re-uploaded.
static bool UiBeforeNewFrame() {
    if (!Ui::rebuildFonts) return false;
    Ui::rebuildFonts = false;
    Ui::scale = Ui::baseScale * Ui::userScale;
    UiLoadFonts(); UiApplyStyle(); Ui::resetPos = true; Ui::selY = -1;
    return true;
}

// ---------------------------------------------------------------- icons
static void DrawIcon(ImDrawList* dl, int id, ImVec2 c, float r, ImU32 col) {
    float t = std::max(1.0f, S(1.5f));
    const float PI = 3.14159265f;
    switch (id) {
    case 0: { // overview: compass
        dl->AddCircle(c, r, col, 32, t);
        ImVec2 n(c.x + r * 0.32f, c.y - r * 0.58f), sp(c.x - r * 0.32f, c.y + r * 0.58f);
        ImVec2 l(c.x - r * 0.2f, c.y - r * 0.12f), rr(c.x + r * 0.2f, c.y + r * 0.12f);
        dl->AddTriangleFilled(n, l, rr, col);
        dl->AddTriangle(sp, rr, l, col, t * 0.8f);
        break; }
    case 1: { // player
        dl->AddCircle(ImVec2(c.x, c.y - r * 0.38f), r * 0.36f, col, 24, t);
        dl->PathArcTo(ImVec2(c.x, c.y + r * 0.95f), r * 0.78f, PI * 1.05f, PI * 1.95f, 20);
        dl->PathStroke(col, 0, t);
        break; }
    case 2: { // weapons: crosshair
        dl->AddCircle(c, r * 0.66f, col, 32, t);
        dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y - r * 0.3f), col, t);
        dl->AddLine(ImVec2(c.x, c.y + r * 0.3f), ImVec2(c.x, c.y + r), col, t);
        dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x - r * 0.3f, c.y), col, t);
        dl->AddLine(ImVec2(c.x + r * 0.3f, c.y), ImVec2(c.x + r, c.y), col, t);
        dl->AddCircleFilled(c, r * 0.12f, col);
        break; }
    case 3: { // inventory: satchel
        dl->AddRect(ImVec2(c.x - r * 0.82f, c.y - r * 0.38f), ImVec2(c.x + r * 0.82f, c.y + r * 0.82f), col, r * 0.22f, 0, t);
        dl->PathArcTo(ImVec2(c.x, c.y - r * 0.38f), r * 0.42f, PI, PI * 2, 12); dl->PathStroke(col, 0, t);
        dl->AddLine(ImVec2(c.x - r * 0.82f, c.y + r * 0.12f), ImVec2(c.x + r * 0.82f, c.y + r * 0.12f), col, t);
        dl->AddRectFilled(ImVec2(c.x - r * 0.16f, c.y - r * 0.02f), ImVec2(c.x + r * 0.16f, c.y + r * 0.26f), col, r * 0.05f);
        break; }
    case 10: { // compare: stopwatch
        ImVec2 cc(c.x, c.y + r * 0.12f);
        dl->AddCircle(cc, r * 0.8f, col, 32, t);
        dl->AddLine(ImVec2(c.x - r * 0.22f, c.y - r * 0.95f), ImVec2(c.x + r * 0.22f, c.y - r * 0.95f), col, t);
        dl->AddLine(ImVec2(c.x, c.y - r * 0.95f), ImVec2(c.x, c.y - r * 0.68f), col, t);
        dl->AddLine(cc, ImVec2(cc.x + r * 0.32f, cc.y - r * 0.34f), col, t);
        dl->AddCircleFilled(cc, r * 0.1f, col);
        break; }
    case 5: { // spawn: globe
        dl->AddCircle(c, r, col, 32, t);
        dl->AddEllipse(c, ImVec2(r * 0.45f, r), col, 0, 24, t);
        dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), col, t);
        break; }
    case 6: { // visuals: eye
        ImVec2 l(c.x - r, c.y), rr(c.x + r, c.y);
        dl->AddBezierQuadratic(l, ImVec2(c.x, c.y - r * 1.25f), rr, col, t, 16);
        dl->AddBezierQuadratic(l, ImVec2(c.x, c.y + r * 1.25f), rr, col, t, 16);
        dl->AddCircle(c, r * 0.32f, col, 16, t);
        dl->AddCircleFilled(c, r * 0.12f, col);
        break; }
    case 7: { // misc: grid
        float g = r * 0.16f, q = r * 0.78f;
        for (int i = 0; i < 4; ++i) {
            float x0 = (i & 1) ? c.x + g : c.x - q, y0 = (i & 2) ? c.y + g : c.y - q;
            dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + q - g, y0 + q - g), col, r * 0.12f, 0, t);
        }
        break; }
    case 9: { // chaos: lightning bolt
        ImVec2 pts[] = {ImVec2(c.x + r * 0.25f, c.y - r), ImVec2(c.x - r * 0.55f, c.y + r * 0.12f), ImVec2(c.x - r * 0.02f, c.y + r * 0.12f),
                        ImVec2(c.x - r * 0.25f, c.y + r), ImVec2(c.x + r * 0.55f, c.y - r * 0.12f), ImVec2(c.x + r * 0.02f, c.y - r * 0.12f)};
        dl->AddPolyline(pts, 6, col, ImDrawFlags_Closed, t);
        break; }
    case 4: { // saves: floppy disk
        ImVec2 a(c.x - r * 0.85f, c.y - r * 0.85f), b(c.x + r * 0.85f, c.y + r * 0.85f);
        ImVec2 pts[] = {a, ImVec2(b.x - r * 0.38f, a.y), ImVec2(b.x, a.y + r * 0.38f), b, ImVec2(a.x, b.y)};
        dl->AddPolyline(pts, 5, col, ImDrawFlags_Closed, t);
        dl->AddRect(ImVec2(c.x - r * 0.45f, a.y), ImVec2(c.x + r * 0.3f, c.y - r * 0.3f), col, 0, 0, t);      // shutter
        dl->AddRectFilled(ImVec2(c.x + r * 0.02f, a.y + r * 0.16f), ImVec2(c.x + r * 0.18f, c.y - r * 0.46f), col);
        dl->AddRect(ImVec2(c.x - r * 0.55f, c.y + r * 0.12f), ImVec2(c.x + r * 0.55f, b.y), col, r * 0.08f, 0, t);   // label
        break; }
    case 15: { // map: a folded map
        ImVec2 pts[] = {ImVec2(c.x - r, c.y - r * 0.7f), ImVec2(c.x - r * 0.33f, c.y - r), ImVec2(c.x + r * 0.33f, c.y - r * 0.7f), ImVec2(c.x + r, c.y - r),
                        ImVec2(c.x + r, c.y + r * 0.7f), ImVec2(c.x + r * 0.33f, c.y + r), ImVec2(c.x - r * 0.33f, c.y + r * 0.7f), ImVec2(c.x - r, c.y + r)};
        dl->AddPolyline(pts, 8, col, ImDrawFlags_Closed, t);
        dl->AddLine(pts[1], pts[6], col, t); dl->AddLine(pts[2], pts[5], col, t);
        break; }
    case 12: { // triggers: a floor tile with a pressure mark
        dl->AddQuad(ImVec2(c.x - r, c.y + r * 0.15f), ImVec2(c.x, c.y - r * 0.35f), ImVec2(c.x + r, c.y + r * 0.15f), ImVec2(c.x, c.y + r * 0.65f), col, t);
        dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y - r * 0.05f), col, t);
        dl->AddTriangleFilled(ImVec2(c.x - r * 0.25f, c.y - r * 0.3f), ImVec2(c.x + r * 0.25f, c.y - r * 0.3f), ImVec2(c.x, c.y + r * 0.02f), col);
        break; }
    case 13: { // learn setup: play button in a rounded screen
        dl->AddRect(ImVec2(c.x - r, c.y - r * 0.75f), ImVec2(c.x + r, c.y + r * 0.75f), col, r * 0.2f, 0, t);
        dl->AddTriangleFilled(ImVec2(c.x - r * 0.3f, c.y - r * 0.4f), ImVec2(c.x + r * 0.45f, c.y), ImVec2(c.x - r * 0.3f, c.y + r * 0.4f), col);
        break; }
    case 14: { // speedrun: stopwatch
        dl->AddCircle(ImVec2(c.x, c.y + r * 0.12f), r * 0.85f, col, 28, t);
        dl->AddLine(ImVec2(c.x, c.y - r * 0.73f), ImVec2(c.x, c.y - r), col, t * 1.4f);
        dl->AddLine(ImVec2(c.x - r * 0.3f, c.y - r), ImVec2(c.x + r * 0.3f, c.y - r), col, t * 1.4f);
        dl->AddLine(ImVec2(c.x, c.y + r * 0.12f), ImVec2(c.x + r * 0.4f, c.y - r * 0.3f), col, t);
        break; }
    case 11: { // trainer: target
        dl->AddCircle(c, r, col, 28, t); dl->AddCircle(c, r * 0.55f, col, 20, t); dl->AddCircleFilled(c, r * 0.16f, col);
        break; }
    case 8: { // settings: gear
        for (int i = 0; i < 8; ++i) {
            float a = i * PI / 4;
            dl->AddLine(ImVec2(c.x + cosf(a) * r * 0.62f, c.y + sinf(a) * r * 0.62f),
                        ImVec2(c.x + cosf(a) * r * 0.98f, c.y + sinf(a) * r * 0.98f), col, t * 1.7f);
        }
        dl->AddCircle(c, r * 0.64f, col, 24, t);
        dl->AddCircle(c, r * 0.24f, col, 16, t);
        break; }
    }
}
static void DrawLogo(ImDrawList* dl, ImVec2 c, float r) {
    ImU32 g = U32(Pal::Gold), gl = U32(Pal::GoldLo);
    dl->AddQuad(ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y), g, S(1.6f));
    float q = r * 0.55f;
    dl->AddQuadFilled(ImVec2(c.x, c.y - q), ImVec2(c.x + q, c.y), ImVec2(c.x, c.y + q), ImVec2(c.x - q, c.y), g);
    dl->AddLine(ImVec2(c.x - r * 1.65f, c.y), ImVec2(c.x - r * 1.15f, c.y), gl, S(1.2f));
    dl->AddLine(ImVec2(c.x + r * 1.15f, c.y), ImVec2(c.x + r * 1.65f, c.y), gl, S(1.2f));
}

// ---------------------------------------------------------------- widgets
enum BtnKind { BtnPrimary, BtnSecondary, BtnGhost, BtnDanger };
// v8 design kit -----------------------------------------------------------
static ImU32 Col(float r, float g, float b, float a = 1) { return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * ImGui::GetStyle().Alpha)); }
static ImU32 Hex(unsigned rgb, float a = 1) { return Col(((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, a); }
static ImVec4 HexV(unsigned rgb, float a = 1) { return ImVec4(((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, a); }
static ImU32 Lift(unsigned rgb, float k) {   // brightness(k), like the design's hover filter
    float r = ((rgb >> 16) & 255) / 255.f * k, g = ((rgb >> 8) & 255) / 255.f * k, b = (rgb & 255) / 255.f * k;
    return Col(std::min(r, 1.f), std::min(g, 1.f), std::min(b, 1.f));
}
// Vertical gradient in a rounded box: top colour, a middle stop at `at` (0..1), bottom colour.
static void GradBox(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, ImU32 c0, ImU32 c1, ImU32 c2, float at = 0.55f) {
    float h = b.y - a.y; r = std::min(r, h * 0.5f);
    float ym = a.y + h * at;
    dl->AddRectFilled(a, ImVec2(b.x, a.y + r + 0.5f), c0, r, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled(ImVec2(a.x, b.y - r - 0.5f), b, c2, r, ImDrawFlags_RoundCornersBottom);
    if (ym > a.y + r) dl->AddRectFilledMultiColor(ImVec2(a.x, a.y + r), ImVec2(b.x, ym), c0, c0, c1, c1);
    if (b.y - r > ym) dl->AddRectFilledMultiColor(ImVec2(a.x, ym), ImVec2(b.x, b.y - r), c1, c1, c2, c2);
}
static void FacePrimary(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, float k = 1) {
    dl->AddRectFilled(ImVec2(a.x, a.y + S(1)), ImVec2(b.x, b.y + S(1)), Col(0, 0, 0, 0.35f), r);
    GradBox(dl, a, b, r, Lift(0xE6C27C, k), Lift(0xC49A55, k), Lift(0xA87B3A, k));
    dl->AddLine(ImVec2(a.x + r * 0.7f, a.y + S(0.5f)), ImVec2(b.x - r * 0.7f, a.y + S(0.5f)), Col(1, 0.94f, 0.82f, 0.45f), S(1));
}
static void FaceSecondary(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, float k = 1) {
    GradBox(dl, a, b, r, Lift(0x2D2E34, k), Lift(0x27282E, k), Lift(0x222328, k), 0.5f);
    dl->AddLine(ImVec2(a.x + r * 0.7f, a.y + S(1)), ImVec2(b.x - r * 0.7f, a.y + S(1)), Col(1, 1, 1, 0.06f), S(1));
    dl->AddRect(a, b, Hex(0x36373D), r, 0, S(1));
}
// Keyboard key chip, like <kbd>. Returns its width.
static float KbdWidth(const char* k) { return Ui::fSmallB->CalcTextSizeA(Ui::fSmallB->FontSize, FLT_MAX, 0, k).x + S(10); }
static float DrawKbd(ImDrawList* dl, ImVec2 p, const char* k, ImU32 border, ImU32 text) {
    float w = KbdWidth(k), h = Ui::fSmallB->FontSize + S(4);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), border, S(4), 0, S(1));
    dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(p.x + S(5), p.y + S(2)), text, k);
    return w;
}
static void Kbd(const char* k) {   // inline, as an item
    ImVec2 p = ImGui::GetCursorScreenPos(); float h = Ui::fSmallB->FontSize + S(4);
    float fh = ImGui::GetFrameHeight();
    DrawKbd(ImGui::GetWindowDrawList(), ImVec2(p.x, p.y + (fh - h) * 0.5f), k, Hex(0x3A3B41), U32(Pal::Text2));
    ImGui::Dummy(ImVec2(KbdWidth(k), fh));
}
static void KeyHint(const char* key, const char* what) {   // [KEY] what
    Kbd(key); ImGui::SameLine(0, S(6));
    ImGui::AlignTextToFramePadding(); ImGui::PushFont(Ui::fSmall); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
    ImGui::TextUnformatted(what); ImGui::PopStyleColor(); ImGui::PopFont();
}
// Rounded tag, like the design's count badges.
static float PillWidth(const char* t) { return Ui::fSmallB->CalcTextSizeA(Ui::fSmallB->FontSize, FLT_MAX, 0, t).x + S(16); }
static void DrawPill(ImDrawList* dl, ImVec2 p, const char* t, const ImVec4& c) {
    float w = PillWidth(t), h = Ui::fSmallB->FontSize + S(4);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), U32(c, 0.12f), h * 0.5f);
    dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(p.x + S(8), p.y + S(2)), U32(c), t);
}
static void Pill(const char* t, const ImVec4& c = Pal::Gold) {
    ImVec2 p = ImGui::GetCursorScreenPos(); float h = Ui::fSmallB->FontSize + S(4), fh = ImGui::GetFrameHeight();
    DrawPill(ImGui::GetWindowDrawList(), ImVec2(p.x, p.y + (fh - h) * 0.5f), t, c);
    ImGui::Dummy(ImVec2(PillWidth(t), fh));
}
// Draws text inside maxW: shrinks the font down to minK of its size, then cuts with "...".
// Returns the width used. p is the top left of a line of f->FontSize.
static float FitText(ImDrawList* dl, ImFont* f, ImVec2 p, float maxW, ImU32 col, const char* t, const char* te = nullptr, float minK = 0.8f) {
    if (!te) te = t + strlen(t);
    float fs = f->FontSize, w = f->CalcTextSizeA(fs, FLT_MAX, 0, t, te).x;
    if (maxW <= 0) return 0;
    if (w <= maxW) { dl->AddText(f, fs, p, col, t, te); return w; }
    float k = maxW / w;
    if (k >= minK) { float z = fs * k; dl->AddText(f, z, ImVec2(p.x, p.y + (fs - z) * 0.5f), col, t, te); return maxW; }
    float z = fs * minK, dw = f->CalcTextSizeA(z, FLT_MAX, 0, "...").x;
    const char* e = te;
    while (e > t) {
        do { --e; } while (e > t && ((unsigned char)*e & 0xC0) == 0x80);   // one UTF-8 character back
        while (e > t && e[-1] == ' ') --e;
        if (f->CalcTextSizeA(z, FLT_MAX, 0, t, e).x + dw <= maxW) break;
    }
    std::string s2(t, e); s2 += "...";
    dl->AddText(f, z, ImVec2(p.x, p.y + (fs - z) * 0.5f), col, s2.c_str());
    return f->CalcTextSizeA(z, FLT_MAX, 0, s2.c_str()).x;
}
static bool Btn(const char* label, BtnKind k = BtnSecondary, ImVec2 size = ImVec2(0, 0), bool small = false) {
    const char* end = ImGui::FindRenderedTextEnd(label);
    const char* tab = (const char*)memchr(label, '\t', end - label);   // "Text\tKEY": a key chip after the text
    std::string txt(label, tab ? tab : end), key = tab ? std::string(tab + 1, end) : std::string();
    if (size.x < 0 && size.x > -2.0f && !small) size.x = 0;   // v8: no stretched buttons
    float h = size.y > 0 ? size.y : (small ? S(26) : S(30));
    bool big = h >= S(38);
    ImFont* f = small ? Ui::fBtnS : big ? Ui::fHead : Ui::fSemi;
    float padX = small ? S(9) : big ? S(20) : S(12), r = big ? S(9) : S(7);
    float tw = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, txt.c_str()).x, kw = key.empty() ? 0 : KbdWidth(key.c_str()) + S(6);
    ImVec2 sz = ImGui::CalcItemSize(ImVec2(size.x, h), tw + kw + padX * 2, h);
    ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + sz.x, a.y + sz.y);
    bool pressed = ImGui::InvisibleButton(label, sz);
    bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    float kk = act ? 0.94f : hov ? (k == BtnPrimary ? 1.05f : 1.18f) : 1.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (act) { float d = S(0.6f); a.x += d; a.y += d; b.x -= d; b.y -= d; }
    if (k == BtnPrimary) FacePrimary(dl, a, b, r, kk); else FaceSecondary(dl, a, b, r, kk);
    ImU32 tc = k == BtnPrimary ? Hex(0x1D160B) : k == BtnDanger ? Hex(0xE8877C) : U32(Pal::Text);
    float x = (a.x + b.x) * 0.5f - (tw + kw) * 0.5f, y = (a.y + b.y) * 0.5f - f->FontSize * 0.5f;
    if (tw + kw > (b.x - a.x) - padX * 2 + 0.5f) {   // text wider than a fixed-width button
        x = a.x + padX;
        tw = FitText(dl, f, ImVec2(x, y), (b.x - a.x) - padX * 2 - kw, tc, txt.c_str());
    } else dl->AddText(f, f->FontSize, ImVec2(x, y), tc, txt.c_str());
    if (!key.empty()) {
        float kh = Ui::fSmallB->FontSize + S(4);
        DrawKbd(dl, ImVec2(x + tw + S(6), (a.y + b.y) * 0.5f - kh * 0.5f), key.c_str(),
                k == BtnPrimary ? Col(0.063f, 0.067f, 0.075f, 0.35f) : Hex(0x3A3B41), k == BtnPrimary ? Hex(0x1B1C1F) : U32(Pal::Text2));
    }
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return pressed;
}
static float BtnWidth(const char* label, bool small = false, bool primary = false) {
    (void)primary;
    ImFont* f = small ? Ui::fBtnS : Ui::fSemi;
    const char* end = ImGui::FindRenderedTextEnd(label);
    const char* tab = (const char*)memchr(label, '\t', end - label);
    float w = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, label, tab ? tab : end).x + (small ? S(18) : S(24));
    if (tab) { std::string k(tab + 1, end); w += KbdWidth(k.c_str()) + S(6); }
    return w;
}
// Buttons that wrap onto the next line when the row is full.
static void Flow(float w, float gap = -1) {
    if (gap < 0) gap = S(6);
    float right = ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x;
    if (ImGui::GetItemRectMax().x + gap + w <= right + 0.5f) ImGui::SameLine(0, gap);
}
// "‹ All levels": a text link back.
static void Chev(ImDrawList* dl, ImVec2 c, float r, ImU32 col, bool left) {   // small › or ‹ (the font has no such glyph)
    float d = left ? -1.f : 1.f;
    dl->AddLine(ImVec2(c.x - d * r * 0.5f, c.y - r), ImVec2(c.x + d * r * 0.5f, c.y), col, S(1.4f));
    dl->AddLine(ImVec2(c.x + d * r * 0.5f, c.y), ImVec2(c.x - d * r * 0.5f, c.y + r), col, S(1.4f));
}
static void ChevItem() {   // › between key hints
    ImVec2 p = ImGui::GetCursorScreenPos(); float fh = ImGui::GetFrameHeight();
    Chev(ImGui::GetWindowDrawList(), ImVec2(p.x + S(4), p.y + fh * 0.5f), S(3.5f), Hex(0x8F8B84), false);
    ImGui::Dummy(ImVec2(S(8), fh));
}
static bool BackLink(const char* label) {   // v8.2: a clear pill button ("< All levels"), not just grey text
    ImFont* f = Ui::fMed; ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, label);
    float h = S(32), w = ts.x + S(42);
    bool r = ImGui::InvisibleButton(label, ImVec2(w, h));
    bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 b(p.x + w, p.y + h);
    dl->AddRectFilled(p, b, Hex(act ? 0x45403A : hov ? 0x3A3631 : 0x2C2D33), h * 0.5f);
    dl->AddRect(p, b, hov ? U32(Pal::Gold, 0.9f) : U32(Pal::Gold, 0.45f), h * 0.5f, 0, S(1.2f));
    ImU32 c = hov ? U32(Pal::Gold) : U32(Pal::Text);
    Chev(dl, ImVec2(p.x + S(17), p.y + h * 0.5f), S(4.5f), c, true);
    dl->AddText(f, f->FontSize, ImVec2(p.x + S(28), p.y + (h - ts.y) * 0.5f), c, label);
    return r;
}
static void Hint(const char* text) { (void)text; }   // v8: explanations removed to keep the menu light
static void Label(const char* text, const ImVec4& col = Pal::Text2) {
    ImGui::PushFont(Ui::fSmall); ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::TextUnformatted(text); ImGui::PopStyleColor(); ImGui::PopFont();
}
static bool Toggle(const char* label, bool* v, const char* hint = nullptr) {
    (void)hint;   // v8: no explanation lines under toggles
    ImGui::PushID(label);
    float w = ImGui::GetContentRegionAvail().x, sw = S(34), sh = S(20), rowH = S(28);
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton("##tg", ImVec2(w, rowH));
    if (clicked) *v = !*v;
    bool hov = ImGui::IsItemHovered();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    float t = AnimFloat("knob", *v ? 1.0f : 0.0f, 16.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* f = Ui::fMed;
    dl->AddText(f, f->FontSize, ImVec2(p.x, p.y + (rowH - f->FontSize) * 0.5f), U32(Pal::Text), label);
    ImVec2 a(p.x + w - sw, p.y + (rowH - sh) * 0.5f), b(a.x + sw, a.y + sh);
    dl->AddRectFilled(a, b, Hex(hov ? 0x36373D : 0x2E2F35), sh * 0.5f);
    if (t > 0.01f) {
        float al = ImGui::GetStyle().Alpha; ImGui::GetStyle().Alpha = al * t;
        GradBox(dl, a, b, sh * 0.5f, Lift(0xE6C27C, hov ? 1.05f : 1), Lift(0xC49A55, hov ? 1.05f : 1), Lift(0xA87B3A, hov ? 1.05f : 1));
        ImGui::GetStyle().Alpha = al;
    }
    float kr = S(7);
    ImVec2 kc(a.x + S(3) + kr + t * (sw - S(6) - kr * 2), a.y + sh * 0.5f);
    dl->AddCircleFilled(kc, kr, U32(ImLerp(HexV(0xB2ADA4), HexV(0x1D160B), t)), 20);
    ImGui::PopID();
    return clicked;
}
static float g_cardAct = 0;    // width kept free at the right of the next card title, for CardAction()
static ImVec2 g_cardActPos;    // right end of the last card title row (centre line)
static void CardReserve(const char* label, bool small = true) { g_cardAct += BtnWidth(label, small) + S(6); }
static bool CardAction(const char* label, BtnKind k = BtnSecondary) {
    ImVec2 back = ImGui::GetCursorScreenPos();
    float w = BtnWidth(label, true);
    ImGui::SetCursorScreenPos(ImVec2(g_cardActPos.x - w, g_cardActPos.y - S(13)));
    bool r = Btn(label, k, ImVec2(w, S(26)), true);
    g_cardActPos.x -= w + S(6);
    ImGui::SetCursorScreenPos(back);
    return r;
}
// Card title row. Returns true when clicked (fold / unfold); dragging it moves
// the card's section when the page is laid out with Sec().
static bool CardTitle(const char* title, const char* right, bool folded) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x, act = g_cardAct; g_cardAct = 0;
    float rowH = S(26);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##cardttl", ImVec2(w, rowH));
    bool hov = ImGui::IsItemHovered(), clicked = false;
    if (ImGui::IsItemDeactivated() && hov && ImGui::GetIO().MouseDragMaxDistanceSqr[0] < S(4) * S(4)) clicked = true;
    if (!Lay::curSec.empty() && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoHoldToOpenOthers)) {
        ImGui::SetDragDropPayload("TRR_CARD", Lay::curSec.c_str(), Lay::curSec.size() + 1);
        ImGui::PushFont(Ui::fSmallB); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Gold);
        ImGui::Text("Move: %s", title); ImGui::PopStyleColor(); ImGui::PopFont();
        ImGui::EndDragDropSource();
    }
    ImFont* tf = Ui::fHead;
    const char* tt = Tr(title);
    float rx = p.x + w - act;
    float ttlMax = rx - p.x - (right ? PillWidth(right) + S(8) : 0) - S(22);
    float x = p.x + FitText(dl, tf, ImVec2(p.x, p.y + (rowH - tf->FontSize) * 0.5f), ttlMax, U32(Pal::Text), tt);
    g_cardActPos = ImVec2(p.x + w, p.y + rowH * 0.5f);
    std::string rlow;
    if (right) {   // v8: badges in sentence case ("7 SAVES" -> "7 saves")
        bool lower = false; for (const char* c = right; *c; ++c) if (*c >= 'a' && *c <= 'z') lower = true;
        if (!lower) { rlow = right; bool first = true; for (auto& ch : rlow) if (ch >= 'A' && ch <= 'Z') { if (!first) ch = (char)(ch - 'A' + 'a'); first = false; } else if (ch >= '0' && ch <= '9') first = false;
                      right = rlow.c_str(); }
    }
    if (right) {   // count or state badge
        bool zero = right[0] == '0' && (right[1] == 0 || right[1] == ' ');
        float pw = PillWidth(right), ph = Ui::fSmallB->FontSize + S(4);
        rx -= pw;
        DrawPill(dl, ImVec2(rx, p.y + (rowH - ph) * 0.5f), right, zero ? HexV(0x8F8B84) : Pal::Gold);
        rx -= S(8);
    }
    if (hov || folded) {   // small chevron after the title: fold state
        float cx = x + S(12), cy = p.y + rowH * 0.5f, cs = S(3.5f);
        ImU32 cc = U32(hov ? Pal::Text2 : Pal::Dim);
        if (folded) { dl->AddLine(ImVec2(cx - cs * 0.5f, cy - cs), ImVec2(cx + cs * 0.5f, cy), cc, S(1.5f)); dl->AddLine(ImVec2(cx + cs * 0.5f, cy), ImVec2(cx - cs * 0.5f, cy + cs), cc, S(1.5f)); }
        else { dl->AddLine(ImVec2(cx - cs, cy - cs * 0.5f), ImVec2(cx, cy + cs * 0.5f), cc, S(1.5f)); dl->AddLine(ImVec2(cx, cy + cs * 0.5f), ImVec2(cx + cs, cy - cs * 0.5f), cc, S(1.5f)); }
    }
    (void)rx;
    return clicked;
}
static std::string PageKey() { char b[8]; snprintf(b, sizeof b, "p%d", Ui::page); return b; }
// Returns false when the card is folded (only its title shows) or clipped.
static bool BeginCard(const char* id, const char* title, float width = 0, const char* right = nullptr, float height = 0) {
    std::string ck = PageKey() + "/" + id;
    bool folded = title && Lay::closed.count(ck);
    if (folded) height = 0;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, A(Pal::Card, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Border, Pal::Line);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(12)));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(12));
    bool r = ImGui::BeginChild(id, ImVec2(width, height), ImGuiChildFlags_Borders | (height > 0 ? 0 : ImGuiChildFlags_AutoResizeY) | ImGuiChildFlags_AlwaysUseWindowPadding,
                               ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2); ImGui::PopStyleColor(2);
    if (!title) g_cardAct = 0;
    if (title && CardTitle(title, right, folded)) {
        if (folded) Lay::closed.erase(ck); else Lay::closed.insert(ck);
        UiSaveSettings();
    }
    if (folded) return false;
    return r;
}
// Page sections: Sec() queues a block of cards, SecFlush() draws them in the
// player's saved order and handles dropping a dragged card title onto them.
static void Sec(const char* key, std::function<void()> fn) { Lay::items.push_back({key, std::move(fn)}); }
static void SecFlush() {
    std::vector<Lay::Item> items; items.swap(Lay::items);
    std::string pk = PageKey();
    std::vector<int> idx; std::vector<bool> used(items.size(), false);
    auto it = Lay::order.find(pk);
    if (it != Lay::order.end())
        for (auto& k : it->second)
            for (int i = 0; i < (int)items.size(); ++i) if (!used[i] && items[i].key == k) { used[i] = true; idx.push_back(i); break; }
    for (int i = 0; i < (int)items.size(); ++i) if (!used[i]) idx.push_back(i);
    std::string moveKey, targetKey; bool after = false;
    float sp = ImGui::GetStyle().ItemSpacing.y;
    for (int n = 0; n < (int)idx.size(); ++n) {
        Lay::Item& itm = items[idx[n]];
        Lay::curSec = itm.key;
        ImGui::PushID(itm.key.c_str());
        ImGui::BeginGroup(); itm.fn(); ImGui::EndGroup();
        ImRect r(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        r.Min.y -= sp * 0.5f; r.Max.y += sp * 0.5f;
        if (r.GetHeight() > 1 && ImGui::BeginDragDropTargetCustom(r, ImGui::GetID("##drop"))) {
            if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("TRR_CARD", ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
                std::string src((const char*)pl->Data);
                bool aft = ImGui::GetIO().MousePos.y > (r.Min.y + r.Max.y) * 0.5f;
                if (src != itm.key) {
                    float y = aft ? r.Max.y : r.Min.y;
                    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(r.Min.x, y - S(1.5f)), ImVec2(r.Max.x, y + S(1.5f)), U32(Pal::Gold), S(2));
                }
                if (pl->IsDelivery() && src != itm.key) { moveKey = src; targetKey = itm.key; after = aft; }
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::PopID();
    }
    Lay::curSec.clear();
    if (!moveKey.empty()) {
        std::vector<std::string> keys; for (int i : idx) keys.push_back(items[i].key);
        // keep keys of sections not shown right now (e.g. hidden in this game)
        if (it != Lay::order.end()) for (auto& k : it->second) if (std::find(keys.begin(), keys.end(), k) == keys.end()) keys.push_back(k);
        keys.erase(std::remove(keys.begin(), keys.end(), moveKey), keys.end());
        auto t = std::find(keys.begin(), keys.end(), targetKey);
        if (t != keys.end()) { if (after) ++t; keys.insert(t, moveKey); Lay::order[pk] = keys; UiSaveSettings(); }
    }
}
static void EndCard() { ImGui::EndChild(); }
// Value with a small caption above it.
static void Stat(const char* caption, const char* value, const ImVec4& col = Pal::Text, ImFont* font = nullptr) {
    ImGui::BeginGroup();
    ImGui::PushFont(Ui::fSmall); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2); ImGui::TextUnformatted(caption); ImGui::PopStyleColor(); ImGui::PopFont();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y + S(2));
    ImGui::PushFont(font ? font : Ui::fVal); ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::TextUnformatted(value); ImGui::PopStyleColor(); ImGui::PopFont();
    ImGui::EndGroup();
}
// Grid of stats: n columns, gap between rows.
static void StatGrid(int cols, const std::vector<std::tuple<const char*, std::string, ImVec4>>& v, float rowGap = -1) {
    float w = ImGui::GetContentRegionAvail().x, gap = S(10), cw = (w - gap * (cols - 1)) / cols;
    if (rowGap < 0) rowGap = S(8);
    float x0 = ImGui::GetCursorPosX();
    for (size_t i = 0; i < v.size(); ++i) {
        int c = (int)(i % cols);
        if (c) ImGui::SameLine(x0 + c * (cw + gap));
        else if (i) ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y + rowGap);
        Stat(std::get<0>(v[i]), std::get<1>(v[i]).c_str(), std::get<2>(v[i]));
    }
}
static ImVec4 HpColor(float pct) { return pct > 50 ? Pal::Green : pct > 25 ? Pal::Amber : Pal::Red; }
static void HpBar(float pct, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
    float shown = AnimFloat("hpbar", pct, 10.0f);
    float h = S(8), cy = p.y + std::max(height, h) * 0.5f;
    dl->AddRectFilled(ImVec2(p.x, cy - h * 0.5f), ImVec2(p.x + w, cy + h * 0.5f), U32(Pal::Line), h * 0.5f);
    float fw = w * std::min(1.0f, std::max(0.0f, shown / 100.0f));
    if (fw > 1) dl->AddRectFilled(ImVec2(p.x, cy - h * 0.5f), ImVec2(p.x + std::max(fw, h), cy + h * 0.5f), U32(HpColor(shown)), h * 0.5f);
    ImGui::Dummy(ImVec2(w, std::max(height, h)));
}
// Row of equally sized cards: call CardCol(i, n) before BeginCard; returns width.
static float ColWidth(int n) {
    float sp = ImGui::GetStyle().ItemSpacing.x;
    return (ImGui::GetContentRegionAvail().x - sp * (n - 1)) / n;
}
static void PageHeader(const char* title, const char* sub) {
    (void)sub;   // v8: no subtitle, less text on screen
    ImVec2 p = ImGui::GetCursorScreenPos(); float h = S(32);
    Ui::hdrPos = p; Ui::hdrW = ImGui::GetContentRegionAvail().x; Ui::hdrH = h;
    FitText(ImGui::GetWindowDrawList(), Ui::fTitle, ImVec2(p.x, p.y + (h - Ui::fTitle->FontSize) * 0.5f), Ui::hdrW * 0.6f, U32(Pal::Text), title, nullptr, 0.75f);
    ImGui::Dummy(ImVec2(S(10), h));
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(2));
}
// Things at the right end of the page title row (a status, a switch).
template <class F> static void HeaderRight(float w, F fn) {
    ImVec2 back = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(ImVec2(Ui::hdrPos.x + Ui::hdrW - w, Ui::hdrPos.y + (Ui::hdrH - ImGui::GetFrameHeight()) * 0.5f));
    ImGui::BeginGroup(); fn(); ImGui::EndGroup();
    ImGui::SetCursorScreenPos(back);
}
static void Notice(const char* text) {
    if (BeginCard("notice", nullptr)) {
        ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
        ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(text); ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    EndCard();
}
static bool StyledSliderInt(const char* label, int* v, int lo, int hi, const char* fmt = "%d") {
    ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
    ImGui::TextUnformatted(label); ImGui::PopStyleColor(); ImGui::PopFont();
    ImGui::SetNextItemWidth(-FLT_MIN);
    char id[80]; snprintf(id, sizeof id, "##%s", label);
    return ImGui::SliderInt(id, v, lo, hi, fmt);
}
static bool TextChips(const char* label, int* v, const char* const* names, int n, int first = 0);
static bool Chips(const char* label, int* v, int lo, int hi) {   // v8: a select, not a row of buttons
    static std::vector<std::string> names; static std::vector<const char*> ptr;
    names.clear(); ptr.clear();
    for (int i = lo; i <= hi; ++i) names.push_back(std::to_string(i));
    for (auto& n : names) ptr.push_back(n.c_str());
    return TextChips(label, v, ptr.data(), (int)ptr.size(), lo);
}
// Select box with the buttons' gradient face. Same as ImGui::BeginCombo.
static int g_testOpenSel = 0;   // harness: opens the Nth select drawn on a frame
static int g_testLvSel = -3;    // harness: opens the Training page on this level
static int g_testSelN = 0;
static bool BeginSel(const char* id, const char* preview, float w, ImGuiComboFlags fl = 0) {
    if (g_testOpenSel && ++g_testSelN == g_testOpenSel) ImGui::OpenPopup(ImHashStr("##ComboPopup", 0, ImGui::GetID(id)));
    ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + ImGui::GetFrameHeight());
    bool hov = ImGui::IsMouseHoveringRect(a, b) && ImGui::IsWindowHovered();
    FaceSecondary(ImGui::GetWindowDrawList(), a, b, S(7), hov ? 1.18f : 1.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0)); ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0, 0, 0, 0)); ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0)); ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);   // the arrow
    ImGui::SetNextItemWidth(w);
    ImGui::PushFont(Ui::fMed);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(6), S(6)));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(8));
    bool r = ImGui::BeginCombo(id, "", fl);
    ImGui::PopStyleVar(2);
    ImGui::PopFont();
    ImGui::PopStyleColor(7);
    // preview text, in the normal colour
    ImFont* f = Ui::fMed;
    FitText(ImGui::GetWindowDrawList(), f, ImVec2(a.x + S(9), a.y + (b.y - a.y - f->FontSize) * 0.5f), b.x - ImGui::GetFrameHeight() - a.x - S(11), U32(Pal::Text), preview);
    if (r) { ImGui::PushFont(Ui::fMed); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(8), S(4))); ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0, 0.5f)); }
    return r;
}
static void EndSel() { ImGui::PopStyleVar(2); ImGui::PopFont(); ImGui::EndCombo(); }
static float SelWidth(const char* const* names, int n) {
    float m = 0; for (int i = 0; i < n; ++i) m = std::max(m, Ui::fMed->CalcTextSizeA(Ui::fMed->FontSize, FLT_MAX, 0, names[i]).x);
    return m + S(18) + ImGui::GetFrameHeight();
}
// "Label [select]" on one line.
static void SelLabel(const char* label) {
    if (!label || !*label) return;
    ImGui::AlignTextToFramePadding(); ImGui::PushFont(Ui::fSmall); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
    ImGui::TextUnformatted(label, ImGui::FindRenderedTextEnd(label)); ImGui::PopStyleColor(); ImGui::PopFont(); ImGui::SameLine(0, S(6));
}
static bool TextChips(const char* label, int* v, const char* const* names, int n, int first) {
    SelLabel(label);
    ImGui::PushID(label ? label : "chips"); bool changed = false;
    float cw = std::min(ImGui::GetContentRegionAvail().x, SelWidth(names, n));
    char prev[48]; snprintf(prev, sizeof prev, "%s", (*v - first >= 0 && *v - first < n) ? names[*v - first] : "");
    if (BeginSel("##dd", prev, cw)) {
        for (int i = 0; i < n; ++i) {
            ImGui::PushID(i); char nm[48]; snprintf(nm, sizeof nm, "%s", names[i]);
            bool sel = *v == first + i;
            if (ImGui::Selectable(nm, sel)) { *v = first + i; changed = true; }
            if (sel) ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        EndSel();
    }
    ImGui::PopID();
    return changed;
}
static bool StyledSliderFloat(const char* label, float* v, float lo, float hi, const char* fmt) {
    ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
    ImGui::TextUnformatted(label); ImGui::PopStyleColor(); ImGui::PopFont();
    ImGui::SetNextItemWidth(-FLT_MIN);
    char id[80]; snprintf(id, sizeof id, "##%s", label);
    return ImGui::SliderFloat(id, v, lo, hi, fmt);
}

// ---------------------------------------------------------------- pages
// ---------------------------------------------------------------- chaos page
static bool ValueChips(const char* label, int* v, const int* opts, int n, const char* suffix) {
    SelLabel(label);
    ImGui::PushID(label); bool changed = false;
    char prev[48]; snprintf(prev, sizeof prev, "%d%s", *v, suffix);
    float m = 0; for (int i = 0; i < n; ++i) { char t[48]; snprintf(t, sizeof t, "%d%s", opts[i], suffix); m = std::max(m, Ui::fMed->CalcTextSizeA(Ui::fMed->FontSize, FLT_MAX, 0, t).x); }
    if (BeginSel("##dd", prev, std::min(ImGui::GetContentRegionAvail().x, m + S(18) + ImGui::GetFrameHeight()))) {
        for (int i = 0; i < n; ++i) {
            ImGui::PushID(i); char nm[48]; snprintf(nm, sizeof nm, "%d%s", opts[i], suffix);
            bool sel = *v == opts[i];
            if (ImGui::Selectable(nm, sel)) { *v = opts[i]; changed = true; }
            if (sel) ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        EndSel();
    }
    ImGui::PopID();
    return changed;
}
static bool g_chaosDirty = false;
static void ChaosCard(const char* id, const char* title, float w, bool* on, const char* desc, const std::function<void()>& body) {
    if (BeginCard(id, title, w, *on ? "ON" : nullptr, S(200))) {
        if (Toggle(desc, on)) g_chaosDirty = true;
        ImGui::Dummy(ImVec2(0, S(2)));
        ImGui::BeginDisabled(!*on);
        body();
        ImGui::EndDisabled();
    }
    EndCard();
}
static void PageChaos(const Snap& s) {
    if (s.activeGame < 0) { Notice("Start Tomb Raider II from the launcher to set up Chaos mode."); return; }
    ChaosInfo ci = ChaosState();
    if (!ci.supported) { Notice("Chaos mode works in Tomb Raider II for now. Tomb Raider I and III are coming next."); return; }
    ChaosCfg& c = g_chaos;
    bool inLevel = s.versionOk && !s.title && s.lara;
    const char* st = ci.active ? "ACTIVE" : c.armed ? "ARMED" : "OFF";
    Sec("cx", [&] {
    if (BeginCard("cx", "Chaos mode", 0, st)) {
        if (Toggle("Play the next New Game in Chaos mode", &c.armed,
                   "Starts when you choose New Game in the main menu, and lasts until you're back on the title screen."))
            g_chaosDirty = true;
        ImGui::Dummy(ImVec2(0, S(2)));
        if (ci.active) {
            if (Btn("Stop chaos", BtnSecondary)) ChaosStopNow();
            ImGui::SameLine(); ImGui::AlignTextToFramePadding();
            char b[96]; snprintf(b, sizeof b, "Running \xC2\xB7 Lara at %d%% speed \xC2\xB7 %d enemies summoned", ci.laraPct, ci.alive);
            Label(b, Pal::Gold);
        } else {
            ImGui::BeginDisabled(!inLevel);
            if (Btn("Start now in this level", BtnPrimary)) ChaosStartNow();
            ImGui::EndDisabled();
            ImGui::SameLine(); ImGui::AlignTextToFramePadding();
            Label(inLevel ? "Try your settings right away." : "Or start a level to try it right away.");
        }
    }
    EndCard();
    });
    static const int every[] = {10, 20, 30, 45, 60, 90};
    float w2 = ColWidth(2);
    Sec("c12", [&] {
    ChaosCard("c1", "Enemy ambush", w2, &c.spawnOn, "Summon a random enemy near Lara", [&] {
        if (ValueChips("Every", &c.spawnEvery, every, 6, "s")) g_chaosDirty = true;
        static const int mx[] = {2, 4, 6, 8, 10};
        if (ValueChips("At most alive at once", &c.spawnMax, mx, 5, "")) g_chaosDirty = true;
    });
    ImGui::SameLine();
    ChaosCard("c2", "Enemy speed", w2, &c.enemySpeedOn, "Every enemy moves faster or slower", [&] {
        static const int sp[] = {25, 50, 75, 150, 200, 300};
        if (ValueChips("Speed", &c.enemySpeed, sp, 6, "%")) g_chaosDirty = true;
        Hint("Below 100% they move in slow motion, above it they act extra times per frame.");
    });
    });
    Sec("c34", [&] {
    ChaosCard("c3", "Room warp", w2, &c.tpOn, "Teleport Lara somewhere in her room", [&] {
        if (ValueChips("Every", &c.tpEvery, every, 6, "s")) g_chaosDirty = true;
        Hint("Lands on a spot of the room she already walked on, facing a random way.");
    });
    ImGui::SameLine();
    ChaosCard("c4", "Speed roulette", w2, &c.laraSpeedOn, "Randomly change Lara's speed", [&] {
        if (ValueChips("Every", &c.laraEvery, every, 6, "s")) g_chaosDirty = true;
        Hint("Picks a new speed between 40% and 250% each time.");
    });
    });
    Sec("c56", [&] {
    ChaosCard("c5", "Moon gravity", w2, &c.moonOn, "Lara falls slower, jumps go further", [&] {
        static const int g[] = {25, 40, 50, 65, 80};
        if (ValueChips("Gravity", &c.moonPct, g, 5, "%")) g_chaosDirty = true;
        Hint("Falling still hurts: don't jump off anything you couldn't before.");
    });
    ImGui::SameLine();
    ChaosCard("c6", "Tough enemies", w2, &c.toughOn, "Change every enemy's health", [&] {
        static const int h[] = {50, 150, 200, 300, 500};
        if (ValueChips("Health", &c.toughPct, h, 5, "%")) g_chaosDirty = true;
        Hint("Applied when an enemy wakes up.");
    });
    });
    Sec("c7", [&] {
    ChaosCard("c7", "Random gifts", 0, &c.giftsOn, "Give Lara a random weapon, ammo or medipack", [&] {
        if (ValueChips("Every", &c.giftEvery, every, 6, "s")) g_chaosDirty = true;
    });
    });
    SecFlush();
}

static const char* kPages[] = {"Overview", "Lara", "Weapons", "Inventory", "Saves", "Spawn", "HUD", "Miscellaneous", "Settings", "Chaos", "Compare", "Training", "Triggers", "Learn", "Speedrun", "Map"};
static const char* kPageSub[] = {
    "Live run data, level select and finishing the level.",
    "Health and Lara's movement.",
    "Add weapons and ammunition to the inventory.",
    "Medipacks, flares and the items of this level.",
    "Practice save states, teleport bookmarks and your game saves.",
    "Spawn enemies next to Lara.",
    "What the in-game HUD shows while the menu is closed.",
    "Activity, files and controls.",
    "Interface preferences.",
    "Game modifiers for a wild run. Set them up, then start a New Game.",
    "Time two routes from the same save to the same finish line.",
    "Drill one Training Scenario from a save and track how consistent it is.",
    "Every trigger of this level: fire one, or jump onto it.",
    "Record a sequence once from a save, then watch it played back with your inputs.",
    "Run a level from its start against your saved ghosts.",
    "The level in 3D: items left, enemies and triggers.",
};
static bool NeedGame(const Snap& s) {
    if (s.activeGame < 0) { Notice(kIsTR456 ? "Start Tomb Raider IV or V from the launcher to use this page." : "Start Tomb Raider I, II or III from the launcher to use this page."); return false; }
    if (!s.versionOk) { Notice("Unsupported game version. The game was probably updated, so the mod needs new addresses."); return false; }
    return true;
}
static bool NeedLevel(const Snap& s) {
    if (!NeedGame(s)) return false;
    if (s.title || !s.lara) { Notice("Start or load a level to use this page."); return false; }
    return true;
}

// ---------------------------------------------------------------- compare page
static bool g_dummyTrue = true;
static void FmtSec(char* b, size_t n, uint32_t ticks) { snprintf(b, n, "%u.%02us", ticks / 30, (ticks % 30) * 100 / 30); }
// Shared "start save + finish line" setup (Compare and Trainer).
static void AttemptSetup(const Snap& s, CompareCfg& c, int idBase, void (*onChange)()) {
    bool inLevel = !s.title && s.lara;
    bool found = false; for (auto& p : g_practice) if (p.name == c.saveName) found = true;
    if (!found && !g_practice.empty()) {
        c.saveName = g_practice.back().name; c.savePath.clear();
        for (auto& p : g_practice) if (p.level == s.level) c.saveName = p.name;
    }
    ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
    ImGui::TextUnformatted("Start save"); ImGui::PopStyleColor(); ImGui::PopFont();
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (g_practice.empty()) Hint("Save a practice state first (Gameplay page).");
    else {
        ImGui::PushFont(Ui::fMed);
        char cur[200]; snprintf(cur, sizeof cur, "%s", c.saveName.c_str());
        for (auto& p : g_practice) if (p.name == c.saveName) snprintf(cur, sizeof cur, "%s  \xC2\xB7  %s", p.name.c_str(), LevelName(p.level));
        ImGui::PushID(idBase);
        if (BeginSel("##save", cur, ImGui::GetContentRegionAvail().x)) {
            for (int i = 0; i < (int)g_practice.size(); ++i) {
                auto& p = g_practice[i]; ImGui::PushID(i);
                char l[200]; snprintf(l, sizeof l, "%s  \xC2\xB7  %s", p.name.c_str(), LevelName(p.level));
                if (ImGui::Selectable(l, p.name == c.saveName)) { if (c.saveName != p.name) onChange(); c.saveName = p.name; c.savePath.clear(); }
                ImGui::PopID();
            }
            EndSel();
        }
        ImGui::PopID();
        ImGui::PopFont();
    }
    ImGui::Dummy(ImVec2(0, S(2)));
    ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
    ImGui::TextUnformatted(idBase ? "Success when Lara..." : "Finish line"); ImGui::PopStyleColor(); ImGui::PopFont();
    float w3 = ColWidth(3);
    if (s.tr6 && c.goal != 0 && c.goal != 1 && c.goal != 3) c.goal = 0;   // TR6: trigger, spot or pickup
    if (c.goal > 4) c.goal = 0;
    for (int g = 0, k = 0; g < 5; ++g) {
        if (s.tr6 && g != 0 && g != 1 && g != 3) continue;
        if (k++ % 3) ImGui::SameLine();
        ImGui::PushID(idBase + 300 + g);
        if (Btn(CompareGoalName(g), c.goal == g ? BtnPrimary : BtnSecondary, ImVec2(w3, 0), true)) { if (c.goal != g) { onChange(); if (s.tr6) c.captured = false; } c.goal = g; }
        ImGui::PopID();
    }
    if (s.tr6 && c.goal == 1) { ImGui::PushID(idBase + 520); StyledSliderInt("Spot size", &g_tr6SpotR, 100, 1500, "%d"); ImGui::PopID(); }
    char d[160] = "";
    if (c.goal <= 2) {
        if (!c.captured) snprintf(d, sizeof d, s.tr6 && c.goal == 0 ? "Stand inside the trigger and press \"Set finish here\"." : "Stand at the finish line and press \"Set finish here\".");
        else if (s.tr6 && c.goal == 0) snprintf(d, sizeof d, "Done when Lara enters trigger #%d (it shows on the trigger map).", c.room);
        else if (s.tr6 && c.goal == 1) snprintf(d, sizeof d, "Done when Lara gets within %d units of this spot.", g_tr6SpotR);
        else if (c.goal == 0) snprintf(d, sizeof d, "Done when Lara enters room %d.", c.room);
        else if (c.goal == 1) snprintf(d, sizeof d, "Done when Lara steps on this sector (room %d). Put it on a trigger to time the trigger.", c.room);
        else snprintf(d, sizeof d, "Done when Lara starts animation %d.", c.anim);
        ImGui::BeginDisabled(!inLevel);
        ImGui::PushID(idBase + 500);
        if (Btn("Set finish here", BtnSecondary, ImVec2(0, 0), true)) { if (CompareCapture(c)) onChange(); }
        ImGui::PopID();
        ImGui::EndDisabled();
        ImGui::SameLine(); ImGui::AlignTextToFramePadding();
    } else snprintf(d, sizeof d, "%s", c.goal == 3 ? "Done on the first item picked up after the start." :
                                     "Done on the first enemy killed after the start.");
    Label(d, Pal::Text2);
}
static void GhostCard() {
    if (BeginCard("ghost", "Ghost replay", 0, g_ghost.on ? "ON" : nullptr)) {
        Toggle("Show a ghost of Lara during attempts", &g_ghost.on, "A grey, see-through Lara replays a recorded attempt in the 3D view, with her path ahead.");
        ImGui::BeginDisabled(!g_ghost.on);
        static const char* src[] = {"Best Route A", "Best Route B", "Best overall"};
        if (g_ghost.source > 2) g_ghost.source = 2;
        ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
        ImGui::TextUnformatted("Ghost replays"); ImGui::PopStyleColor(); ImGui::PopFont();
        float w3 = ColWidth(3);
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine();
            ImGui::PushID(600 + i);
            if (Btn(src[i], g_ghost.source == i ? BtnPrimary : BtnSecondary, ImVec2(w3, 0), true)) g_ghost.source = i;
            ImGui::PopID();
        }
        ImGui::EndDisabled();
    }
    EndCard();
}
// Compare setup wizard: 1 = waiting for the start save, 2 = pick a finish line,
// 3 = waiting for ENTER at the finish line (menu closed).
namespace CmpWiz { static int step = 0, mode = 0; static uint64_t base = 0; static bool freecam = false; }   // step 5 = picking the finish tile in free camera   // mode 0 Compare, 1 Training
static int g_trickCur = -1;   // saved trick being trained, -1 = none
static bool CmpWizWaiting() { return CmpWiz::step == 1 || CmpWiz::step == 3 || CmpWiz::step == 5; }
static std::vector<uint8_t> g_pendThumb; static int g_pendThumbW = 0, g_pendThumbH = 0;   // the unsaved trick's preview
static bool SetupUiActive();
static void CmpWizStart(int mode = 0) {
    CmpWiz::base = 0; for (auto& p : g_practice) CmpWiz::base = std::max<uint64_t>(CmpWiz::base, p.written);
    CmpWiz::step = 1; CmpWiz::mode = mode;
    CompareCfg& c = ModeCfg(mode); c.saveName.clear(); c.savePath.clear(); c.captured = false;
    if (mode == 0) { g_cmp.on = false; CompareClear(); } else { g_trickCur = -1; TrainerClear(); g_pendThumb.clear(); }
}
static void ReloadStartAndMenu(int mode, const std::string& what);
static int g_startOnClose = 0;   // 1 = Compare Route A, 2 = Training: starts once the menu is closed and nothing loads
static void DialogFact(const char* k, const std::string& v);
static bool g_scenPopup = false;      // v8: "Save Training Scenario" window (fail conditions + name)
static bool g_scenFreecam = false;    // the finish was picked in free camera: Cancel goes back there
static char g_scenName[64] = "";
static void CmpWizDone(const char* what) {
    int was = CmpWiz::step;
    CmpWiz::step = 0;
    if (CmpWiz::mode == 1) {   // v8: name it and pick the fail conditions first, in a window
        g_scenFreecam = was == 5; g_trickCur = -1; g_scenName[0] = 0; g_scenPopup = true;
        Ui::page = 11; OpenMenu();
        StatusCmp(std::string(what) + " Name the scenario and choose what counts as a fail.");
        return;
    }
    g_cmp.on = true; CompareClear(); g_cmp.route = 0;   // v8.1: Route A starts right away, no menu
    if (g_menuOpen) CloseMenu();
    g_startOnClose = 1; StatusCmp(std::string(what) + " Route A starts.");
}
// Every frame: pick up the next practice save as the start save.
static void CmpWizTick() {
    if (CmpWiz::step != 1) return;
    const PracticeSave* n = nullptr;
    for (auto& p : g_practice) if (p.written > CmpWiz::base && (!n || p.written > n->written)) n = &p;
    if (!n) return;
    ModeCfg(CmpWiz::mode).saveName = n->name; ModeCfg(CmpWiz::mode).savePath.clear(); CmpWiz::step = 2;
    if (CmpWiz::freecam) {
        CmpWiz::freecam = false;
        if (FreecamStart()) { CmpWiz::step = 5; StatusCmp("Select the finish line."); return; }
        Status(CmpWiz::mode ? "Free camera unavailable here: open the menu and pick what counts as a success." : "Free camera unavailable here: open the menu and pick a finish line.");
        return;
    }
    Status("Start save set: " + n->name + (CmpWiz::mode ? ". Open the menu and pick what counts as a success." : ". Open the menu and pick a finish line."));
}
// ENTER in game (menu closed) while the wizard waits for the finish line.
static void CmpWizEnter() {
    if (CmpWiz::step != 3) return;
    if (CompareCapture(ModeCfg(CmpWiz::mode))) CmpWizDone(CmpWiz::mode ? "Success spot set." : "Finish line set.");
    else Status("Couldn't read Lara's position: be in the level and press ENTER again.");
}
// "Tiger" / "Small medipack" for a finish picked on an enemy or an item.
static const char* TargetName(const CompareCfg& c) {
    if (c.goal == 6) { const char* n = EnemyName(c.anim); return n ? n : "enemy"; }
    return PickupName(c.anim);
}
static void FinishText(const Snap& s, const CompareCfg& c, char* d, size_t n) {
    if (c.goal == 6) { snprintf(d, n, "Done when this %s is dead.", TargetName(c)); return; }
    if (c.goal == 7) { snprintf(d, n, "Done when this %s is picked up.", TargetName(c)); return; }
    if (c.goal <= 2) {
        if (!c.captured) snprintf(d, n, "Not set yet.");
        else if (s.tr6 && c.goal == 0) snprintf(d, n, "Done when Lara enters trigger #%d (it shows on the trigger map).", c.room);
        else if (s.tr6 && c.goal == 1) snprintf(d, n, "Done when Lara gets within %d units of this spot.", g_tr6SpotR);
        else if (c.goal == 0) snprintf(d, n, "Done when Lara enters room %d.", c.room);
        else if (c.goal == 1 && c.sy != kNoY) snprintf(d, n, "Done when Lara steps on the tile picked in the free camera.");
        else if (c.goal == 1) snprintf(d, n, "Done when Lara steps on this sector (room %d).", c.room);
        else snprintf(d, n, "Done when Lara starts animation %d.", c.anim);
    } else snprintf(d, n, "%s", c.goal == 3 ? "Done on the first item picked up after the start." : "Done on the first enemy killed after the start.");
}
static void WizStep(int n, const char* text, bool active, bool done) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(); float r = S(11);
    ImVec2 c(p.x + r, p.y + r);
    if (done) dl->AddCircleFilled(c, r, U32(Pal::GoldLo), 24);
    else if (active) dl->AddCircleFilled(c, r, U32(Pal::Gold), 24);
    else dl->AddCircle(c, r, U32(Pal::Dim), 24, S(1.2f));
    char t[4]; snprintf(t, sizeof t, "%d", n);
    ImVec2 ts = Ui::fSmallB->CalcTextSizeA(Ui::fSmallB->FontSize, FLT_MAX, 0, t);
    dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), active || done ? IM_COL32(20, 18, 14, 255) : U32(Pal::Dim), t);
    ImGui::Dummy(ImVec2(r * 2, r * 2)); ImGui::SameLine(0, S(10));
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + r - ImGui::GetTextLineHeight() * 0.5f);
    ImGui::PushFont(active ? Ui::fSemi : Ui::fMed);
    ImGui::PushStyleColor(ImGuiCol_Text, active ? Pal::Text : done ? Pal::Text2 : Pal::Dim);
    ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(text); ImGui::PopTextWrapPos();
    ImGui::PopStyleColor(); ImGui::PopFont();
}
static void WizardBody(const Snap& s, CompareCfg& c, int step) {
    bool inLevel = !s.title && s.lara; bool tr = CmpWiz::mode == 1;
    if (step == 5) {
        WizStep(1, ("Start save: " + c.saveName).c_str(), false, true);
        ImGui::Dummy(ImVec2(0, S(2)));
        WizStep(2, "Close the menu and pick the finish in the free camera: hold right click and left click a tile, an enemy or an item, then ENTER.", true, false);
        ImGui::Dummy(ImVec2(0, S(4)));
        if (Btn("Cancel", BtnGhost, ImVec2(0, 0), true)) { FreecamStop(); CmpWiz::step = 0; Status(tr ? "Training setup cancelled." : "Compare setup cancelled."); }
        return;
    }
            char t[200];
            snprintf(t, sizeof t, tr ? "Place a save state where the scenario starts: close the menu and press %s, or use the button below." : "Place a save state where both routes start: close the menu and press %s, or use the button below.",
                     Keys::vk[Keys::Save] ? KeyName(Keys::vk[Keys::Save]).c_str() : "the save key");
            WizStep(1, step == 1 ? t : ("Start save: " + c.saveName).c_str(), step == 1, step > 1);
            if (step == 1) {
                ImGui::Indent(S(32));
                ImGui::BeginDisabled(!inLevel || PracticeBusy());
                if (Btn("Save state here", BtnPrimary, ImVec2(0, 0), true)) StartCapture(LevelName(s.level));
                ImGui::EndDisabled();
                if (!inLevel) { ImGui::SameLine(); ImGui::AlignTextToFramePadding(); Label("Go into a level first."); }
                ImGui::Unindent(S(32));
            }
            ImGui::Dummy(ImVec2(0, S(2)));
            WizStep(2, step == 3 ? (std::string(tr ? "Success when Lara: " : "Finish line: ") + CompareGoalName(c.goal)).c_str() : tr ? "Choose what counts as a success." : "Choose the type of finish line.", step == 2, step > 2);
            if (step == 2) {
                ImGui::Indent(S(32));
                float w3 = ColWidth(3); int k = 0;
                for (int g = 0; g < 5; ++g) {
                    if (s.tr6 && g != 0 && g != 1 && g != 3) continue;
                    if (k++ % 3) ImGui::SameLine();
                    ImGui::PushID(700 + g + tr * 50);
                    if (Btn(CompareGoalName(g), BtnSecondary, ImVec2(w3, 0), true)) {
                        c.goal = g; c.captured = false;
                        if (g <= 2) CmpWiz::step = 3;
                        else CmpWizDone(g == 3 ? (tr ? "Success: picking up the next item." : "Finish line: the next item picked up.") : (tr ? "Success: killing the next enemy." : "Finish line: the next enemy killed."));
                    }
                    ImGui::PopID();
                }
                Hint("Room, spot and animation: you press ENTER at the finish. Item and enemy: the next one picked up or killed after the start ends the run.");
                ImGui::Unindent(S(32));
            }
            ImGui::Dummy(ImVec2(0, S(2)));
            const char* what = c.goal == 0 ? (s.tr6 ? "inside the finish trigger" : "in the finish room") : c.goal == 1 ? "on the finish spot" : "while she does the finish animation";
            if (step == 3) snprintf(t, sizeof t, "Close the menu, bring Lara %s and press ENTER.", what);
            else snprintf(t, sizeof t, tr ? "Set the success point: ENTER there for a room, spot or animation, or the next item / enemy." : "Set the finish: ENTER at the finish for a room, spot or animation, or the next item / enemy.");
            WizStep(3, t, step == 3, false);
            if (step == 3) {
                ImGui::Indent(S(32));
                if (s.tr6 && c.goal == 1) { ImGui::PushID(720); StyledSliderInt("Spot size", &g_tr6SpotR, 100, 1500, "%d"); ImGui::PopID(); }
                ImGui::BeginDisabled(!inLevel);
                if (Btn("Set finish here", BtnSecondary, ImVec2(0, 0), true)) { if (CompareCapture(c)) CmpWizDone(tr ? "Success spot set." : "Finish line set."); }
                ImGui::EndDisabled();
                ImGui::SameLine(); ImGui::AlignTextToFramePadding(); Label("Same as ENTER, from where Lara is now.");
                ImGui::Unindent(S(32));
            }
            ImGui::Dummy(ImVec2(0, S(4)));
            if (Btn("Cancel", BtnGhost, ImVec2(0, 0), true)) { CmpWiz::step = 0; Status(tr ? "Training setup cancelled." : "Compare setup cancelled."); }
}
static void FlySetup(const Snap& s, int mode);
static void PageCompare(const Snap& s) {
    if (!NeedGame(s)) return;
    if (!PracticeAvailable()) { Notice("Practice saves are unavailable for this game version."); return; }
    CompareCfg& c = g_cmp;
    CompareInfo ci = CompareState();
    bool cmpRun = ci.running && ci.mode == 0;
    if (c.goal > 7 || c.goal == 5) c.goal = 0;
    bool ready = !c.saveName.empty() && (c.goal > 2 || c.captured);
    bool found = false; for (auto& p : g_practice) if (p.name == c.saveName) found = true;
    if (!found) ready = false;
    int step = CmpWiz::mode == 0 ? CmpWiz::step : 0;
    Sec("cmp", [&] {
    if (step == 0 && ready) return;   // v8.1: while comparing, only the Comparison card shows
    if (BeginCard("cmp", "Compare 2 routes", 0, step ? "SETTING UP" : nullptr)) {
        if (step == 0) {
            Hint("Time two routes from the same start to the same finish line, and see which one is faster.");
            ImGui::Dummy(ImVec2(0, S(2)));
            if (Btn("Compare 2 routes", BtnPrimary, ImVec2(0, S(38)))) FlySetup(s, 0);
        } else WizardBody(s, c, step);
    }
    EndCard();
    });
    if (step || !ready) { SecFlush(); return; }
    // ---- v8.1: one Comparison card: the routes with their times and Run buttons, the ghost, End Comparison
    auto& runs = CompareRuns();
    uint32_t best[2] = {0, 0}, last[2] = {0, 0}; double sum[2] = {0, 0}; int cnt[2] = {0, 0};
    for (auto& r : runs) { if (!cnt[r.route] || r.ticks < best[r.route]) best[r.route] = r.ticks; sum[r.route] += r.ticks; cnt[r.route]++; last[r.route] = r.ticks; }
    Sec("res", [&] {
    char right[32]; snprintf(right, sizeof right, "%d attempt%s", (int)runs.size(), runs.size() == 1 ? "" : "s");
    if (BeginCard("res", "Comparison", 0, cmpRun ? "Timing" : ci.pending ? "Loading" : right)) {
        {   // start and finish, one line each
            char d[160]; const char* lv = ""; for (auto& p : g_practice) if (p.name == c.saveName) lv = LevelName(p.level);
            FinishText(s, c, d, sizeof d);
            DialogFact("Start", c.saveName + (*lv ? std::string("  \xC2\xB7  ") + lv : std::string()));
            DialogFact("Finish", std::string(CompareGoalName(c.goal)) + "  \xC2\xB7  " + d);
        }
        ImGui::Dummy(ImVec2(0, S(2)));
        {   // who wins
            char v[160]; ImVec4 vc = Pal::Gold;
            if (cnt[0] && cnt[1]) {
                int diff = (int)best[1] - (int)best[0];
                if (diff == 0) snprintf(v, sizeof v, "Both routes tie on their best time");
                else snprintf(v, sizeof v, "Route %s is faster by %.2fs (%d frames)", diff > 0 ? "A" : "B", abs(diff) / 30.0, abs(diff));
            } else { snprintf(v, sizeof v, "Run each route at least once to compare them"); vc = Pal::Text2; }
            ImGui::PushFont(Ui::fSemi); ImGui::PushStyleColor(ImGuiCol_Text, vc); ImGui::TextUnformatted(v); ImGui::PopStyleColor(); ImGui::PopFont();
        }
        int winner = cnt[0] && cnt[1] && best[0] != best[1] ? (best[0] < best[1] ? 0 : 1) : -1;
        float gap = S(10), cw = (ImGui::GetContentRegionAvail().x - gap) * 0.5f, ph = S(232);
        for (int r = 0; r < 2; ++r) {   // a panel per route
            if (r) ImGui::SameLine(0, gap);
            ImGui::PushID(700 + r);
            bool sel = c.route == r, running = cmpRun && ci.runRoute == r;
            ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(p, ImVec2(p.x + cw, p.y + ph), U32(Pal::Card2), S(10));
            dl->AddRect(p, ImVec2(p.x + cw, p.y + ph), running ? U32(Pal::Gold, 0.8f) : sel ? U32(Pal::Gold, 0.35f) : U32(Pal::Line), S(10), 0, S(1));
            ImGui::BeginGroup();
            ImGui::SetCursorScreenPos(ImVec2(p.x + S(12), p.y + S(10)));
            ImGui::BeginGroup();
            char h[32]; snprintf(h, sizeof h, "Route %s", r ? "B" : "A");
            ImGui::PushFont(Ui::fHead); ImGui::TextUnformatted(h); ImGui::PopFont();
            ImGui::SameLine(0, S(8));
            if (winner == r) Pill("Faster", Pal::Green);
            else if (running) Pill("Running", Pal::Gold);
            else ImGui::Dummy(ImVec2(0, ImGui::GetFrameHeight()));
            char b1[32], b2[32], b3[32];
            if (cnt[r]) { FmtSec(b1, sizeof b1, best[r]); FmtSec(b2, sizeof b2, (uint32_t)(sum[r] / cnt[r] + 0.5)); FmtSec(b3, sizeof b3, last[r]); }
            else { snprintf(b1, sizeof b1, "-"); snprintf(b2, sizeof b2, "-"); snprintf(b3, sizeof b3, "-"); }
            if (running) { FmtSec(b3, sizeof b3, ci.elapsed); }
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(10), S(6)));
            ImGui::BeginChild("##st", ImVec2(cw - S(24), S(100)), 0, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
            StatGrid(2, {{"Best", b1, Pal::Gold}, {running ? "Now" : "Last", b3, running ? Pal::Gold : Pal::Text}, {"Average", b2, Pal::Text}, {"Attempts", std::to_string(cnt[r]), Pal::Text}});
            ImGui::EndChild();
            ImGui::PopStyleVar();
            {   // the last few times, newest first
                std::string ls; int shown = 0;
                for (int i = (int)runs.size() - 1; i >= 0 && shown < 4; --i) {
                    if (runs[i].route != r) continue;
                    char tt[32]; FmtSec(tt, sizeof tt, runs[i].ticks);
                    if (shown++) ls += "   ";
                    ls += tt;
                }
                ImVec2 lp = ImGui::GetCursorScreenPos();
                FitText(dl, Ui::fSmall, lp, cw - S(24), U32(Pal::Text2), ls.empty() ? "No attempt yet" : ls.c_str());
                ImGui::Dummy(ImVec2(cw - S(24), Ui::fSmall->FontSize + S(4)));
            }
            ImGui::BeginDisabled(PracticeBusy());
            char sb[32]; snprintf(sb, sizeof sb, cnt[r] ? "Run Route %s again" : "Run Route %s", r ? "B" : "A");
            if (Btn(sb, sel ? BtnPrimary : BtnSecondary, ImVec2(cw - S(24), S(36)))) { c.route = r; c.on = true; CompareStart(); CloseMenu(); }
            ImGui::EndDisabled();
            ImGui::EndGroup();
            ImGui::EndGroup();
            ImGui::SetCursorScreenPos(ImVec2(p.x, p.y)); ImGui::Dummy(ImVec2(cw, ph));
            ImGui::PopID();
        }
        ImGui::Dummy(ImVec2(0, S(2)));
        {   // keys in game
            std::string lk = KeyName(Keys::vk[Keys::Load]), sk = KeyName(Keys::vk[Keys::Swap]);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(9), (S(22) - Ui::fSmall->FontSize) * 0.5f));
            KeyHint(lk.c_str(), "restart"); ImGui::SameLine(0, S(12));
            KeyHint(sk.c_str(), "switch route"); ImGui::SameLine(0, S(12));
            KeyHint("ENTER", "pause the comparison");
            ImGui::PopStyleVar();
        }
        ImGui::Dummy(ImVec2(0, S(2)));
        Toggle("Compare keys in game", &c.on);
        Toggle("Timer at the top of the screen", &Ui::cmpBar);
        if (!s.tr6) {   // the ghost
            Toggle("Ghost of Lara during attempts", &g_ghost.on);
            if (g_ghost.on) {
                static const char* const src[] = {"Best Route A", "Best Route B", "Best overall"};
                if (g_ghost.source > 2) g_ghost.source = 2;
                TextChips("Ghost replays", &g_ghost.source, src, 3);
            }
        }
        ImGui::Dummy(ImVec2(0, S(6)));
        ImGui::BeginDisabled(runs.empty());
        if (Btn("Clear results", BtnSecondary)) CompareClear();
        ImGui::EndDisabled();
        ImGui::SameLine(0, S(8));
        {   // End Comparison, at the right
            float ew = BtnWidth("End Comparison");
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - ew));
            if (Btn("End Comparison", BtnDanger)) {
                if (cmpRun || ci.pending) CompareLeave();
                c.on = false; c.saveName.clear(); c.savePath.clear(); c.captured = false; CompareClear();
                StatusCmp("Comparison ended.");
            }
        }
    }
    EndCard();
    });
    SecFlush();
}
// ---------------------------------------------------------------- saved tricks
// A trick = start save + success condition, kept with its lifetime clear rate.
struct Trick { int game = 0; std::string name, folder, pack; CompareCfg cfg; int ok = 0, n = 0, best = 0, streak = 0; uint32_t fast = 0;
               bool failDmg = false; int timeLimit = 0, level = -1, scheme = -1; };
static void WriteThumb(const std::string& path, const std::vector<uint8_t>& rgb, int w, int h);
struct Snap; static int LevelGrid(const Snap& s, const std::map<int, int>& per, const char* one, const char* many);
// "Level - " at the front of names from before v6.6: the level shows on its own now
static std::string StripLevel(const std::string& name, int level) {
    if (level < 0) return name;
    std::string ln = LevelName(level);
    for (const char* sep : {" - ", " "})
        if (name.size() > ln.size() + strlen(sep) && name.compare(0, ln.size(), ln) == 0 && name.compare(ln.size(), strlen(sep), sep) == 0) {
            std::string r = name.substr(ln.size() + strlen(sep)); if (!r.empty() && r[0] >= 'a' && r[0] <= 'z') r[0] -= 32; return r;
        }
    return name;
}
// "Level - XXXX - Tank Controls" (the controls only once known)
static std::string TrickTitle(const Trick& t) {
    std::string r = std::string(t.level >= 0 ? LevelName(t.level) : "Unknown level") + " - " + t.name;
    if (t.scheme >= 0) r += std::string(" - ") + (t.scheme ? "Modern" : "Tank") + " Controls";
    return r;
}   // its own fail rules (v6.5), level of its start save
static std::vector<Trick> g_tricks;
static size_t g_trnSeen = 0;
static bool g_practicing = false;   // a trick practice session is going: box at the top, ENTER ends it
static bool PracticingTrick() { return g_practicing; }
static void StopPracticing() { TrainerStop(); g_practicing = false; StatusCmp("Stopped practicing the scenario."); }
// After ENTER confirms a finish (Compare / Training): reload the start save, open the menu on that
// page, and start the attempt when the menu closes.
static void ReloadStartAndMenu(int mode, const std::string& what) {
    CompareCfg& c = ModeCfg(mode);
    std::string path = c.savePath;
    if (path.empty() || !FileThere(path)) { path.clear(); for (auto& p : g_practice) if (p.name == c.saveName) path = p.path; }
    if (!path.empty()) SetupLoadPath(path, c.saveName);
    Ui::page = mode ? 11 : 10; OpenMenu();
    g_startOnClose = mode ? 2 : 1;
    Status(what + (mode ? std::string(" Close the menu to start training.") : std::string(" Close the menu to start Route A.")));
}
static void TickStartOnClose() {
    if (!g_startOnClose || g_menuOpen || PracticeBusy()) return;
    int m = g_startOnClose; g_startOnClose = 0;
    if (CmpWiz::step || FreecamOn()) return;                      // something else was started meanwhile
    if (m == 2) { if (g_practicing) return; g_trnSeen = TrainerRuns().size(); TrainerStart(); g_practicing = true; }
    else { if (!g_cmp.on || CompareState().running || CompareLoading()) return; CompareStart(); }
}
// v6.0: one folder per trick in <data>\Tricks: trick.txt (one line) + start.<ext> (its own start save),
// so a trick folder can be shared and dropped into someone else's Tricks folder.
static std::string TrickLine(const Trick& t) {
    char b[700];
    snprintf(b, sizeof b, "%d|%s|%s|%d|%d|%d|%d|%d|%d|%d|%d|%u|%d|%d|%d|%d|%d\n", t.game, t.name.c_str(), t.cfg.saveName.c_str(), t.cfg.goal, t.cfg.room,
             t.cfg.sx, t.cfg.sz, t.cfg.anim, t.ok, t.n, t.best, t.fast, t.cfg.sy, t.failDmg ? 1 : 0, t.timeLimit, t.level, t.scheme);
    return b;
}
static bool ParseTrick(const char* line, Trick& t) {
    std::vector<std::string> v; std::string cur;
    for (const char* c = line; *c && *c != '\n' && *c != '\r'; ++c) { if (*c == '|') { v.push_back(cur); cur.clear(); } else cur += *c; }
    v.push_back(cur);
    if (v.size() < 12) return false;
    t.game = atoi(v[0].c_str()); t.name = v[1]; t.cfg.saveName = v[2]; t.cfg.goal = atoi(v[3].c_str());
    t.cfg.room = atoi(v[4].c_str()); t.cfg.sx = atoi(v[5].c_str()); t.cfg.sz = atoi(v[6].c_str()); t.cfg.anim = atoi(v[7].c_str());
    t.cfg.captured = true; t.ok = atoi(v[8].c_str()); t.n = atoi(v[9].c_str()); t.best = atoi(v[10].c_str()); t.fast = (uint32_t)strtoul(v[11].c_str(), nullptr, 10);
    if (v.size() >= 13) t.cfg.sy = atoi(v[12].c_str());
    if (v.size() >= 15) { t.failDmg = atoi(v[13].c_str()) != 0; t.timeLimit = std::min(180, std::max(0, atoi(v[14].c_str()))); }
    else { t.failDmg = g_trnOpt.failOnDamage; t.timeLimit = g_trnOpt.timeLimit; }   // older tricks: the page's old settings
    if (v.size() >= 16) t.level = atoi(v[15].c_str());
    if (v.size() >= 17) t.scheme = atoi(v[16].c_str());
    t.name = StripLevel(t.name, t.level);
    return !(t.cfg.goal < 0 || t.cfg.goal > 7 || t.cfg.goal == 5);
}
// The level of a trick's start save (kept in the trick once known).
static int TrickLevel(Trick& t) {
    if (t.level >= 0) return t.level;
    for (auto& p : g_practice) if (p.name == t.cfg.saveName && p.level >= 0) t.level = p.level;
    std::vector<uint8_t> b;
    if (t.level < 0 && !t.cfg.savePath.empty() && t.game == g_gameIdx && ReadBlobFile(t.cfg.savePath, b)) t.level = BlobLevel(b.data());
    if (t.level >= 0) t.name = StripLevel(t.name, t.level);
    return t.level;
}
static std::string PracticePath(const std::string& name) { for (auto& p : g_practice) if (p.name == name) return p.path; return ""; }
static std::string ExtOf(const std::string& p) { size_t d = p.rfind('.'); return d == std::string::npos ? std::string() : p.substr(d); }
// Gives a trick its folder and its own copy of the start save (when it doesn't have them yet).
static void TrickFolder(Trick& t) {
    if (t.folder.empty()) t.folder = NewFolder(CacheDir("Tricks"), t.name);
    if (t.pack.empty()) t.pack = NewPackPath(GameFolder(DataDir() + kTrainDir + "\\", t.game), TrickTitle(t), ".ttrick");   // v8.2: My Training Scenarios\TRn
    if (t.cfg.savePath.empty() || !FileThere(t.cfg.savePath)) {
        std::string src = PracticePath(t.cfg.saveName);
        if (!src.empty()) { std::string dst = t.folder + "start" + ExtOf(src); if (CopyTo(src, dst)) t.cfg.savePath = dst; }
    }
}
static void SaveTrick(Trick& t) {
    TrickFolder(t);
    FILE* f = fopen((t.folder + "trick.txt").c_str(), "w"); if (!f) return;
    std::string l = TrickLine(t); fputs(l.c_str(), f); fclose(f);
    PackFolder(t.folder, t.pack);   // the shareable file: Tricks\<name>.ttrick
}
static void SaveTricks() { for (auto& t : g_tricks) SaveTrick(t); }
static void LoadTricks() {
    g_tricks.clear();
    std::string old = ModDir() + "trr_tricks.txt";
    if (FILE* f = fopen(old.c_str(), "r")) {   // tricks from before v6.0: give each one its folder
        char line[700]; int n = 0;
        while (fgets(line, sizeof line, f)) { Trick t; if (ParseTrick(line, t)) { SaveTrick(t); ++n; } }
        fclose(f); MoveTo(old, old + ".old");
        Log("Moved %d tricks into %sTricks", n, DataDir().c_str());
    }
    std::string root = DataDir() + kTrainDir + "\\";
    for (auto& d : ListDirs(root)) {   // v6.0 trick folders: one file each now
        if (d == "TR1" || d == "TR2" || d == "TR3" || d == "TR4" || d == "TR5" || d == "TR6") continue;
        std::string dir = root + d + "\\";
        if (!FileThere(dir + "trick.txt")) continue;
        std::string pk = NewPackPath(root, d, ".ttrick");
        if (PackFolder(dir, pk)) { DeleteFolder(dir); Log("Packed trick folder %s into %s", d.c_str(), pk.c_str()); }
    }
    ClearCache("Tricks");
    // v8.2: the root (older files, moved into their game's folder) then TR1, TR2, TR3
    std::vector<std::string> dirs = {root}; for (int g = 0; g < 3; ++g) dirs.push_back(GameFolder(root, g));
    std::set<std::string> moved;   // already loaded from the root: not twice
    for (size_t di = 0; di < dirs.size(); ++di)
    for (auto& fn : ListFiles(dirs[di], "*.ttrick")) {
        if (moved.count(dirs[di] + fn)) continue;
        std::string dir = NewFolder(CacheDir("Tricks"), StemOf(fn)); char line[700] = {};
        if (!UnpackFile(dirs[di] + fn, dir)) { Log("Couldn't read trick file %s", fn.c_str()); DeleteFolder(dir); continue; }
        FILE* f = fopen((dir + "trick.txt").c_str(), "r"); if (!f) { DeleteFolder(dir); continue; }
        bool ok = fgets(line, sizeof line, f) != nullptr; fclose(f);
        Trick t; if (!ok || !ParseTrick(line, t)) { DeleteFolder(dir); continue; }
        t.folder = dir; t.pack = dirs[di] + fn; t.cfg.savePath = FindStart(dir, "start");
        if (di == 0) {   // an older file in the root: into its game's folder
            std::string to = NewPackPath(GameFolder(root, t.game), StemOf(fn), ".ttrick");
            if (MoveFileA(t.pack.c_str(), to.c_str())) { t.pack = to; moved.insert(to); }
        }
        g_tricks.push_back(t);
    }
}
static std::string CleanName(const char* n) { std::string r; for (const char* c = n; *c; ++c) if (*c != '|' && *c != '\n' && *c != '\r') r += *c; return r; }
// Every frame: count finished training attempts into the trick being trained.
// A trick's thumbnail: the first frames of an attempt, taken once (kept for the unsaved trick until it's saved).
static void TrickThumbTick() {
    static int waiting = -2; static bool asked = false;
    CompareInfo ci = CompareState();
    bool live = g_practicing && ci.running && ci.mode == 1;
    if (!live) asked = false;
    if (waiting != -2) {
        if (!ThumbReady()) return;
        std::vector<uint8_t> px; int w = 0, h = 0;
        if (SetupTakeThumb(px, w, h)) {
            if (waiting >= 0 && waiting < (int)g_tricks.size()) {
                Trick& t = g_tricks[waiting];
                if (!t.folder.empty()) { WriteThumb(t.folder + "thumb.bin", px, w, h); ForgetThumb(t.folder + "thumb.bin"); PackFolder(t.folder, t.pack); }
            } else if (waiting == -1) { g_pendThumb = px; g_pendThumbW = w; g_pendThumbH = h; }
        }
        waiting = -2; return;
    }
    if (!live || asked || ci.elapsed < 3 || SetupUiActive()) return;
    asked = true;
    if (g_trickCur >= 0 && g_trickCur < (int)g_tricks.size()) {
        const Trick& t = g_tricks[g_trickCur];
        if (!t.folder.empty() && !FileThere(t.folder + "thumb.bin")) { RequestThumb(); waiting = g_trickCur; }
    } else if (g_trickCur < 0 && g_pendThumb.empty()) { RequestThumb(); waiting = -1; }
}
static void TrickTick() {
    TrickThumbTick();
    auto& rs = TrainerRuns();
    if (rs.size() < g_trnSeen) g_trnSeen = rs.size();
    bool dirty = false;
    while (g_trnSeen < rs.size()) {
        const TrainResult& r = rs[g_trnSeen++];
        if (g_trickCur < 0 || g_trickCur >= (int)g_tricks.size()) continue;
        Trick& t = g_tricks[g_trickCur]; t.n++;
        if (r.ok) { t.ok++; t.streak++; t.best = std::max(t.best, t.streak); if (!t.fast || r.ticks < t.fast) t.fast = r.ticks; }
        else t.streak = 0;
        dirty = true;
    }
    if (dirty && g_trickCur >= 0 && g_trickCur < (int)g_tricks.size()) SaveTrick(g_tricks[g_trickCur]);
}
static void StartTrick(int i) {
    if (i < 0 || i >= (int)g_tricks.size() || PracticeBusy()) return;
    CmpWiz::step = CmpWiz::mode == 1 ? 0 : CmpWiz::step;
    g_trn = g_tricks[i].cfg; g_trickCur = i; g_tricks[i].streak = 0;
    g_trnOpt.failOnDamage = g_tricks[i].failDmg; g_trnOpt.timeLimit = g_tricks[i].timeLimit; g_trnOpt.autoRestart = false;
    if (g_tricks[i].scheme < 0) {   // older trick: it takes the controls it is first trained with
        Trick& t = g_tricks[i]; t.scheme = ControlScheme(); TrickLevel(t);
        if (t.scheme >= 0) { if (!t.pack.empty()) t.pack = RenamePack(t.pack, TrickTitle(t), ".ttrick"); SaveTrick(t); }
    }
    TrainerClear(); g_trnSeen = 0;
    TrainerStart(); g_practicing = true;
}
static bool TrickSaveExists(const Trick& t) { if (!t.cfg.savePath.empty() && FileThere(t.cfg.savePath)) return true; for (auto& p : g_practice) if (p.name == t.cfg.saveName) return true; return false; }

// "New Training Scenario" (TR1-3, in a level): save a state right here, then pick the finish tile in free camera.
// Same for "Compare 2 routes" (mode 0): save a state, pick the finish in free camera, Route A starts.
static void FlySetup(const Snap& s, int mode) {
    bool inLevel = s.versionOk && !s.title && s.lara;
    CmpWizStart(mode);
    if (kIsTR456 || !inLevel || PracticeBusy()) return;        // the step-by-step setup instead
    CmpWiz::freecam = true;
    StartCapture(std::string(LevelName(s.level)) + (mode ? " scenario" : " compare"));
    CloseMenu();
}
static void NewTrick(const Snap& s) { FlySetup(s, 1); }
static void PageTrainer(const Snap& s) {
    if (!NeedGame(s)) return;
    if (!PracticeAvailable()) { Notice("Practice saves are unavailable for this game version."); return; }
    CompareInfo ci = CompareState();
    bool run = ci.running && ci.mode == 1;
    auto& rs = TrainerRuns();
    int n = (int)rs.size(), ok = 0, streak = 0, bestStreak = 0, cur = 0;
    for (auto& r : rs) { ok += r.ok; cur = r.ok ? cur + 1 : 0; bestStreak = std::max(bestStreak, cur); }
    streak = cur;
    CompareCfg& c = g_trn;
    if (c.goal > 7 || c.goal == 5) c.goal = 0;
    bool ready = !c.saveName.empty() && (c.goal > 2 || c.captured);
    bool found = !c.savePath.empty() && FileThere(c.savePath); for (auto& p : g_practice) if (p.name == c.saveName) found = true;
    if (!found) ready = false;
    int step = CmpWiz::mode == 1 ? CmpWiz::step : 0;
    if (g_trickCur >= (int)g_tricks.size()) g_trickCur = -1;
    const char* state = step ? "SETTING UP" : run ? "RUNNING" : ci.restartIn >= 0 ? "NEXT..." : nullptr;
    // saved tricks of this game
    std::vector<int> mine; for (int i = 0; i < (int)g_tricks.size(); ++i) if (g_tricks[i].game == s.activeGame) mine.push_back(i);
    Sec("scenarios", [&] {
    // level picker, then that level's tricks (like the Learn page)
    static int lvSel = -2, editing = -1; static char eName[64] = ""; static bool eDmg = false; static int eLim = 0;
    static int lastGame = -1; if (lastGame != s.activeGame) { lastGame = s.activeGame; lvSel = -2; editing = -1; }
    std::map<int, int> perLevel; for (int i : mine) perLevel[TrickLevel(g_tricks[i])]++;
    if (g_testLvSel != -3) { lvSel = g_testLvSel; g_testLvSel = -3; }
    char rr[32]; snprintf(rr, sizeof rr, "%d SAVED", lvSel == -2 ? (int)mine.size() : perLevel[lvSel]);
    if (BeginCard("scenarios", lvSel == -2 ? "My Training Scenarios" : (lvSel >= 0 ? LevelName(lvSel) : "Unknown level"), 0, rr)) {
        if (lvSel == -2) {
            Hint("Pick a level to see its scenarios.");
            ImGui::Dummy(ImVec2(0, S(2)));
            int hit = LevelGrid(s, perLevel, "scenario", "scenarios");
            if (hit != -3) { lvSel = hit; editing = -1; }
        } else {
            if (BackLink("All levels")) { lvSel = -2; editing = -1; }
            Hint("Click a scenario to load its save and start training it. Its clear rate keeps counting across sessions.");
            ImGui::Dummy(ImVec2(0, S(2)));
            static int delArm = -1; static double delAt = 0;
            if (ImGui::GetTime() - delAt > 3) delArm = -1;
            float full = ImGui::GetContentRegionAvail().x;
            if (!perLevel[lvSel]) Label("No Training Scenario in this level yet. Create one while playing it.", Pal::Text2);
            for (int i : mine) {
                Trick& t = g_tricks[i]; if (TrickLevel(t) != lvSel) continue;
                ImGui::PushID(4000 + i);
                bool on = g_trickCur == i, has = TrickSaveExists(t);
                // v8.2: one card per scenario: preview, name and clear rate, then Play / Edit / Delete (always visible)
                const float rowH = S(66), pad = S(8), thH = rowH - pad * 2, thW = thH * 16.f / 9.f, bh2 = S(28);
                ImVec2 r0 = ImGui::GetCursorScreenPos(), r1(r0.x + full, r0.y + rowH);
                ImGui::SetNextItemAllowOverlap();
                bool rowHit = ImGui::InvisibleButton("##row", ImVec2(full, rowH));
                bool rowHov = ImGui::IsItemHovered();
                if (rowHov && has) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(r0, r1, U32(rowHov ? Pal::Line : Pal::Card2), S(8));
                dl->AddRect(r0, r1, on ? U32(Pal::Gold, 0.9f) : U32(Pal::Line), S(8), 0, S(on ? 1.5f : 1.0f));
                ImVec2 t0(r0.x + pad, r0.y + pad), t1(t0.x + thW, t0.y + thH);
                {   // thumbnail: the first frames of its first attempt
                    ImTextureID tex = t.folder.empty() ? (ImTextureID)0 : ThumbTexture(t.folder + "thumb.bin");
                    if (tex) dl->AddImageRounded(tex, t0, t1, ImVec2(0, 0), ImVec2(1, 1), has ? IM_COL32(255, 255, 255, 235) : IM_COL32(255, 255, 255, 90), S(4));
                    else {
                        dl->AddRectFilled(t0, t1, IM_COL32(255, 255, 255, 10), S(4));
                        ImFont* sf = Ui::fSmall; ImVec2 ts = sf->CalcTextSizeA(sf->FontSize, FLT_MAX, 0, "no preview");
                        dl->AddText(sf, sf->FontSize, ImVec2(t0.x + (thW - ts.x) * .5f, t0.y + (thH - ts.y) * .5f), IM_COL32(255, 255, 255, 70), "no preview");
                    }
                    dl->AddRect(t0, t1, IM_COL32(255, 255, 255, 40), S(4));
                }
                // the buttons on the right
                const char* delLb = delArm == i ? "Confirm" : "Delete";
                float pw = BtnWidth("Play", true), ew2 = BtnWidth("Edit", true), dw = BtnWidth(delLb, true), gap = S(6);
                float bx = r1.x - pad - pw - ew2 - dw - gap * 2, by = r0.y + (rowH - bh2) * 0.5f;
                // name and clear rate
                float tx = t1.x + S(12), maxw = std::max(S(40), bx - tx - S(12));
                ImFont* bf = Ui::fSemi; std::string title = TrickTitle(t), shown = title;
                if (bf->CalcTextSizeA(bf->FontSize, FLT_MAX, 0, shown.c_str()).x > maxw) {
                    while (shown.size() > 1 && bf->CalcTextSizeA(bf->FontSize, FLT_MAX, 0, (shown + "...").c_str()).x > maxw) shown.pop_back();
                    shown += "...";
                }
                char sub[96]; snprintf(sub, sizeof sub, "%d%% cleared  \xC2\xB7  %d / %d attempts%s", t.n ? t.ok * 100 / t.n : 0, t.ok, t.n, !has ? "  \xC2\xB7  save missing" : on ? "  \xC2\xB7  training now" : "");
                ImFont* sf = Ui::fSmall; float ty = r0.y + (rowH - bf->FontSize - sf->FontSize - S(4)) * 0.5f;
                dl->AddText(bf, bf->FontSize, ImVec2(tx, ty), U32(Pal::Text, has ? 1.0f : 0.5f), shown.c_str());
                dl->AddText(sf, sf->FontSize, ImVec2(tx, ty + bf->FontSize + S(4)), on ? U32(Pal::Gold) : U32(Pal::Text2, has ? 1.0f : 0.6f), sub);
                if (rowHov && !ImGui::IsAnyItemActive()) {
                    if (!has) ImGui::SetTooltip("%s\nIts start save \"%s\" is missing.", title.c_str(), t.cfg.saveName.c_str());
                    else if (shown != title) ImGui::SetTooltip("%s", title.c_str());
                }
                ImVec2 after(r0.x, r1.y + S(6));
                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                ImGui::BeginDisabled(!has || PracticeBusy());
                bool play = Btn("Play", on ? BtnSecondary : BtnPrimary, ImVec2(pw, bh2), true);
                ImGui::EndDisabled();
                if ((play || (rowHit && has && !PracticeBusy()))) { editing = -1; StartTrick(i); }
                ImGui::SameLine(0, gap);
                if (Btn("Edit", editing == i ? BtnPrimary : BtnSecondary, ImVec2(ew2, bh2), true)) {
                    if (editing == i) editing = -1;
                    else { editing = i; TrickLevel(t); snprintf(eName, sizeof eName, "%s", t.name.c_str()); eDmg = t.failDmg; eLim = t.timeLimit; }
                }
                ImGui::SameLine(0, gap);
                if (Btn(delLb, delArm == i ? BtnDanger : BtnGhost, ImVec2(dw, bh2), true)) {
                    if (delArm == i) {
                        if (!t.folder.empty()) DeleteFolder(t.folder); if (!t.pack.empty()) DeleteFileA(t.pack.c_str());
                        g_tricks.erase(g_tricks.begin() + i); if (g_trickCur == i) g_trickCur = -1; else if (g_trickCur > i) --g_trickCur;
                        if (editing == i) editing = -1; else if (editing > i) --editing;
                        delArm = -1; ImGui::SetCursorScreenPos(after); ImGui::Dummy(ImVec2(0, 0)); ImGui::PopID(); break;
                    }
                    delArm = i; delAt = ImGui::GetTime();
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip(delArm == i ? "Click again to delete this scenario" : "Delete this scenario");
                ImGui::SetCursorScreenPos(after); ImGui::Dummy(ImVec2(0, 0));
                if (editing == i) {   // the trick's name and what counts as a fail
                    {   // only XXXX of "Level - XXXX - Y Controls" can change
                        std::string pre = std::string(t.level >= 0 ? LevelName(t.level) : "Unknown level") + "  -";
                        std::string post = t.scheme >= 0 ? std::string("-  ") + (t.scheme ? "Modern" : "Tank") + " Controls" : std::string();
                        ImGui::PushFont(Ui::fMed);
                        float pw = ImGui::CalcTextSize(pre.c_str()).x, qw = post.empty() ? 0 : ImGui::CalcTextSize(post.c_str()).x, sp = ImGui::GetStyle().ItemSpacing.x;
                        float y0 = ImGui::GetCursorPosY(), fh = ImGui::GetFrameHeight(), ty = y0 + (fh - ImGui::GetTextLineHeight()) * 0.5f;
                        ImGui::SetCursorPosY(ty); ImGui::TextColored(Pal::Text2, "%s", pre.c_str()); ImGui::SameLine(); ImGui::SetCursorPosY(y0);
                        ImGui::SetNextItemWidth(std::max(S(80), full - pw - qw - sp * (post.empty() ? 1 : 2)));
                        ImGui::InputTextWithHint("##en", "Name of the scenario", eName, sizeof eName);
                        if (!post.empty()) { ImGui::SameLine(); ImGui::SetCursorPosY(ty); ImGui::TextColored(Pal::Text2, "%s", post.c_str()); }
                        ImGui::PopFont();
                    }
                    Label("Counts as a fail", Pal::Text2);
                    Toggle("Lara dies", &g_dummyTrue, "Always on."); g_dummyTrue = true;
                    Toggle("Lara takes damage", &eDmg);
                    if (Btn("Save", BtnPrimary, ImVec2(0, 0), true) && eName[0]) {
                        std::string nn = CleanName(eName);
                        while (!nn.empty() && (nn.back() == ' ' || nn.back() == '-')) nn.pop_back();
                        while (!nn.empty() && (nn[0] == ' ' || nn[0] == '-')) nn.erase(0, 1);
                        if (nn.empty()) nn = t.name;
                        bool ren = nn != t.name; t.name = nn; t.failDmg = eDmg; t.timeLimit = eLim;
                        if (ren && !t.pack.empty()) t.pack = RenamePack(t.pack, TrickTitle(t), ".ttrick");   // the file follows the name
                        if (g_trickCur == i) { g_trnOpt.failOnDamage = eDmg; g_trnOpt.timeLimit = eLim; }
                        SaveTrick(t); editing = -1;
                    }
                    ImGui::SameLine();
                    if (Btn("Cancel", BtnGhost, ImVec2(0, 0), true)) editing = -1;
                    ImGui::Dummy(ImVec2(0, S(4)));
                }
                ImGui::PopID();
            }
        }
    }
    EndCard();
    });
    Sec("trn", [&] {
    if (BeginCard("trn", "Training Scenario", 0, state)) {
        if (step == 0 && !ready) {
            Hint("Repeat one scenario from a save until it's consistent: every attempt is a success or a fail, and the next one starts by itself.");
            ImGui::Dummy(ImVec2(0, S(2)));
            if (Btn("New Training Scenario", BtnPrimary, ImVec2(0, S(38)))) NewTrick(s);
        } else if (step == 0) {
            char t[220], d[160];
            const char* lv = ""; for (auto& p : g_practice) if (p.name == c.saveName) lv = LevelName(p.level);
            if (g_trickCur >= 0) {
                const Trick& tk = g_tricks[g_trickCur];
                snprintf(t, sizeof t, "%s  \xC2\xB7  %d%% clear rate (%d / %d)", tk.name.c_str(), tk.n ? tk.ok * 100 / tk.n : 0, tk.ok, tk.n);
                ImGui::PushFont(Ui::fSemi); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Gold); ImGui::TextUnformatted(t); ImGui::PopStyleColor(); ImGui::PopFont();
            }
            snprintf(t, sizeof t, "Start:  %s  \xC2\xB7  %s", c.saveName.c_str(), lv);
            ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(t); ImGui::PopFont();
            FinishText(s, c, d, sizeof d);
            snprintf(t, sizeof t, "Success:  %s  \xC2\xB7  %s", CompareGoalName(c.goal), d);
            ImGui::PushFont(Ui::fMed); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(t); ImGui::PopTextWrapPos(); ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, S(2)));
            if (g_trickCur < 0) {
                if (Btn("Save as a Training Scenario", BtnPrimary)) g_scenPopup = true;
                ImGui::SameLine();
            }
            if (run || ci.restartIn >= 0 || g_practicing) { if (Btn("Stop training", BtnSecondary, ImVec2(0, 0), true)) StopPracticing(); ImGui::SameLine(); }
            else { ImGui::BeginDisabled(PracticeBusy()); if (Btn("Start training", BtnPrimary, ImVec2(0, 0), true)) { g_trnSeen = TrainerRuns().size(); g_trnOpt.autoRestart = false; TrainerStart(); g_practicing = true; } ImGui::EndDisabled(); ImGui::SameLine(); }
            if (Btn("New Training Scenario", BtnSecondary, ImVec2(0, 0), true)) { g_scenName[0] = 0; NewTrick(s); }
        } else WizardBody(s, c, step);
    }
    EndCard();
    });
    if (step || !ready) { SecFlush(); return; }
    char right[32]; snprintf(right, sizeof right, "%d ATTEMPTS", n);
    Sec("trs", [&] {
    if (BeginCard("trs", "This session", 0, right)) {
        if (ImGui::BeginTable("ts", 4, ImGuiTableFlags_SizingStretchSame)) {
            char b[32];
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d%%", n ? ok * 100 / n : 0); Stat("Success rate", b, Pal::Gold, Ui::fBig);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d / %d", ok, n); Stat("Successes", b);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", streak); Stat("Current streak", b, streak ? Pal::Green : Pal::Text);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", bestStreak); Stat("Best streak", b);
            ImGui::EndTable();
        }
        ImGui::Dummy(ImVec2(0, S(2)));
        // last 30 attempts as dots
        ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p = ImGui::GetCursorScreenPos(); float r = S(5), gap = S(14);
        int from = std::max(0, n - 30);
        for (int i = from; i < n; ++i) dl->AddCircleFilled(ImVec2(p.x + r + (i - from) * gap, p.y + r), r, U32(rs[i].ok ? Pal::Green : Pal::Red));
        ImGui::Dummy(ImVec2(0, n ? r * 2 + S(4) : 0));
        if (!n) Hint("No attempts yet.");
        uint32_t bestT = 0; for (auto& q : rs) if (q.ok && (!bestT || q.ticks < bestT)) bestT = q.ticks;
        if (bestT) { char t[32], l[64]; FmtSec(t, sizeof t, bestT); snprintf(l, sizeof l, "Fastest success: %s", t); Label(l, Pal::Text2); }
        ImGui::BeginDisabled(!n);
        if (Btn("Clear", BtnGhost, ImVec2(0, 0), true)) TrainerClear();
        ImGui::EndDisabled();
    }
    EndCard();
    });
    SecFlush();
}
static ImVec4 KindColor(int k);
static void PageTriggers(const Snap& s) {
    if (!NeedLevel(s)) return;
    const auto& list = LevelTriggers();
    static int filter = 0; static bool hereOnly = false;
    static const char* kF[] = {"All", "Items", "Cameras", "Flip maps", "Secrets", "Music & effects", "End level"};
    auto pass = [&](const TriggerEntry& e) {
        if (hereOnly && e.room != s.room) return false;
        if (!filter) return true;
        for (int a : e.actTypes) {
            if (filter == 1 && a == 0) return true;
            if (filter == 2 && (a == 1 || a == 6 || (kIsTR456 && a == 12))) return true;
            if (filter == 3 && a >= 3 && a <= 5) return true;
            if (filter == 4 && a == 10) return true;
            if (filter == 5 && (a == 8 || a == 9)) return true;
            if (filter == 6 && a == 7) return true;
        }
        return false; };
    int shown = 0; for (auto& e : list) shown += pass(e);
    char right[40]; snprintf(right, sizeof right, "%d OF %d", shown, (int)list.size());
    Sec("trl", [&] {
    if (BeginCard("trl", "Triggers in this level", 0, right)) {
        Hint("Fire runs a trigger's actions right away, whatever kind it is (pads, switches, keyholes too). Go moves Lara onto it.");
        ImGui::Dummy(ImVec2(0, S(2)));
        TextChips("Show", &filter, kF, 7);   // v8: drop-down filter
        Toggle("Only Lara's room", &hereOnly);
        ImGui::Dummy(ImVec2(0, S(2)));
        static const char* kName[] = {"Floor", "Wall", "Portal", "Death", "Trigger", "Pad", "Switch", "Keyhole", "Pickup",
                                      "Heavy trigger", "Anti-pad", "Combat trigger", "Dummy", "Anti-trigger", "Special"};
        if (!shown) Hint(list.empty() ? "No triggers found in this level." : "No trigger matches this filter.");
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float bw = S(58), full = ImGui::GetContentRegionAvail().x;
        for (int i = 0; i < (int)list.size(); ++i) {
            const TriggerEntry& e = list[i]; if (!pass(e)) continue;
            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            float textW = full - bw * 2 - S(30);
            std::string acts; for (size_t k = 0; k < e.actions.size(); ++k) { if (k) acts += "   \xC2\xB7   "; acts += e.actions[k]; }
            ImGui::PushFont(Ui::fSmall);
            float ah = ImGui::CalcTextSize(acts.c_str(), nullptr, false, textW).y;
            ImGui::PopFont();
            float rowH = std::max(S(44), S(26) + ah + S(8));
            bool here = e.room == s.room;
            dl->AddRectFilled(p, ImVec2(p.x + full, p.y + rowH - S(4)), U32(here ? A(Pal::Gold, 0.07f) : ImVec4(1, 1, 1, 0.025f)), S(8));
            dl->AddCircleFilled(ImVec2(p.x + S(12), p.y + S(15)), S(4.5f), U32(KindColor(e.kind)));
            char t[96]; snprintf(t, sizeof t, "Room %d  \xC2\xB7  %s%s%s", e.room, e.kind <= 14 ? kName[e.kind] : "?",
                                 e.oneshot ? "  \xC2\xB7  one shot" : "", e.timer ? ("  \xC2\xB7  " + std::to_string(e.timer) + " s").c_str() : "");
            dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(p.x + S(24), p.y + S(7)), U32(here ? Pal::Gold : Pal::Text), t);
            dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p.x + S(24), p.y + S(25)), U32(Pal::Text2), acts.c_str(), nullptr, textW);
            ImGui::SetCursorScreenPos(ImVec2(p.x + full - bw * 2 - S(14), p.y + (rowH - S(4)) * 0.5f - S(12)));
            if (Btn("Go", BtnSecondary, ImVec2(bw, 0), true)) GoToTrigger(i);
            ImGui::SameLine(0, S(6));
            if (Btn("Fire", BtnPrimary, ImVec2(bw, 0), true)) FireTrigger(i);
            ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + rowH));
            ImGui::Dummy(ImVec2(full, 0));
            ImGui::PopID();
        }
    }
    EndCard();
    });
    SecFlush();
}
// Level picker + Start (+ Finish level when in a level), on one line.
static void LevelRow(bool busy, bool finish) {
    static int sel = 1;
    if (sel < 1 || sel >= LevelSelectCount()) sel = 1;
    static double armAt = -10;
    bool armed = ImGui::GetTime() - armAt < 3.0;
    const char* fl = armed ? "Sure? Finish" : "Finish level";
    float right = BtnWidth("Start") + (finish ? S(6) + BtnWidth(fl) : 0) + S(6);
    char cur[96]; snprintf(cur, sizeof cur, "%d. %s", sel, LevelSelectName(sel).c_str());
    if (BeginSel("##lsel", cur, ImGui::GetContentRegionAvail().x - right, ImGuiComboFlags_HeightLarge)) {
        for (int i = 1; i < LevelSelectCount(); ++i) {
            if (LevelSelectName(i)[0] == '(') continue;   // unused slots
            ImGui::PushID(i);
            char t[96]; snprintf(t, sizeof t, "%d. %s", i, LevelSelectName(i).c_str());
            if (ImGui::Selectable(t, i == sel)) sel = i;
            if (i == sel) ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        EndSel();
    }
    ImGui::SameLine(0, S(6));
    ImGui::BeginDisabled(busy);
    if (Btn("Start")) RequestLevelStart(sel);
    ImGui::EndDisabled();
    if (finish) {
        ImGui::SameLine(0, S(6));
        if (Btn(fl, armed ? BtnPrimary : BtnDanger)) { if (armed) { FinishLevel(); armAt = -10; } else armAt = ImGui::GetTime(); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip(armed ? "Click again: the level ends now, as if Lara reached its end" : "Ends this level now, as if Lara reached its end trigger");
    }
}
static void LevelSelectCard(bool busy) {
    if (BeginCard("lsel", "Level")) LevelRow(busy, false);
    EndCard();
}
static void FinishLevelCard() {}
// Small tile: caption over a big value.
static void Tile(const char* id, const char* caption, const char* value, ImFont* f, const ImVec4& col, float w) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, A(Pal::Card, 0.96f)); ImGui::PushStyleColor(ImGuiCol_Border, Pal::Line);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(10))); ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(12));
    ImGui::BeginChild(id, ImVec2(w, S(10) * 2 + Ui::fSmall->FontSize + S(3) + Ui::fBig->FontSize + S(2)), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2); ImGui::PopStyleColor(2);
    ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, p, U32(Pal::Text2), caption);
    float vy = p.y + Ui::fSmall->FontSize + S(3);
    if (f != Ui::fBig) vy += (Ui::fBig->FontSize - f->FontSize) * 0.5f;
    FitText(dl, f, ImVec2(p.x, vy), ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - S(14) - p.x, U32(col), value, nullptr, 0.7f);
    ImGui::EndChild();
}
// Health: big percent + bar, presets, raw value; Lock health on the Lara page.
static void HealthBody(const Snap& s, bool lock) {
    char b[48];
    float pct = s.hp / 10.0f;
    if (s.hp <= 0) { Label("Lara is dead: health can't be changed.", Pal::Red); return; }
    snprintf(b, sizeof b, "%.1f%%", pct);
    ImVec2 p = ImGui::GetCursorScreenPos(); float rowH = S(30);
    ImGui::GetWindowDrawList()->AddText(Ui::fHuge, Ui::fHuge->FontSize, ImVec2(p.x, p.y + (rowH - Ui::fHuge->FontSize) * 0.5f), U32(HpColor(pct)), b);
    ImGui::Dummy(ImVec2(S(84), rowH)); ImGui::SameLine(0, S(12));
    HpBar(pct, rowH);
    struct { const char* l; int v; } pr[] = {{"100%", 1000}, {"50%", 500}, {"1 HP", 1}};
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine(0, S(6));
        if (Btn(pr[i].l, BtnSecondary, ImVec2(0, 0), true)) { g_hpTarget = pr[i].v; SetHpNow(pr[i].v); }
    }
    snprintf(b, sizeof b, "%d / 1000", s.hp);
    float tw = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, b).x;
    ImGui::SameLine(ImGui::GetContentRegionMax().x - tw);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(26) - Ui::fSmall->FontSize) * 0.5f);
    Label(b);
    if (lock) Toggle("Lock health", &g_lockHp);
}
static void PageOverview(const Snap& s) {
    if (!NeedGame(s)) return;
    bool inLevel = !s.title && s.lara;
    if (inLevel) HeaderRight(S(46), [] {
        ImVec2 p = ImGui::GetCursorScreenPos(); float fh = ImGui::GetFrameHeight();
        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + S(3.5f), p.y + fh * 0.5f), S(3.5f), U32(Pal::Green), 12);
        ImGui::GetWindowDrawList()->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p.x + S(13), p.y + (fh - Ui::fSmall->FontSize) * 0.5f), U32(Pal::Green), "Live");
        ImGui::Dummy(ImVec2(S(46), fh));
    });
    if (!inLevel) {
        if (LevelSelectCount() > 1) Sec("lsel", [&] { LevelSelectCard(PracticeBusy()); });
        SecFlush();
        Notice("Start or load a level to see the rest of this page.");
        return;
    }
    char b[64];
    Sec("top", [&] {
        float full = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
        int n = kIsTR456 ? 2 : 3;   // TR4-6 keep no level timer: only the game total
        float unit = (full - gap * (n - 1)) / (n == 3 ? 3.2f : 2.2f);
        Tile("lvl", "Level", LevelName(s.level), Ui::fBold, Pal::Text, unit * 1.2f); ImGui::SameLine();
        if (!kIsTR456) { FmtIgt(b, sizeof b, s.igt); Tile("lt", "Level time", b, Ui::fBig, Pal::Text, unit); ImGui::SameLine(); }
        if (s.hasTotal) FmtIgt(b, sizeof b, s.total); else snprintf(b, sizeof b, "\xE2\x80\x94");
        Tile("tt", "Total time", b, Ui::fBig, kIsTR456 ? Pal::Text : Pal::Text2, ImGui::GetContentRegionAvail().x);
    });
    Sec("hp", [&] {
        float w2 = ColWidth(2), hh = S(12) * 2 + S(26) + S(10) + 2 * (Ui::fSmall->FontSize + S(2) + Ui::fVal->FontSize) + S(8) + S(2);
        if (BeginCard("hp", "Health", w2, g_lockHp ? "Locked" : nullptr, hh)) HealthBody(s, false);
        EndCard(); ImGui::SameLine();
        CardReserve("Copy");
        if (BeginCard("pos", "Position", 0, nullptr, hh)) {
            char c[96];
            if (s.tr6) snprintf(c, sizeof c, "%.2f, %.2f, %.2f", s.fx, s.fy, s.fz); else snprintf(c, sizeof c, "%d, %d, %d (room %d)", s.x, s.y, s.z, s.room);
            if (CardAction("Copy")) ImGui::SetClipboardText(c);
            auto f = [](const char* fmt, double v) { char t[32]; snprintf(t, sizeof t, fmt, v); return std::string(t); };
            std::string cam = s.camOk ? f("%.1f\xC2\xB0", s.camYaw) : std::string("\xE2\x80\x94");
            if (s.tr6) StatGrid(3, {{"X", f("%.2f", s.fx), Pal::Text}, {"Y", f("%.2f", s.fy), Pal::Text}, {"Z", f("%.2f", s.fz), Pal::Text},
                                    {"Cam pitch", s.camOk ? f("%.1f\xC2\xB0", s.camPitch) : std::string("\xE2\x80\x94"), Pal::Text}, {"Facing", f("%.1f\xC2\xB0", s.facing), Pal::Text}, {"Camera", cam, Pal::Text}});
            else StatGrid(3, {{"X", std::to_string(s.x), Pal::Text}, {"Y", std::to_string(s.y), Pal::Text}, {"Z", std::to_string(s.z), Pal::Text},
                              {"Room", std::to_string(s.room), Pal::Gold}, {"Facing", f("%.1f\xC2\xB0", s.facing), Pal::Text}, {"Camera", cam, Pal::Text}});
        }
        EndCard();
    });
    if (!s.tr6) Sec("stats", [&] {   // TR6: no statistics or quick actions yet
        if (BeginCard("stats", kIsTR456 ? "Game statistics" : "Level statistics")) {
            auto num = [](int v) { return v < 0 ? std::string("\xE2\x80\x94") : std::to_string(v); };
            auto lc = [](int v) { return v > 0 ? Pal::Amber : v == 0 ? Pal::Green : Pal::Text2; };
            char sec[16]; if (IsTR2()) snprintf(sec, sizeof sec, "%d / 3", s.secrets); else snprintf(sec, sizeof sec, "%d", s.secrets);
            char dist[24]; snprintf(dist, sizeof dist, "%.0f m", s.dist / 445.0);
            StatGrid(4, {{"Enemies left", num(s.enemiesLeft), lc(s.enemiesLeft)}, {"Items left", num(s.itemsLeft), lc(s.itemsLeft)},
                         {"Kills", std::to_string(s.kills), Pal::Text}, {"Secrets", sec, (IsTR2() && s.secrets >= 3) ? Pal::Gold : Pal::Text},
                         {kIsTR456 ? "Hits" : "Pickups", kIsTR456 ? std::to_string(s.hits) : std::to_string(s.pickups), Pal::Text},
                         {"Ammo used", std::to_string(s.ammo), Pal::Text}, {"Medipacks", std::to_string(s.medis), Pal::Text}, {"Distance", dist, Pal::Text}});
        }
        EndCard();
    });
    Sec("qa", [&] {
        bool lv = LevelSelectCount() > 1;
        float w2 = lv && !s.tr6 ? ColWidth(2) : 0, hh = S(12) * 2 + S(26) + S(10) + S(30) * 2 + S(6) + S(2);
        if (!s.tr6) {
            if (BeginCard("qa", "Quick actions", w2, nullptr, lv ? hh : 0)) {
                bool busy = PracticeBusy();
                std::string sk = Keys::vk[Keys::Save] ? "Save state\t" + KeyName(Keys::vk[Keys::Save]) : std::string("Save state");
                ImGui::BeginDisabled(busy || !PracticeAvailable());
                if (Btn(sk.c_str(), BtnPrimary)) { char nm[128]; snprintf(nm, sizeof nm, "%s %s", LevelName(s.level), FmtTime(s.igt).c_str()); StartCapture(nm); }
                ImGui::EndDisabled();
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(6), S(6)));
                Flow(BtnWidth("Full health")); if (Btn("Full health")) SetHpNow(1000);
                Flow(BtnWidth("All weapons")); if (Btn("All weapons")) RequestGive(1);
                if (!kIsTR456) { Flow(BtnWidth("Level pickups")); if (Btn("Level pickups")) RequestGive(4); }
                ImGui::PopStyleVar();
            }
            EndCard();
            if (lv) ImGui::SameLine();
        }
        if (lv) { if (BeginCard("lsel", "Level", 0, nullptr, s.tr6 ? 0 : hh)) LevelRow(PracticeBusy(), !s.tr6); EndCard(); }
    });
    SecFlush();
}

static void PagePlayer(const Snap& s) {
    if (!NeedLevel(s)) return;
    char b[64];
    bool qa = QwopActive();
    float pct = s.hp / 10.0f;
    Sec("health", [&] {
    if (BeginCard("health", "Health", 0, g_lockHp ? "LOCKED" : nullptr)) {
        if (s.hp <= 0) { ImGui::TextColored(Pal::Red, "Lara is dead: health can't be changed."); }
        else {
            snprintf(b, sizeof b, "%.1f%%", pct);
            ImGui::PushFont(Ui::fHuge); ImGui::PushStyleColor(ImGuiCol_Text, HpColor(pct)); ImGui::TextUnformatted(b);
            ImGui::PopStyleColor(); ImGui::PopFont();
            ImGui::SameLine(); ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(13));
            snprintf(b, sizeof b, "%d / 1000 HP", s.hp); Label(b);
            HpBar(pct, S(12));
            ImGui::Dummy(ImVec2(0, S(2)));
            struct { const char* l; int v; } pr[] = {{"100%", 1000}, {"75%", 750}, {"50%", 500}, {"25%", 250}, {"1 HP", 1}};
            for (int i = 0; i < 5; ++i) {
                if (i) ImGui::SameLine();
                if (Btn(pr[i].l, BtnSecondary, ImVec2(0, 0), true)) { g_hpTarget = pr[i].v; SetHpNow(pr[i].v); }
            }
            ImGui::Dummy(ImVec2(0, S(2)));
            Toggle("Lock health", &g_lockHp, "Keeps Lara's health at the last value picked above, every frame.");
        }
    }
    EndCard();
    });
    if (s.tr6) {
        Sec("move", [&] {
        if (BeginCard("move", "Position")) {
            char c[96]; snprintf(c, sizeof c, "X %.2f   Y %.2f   Z %.2f", s.fx, s.fy, s.fz);
            ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(c); ImGui::PopFont();
            if (Btn("Copy coordinates", BtnGhost, ImVec2(0, 0), true)) ImGui::SetClipboardText(c);
        }
        EndCard();
        });
    } else Sec("move", [&] {
    if (BeginCard("move", "Movement")) {
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(4), S(6)));
        if (ImGui::BeginTable("mv", 5, ImGuiTableFlags_SizingStretchSame)) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", s.speed); Stat("Speed", b);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", s.fall); Stat("Fall speed", b);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%.0f\xC2\xB0", s.facing); Stat("Facing", b);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", s.state); Stat("Anim state", b);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", s.room); Stat("Room", b, Pal::Gold);
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", s.x); Stat("X", b);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", s.y); Stat("Y", b);
            ImGui::TableNextColumn(); snprintf(b, sizeof b, "%d", s.z); Stat("Z", b);
            ImGui::EndTable();
        }
        ImGui::PopStyleVar();
        if (Btn("Copy coordinates", BtnGhost, ImVec2(0, 0), true)) {
            char c[96]; snprintf(c, sizeof c, "%d, %d, %d (room %d)", s.x, s.y, s.z, s.room); ImGui::SetClipboardText(c);
        }
    }
    EndCard();
    });
    if (!kIsTR456) Sec("fly", [&] {
    if (BeginCard("fly", "Fly mode", 0, FlyActive() ? "FLYING" : nullptr)) {
        char t[700];
        snprintf(t, sizeof t, "Lara swims anywhere in the level, through walls, floors and doors, and the view follows her through them. Press %s in game to start or stop. Modern controls: the direction keys move her where the mouse looks, jump goes straight up. Tank controls: jump swims, forward / back dive and rise, left / right turn. Nothing can hurt her while she flies. Stopping in water keeps her swimming; anywhere else she falls from where she is.", KeyName(Keys::vk[Keys::Fly]).c_str());
        Hint(t);
        ImGui::Dummy(ImVec2(0, S(2)));
        if (FlyActive()) { if (Btn("Stop flying", BtnSecondary)) FlyToggle(); }
        else if (Btn("Start flying", BtnPrimary)) FlyToggle();
        if (!FlyActive() && FlyWhy()) { ImGui::SameLine(); ImGui::AlignTextToFramePadding(); Label(FlyWhy(), Pal::Red); }
        ImGui::Dummy(ImVec2(0, S(2)));
        int sp = Fly::speedPct;
        ImGui::PushID("flysp"); if (StyledSliderInt("Speed", &sp, 100, 400, "%d%% of a normal swim")) Fly::speedPct = sp; ImGui::PopID();
    }
    EndCard();
    });
    if (!kIsTR456) Sec("qwop", [&] {
    if (BeginCard("qwop", "QWOP", 0, qa ? "ACTIVE" : QwopArmed() ? "ARMED" : nullptr)) {
        Hint("Puts Lara straight into a QWOP: running at jump speed while the game still thinks she's in the air. Press the button, close the menu, then hold forward: the QWOP starts on that frame. Fall speed climbs to 385; jumping then kills her.");
        ImGui::Dummy(ImVec2(0, S(2)));
        if (QwopArmed()) { if (Btn("Cancel", BtnSecondary)) CancelQwop(); ImGui::SameLine(); ImGui::AlignTextToFramePadding(); Label("Armed: close the menu and hold forward.", Pal::Gold); }
        else if (Btn("Start QWOP", BtnPrimary)) StartQwop();
    }
    EndCard();
    });
    SecFlush();
}

static void PageWeapons(const Snap& s) {
    if (!NeedLevel(s)) return;
    Sec("all", [&] {
    if (BeginCard("all", "Full arsenal")) {
        if (Btn("Give all weapons + ammo", BtnPrimary)) RequestGive(1);
        Hint(kIsTR456 ? "Adds every weapon and 5 pickups' worth of each ammo type." : "Adds every weapon and 10 pickups' worth of each ammo type. Each one shows the pickup animation.");
    }
    EndCard();
    });
    Sec("each", [&] {
    if (BeginCard("each", "Individual weapons")) {
        auto W = GameWeapons();
        if (ImGui::BeginTable("w", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
            ImGui::TableSetupColumn("n", ImGuiTableColumnFlags_WidthStretch);
            for (auto& w : W) {
                ImGui::TableNextRow(0, S(38)); ImGui::PushID(w.weapon);
                ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding();
                ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(w.name); ImGui::PopFont();
                ImGui::TableNextColumn();
                if (Btn("Give", BtnSecondary, ImVec2(S(70), 0), true)) RequestGiveObj(w.weapon, 1);
                ImGui::TableNextColumn();
                if (w.ammo) { if (Btn("+10 ammo", BtnGhost, ImVec2(S(90), 0), true)) RequestGiveObj(w.ammo, 10); }
                else { ImGui::AlignTextToFramePadding(); Label("unlimited"); }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    EndCard();
    });
    SecFlush();
}

static void PageInventory6(const Snap& s) {
    if (!NeedLevel(s)) return;
    auto inv = Tr6Inventory();
    static const char* const kTypes[] = {"Items", "Weapons", "Ammo", "Health"};
    static const int kTypeIds[] = {2, 3, 7, 4};
    if (BeginCard("give6", "Add health items")) {
        // the health items a new game starts with (tomb6+0xBA411..): the game knows these ids
        struct { const char* n; int id; } H[] = {{"Small Health Pack", 518}, {"Large Health Pack", 149}, {"Health Pills", 146}, {"Poison Antidote", 145}};
        for (auto& h : H) {
            ImGui::PushID(h.id);
            ImGui::AlignTextToFramePadding(); ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(h.n); ImGui::PopFont();
            ImGui::SameLine(ImGui::GetContentRegionMax().x - S(118));
            if (Btn("+1", BtnSecondary, ImVec2(S(52), 0), true)) Tr6Give(h.id, 4, 1);
            ImGui::SameLine();
            if (Btn("+5", BtnSecondary, ImVec2(S(52), 0), true)) Tr6Give(h.id, 4, 5);
            ImGui::PopID();
        }
    }
    EndCard();
    {   // every item the game defines that Lara doesn't carry
        static std::vector<Tr6Item> all; static double allAt = -100;
        if (ImGui::GetTime() - allAt > 2) { all = Tr6AllItems(); allAt = ImGui::GetTime(); }
        static char filt[64] = "";
        std::vector<const Tr6Item*> miss;
        for (auto& a : all) {
            bool have = false; for (auto& it : inv) if (it.id == a.id) have = true;
            if (have) continue;
            if (filt[0]) { std::string n = a.name, f = filt; for (auto& c : n) c = (char)tolower((unsigned char)c); for (auto& c : f) c = (char)tolower((unsigned char)c); if (n.find(f) == std::string::npos) continue; }
            miss.push_back(&a);
        }
        char right[24]; snprintf(right, sizeof right, "%d", (int)miss.size());
        if (BeginCard("add6", "Add other items", 0, right)) {
            Hint("Every item of the game that Lara isn't carrying. Giving a key item early can confuse the level's scripts.");
            ImGui::SetNextItemWidth(-FLT_MIN); ImGui::PushFont(Ui::fMed);
            ImGui::InputTextWithHint("##f6", "Search, e.g. \"key\" or \"clip\"", filt, sizeof filt);
            ImGui::PopFont();
            if (miss.empty()) Hint(all.empty() ? "Go into a level to see the items." : "Nothing matches.");
            else if (ImGui::BeginChild("miss6c", ImVec2(0, S(260)), false) && ImGui::BeginTable("miss6", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("n", ImGuiTableColumnFlags_WidthStretch);
                static const char* tn[8] = {"", "", "item", "weapon", "health", "", "", "ammo"};
                for (auto* a : miss) {
                    ImGui::PushID(a->id); ImGui::TableNextRow(0, S(34)); ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding(); ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(a->name.c_str()); ImGui::PopFont();
                    ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); Label(a->type >= 0 && a->type < 8 ? tn[a->type] : "");
                    ImGui::TableNextColumn();
                    if (Btn("Add", BtnSecondary, ImVec2(S(52), 0), true)) Tr6Give(a->id, a->type, 1);
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            if (!miss.empty()) ImGui::EndChild();
        }
        EndCard();
    }
    for (int k = 0; k < 4; ++k) {
        int n = 0; for (auto& it : inv) if (it.type == kTypeIds[k] || (k == 0 && it.type != 3 && it.type != 4 && it.type != 7)) ++n;
        char right[24]; snprintf(right, sizeof right, "%d", n);
        ImGui::PushID(k);
        if (BeginCard(kTypes[k], kTypes[k], 0, right)) {
            if (!n) Hint("Lara isn't carrying any.");
            else if (ImGui::BeginTable("inv6", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("n", ImGuiTableColumnFlags_WidthStretch);
                for (auto& it : inv) {
                    if (!(it.type == kTypeIds[k] || (k == 0 && it.type != 3 && it.type != 4 && it.type != 7))) continue;
                    ImGui::PushID(it.slot); ImGui::TableNextRow(0, S(34)); ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding(); ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(it.name.c_str()); ImGui::PopFont();
                    ImGui::SameLine(); char idb[24]; snprintf(idb, sizeof idb, "id %d", it.id); Label(idb);
                    ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding();
                    char c[16]; snprintf(c, sizeof c, "x%d", it.count); Label(c);
                    ImGui::TableNextColumn();
                    if (Btn("-1", BtnGhost, ImVec2(S(44), 0), true)) { if (it.count > 1) Tr6SetCount(it.slot, it.count - 1); else Tr6RemoveItem(it.slot); }
                    ImGui::SameLine();
                    if (Btn("+1", BtnSecondary, ImVec2(S(44), 0), true)) Tr6SetCount(it.slot, it.count + 1);
                    ImGui::SameLine();
                    if (Btn("+10", BtnSecondary, ImVec2(S(52), 0), true)) Tr6SetCount(it.slot, it.count + 10);
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
        }
        EndCard();
        ImGui::PopID();
    }
}
static void PageInventory(const Snap& s) {
    if (s.tr6) { PageInventory6(s); return; }
    if (!NeedLevel(s)) return;
    Sec("med", [&] {
    if (BeginCard("med", "Medical")) {
        struct { const char* n; int o; } M[] = {{"Small medipack", MediObj(false)}, {"Large medipack", MediObj(true)}};
        for (auto& m : M) {
            ImGui::PushID(m.o);
            ImGui::AlignTextToFramePadding(); ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(m.n); ImGui::PopFont();
            ImGui::SameLine(ImGui::GetContentRegionMax().x - S(118));
            if (Btn("+1", BtnSecondary, ImVec2(S(52), 0), true)) RequestGiveObj(m.o, 1);
            ImGui::SameLine();
            if (Btn("+5", BtnSecondary, ImVec2(S(52), 0), true)) RequestGiveObj(m.o, 5);
            ImGui::PopID();
        }
    }
    EndCard();
    });
    if (kIsTR456) Sec("pz", [&] {
        auto q = LevelQuestObjs();
        char rq[24]; snprintf(rq, sizeof rq, "%d IN THIS LEVEL", (int)q.size());
        if (BeginCard("pz", "Puzzle items and keys", 0, rq)) {
            if (q.empty()) Hint("This level has no puzzle items or keys.");
            else {
                Hint("Only the ones this level has loaded. The numbers are the level's own item slots.");
                if (Btn("Give all of them", BtnPrimary)) RequestGive(6);
                ImGui::Dummy(ImVec2(0, S(2)));
                float pw = ColWidth(4);
                for (size_t i = 0; i < q.size(); ++i) {
                    if (i % 4) ImGui::SameLine();
                    ImGui::PushID(800 + (int)i);
                    if (Btn(PickupName(q[i]), BtnSecondary, ImVec2(pw, 0), true)) RequestGiveObj(q[i], 1);
                    ImGui::PopID();
                }
            }
        }
        EndCard();
    });
    else Sec("lvl", [&] {
    auto v = ListLevelPickups();
    char right[48]; snprintf(right, sizeof right, "%d LEFT", (int)v.size());
    if (BeginCard("lvl", "Items in this level", 0, right)) {
        ImGui::BeginDisabled(v.empty());
        if (Btn("Give all remaining items", BtnPrimary)) RequestGive(4);
        ImGui::EndDisabled();
        { int np = 0; for (auto& p : v) if (IsQuestObj(p.obj)) ++np;
          ImGui::SameLine(); ImGui::BeginDisabled(np == 0);
          char pb[48]; snprintf(pb, sizeof pb, "Give Puzzle Items and Keys (%d)", np);
          if (Btn(pb, BtnSecondary)) RequestGive(6);
          ImGui::EndDisabled(); }
        if (v.empty()) Hint("Nothing left to pick up in this level.");
        else {
            Hint(IsTR2() ? "Includes keys, puzzle items and secrets. Items stay in the level too."
                                   : "Includes keys, puzzle items and quest items. Items stay in the level too.");
            ImGui::Dummy(ImVec2(0, S(2)));
            if (ImGui::BeginTable("pk", 2, ImGuiTableFlags_SizingStretchSame)) {
                for (auto& p : v) {
                    ImGui::TableNextColumn();
                    ImVec2 c = ImGui::GetCursorScreenPos();
                    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(c.x + S(4), c.y + ImGui::GetTextLineHeight() * 0.55f), S(2.5f),
                        U32(IsSecretObj(p.obj) ? Pal::Gold : Pal::GoldLo));
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + S(14));
                    ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2); ImGui::TextUnformatted(PickupName(p.obj)); ImGui::PopStyleColor();
                }
                ImGui::EndTable();
            }
        }
    }
    EndCard();
    });
    SecFlush();
}

// One list row (34 px): dot, name, then whatever the caller puts at the right (drawn by fn at x = right edge).
template <class F> static void ListRow(const char* name, const ImVec4& dot, const ImVec4& tc, F right) {
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = S(34);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (ImGui::IsMouseHoveringRect(p, ImVec2(p.x + w, p.y + h)) && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Hex(0x26272C), S(7));
    float x = p.x + S(8);
    if (dot.w > 0) { dl->AddCircleFilled(ImVec2(x + S(3.5f), p.y + h * 0.5f), S(3.5f), U32(dot), 12); x += S(7) + S(10); }
    ImVec2 back = p;
    ImGuiID before = ImGui::GetItemID();
    right(p.x + w - S(8), p.y + (h - S(26)) * 0.5f);
    float lim = p.x + w - S(8);
    if (ImGui::GetItemID() != before) lim = ImGui::GetItemRectMin().x - S(10);
    FitText(dl, Ui::fMed, ImVec2(x, p.y + (h - Ui::fMed->FontSize) * 0.5f), lim - x, U32(tc), name);
    ImGui::SetCursorScreenPos(back);
    ImGui::Dummy(ImVec2(w, h));
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);
}
static void FlyCard() {
    if (BeginCard("fly", "Fly mode", 0, FlyActive() ? "Flying" : nullptr)) {
        std::string k = "Start flying\t" + KeyName(Keys::vk[Keys::Fly]);
        if (FlyActive()) { if (Btn("Stop flying", BtnSecondary)) FlyToggle(); }
        else if (Btn(k.c_str(), BtnPrimary)) FlyToggle();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lara swims anywhere, through walls and floors. Nothing can hurt her while she flies.");
        ImGui::SameLine(0, S(12));
        static const int sp[] = {100, 150, 200, 300, 400};
        int v = Fly::speedPct;
        if (ValueChips("Speed", &v, sp, 5, "%")) Fly::speedPct = v;
        if (!FlyActive() && FlyWhy()) Label(FlyWhy(), Pal::Red);
    }
    EndCard();
}
static void QwopCard() {
    bool qa = QwopActive();
    if (BeginCard("qwop", "QWOP", 0, qa ? "Active" : QwopArmed() ? "Armed" : nullptr)) {
        if (QwopArmed()) { if (Btn("Cancel", BtnSecondary)) CancelQwop(); ImGui::SameLine(0, S(10)); ImGui::AlignTextToFramePadding(); Label("Close the menu and hold forward.", Pal::Gold); }
        else if (Btn("Start QWOP", BtnPrimary)) StartQwop();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lara runs at jump speed while the game thinks she's in the air. Close the menu, then hold forward.");
    }
    EndCard();
}
static void WeaponsCard(const Snap& s) {
    (void)s;
    CardReserve("Give all");
    if (BeginCard("weap", "Weapons")) {
        if (CardAction("Give all", BtnPrimary)) RequestGive(1);
        float wa = BtnWidth("+1 Pickup", true), wg = BtnWidth("Give", true);
        for (auto& w : GameWeapons()) {
            ImGui::PushID(w.weapon);
            ListRow(w.name, A(Pal::GoldLo, 0.9f), Pal::Text, [&](float rx, float y) {
                ImGui::SetCursorScreenPos(ImVec2(rx - wa, y));
                if (w.ammo) { if (Btn("+1 Pickup", BtnSecondary, ImVec2(wa, 0), true)) RequestGiveObj(w.ammo, 1);
                              if (ImGui::IsItemHovered()) ImGui::SetTooltip("One %s pickup", PickupName(w.ammo)); }
                else { float uw = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, "Unlimited").x;
                       ImGui::GetWindowDrawList()->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(rx - wa * 0.5f - uw * 0.5f, y + (S(26) - Ui::fSmall->FontSize) * 0.5f), U32(Pal::Text2), "Unlimited"); }
                ImGui::SetCursorScreenPos(ImVec2(rx - wa - S(6) - wg, y));
                if (Btn("Give", BtnSecondary, ImVec2(wg, 0), true)) RequestGiveObj(w.weapon, 1);
            });
            ImGui::PopID();
        }
    }
    EndCard();
}
// Compact tooltip: one line of text, then the items grouped ("2x Shotgun shells, Key").
static void SmallTip(const char* text, const std::vector<LevelPickup>& v, bool questOnly) {
    std::map<std::string, int> n; for (auto& p : v) if (!questOnly || IsQuestObj(p.obj)) n[PickupName(p.obj)]++;
    std::string list; for (auto& kv : n) { if (!list.empty()) list += ", "; if (kv.second > 1) list += std::to_string(kv.second) + "x "; list += kv.first; }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(10), S(8)));
    ImGui::BeginTooltip(); ImGui::PushFont(Ui::fSmall); ImGui::PushTextWrapPos(S(300));
    ImGui::TextUnformatted(text);
    if (!list.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2); ImGui::TextUnformatted(list.c_str()); ImGui::PopStyleColor(); }
    ImGui::PopTextWrapPos(); ImGui::PopFont(); ImGui::EndTooltip();
    ImGui::PopStyleVar();
}
static void ItemsCard(const Snap& s) {
    (void)s;
    if (BeginCard("items", "Items")) {
        struct { const char* n; int o; } M[] = {{"Small medipack", MediObj(false)}, {"Large medipack", MediObj(true)}, {"Flares", FlaresObj()}};
        float w1 = BtnWidth("+5", true);
        for (auto& m : M) {
            if (m.o <= 0) continue;
            ImGui::PushID(m.o);
            ListRow(m.n, ImVec4(0, 0, 0, 0), Pal::Text, [&](float rx, float y) {
                ImGui::SetCursorScreenPos(ImVec2(rx - w1, y));
                if (Btn("+5", BtnSecondary, ImVec2(w1, 0), true)) RequestGiveObj(m.o, 5);
                ImGui::SetCursorScreenPos(ImVec2(rx - w1 * 2 - S(6), y));
                if (Btn("+1", BtnSecondary, ImVec2(w1, 0), true)) RequestGiveObj(m.o, 1);
            });
            ImGui::PopID();
        }
        ImGui::Dummy(ImVec2(0, S(2)));
        if (kIsTR456) {
            auto q = LevelQuestObjs();
            ImGui::BeginDisabled(q.empty());
            char t[64]; snprintf(t, sizeof t, "Keys and puzzle items (%d)", (int)q.size());
            if (Btn(t, BtnSecondary, ImVec2(0, 0), true)) RequestGive(6);
            ImGui::EndDisabled();
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(6), S(6)));
            for (size_t i = 0; i < q.size(); ++i) {
                ImGui::PushID(800 + (int)i);
                Flow(BtnWidth(PickupName(q[i]), true));
                if (Btn(PickupName(q[i]), BtnSecondary, ImVec2(0, 0), true)) RequestGiveObj(q[i], 1);
                ImGui::PopID();
            }
            ImGui::PopStyleVar();
        } else {
            auto v = ListLevelPickups();
            int np = 0; for (auto& p : v) if (IsQuestObj(p.obj)) ++np;
            ImGui::BeginDisabled(np == 0);
            if (Btn("Keys and puzzle items", BtnSecondary, ImVec2(0, 0), true)) RequestGive(6);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) SmallTip(np ? "Gives the keys and puzzle items still in this level and takes them out of it." : "No key or puzzle item left in this level.", v, true);
            ImGui::SameLine(0, S(6));
            ImGui::BeginDisabled(v.empty());
            if (Btn("Items left in this level", BtnSecondary, ImVec2(0, 0), true)) RequestGive(4);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) SmallTip(v.empty() ? "Nothing left to pick up in this level." : "Gives every item still in this level and takes them out of it.", v, false);
        }
    }
    EndCard();
}
// v8: Lara = Player + Weapons + Inventory, in two columns.
static void PageLara(const Snap& s) {
    if (!NeedLevel(s)) return;
    float gap = ImGui::GetStyle().ItemSpacing.x, cw = (ImGui::GetContentRegionAvail().x - gap) * 0.5f;
    ImGui::BeginGroup(); ImGui::PushItemWidth(cw);
    ImGui::BeginChild("##colA", ImVec2(cw, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
    if (BeginCard("health", "Health", 0, g_lockHp ? "Locked" : nullptr)) HealthBody(s, true);
    EndCard();
    if (s.tr6) {
        CardReserve("Copy");
        if (BeginCard("move", "Position")) {
            char c[96]; snprintf(c, sizeof c, "%.2f, %.2f, %.2f", s.fx, s.fy, s.fz);
            if (CardAction("Copy")) ImGui::SetClipboardText(c);
            auto f = [](double v) { char t[32]; snprintf(t, sizeof t, "%.2f", v); return std::string(t); };
            StatGrid(3, {{"X", f(s.fx), Pal::Text}, {"Y", f(s.fy), Pal::Text}, {"Z", f(s.fz), Pal::Text}});
        }
        EndCard();
    } else {
        CardReserve("Copy");
        if (BeginCard("move", "Movement")) {
            char c[96]; snprintf(c, sizeof c, "%d, %d, %d (room %d)", s.x, s.y, s.z, s.room);
            if (CardAction("Copy")) ImGui::SetClipboardText(c);
            char fc[16]; snprintf(fc, sizeof fc, "%.0f\xC2\xB0", s.facing);
            StatGrid(4, {{"Speed", std::to_string(s.speed), Pal::Text}, {"Fall speed", std::to_string(s.fall), Pal::Text}, {"Facing", fc, Pal::Text}, {"Room", std::to_string(s.room), Pal::Gold},
                         {"X", std::to_string(s.x), Pal::Text}, {"Y", std::to_string(s.y), Pal::Text}, {"Z", std::to_string(s.z), Pal::Text}, {"Anim", std::to_string(s.state), Pal::Text}});
        }
        EndCard();
    }
    if (!kIsTR456) { FlyCard(); QwopCard(); }
    ImGui::EndChild();
    ImGui::PopItemWidth(); ImGui::EndGroup();
    ImGui::SameLine();
    ImGui::BeginChild("##colB", ImVec2(cw, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
    if (s.tr6) PageInventory6(s);
    else { WeaponsCard(s); ItemsCard(s); }
    ImGui::EndChild();
}

// Practice saves grouped by level.
static void PracticeGroups(const Snap& s, bool busy) {
    std::vector<int> levels;
    for (auto& p : g_practice) if (std::find(levels.begin(), levels.end(), p.level) == levels.end()) levels.push_back(p.level);
    if (g_practice.empty()) { Hint("No practice saves yet. Use \"Save current state\" above, or copy your game saves below."); return; }
    int shown = 0, newest = -1;   // the most recently written save gets a "Most recent" tag
    for (int i = 0; i < (int)g_practice.size(); ++i) if (newest < 0 || g_practice[i].written > g_practice[newest].written) newest = i;
    for (int lvl : levels) {
        if (Ui::onlyCurLevel && lvl != s.level) continue;
        ++shown;
        int count = 0; for (auto& p : g_practice) if (p.level == lvl) ++count;
        if (!Ui::groupOpen.count(lvl)) Ui::groupOpen[lvl] = (lvl == s.level) || levels.size() <= 3;
        bool& open = Ui::groupOpen[lvl];
        ImGui::PushID(lvl);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = S(36);
        if (ImGui::InvisibleButton("hdr", ImVec2(w, h))) open = !open;
        bool hov = ImGui::IsItemHovered(); if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float t = AnimFloat("chev", open ? 1.0f : 0.0f, 18.0f);
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), U32(hov ? Pal::Card2 : ImVec4(0.12f, 0.124f, 0.137f, 1)), S(8));
        if (lvl == s.level) dl->AddRectFilled(ImVec2(p.x, p.y + S(8)), ImVec2(p.x + S(3), p.y + h - S(8)), U32(Pal::Gold), S(2));
        // chevron
        ImVec2 cc(p.x + S(18), p.y + h * 0.5f); float r = S(4.5f), ang = (1 - t) * -1.5707963f;
        auto rot = [&](float x, float y) { return ImVec2(cc.x + x * cosf(ang) - y * sinf(ang), cc.y + x * sinf(ang) + y * cosf(ang)); };
        dl->AddTriangleFilled(rot(-r, -r * 0.5f), rot(r, -r * 0.5f), rot(0, r * 0.7f), U32(open ? Pal::Gold : Pal::Dim));
        char nm[96]; snprintf(nm, sizeof nm, "%s", LevelName(lvl));
        dl->AddText(Ui::fSemi, Ui::fSemi->FontSize, ImVec2(p.x + S(34), p.y + (h - Ui::fSemi->FontSize) * 0.5f), U32(Pal::Text), nm);
        float nx = p.x + S(34) + Ui::fSemi->CalcTextSizeA(Ui::fSemi->FontSize, FLT_MAX, 0, nm).x + S(10);
        if (lvl == s.level)
            dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(nx, p.y + (h - Ui::fSmall->FontSize) * 0.5f), U32(Pal::Gold, 0.8f), "current level");
        char cnt[16]; snprintf(cnt, sizeof cnt, "%d", count);
        ImVec2 cs = Ui::fSmallB->CalcTextSizeA(Ui::fSmallB->FontSize, FLT_MAX, 0, cnt);
        ImVec2 pa(p.x + w - S(14) - cs.x - S(16), p.y + (h - S(20)) * 0.5f), pb(p.x + w - S(14), pa.y + S(20));
        dl->AddRectFilled(pa, pb, U32(Pal::Gold, 0.14f), S(10));
        dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(pa.x + S(8), pa.y + (S(20) - cs.y) * 0.5f), U32(Pal::Gold), cnt);
        if (open) {
            ImGui::Indent(S(10));
            if (ImGui::BeginTable("rows", 3, ImGuiTableFlags_SizingFixedFit)) {
                ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch);
                for (int i = 0; i < (int)g_practice.size(); ++i) {
                    auto& ps = g_practice[i];
                    if (ps.level != lvl) continue;
                    ImGui::PushID(i);
                    ImGui::TableNextRow(0, S(34));
                    ImGui::TableNextColumn();
                    if (Ui::renameIdx == i) {
                        ImGui::SetNextItemWidth(-FLT_MIN);
                        if (Ui::renameFocus) { ImGui::SetKeyboardFocusHere(); }
                        bool enter = ImGui::InputText("##rn", Ui::renameBuf, sizeof Ui::renameBuf,
                                                      ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                        if (enter) { RenamePractice(i, Ui::renameBuf); Ui::renameIdx = -1; ImGui::PopID(); break; }
                        if (ImGui::IsKeyPressed(ImGuiKey_Escape) || (!Ui::renameFocus && !ImGui::IsItemActive())) Ui::renameIdx = -1;
                        Ui::renameFocus = false;
                    } else {
                        ImGui::AlignTextToFramePadding();
                        ImGui::PushFont(Ui::fMed);
                        ImGui::Selectable(ps.name.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_AllowOverlap, ImVec2(i == newest ? ImGui::CalcTextSize(ps.name.c_str()).x : 0, 0));
                        ImGui::PopFont();
                        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
                            Ui::renameIdx = i; Ui::renameFocus = true; snprintf(Ui::renameBuf, sizeof Ui::renameBuf, "%s", ps.name.c_str());
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Double-click to rename");
                        if (i == newest) {
                            ImGui::SameLine(0, S(10)); ImGui::AlignTextToFramePadding();
                            ImGui::PushFont(Ui::fSmallB); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Gold);
                            ImGui::TextUnformatted("MOST RECENT"); ImGui::PopStyleColor(); ImGui::PopFont();
                        }
                    }
                    ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding();
                    Label(FmtTime(ps.time).c_str());
                    ImGui::TableNextColumn();
                    if (Ui::confirmDel == i) {
                        if (Btn("Delete", BtnDanger, ImVec2(0, 0), true)) { DeletePractice(i); Ui::confirmDel = -1; ImGui::PopID(); break; }
                        ImGui::SameLine();
                        if (Btn("Keep", BtnGhost, ImVec2(0, 0), true)) Ui::confirmDel = -1;
                    } else {
                        ImGui::BeginDisabled(busy);
                        if (Btn("Load", BtnPrimary, ImVec2(S(64), 0), true)) LoadPractice(i);
                        ImGui::EndDisabled();
                        ImGui::SameLine();
                        if (Btn("Rename", BtnGhost, ImVec2(0, 0), true)) {
                            Ui::renameIdx = i; Ui::renameFocus = true; Ui::confirmDel = -1;
                            snprintf(Ui::renameBuf, sizeof Ui::renameBuf, "%s", ps.name.c_str());
                        }
                        ImGui::SameLine();
                        if (Btn("Delete", BtnGhost, ImVec2(0, 0), true)) { Ui::confirmDel = i; Ui::renameIdx = -1; }
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ImGui::Unindent(S(10));
            ImGui::Dummy(ImVec2(0, S(2)));
        }
        ImGui::PopID();
    }
    if (!shown) Hint("No practice saves for this level yet.");
}

static void BookmarksCard(const Snap& s);
static void PageGameplay(const Snap& s) {
    if (!NeedGame(s)) return;
    if (!PracticeAvailable()) { Notice("Practice saves are unavailable for this game version."); return; }
    bool busy = PracticeBusy();
    bool inLevel = !s.title && s.lara;
    Sec("save", [&] {
    if (BeginCard("save", "Save current state")) {
        if (!inLevel) Hint("Load a level to save its state.");
        float bw = BtnWidth("Save state", false, true);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x);
        ImGui::PushFont(Ui::fMed);
        bool enter = ImGui::InputTextWithHint("##nn", "Name of the save", Ui::newName, sizeof Ui::newName, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::PopFont();
        ImGui::SameLine();
        ImGui::BeginDisabled(busy || !inLevel);
        if ((Btn("Save state", BtnPrimary) || enter) && inLevel && !busy) StartCapture(Ui::newName[0] ? Ui::newName : LevelName(s.level));
        ImGui::EndDisabled();
        char b[128]; snprintf(b, sizeof b, "It will be filed under \"%s\".", inLevel ? LevelName(s.level) : "its level");
        Hint(b);
        ImGui::Dummy(ImVec2(0, S(2)));
        Toggle("Fast load", &g_fastLoad, "Skips the loading screen when loading a practice save.");
    }
    EndCard();
    });
    char right[32]; snprintf(right, sizeof right, "%d SAVES", (int)g_practice.size());
    Sec("list", [&] {
    if (BeginCard("list", "Practice saves", 0, right)) {
        {   // v8: drop-down filter
            static const char* const kLv[] = {"All levels", "Current level"}; int lv = Ui::onlyCurLevel ? 1 : 0;
            ImGui::BeginGroup(); ImGui::PushItemWidth(S(170));
            if (TextChips(nullptr, &lv, kLv, 2)) Ui::onlyCurLevel = lv == 1;
            ImGui::PopItemWidth(); ImGui::EndGroup();
        }
        ImGui::SameLine(ImGui::GetContentRegionMax().x - BtnWidth("Refresh", true) - BtnWidth("Open folder", true) - ImGui::GetStyle().ItemSpacing.x);
        if (Btn("Refresh", BtnGhost, ImVec2(0, 0), true)) RefreshPractice();
        ImGui::SameLine();
        if (Btn("Open folder", BtnGhost, ImVec2(0, 0), true)) OpenPath(1);
        ImGui::Dummy(ImVec2(0, S(1)));
        PracticeGroups(s, busy);
    }
    EndCard();
    });
    if (inLevel) Sec("marks", [&] { BookmarksCard(s); });
    if (!s.tr6) Sec("slots", [&] {   // TR6 game slots aren't listed yet
    auto slots = ListGameSlots();
    char sr[32]; snprintf(sr, sizeof sr, "%d USED", (int)slots.size());
    if (BeginCard("slots", "Game save slots", 0, sr)) {
        { char hb[96]; snprintf(hb, sizeof hb, "Your normal %s saves. Loading them here doesn't change them.", GameShort()); Hint(hb); }
        if (Btn(Ui::showSlots ? "Hide slots" : "Show slots", BtnSecondary, ImVec2(0, 0), true)) Ui::showSlots = !Ui::showSlots;
        ImGui::SameLine();
        ImGui::BeginDisabled(slots.empty());
        if (Btn("Copy all to practice saves", BtnGhost, ImVec2(0, 0), true)) CopyAllGameSlots();
        ImGui::EndDisabled();
        if (Ui::showSlots && ImGui::BeginTable("gs", 4, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("n", ImGuiTableColumnFlags_WidthStretch);
            for (auto& g : slots) {
                if (Ui::onlyCurLevel && g.level != s.level) continue;
                ImGui::PushID(1000 + g.slot);
                ImGui::TableNextRow(0, S(34));
                ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding();
                char nm[96]; snprintf(nm, sizeof nm, "Slot %d  \xE2\x80\x94  %s", g.slot + 1, LevelName(g.level));
                ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(nm); ImGui::PopFont();
                ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); Label(FmtTime(g.time).c_str());
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(busy);
                if (Btn("Load", BtnPrimary, ImVec2(S(64), 0), true)) LoadGameSlot(g.slot);
                ImGui::EndDisabled();
                ImGui::TableNextColumn();
                if (Btn("Copy", BtnGhost, ImVec2(0, 0), true)) CopyGameSlot(g.slot);
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    EndCard();
    });
    Sec("ar", [&] {   // v8.0: at the bottom by default
    if (BeginCard("ar", "Auto-reload on fail", 0, g_autoReload.on ? "ON" : nullptr)) {
        Toggle("Reload the last loaded save when Lara dies", &g_autoReload.on, "While comparing routes, it restarts the Compare attempt instead.");
        ImGui::BeginDisabled(!g_autoReload.on);
        Toggle("Also when she takes damage", &g_autoReload.onDamage);
        static const char* const dn[] = {"No wait", "0.5s", "1.0s", "2.0s"}; static const int dl[] = {0, 500, 1000, 2000};
        int di = 0; for (int i = 0; i < 4; ++i) if (g_autoReload.delayMs == dl[i]) di = i;
        if (TextChips("Wait before reloading", &di, dn, 4)) g_autoReload.delayMs = dl[di];
        ImGui::EndDisabled();
    }
    EndCard();
    });
    SecFlush();
}

static void BookmarksCard(const Snap& s) {
    auto& marks = Bookmarks();
    int here = 0; for (auto& m : marks) if (m.game == s.activeGame && m.level == s.level) ++here;
    char right[32]; snprintf(right, sizeof right, "%d IN THIS LEVEL", here);
    if (!BeginCard("marks", "Teleport bookmarks", 0, right)) { EndCard(); return; }
    float bw = BtnWidth("Bookmark this spot", false, true);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x);
    ImGui::PushFont(Ui::fMed);
    bool enter = ImGui::InputTextWithHint("##mk", "Name, e.g. \"before the boulder\"", Ui::markName, sizeof Ui::markName, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopFont(); ImGui::SameLine();
    if (Btn("Bookmark this spot", BtnPrimary) || enter) { RequestMark(Ui::markName); Ui::markName[0] = 0; }
    Hint("Saves Lara's exact position, facing and pose. Teleporting puts her back there instantly, without loading.");
    ImGui::Dummy(ImVec2(0, S(2)));
    if (!here) Hint("No bookmarks in this level yet.");
    else if (ImGui::BeginTable("bm", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("n", ImGuiTableColumnFlags_WidthStretch);
        for (int i = 0; i < (int)marks.size(); ++i) {
            auto& m = marks[i]; if (m.game != s.activeGame || m.level != s.level) continue;
            ImGui::PushID(i); ImGui::TableNextRow(0, S(34)); ImGui::TableNextColumn();
            if (Ui::markRename == i) {
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (Ui::markFocus) ImGui::SetKeyboardFocusHere();
                bool en = ImGui::InputText("##rn", Ui::markBuf, sizeof Ui::markBuf, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                if (en) { RenameBookmark(i, Ui::markBuf); Ui::markRename = -1; }
                else if (ImGui::IsKeyPressed(ImGuiKey_Escape) || (!Ui::markFocus && !ImGui::IsItemActive())) Ui::markRename = -1;
                Ui::markFocus = false;
            } else {
                ImGui::AlignTextToFramePadding(); ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(m.name.c_str()); ImGui::PopFont();
            }
            ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding();
            char r[32]; snprintf(r, sizeof r, "room %d", m.room); if (!s.tr6) Label(r);
            ImGui::TableNextColumn();
            if (Ui::markDel == i) {
                if (Btn("Delete", BtnDanger, ImVec2(0, 0), true)) { DeleteBookmark(i); Ui::markDel = -1; ImGui::PopID(); break; }
                ImGui::SameLine(); if (Btn("Keep", BtnGhost, ImVec2(0, 0), true)) Ui::markDel = -1;
            } else {
                if (Btn("Teleport", BtnPrimary, ImVec2(0, 0), true)) RequestTeleport(i);
                ImGui::SameLine();
                if (Btn("Rename", BtnGhost, ImVec2(0, 0), true)) { Ui::markRename = i; Ui::markFocus = true; Ui::markDel = -1; snprintf(Ui::markBuf, sizeof Ui::markBuf, "%s", m.name.c_str()); }
                ImGui::SameLine();
                if (Btn("Delete", BtnGhost, ImVec2(0, 0), true)) { Ui::markDel = i; Ui::markRename = -1; }
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::Dummy(ImVec2(0, S(2)));
    Toggle("Hotkeys", &Ui::hotkeys, "Mark quick spot, load latest save and save state keys work while the menu is closed. Change them on the Misc page.");
    if (QuickSpotSet()) { if (Btn("Go to quick spot", BtnSecondary, ImVec2(0, 0), true)) RequestTeleport(-2); }
    EndCard();
}

// TR6: the enemies placed in this level; any of them can be brought in front of Lara (and brought back to life).
static void EnemiesCard6(const Snap& s) {
    static double last = -1; static std::vector<Tr6Enemy> v;
    if (ImGui::GetTime() - last > 0.25) { v = Tr6Enemies(); last = ImGui::GetTime(); }
    char right[32]; snprintf(right, sizeof right, "%d IN LEVEL", (int)v.size());
    if (BeginCard("en6", "Enemies", 0, right)) {
        Hint("Every enemy the level holds, nearest first. \"Go to\" takes Lara next to it; \"Kill\" kills it where it stands.");
        ImGui::Dummy(ImVec2(0, S(2)));
        if (v.empty()) Hint("This level has no enemies.");
        float full = ImGui::GetContentRegionAvail().x, bw = S(96);
        ImGui::BeginChild("##enl", ImVec2(full, std::min(S(330), (float)v.size() * (S(44) + ImGui::GetStyle().ItemSpacing.y) + S(4))), 0);
        for (size_t i = 0; i < v.size(); ++i) {
            auto& e = v[i]; ImGui::PushID(e.idx);
            ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
            float w = ImGui::GetContentRegionAvail().x;
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + S(40)), U32(ImVec4(1, 1, 1, 0.025f)), S(8));
            bool dead = e.hasChar && e.hp <= 0;
            ImVec4 dot = !e.hasChar ? ImVec4(0.55f, 0.55f, 0.6f, 1) : dead ? Pal::Red : Pal::Green;
            dl->AddCircleFilled(ImVec2(p.x + S(12), p.y + S(20)), S(4.5f), U32(dot));
            dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(p.x + S(24), p.y + S(5)), U32(Pal::Text), e.name.c_str());
            char t[96];
            if (!e.hasChar) snprintf(t, sizeof t, "not appeared yet  \xC2\xB7  %.0f away", e.dist);
            else if (dead) snprintf(t, sizeof t, "dead  \xC2\xB7  %.0f away", e.dist);
            else snprintf(t, sizeof t, "health %.0f / %.0f  \xC2\xB7  %.0f away%s", e.hp, e.maxHp, e.dist, e.active ? "" : "  \xC2\xB7  asleep");
            dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p.x + S(24), p.y + S(22)), U32(Pal::Text2), t);
            ImGui::SetCursorScreenPos(ImVec2(p.x + w - bw * 2 - S(14), p.y + S(8)));
            if (Btn("Go to", BtnSecondary, ImVec2(bw, 0), true)) Tr6EnemyCmd(e.idx, 2);
            ImGui::SameLine(0, S(6));
            ImGui::BeginDisabled(!e.hasChar || dead);
            if (Btn("Kill", BtnSecondary, ImVec2(bw, 0), true)) Tr6EnemyCmd(e.idx, 1);
            ImGui::EndDisabled();
            ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + S(44)));
            ImGui::Dummy(ImVec2(w, 0));
            ImGui::PopID();
        }
        ImGui::EndChild();
    }
    EndCard();
}
static void PageWorld(const Snap& s) {
    if (!NeedLevel(s)) return;
    if (s.tr6) Sec("en6", [&] { EnemiesCard6(s); });
    else if (!kIsTR456) Sec("spawn", [&] {          // enemy spawning isn't ported to TR4/5 yet
    auto v = ListSpawnable();
    if (BeginCard("spawn", "Spawn enemy")) {
        if (v.empty()) Hint("No enemy types are loaded in this level.");
        else {
            if (Ui::spawnSel >= (int)v.size()) Ui::spawnSel = 0;
            auto label = [](int o) { const char* n = EnemyName(o); char b[80]; snprintf(b, sizeof b, "%s", n ? n : "Enemy"); return std::string(b); };
            SelLabel("Enemy");
            if (BeginSel("##enemy", label(v[Ui::spawnSel]).c_str(), S(200), ImGuiComboFlags_HeightLarge)) {
                for (int i = 0; i < (int)v.size(); ++i) {
                    ImGui::PushID(i);
                    if (ImGui::Selectable(label(v[i]).c_str(), i == Ui::spawnSel)) Ui::spawnSel = i;
                    ImGui::PopID();
                }
                EndSel();
            }
            ImGui::SameLine(0, S(12)); Chips("Distance", &Ui::spawnDist, 1, 5);
            ImGui::SameLine(0, S(12)); Chips("How many", &Ui::spawnCount, 1, 5);
            ImGui::Dummy(ImVec2(0, S(2)));
            if (Btn("Spawn", BtnPrimary)) RequestSpawn(v[Ui::spawnSel], Ui::spawnDist, Ui::spawnCount);
            ImGui::SameLine(); ImGui::AlignTextToFramePadding();
            char b[64]; snprintf(b, sizeof b, "%d spawned in this level", SpawnedCount()); Label(b);
            Hint("Enemies appear on a spot Lara walked over a moment ago, facing her. Only enemy types this level has loaded can be spawned.");
        }
    }
    EndCard();
    });
    SecFlush();
}

static void PageVisuals(const Snap& s) {
    Sec("hud", [&] {
    if (BeginCard("hud", "In-game HUD")) {
        Toggle("Show HUD when the menu is closed", &Ui::hudShow, "A compact panel with your run data.");
        ImGui::BeginDisabled(!Ui::hudShow);
        ImGui::Separator();
        if (!kIsTR456) Toggle("Level timer", &Ui::hudTimer);
        Toggle("Total time", &Ui::hudTotal, nullptr);
        Toggle("Health bar", &Ui::hudHp);
        Toggle("Position and room", &Ui::hudPos);
        Toggle("Camera angle", &Ui::hudCamera, "Where the camera looks, next to Lara's facing. 0\xC2\xB0 = +Z, 90\xC2\xB0 = +X.");
        Toggle("Speed and animation state", &Ui::hudSpeed);
        Toggle("Level statistics", &Ui::hudStats);
        ImGui::EndDisabled();
    }
    EndCard();
    });
    Sec("hudl", [&] {
    if (BeginCard("hudl", "HUD layout")) {
        ImGui::BeginDisabled(!Ui::hudShow);
        float o = Ui::hudOpacity * 100;
        if (StyledSliderFloat("Background opacity", &o, 30, 100, "%.0f%%")) Ui::hudOpacity = o / 100;
        ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
        ImGui::TextUnformatted("Screen corner"); ImGui::PopStyleColor(); ImGui::PopFont();
        static const char* corners[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
        float w4 = ColWidth(4);
        for (int i = 0; i < 4; ++i) {
            if (i) ImGui::SameLine();
            if (Btn(corners[i], Ui::hudCorner == i ? BtnPrimary : BtnSecondary, ImVec2(w4, 0), true)) Ui::hudCorner = i;
        }
        ImGui::EndDisabled();
    }
    EndCard();
    });
    {
    Sec("trig", [&] {
    if (BeginCard("trig", "Trigger map")) {
        Toggle("Show the trigger map when the menu is closed", &Ui::trigShow,
               "A top-down map of Lara's room: triggers, pads, switches, death floors, Lara and the camera's view.");
        ImGui::BeginDisabled(!Ui::trigShow);
        if (!kIsTR456) Toggle("Mark QWOP spots", &Ui::qwopShow,
               "Violet diamonds: both squares of a flat 1-click step that meets a wall corner (a wall 4+ clicks high, or solid). Ramps, floor portals and water are left out.");
        ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
        ImGui::TextUnformatted("Screen corner"); ImGui::PopStyleColor(); ImGui::PopFont();
        static const char* tc[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
        float w4b = ColWidth(4);
        for (int i = 0; i < 4; ++i) {
            if (i) ImGui::SameLine();
            ImGui::PushID(100 + i);
            if (Btn(tc[i], Ui::trigCorner == i ? BtnPrimary : BtnSecondary, ImVec2(w4b, 0), true)) Ui::trigCorner = i;
            ImGui::PopID();
        }
        ImGui::PushFont(Ui::fMed); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
        ImGui::TextUnformatted("Size"); ImGui::PopStyleColor(); ImGui::PopFont();
        static const char* sz[] = {"Small", "Medium", "Large"};
        float w3b = ColWidth(3);
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine();
            ImGui::PushID(200 + i);
            if (Btn(sz[i], Ui::trigSize == i ? BtnPrimary : BtnSecondary, ImVec2(w3b, 0), true)) Ui::trigSize = i;
            ImGui::PopID();
        }
        ImGui::EndDisabled();
    }
    EndCard();
    });
    }
    Sec("inp", [&] {
    if (BeginCard("inp", "Input display", 0, Ui::inpShow ? "ON" : nullptr)) {
        if (kIsTR456) Hint("Shows the buttons Lara receives in real time. Tomb Raider I-III only for now.");
        else {
            Toggle("Show inputs during Training Scenarios", &Ui::inpShow, "The buttons Lara receives in real time (keyboard or controller), on screen while you train a scenario.");
            ImGui::BeginDisabled(!Ui::inpShow);
            Toggle("Show them all the time", &Ui::inpAlways, "Also outside of training, whenever you're in a level.");
            float sc = Ui::inpScale * 100;
            if (StyledSliderFloat("Size", &sc, 50, 200, "%.0f%%")) Ui::inpScale = roundf(sc / 5) * 5 / 100;
            if (Btn("Reset position", BtnGhost, ImVec2(0, 0), true)) { Ui::inpX = 0.02f; Ui::inpY = 0.72f; Ui::inpScale = 1.0f; UiSaveSettings(); }
            ImGui::SameLine(); ImGui::AlignTextToFramePadding();
            Label("While this page is open, drag the box on screen to move it.");
            ImGui::EndDisabled();
        }
    }
    EndCard();
    });
    SecFlush();
}

// v8: HUD = Visuals + Files, in two columns. Controls and Activity moved to Settings.
static void PageHud(const Snap& s) {
    (void)s;
    {   // header switch: the whole HUD on / off
        const char* t = "Show when the menu is closed";
        float tw = Ui::fMed->CalcTextSizeA(Ui::fMed->FontSize, FLT_MAX, 0, t).x + S(10) + S(34);
        HeaderRight(tw, [&] {
            ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
            ImGui::PushID("hudall"); ImGui::BeginChild("##hs", ImVec2(tw, ImGui::GetFrameHeight()), 0, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
            ImGui::SetCursorPosY((ImGui::GetFrameHeight() - S(28)) * 0.5f);
            Toggle(t, &Ui::hudShow); ImGui::EndChild(); ImGui::PopID();
            ImGui::PopStyleColor();
        });
    }
    static const char* const kCorner[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
    static const char* const kSize[] = {"Small", "Medium", "Large"};
    float gap = ImGui::GetStyle().ItemSpacing.x, cw = (ImGui::GetContentRegionAvail().x - gap) * 0.5f;
    ImGui::BeginChild("##colA", ImVec2(cw, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
    if (BeginCard("hud", "On screen")) {
        ImGui::BeginDisabled(!Ui::hudShow);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(10), S(10)));
        if (!kIsTR456) Toggle("Level timer", &Ui::hudTimer);
        Toggle("Total time", &Ui::hudTotal);
        Toggle("Health bar", &Ui::hudHp);
        Toggle("Position and room", &Ui::hudPos);
        Toggle("Camera angle", &Ui::hudCamera);
        Toggle("Speed and animation", &Ui::hudSpeed);
        Toggle("Level statistics", &Ui::hudStats);
        ImGui::PopStyleVar();
        ImGui::EndDisabled();
    }
    EndCard();
    if (BeginCard("hudl", "Layout")) {
        ImGui::BeginDisabled(!Ui::hudShow);
        TextChips("Position", &Ui::hudCorner, kCorner, 4);
        ImGui::SameLine(0, S(10));
        static const int ops[] = {40, 50, 60, 70, 80, 90, 100};
        int o = (int)roundf(Ui::hudOpacity * 10) * 10;
        if (ValueChips("Opacity", &o, ops, 7, "%")) Ui::hudOpacity = o / 100.0f;
        ImGui::EndDisabled();
    }
    EndCard();
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##colB", ImVec2(cw, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
    if (BeginCard("trig", "Trigger map")) {
        Toggle("Show in game", &Ui::trigShow);
        if (!kIsTR456) Toggle("Mark QWOP spots", &Ui::qwopShow);
        if (Ui::trigShow) {
            TextChips("Position##tm", &Ui::trigCorner, kCorner, 4);
            ImGui::SameLine(0, S(10));
            TextChips("Size##tm", &Ui::trigSize, kSize, 3);
        }
    }
    EndCard();
    if (kIsTR456) {
        if (BeginCard("inp", "Input display")) Label("Tomb Raider I-III only for now.");
        EndCard();
    } else {
        CardReserve("Reset position");
        if (BeginCard("inp", "Input display")) {
            if (CardAction("Reset position")) { Ui::inpX = 0.02f; Ui::inpY = 0.72f; Ui::inpScale = 1.0f; UiSaveSettings(); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("While this page is open, drag the box on screen to move it.");
            Toggle("During Training Scenarios", &Ui::inpShow);
            ImGui::BeginDisabled(!Ui::inpShow);
            Toggle("All the time", &Ui::inpAlways);
            static const int szs[] = {50, 75, 100, 125, 150, 200};
            int sc = (int)roundf(Ui::inpScale * 100);
            if (ValueChips("Size##inp", &sc, szs, 6, "%")) Ui::inpScale = sc / 100.0f;
            ImGui::EndDisabled();
        }
        EndCard();
    }
    if (BeginCard("files", "Files")) {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(6), S(6)));
        if (Btn("Mod folder", BtnSecondary, ImVec2(0, 0), true)) OpenPath(3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Save states, sequences, Training Scenarios and ghosts");
        Flow(BtnWidth("Save states", true)); if (Btn("Save states", BtnSecondary, ImVec2(0, 0), true)) OpenPath(1);
        Flow(BtnWidth("Game folder", true)); if (Btn("Game folder", BtnSecondary, ImVec2(0, 0), true)) OpenPath(0);
        Flow(BtnWidth("Log", true)); if (Btn("Log", BtnSecondary, ImVec2(0, 0), true)) OpenPath(2);
        ImGui::PopStyleVar();
        if (!kIsTR456) {
            if (Toggle("State recorder", &Ui::recorder) && !Ui::recorder && RecorderOn()) ToggleRecorder();
            if (Ui::recorder) {
                std::string rk = Keys::vk[Keys::Record] ? "\t" + KeyName(Keys::vk[Keys::Record]) : std::string();
                if (Btn(((RecorderOn() ? "Stop recording" : "Record Lara's state") + rk).c_str(), RecorderOn() ? BtnDanger : BtnPrimary)) ToggleRecorder();
            }
        }
    }
    EndCard();
    ImGui::EndChild();
}

static void PageMisc(const Snap&) {
    float w2 = ColWidth(2);
    Sec("fk", [&] {
    if (false && BeginCard("files", "Files", w2, nullptr, S(400))) {
        if (Btn("Open mod data folder (save states, sequences, scenarios)", BtnSecondary, ImVec2(-FLT_MIN, 0))) OpenPath(3);
        if (Btn("Open save states", BtnSecondary, ImVec2(-FLT_MIN, 0))) OpenPath(1);
        if (Btn("Open game folder", BtnSecondary, ImVec2(-FLT_MIN, 0))) OpenPath(0);
        if (Btn("Open log file", BtnSecondary, ImVec2(-FLT_MIN, 0))) OpenPath(2);
        ImGui::Dummy(ImVec2(0, S(2)));
        if (!kIsTR456 && Toggle("State recorder", &Ui::recorder, "Logs Lara's state every tick to a file.") && !Ui::recorder && RecorderOn()) ToggleRecorder();
        if (Ui::recorder) {
            std::string rk = Keys::vk[Keys::Record] ? " (" + KeyName(Keys::vk[Keys::Record]) + ")" : std::string();
            if (Btn(((RecorderOn() ? "Stop recording" : "Record Lara's state") + rk).c_str(), RecorderOn() ? BtnDanger : BtnPrimary, ImVec2(-FLT_MIN, 0))) ToggleRecorder();
        }
    }
    if (false) EndCard();
    if (BeginCard("keys", "Controls")) {
        auto chip = [](const char* k, bool live, bool click) {
            ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p = ImGui::GetCursorScreenPos();
            ImVec2 ks = Ui::fSmallB->CalcTextSizeA(Ui::fSmallB->FontSize, FLT_MAX, 0, k);
            float h = S(24), w = std::max(S(70), ks.x + S(16));
            bool pressed = click && ImGui::InvisibleButton(k, ImVec2(w, h));
            if (!click) ImGui::Dummy(ImVec2(w, h));
            bool hov = click && ImGui::IsItemHovered();
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), U32(live ? Pal::GoldLo : Pal::Card2, live ? 0.35f : 1.0f), S(5));
            dl->AddRect(p, ImVec2(p.x + w, p.y + h), U32(Pal::Gold, hov || live ? 0.9f : 0.35f), S(5));
            dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(p.x + (w - ks.x) / 2, p.y + (h - ks.y) / 2), U32(Pal::Gold), k);
            return pressed;
        };
        auto label = [](const char* what) {
            ImGui::SameLine(S(140)); ImGui::AlignTextToFramePadding();
            ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2); ImGui::TextUnformatted(what); ImGui::PopStyleColor();
        };
        for (int i = 0; i < Keys::Count; ++i) {
            if (i == Keys::Record && !Ui::recorder) continue;
            if (kIsTR456 && (i == Keys::Record || i == Keys::Scheme || i == Keys::SetupRec)) continue;
            ImGui::PushID(900 + i);
            bool live = Keys::capturing == i;
            std::string nm = live ? "Press a key" : KeyName(Keys::vk[i]);
            if (chip(nm.c_str(), live, true)) Keys::capturing = live ? -1 : i;
            label(Keys::what[i]);
            ImGui::PopID();
        }
        chip("ENTER", false, false); label("Confirm a rename");
        chip("ESC", false, false); label("Cancel a rename");
        Hint(Keys::capturing >= 0 ? "Press the new key. ESC cancels, BACKSPACE clears it."
                                  : "Click a key to change it. Game controls are paused while the menu is open.");
    }
    EndCard();
    });
    Sec("act", [&] {
    if (BeginCard("act", "Activity")) {
        const auto a = Activity();
        if (a.empty()) Hint("Nothing yet. Actions you take in the menu appear here.");
        int n = 0;
        for (int i = (int)a.size() - 1; i >= 0 && n < 14; --i, ++n) {
            ImGui::PushFont(Ui::fSmall); ImGui::PushStyleColor(ImGuiCol_Text, Pal::GoldLo);
            ImGui::TextUnformatted(a[i].when.c_str()); ImGui::PopStyleColor(); ImGui::PopFont();
            ImGui::SameLine(S(70));
            ImGui::PushStyleColor(ImGuiCol_Text, n == 0 ? Pal::Text : Pal::Text2);
            ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(a[i].text.c_str()); ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }
    }
    EndCard();
    });
    SecFlush();
}

static void PageSettings(const Snap& s) {
    Sec("ui", [&] {
    if (BeginCard("ui", "Interface")) {
        static float pendingScale = -1;
        if (pendingScale < 0) pendingScale = Ui::userScale;
        float sc = pendingScale * 100;
        if (StyledSliderFloat("Menu size", &sc, 75, 150, "%.0f%%")) pendingScale = roundf(sc / 5) * 5 / 100;
        if (ImGui::IsItemDeactivatedAfterEdit() && pendingScale != Ui::userScale) { Ui::userScale = pendingScale; Ui::rebuildFonts = true; }
        float op = Ui::menuOpacity * 100;
        if (StyledSliderFloat("Menu opacity", &op, 60, 100, "%.0f%%")) Ui::menuOpacity = op / 100;
        ImGui::Dummy(ImVec2(0, S(2)));
        Toggle("Animations", &Ui::animations, "Fades, sliding highlights and animated switches.");
        ImGui::Dummy(ImVec2(0, S(2)));
        if (Btn("Reset window position", BtnSecondary, ImVec2(0, 0), true)) Ui::resetPos = true;
        ImGui::SameLine();
        if (Btn("Restore defaults", BtnGhost, ImVec2(0, 0), true)) {
            Ui::menuOpacity = 0.96f; Ui::animations = true; Ui::hudOpacity = 0.88f; Ui::hudCorner = 0;
            if (Ui::userScale != 1.0f) { Ui::userScale = 1.0f; pendingScale = 1.0f; Ui::rebuildFonts = true; }
        }
        ImGui::SameLine();
        if (Btn("Reset card layout", BtnGhost, ImVec2(0, 0), true)) { Lay::order.clear(); Lay::closed.clear(); UiSaveSettings(); }
        Hint("Click a card's title to fold it. Drag a title to move the card up or down the page.");
    }
    EndCard();
    });
    Sec("about", [&] {
    if (BeginCard("about", "About")) {
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(4), S(6)));
        if (ImGui::BeginTable("ab", 2, ImGuiTableFlags_SizingStretchSame)) {
            ImGui::TableNextColumn(); Stat("Mod menu", TK_VERSION);
            ImGui::TableNextColumn(); Stat("Game detected", s.activeGame >= 0 ? GameLong(s.activeGame) : "\xE2\x80\x94");
            ImGui::TableNextColumn(); Stat("Game version", GameVersionText().c_str(), s.versionOk ? Pal::Text : Pal::Red);
            ImGui::TableNextColumn(); Stat("Settings file", "trr_modmenu.ini");
            ImGui::EndTable();
        }
        ImGui::PopStyleVar();
        Hint("Typeface: Inter (SIL Open Font License).");
    }
    EndCard();
    });
    SecFlush();
}

// ---------------------------------------------------------------- frame parts
static void DrawShadow(ImVec2 a, ImVec2 b, float rounding, float alpha) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    for (int i = 1; i <= 14; ++i) {
        float g = S((float)i * 2.0f);
        dl->AddRectFilled(ImVec2(a.x - g, a.y - g + S(12)), ImVec2(b.x + g, b.y + g + S(12)),
                          IM_COL32(0, 0, 0, (int)(16 * alpha * (1.0f - i / 15.0f))), rounding + g);
    }
}
static bool HeaderButton(const char* id, ImVec2 p, float sz, int kind) {
    ImGui::SetCursorScreenPos(p);
    bool r = ImGui::InvisibleButton(id, ImVec2(sz, sz));
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hov) dl->AddRectFilled(p, ImVec2(p.x + sz, p.y + sz), U32(ImVec4(1, 1, 1, 0.07f)), S(8));
    ImU32 c = U32(hov ? Pal::Text : Pal::Text2);
    ImVec2 cc(p.x + sz / 2, p.y + sz / 2); float r2 = S(5);
    if (kind == 0) dl->AddLine(ImVec2(cc.x - r2, cc.y), ImVec2(cc.x + r2, cc.y), c, S(1.6f));
    else { dl->AddLine(ImVec2(cc.x - r2, cc.y - r2), ImVec2(cc.x + r2, cc.y + r2), c, S(1.6f));
           dl->AddLine(ImVec2(cc.x - r2, cc.y + r2), ImVec2(cc.x + r2, cc.y - r2), c, S(1.6f)); }
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return r;
}
static float g_findRight = 0;   // right end of the search box, set by DrawHeader
static void DrawHeader(const Snap& s, ImVec2 wp, float ww, float hh) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cy = wp.y + hh * 0.5f;
    {   // logo: diamond outline with a filled diamond inside
        ImVec2 c(wp.x + S(18) + S(11), cy); float r = S(10);
        dl->AddQuad(ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y), U32(Pal::Gold), S(1.4f));
        float q = r * 0.46f, qh = r * 0.27f;
        dl->AddQuadFilled(ImVec2(c.x, c.y - q), ImVec2(c.x + qh, c.y), ImVec2(c.x, c.y + q), ImVec2(c.x - qh, c.y), U32(Pal::Gold));
    }
    float tx = wp.x + S(18) + S(22) + S(12);
    float th = Ui::fBrand->FontSize + Ui::fSmall->FontSize - S(2);
    dl->AddText(Ui::fBrand, Ui::fBrand->FontSize, ImVec2(tx, cy - th * 0.5f), U32(Pal::Text), "TimmyAkmed's Mod Menu");
    dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(tx, cy - th * 0.5f + Ui::fBrand->FontSize - S(2)), U32(Pal::Text2),
                kIsTR456 ? "Tomb Raider IV-VI Remastered" : "Tomb Raider I-III Remastered");
    // close
    float bs = S(30), bx = wp.x + ww - S(14) - bs;
    if (HeaderButton("##close", ImVec2(bx, cy - bs * 0.5f), bs, 1)) CloseMenu();
    // version, plain text
    ImFont* vf = Ui::fBtnS;
    ImVec2 vs = vf->CalcTextSizeA(vf->FontSize, FLT_MAX, 0, TK_VERSION);
    float vx = bx - S(12) - S(6) - vs.x;
    dl->AddText(vf, vf->FontSize, ImVec2(vx, cy - vs.y * 0.5f), U32(Pal::Text2), TK_VERSION);
    // game switch
    const char* games[] = {GameTag(0), GameTag(1), GameTag(2)};
    float bw[3], tot = 0; for (int i = 0; i < 3; ++i) { bw[i] = vf->CalcTextSizeA(vf->FontSize, FLT_MAX, 0, games[i]).x + S(24); tot += bw[i]; }
    float segH = S(32), segW = tot + S(4) + S(6), segX = vx - S(6) - S(12) - segW, segY = cy - segH * 0.5f;
    dl->AddRectFilled(ImVec2(segX, segY), ImVec2(segX + segW, segY + segH), U32(Pal::Panel), S(9));
    dl->AddRect(ImVec2(segX, segY), ImVec2(segX + segW, segY + segH), U32(Pal::Line), S(9), 0, S(1));
    int active = s.activeGame >= 0 && s.activeGame <= 2 ? s.activeGame : 1;
    float bx0[3]; { float x = segX + S(3); for (int i = 0; i < 3; ++i) { bx0[i] = x; x += bw[i] + S(2); } }
    float hl = AnimFloat("gamesel", (float)active, 12.0f);
    int i0 = std::min(2, (int)hl); float fr = hl - i0; int i1 = std::min(2, i0 + 1);
    float hx = bx0[i0] + (bx0[i1] - bx0[i0]) * fr, hw = bw[i0] + (bw[i1] - bw[i0]) * fr;
    dl->AddRectFilled(ImVec2(hx, segY + S(3)), ImVec2(hx + hw, segY + segH - S(3)), U32(Pal::Gold), S(6));
    for (int i = 0; i < 3; ++i) {
        ImVec2 p(bx0[i], segY + S(3));
        ImGui::SetCursorScreenPos(p); ImGui::PushID(i);
        bool clicked = ImGui::InvisibleButton("##g", ImVec2(bw[i], segH - S(6)));
        bool hov = ImGui::IsItemHovered();
        bool canGo = !kIsTR456 && s.activeGame >= 0 && s.versionOk;
        if (hov && canGo) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (hov) {
            if (canGo) ImGui::SetTooltip(i == active ? (s.title ? "%s: running" : "%s: back to its main menu") : "%s: go to its main menu", GameLong(i));
            else ImGui::SetTooltip(i == active && s.activeGame >= 0 ? "%s: running" : (kIsTR456 && i == 2) ? "%s: first port (Overview, Player and HUD)" : "%s: supported (start it from the launcher)", GameLong(i));
        }
        if (clicked && canGo && !(i == active && s.title)) {   // v8: to that game's main menu
            if (PracticeBusy()) Status("Wait for the current load to finish.");
            else { RequestGame(i); CloseMenu(); Status(std::string("Going to the ") + GameLong(i) + " main menu..."); }
        }
        ImGui::PopID();
        bool on = i == active;
        ImFont* gf = on ? Ui::fBtnS : Ui::fBtnS;
        ImVec2 ts = gf->CalcTextSizeA(gf->FontSize, FLT_MAX, 0, games[i]);
        ImU32 col = on ? Hex(0x17140F) : U32(hov ? Pal::Text : Pal::Text2);
        dl->AddText(gf, gf->FontSize, ImVec2(p.x + (bw[i] - ts.x) * 0.5f, p.y + (segH - S(6) - ts.y) * 0.5f), col, games[i]);
    }
    g_findRight = segX - S(12);
    dl->AddLine(ImVec2(wp.x + 1, wp.y + hh - 1), ImVec2(wp.x + ww - 1, wp.y + hh - 1), U32(Pal::Line), 1);
}
static void DrawSidebar(const Snap& s, float h) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
    struct NavGroup { const char* title; int n; int items[6]; };
    static const NavGroup groupsAll[] = {
        {"Main", 3, {0, 1, 15}}, {"Practice", 6, {4, 10, 11, 13, 12, 5}}, {"Fun", 2, {9, 14}}, {"Interface", 2, {6, 8}}};
    // TR4-6: Chaos isn't there yet
    static const NavGroup groups456[] = {{"Main", 2, {0, 1}}, {"Practice", 4, {4, 10, 11, 12}}, {"Interface", 2, {6, 8}}};
    static const NavGroup groups6[] = {{"Main", 2, {0, 1}}, {"Practice", 4, {4, 10, 11, 5}}, {"Interface", 2, {6, 8}}};   // TR6 so far
    if (Ui::page == 2 || Ui::page == 3) Ui::page = 1;   // v8: Weapons and Inventory live on the Lara page
    if (Ui::page == 7) Ui::page = 6;                     // v8: Miscellaneous lives on the HUD page
    struct { const NavGroup* b; const NavGroup* e; const NavGroup* begin() const { return b; } const NavGroup* end() const { return e; } } groups =
        IsTR6() && s.activeGame == 2 ? decltype(groups){groups6, groups6 + 3} :
        kIsTR456 ? decltype(groups){groups456, groups456 + 3} : decltype(groups){groupsAll, groupsAll + 4};
    if (IsTR6() && s.activeGame == 2 && !(Ui::page <= 1 || (Ui::page >= 3 && Ui::page <= 8) || Ui::page == 10 || Ui::page == 11)) Ui::page = 0;
    if (kIsTR456 && (Ui::page == 9 || (Ui::page == 5 && !(IsTR6() && s.activeGame == 2)))) Ui::page = 0;
    float itemH = S(30), gap = S(1), labelH = S(27), padX = S(8);
    float ys[16] = {}; float y = S(6);
    auto pinned = [](const NavGroup& g) { return !strcmp(g.title, "Interface"); };   // v8: kept at the bottom of the bar
    for (auto& g : groups) {
        if (pinned(g)) { float yb = h - S(6) - g.n * (itemH + gap); y = std::max(y + S(13), yb); }
        else y += labelH;
        for (int k = 0; k < g.n; ++k) { ys[g.items[k]] = y; y += itemH + gap; }
    }
    float target = ys[Ui::page];
    if (Ui::selY < 0) Ui::selY = target;
    Ui::selY = Approach(Ui::selY, target, 16.0f);
    ImVec2 ha(o.x + padX, o.y + Ui::selY), hb(o.x + w - padX, o.y + Ui::selY + itemH);
    dl->AddRectFilled(ha, hb, U32(Pal::Gold, 0.14f), S(8));
    for (auto& g : groups) {
        if (pinned(g)) dl->AddLine(ImVec2(o.x + padX + S(4), o.y + ys[g.items[0]] - S(7)), ImVec2(o.x + w - padX - S(4), o.y + ys[g.items[0]] - S(7)), U32(Pal::Line), 1);
        else dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(o.x + padX + S(10), o.y + ys[g.items[0]] - S(4) - Ui::fSmallB->FontSize), Hex(0x8F8B84), Tr(g.title));
        for (int k = 0; k < g.n; ++k) {
            int i = g.items[k];
            ImVec2 p(o.x + padX, o.y + ys[i]); float iw = w - padX * 2;
            ImGui::SetCursorScreenPos(p); ImGui::PushID(i);
            if (ImGui::InvisibleButton("##nav", ImVec2(iw, itemH)) && Ui::page != i) { Ui::page = i; Ui::pageAnim = 0; }
            bool hov = ImGui::IsItemHovered(); bool on = Ui::page == i;
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float hv = AnimFloat("hov", hov && !on ? 1.0f : 0.0f, 20.0f);
            if (hv > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + iw, p.y + itemH), U32(ImVec4(1, 1, 1, 0.05f * hv)), S(8));
            ImVec4 col = on ? Pal::Text : ImLerp(Pal::Text2, Pal::Text, hv);
            DrawIcon(dl, i, ImVec2(p.x + S(10) + S(8), p.y + itemH * 0.5f), S(7.5f), U32(on ? Pal::Gold : col));
            ImFont* f = on ? Ui::fSemi : Ui::fMed;
            dl->AddText(f, f->FontSize * 1.04f, ImVec2(p.x + S(36), p.y + (itemH - f->FontSize * 1.04f) * 0.5f), U32(col), kPages[i]);
            if (on) dl->AddCircleFilled(ImVec2(p.x + iw - S(10) - S(3), p.y + itemH * 0.5f), S(3), U32(Pal::Gold), 12);
            ImGui::PopID();
        }
    }
}
static void DrawFooter(ImVec2 p, float w, float h) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float r = ImGui::GetStyle().WindowRounding;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), U32(Pal::Panel, Ui::menuOpacity), r, ImDrawFlags_RoundCornersBottom);
    dl->AddLine(p, ImVec2(p.x + w, p.y), U32(Pal::Line), 1);
    std::string st = CurrentStatus();
    bool busy = PracticeBusy();
    float cy = p.y + h * 0.5f;
    ImFont* f = Ui::fSmall;
    if (busy || !st.empty()) {
        std::string text = busy ? PendingText() : st;
        float pulse = busy ? 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 6.0f) : 1.0f;
        dl->AddCircleFilled(ImVec2(p.x + S(19), cy), S(3), U32(busy ? Pal::Amber : Pal::Gold, pulse));
        dl->AddText(f, f->FontSize, ImVec2(p.x + S(28), cy - f->FontSize * 0.5f), U32(busy ? Pal::Amber : Pal::Text2), text.c_str());
        if (busy) {
            float tw = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, text.c_str()).x;
            ImGui::SetCursorScreenPos(ImVec2(p.x + S(38) + tw, cy - S(11)));
            if (Btn("Cancel", BtnSecondary, ImVec2(0, S(22)), true)) CancelPending();
        }
    }
    const char* hint = "hides the menu";
    ImVec2 hs = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, hint);
    float hx = p.x + w - S(16) - hs.x;
    dl->AddText(f, f->FontSize, ImVec2(hx, cy - hs.y * 0.5f), U32(Pal::Text2), hint);
    std::string mk = KeyName(Keys::vk[Keys::Menu]);
    float kw = KbdWidth(mk.c_str()), kh = Ui::fSmallB->FontSize + S(4);
    DrawKbd(dl, ImVec2(hx - S(5) - kw, cy - kh * 0.5f), mk.c_str(), Hex(0x3A3B41), U32(Pal::Text2));
}

// ---------------------------------------------------------------- HUD (menu closed)
// ---------------------------------------------------------------- trigger map overlay
static ImVec4 KindColor(int k) {
    switch (k) {
    case 1: return ImVec4(0.04f, 0.04f, 0.05f, 1);          // wall
    case 2: return ImVec4(0.20f, 0.24f, 0.30f, 1);          // portal
    case 3: return Pal::Red;                                // death
    case 4: return Pal::Gold;                               // trigger
    case 5: return ImVec4(0.93f, 0.55f, 0.20f, 1);          // pad
    case 6: return ImVec4(0.35f, 0.72f, 0.85f, 1);          // switch
    case 7: return ImVec4(0.66f, 0.50f, 0.90f, 1);          // key
    case 8: return Pal::Green;                              // pickup
    case 9: return ImVec4(0.62f, 0.45f, 0.30f, 1);          // heavy
    case 10: case 13: return ImVec4(0.55f, 0.35f, 0.38f, 1); // anti
    case 11: return ImVec4(0.90f, 0.35f, 0.25f, 1);         // combat
    case 12: return ImVec4(0.55f, 0.50f, 0.40f, 1);         // dummy
    case 14: return Pal::Text;                              // other
    default: return ImVec4(0.16f, 0.165f, 0.18f, 1);        // floor
    }
}
static const char* KindShort(int k) {
    static const char* n[] = {"Floor", "Wall", "Portal", "Death", "Trigger", "Pad", "Switch", "Key", "Pickup", "Heavy",
                              "Anti-pad", "Combat", "Dummy", "Anti-trig", "Special"};
    return k >= 0 && k <= 14 ? n[k] : "?";
}
static void DrawTrigMap6(const Snap& s, bool interactive = false) {
    Tr6TrigView v;
    float range = 1500.0f + 1000.0f * Ui::trigSize;
    if (!Tr6TriggerMap(v, range)) return;
    ImGuiIO& io = ImGui::GetIO();
    float box = S(170 + 70 * Ui::trigSize), pad = S(12), m = S(16);
    int cor = Ui::trigCorner;
    ImGui::SetNextWindowPos(ImVec2(cor & 1 ? io.DisplaySize.x - m : m, cor & 2 ? io.DisplaySize.y - m : m), ImGuiCond_Always,
                            ImVec2(cor & 1 ? 1.0f : 0.0f, cor & 2 ? 1.0f : 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(8), S(4)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, Ui::hudOpacity));
    ImGui::PushStyleColor(ImGuiCol_Border, A(Pal::Gold, 0.22f));
    ImGui::Begin(interactive ? "##trigmap6i" : "##trigmap6", nullptr, ImGuiWindowFlags_NoDecoration | (interactive ? ImGuiWindowFlags_NoMove : ImGuiWindowFlags_NoInputs) | ImGuiWindowFlags_AlwaysAutoResize |
                                         ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[96]; snprintf(b, sizeof b, "TRIGGERS  \xC2\xB7  %d NEARBY", (int)v.boxes.size());
    ImGui::PushFont(Ui::fSmallB); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Gold); ImGui::TextUnformatted(b); ImGui::PopStyleColor(); ImGui::PopFont();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float sc = box / (2 * range);
    auto P = [&](float x, float y) { return ImVec2(o.x + (x - v.lx + range) * sc, o.y + (v.ly + range - y) * sc); };
    dl->PushClipRect(o, ImVec2(o.x + box, o.y + box), true);
    dl->AddRectFilled(o, ImVec2(o.x + box, o.y + box), U32(ImVec4(1, 1, 1, 0.03f)), S(6));
    for (float g = -range; g <= range; g += 512) {   // faint 512-unit grid
        ImVec2 a = P(v.lx + g, v.ly - range), c = P(v.lx + g, v.ly + range); dl->AddLine(a, c, U32(ImVec4(1, 1, 1, 0.04f)));
        a = P(v.lx - range, v.ly + g); c = P(v.lx + range, v.ly + g); dl->AddLine(a, c, U32(ImVec4(1, 1, 1, 0.04f)));
    }
    int insideN = 0, insideIdx = -1; bool insideOn = false;
    const Tr6TrigBox* hov = nullptr;   // menu open: the trigger under the mouse (smallest one)
    if (interactive && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(o, ImVec2(o.x + box, o.y + box))) {
        ImVec2 mp = io.MousePos; float best = 0;
        for (auto& t : v.boxes) {
            ImVec2 a = P(t.x0, t.y1), c = P(t.x1, t.y0);
            if (mp.x < a.x - S(2) || mp.x > c.x + S(2) || mp.y < a.y - S(2) || mp.y > c.y + S(2)) continue;
            float ar = (t.x1 - t.x0) * (t.y1 - t.y0);
            if (!hov || ar < best) { hov = &t; best = ar; }
        }
    }
    for (int pass = 0; pass < 2; ++pass)
        for (auto& t : v.boxes) {
            if ((pass == 1) != t.inside) continue;
            ImVec2 a = P(t.x0, t.y1), c = P(t.x1, t.y0);
            ImVec4 col = t.inside ? Pal::Gold : t.active ? ImVec4(0.35f, 0.65f, 1.0f, 1) : ImVec4(0.55f, 0.55f, 0.6f, 1);
            dl->AddRectFilled(a, c, U32(col, t.inside ? 0.35f : t.active ? 0.18f : 0.08f), S(2));
            dl->AddRect(a, c, U32(col, t.active || t.inside ? 0.9f : 0.45f), S(2), 0, S(t.inside ? 2.0f : 1.2f));
            if (t.inside) { ++insideN; insideIdx = t.idx; insideOn = t.active; }
        }
    if (hov) {
        ImVec2 a = P(hov->x0, hov->y1), c = P(hov->x1, hov->y0);
        dl->AddRect(a - ImVec2(S(1), S(1)), c + ImVec2(S(1), S(1)), IM_COL32(255, 255, 255, 235), S(2), 0, S(2));
    }
    ImVec2 lp = P(v.lx, v.ly);
    auto dir = [](float deg) { float r = deg * 3.14159265f / 180; return ImVec2(sinf(r), -cosf(r)); };
    if (v.camOk) {
        float len = box * 0.45f;
        ImVec2 d1 = dir(v.camYaw - 30), d2 = dir(v.camYaw + 30), d0 = dir(v.camYaw);
        dl->AddTriangleFilled(lp, lp + d1 * len, lp + d2 * len, U32(ImVec4(1, 1, 1, 0.07f)));
        dl->AddLine(lp, lp + d0 * len, U32(ImVec4(1, 1, 1, 0.45f)), S(1));
    }
    if (v.yawOk) {
        ImVec2 f = dir(v.yaw), r(-f.y, f.x); float ar = S(8);
        dl->AddTriangleFilled(lp + f * ar, lp - f * (ar * 0.6f) + r * (ar * 0.6f), lp - f * (ar * 0.6f) - r * (ar * 0.6f), IM_COL32(255, 255, 255, 240));
        dl->AddCircle(lp, ar * 0.25f, U32(Pal::Bg), 12, S(1));
    } else {
        dl->AddCircleFilled(lp, S(5), IM_COL32(255, 255, 255, 240), 16);
        dl->AddCircle(lp, S(5), U32(Pal::Bg), 16, S(1.2f));
    }
    dl->PopClipRect();
    ImGui::Dummy(ImVec2(box, box));
    if (hov) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) Tr6TriggerCmd(hov->idx, 0);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) Tr6TriggerCmd(hov->idx, hov->active ? 2 : 1);
        ImGui::BeginTooltip();
        char t[96]; snprintf(t, sizeof t, "Trigger #%d  \xC2\xB7  %s", hov->idx, hov->active ? "enabled" : "disabled");
        ImGui::PushFont(Ui::fSmallB); ImGui::TextUnformatted(t); ImGui::PopFont();
        ImGui::PushFont(Ui::fSmall); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2);
        ImGui::TextUnformatted("Left click: fire it");
        ImGui::TextUnformatted(hov->active ? "Right click: disable it" : "Right click: enable it");
        ImGui::PopStyleColor(); ImGui::PopFont();
        ImGui::EndTooltip();
    }
    ImGui::PushFont(Ui::fSmall);
    {
        ImVec2 p0 = ImGui::GetCursorScreenPos(); float h = ImGui::GetTextLineHeight(), lx = 0;
        struct { const char* n; ImVec4 c; } L[] = {{"Enabled", ImVec4(0.35f, 0.65f, 1.0f, 1)}, {"Disabled", ImVec4(0.55f, 0.55f, 0.6f, 1)}, {"Lara inside", Pal::Gold}};
        for (auto& l : L) {
            ImVec2 p(p0.x + lx, p0.y);
            dl->AddRectFilled(ImVec2(p.x, p.y + h * 0.25f), ImVec2(p.x + h * 0.5f, p.y + h * 0.75f), U32(l.c), S(2));
            dl->AddText(ImVec2(p.x + h * 0.5f + S(5), p.y), U32(Pal::Text2), l.n);
            lx += ImGui::CalcTextSize(l.n).x + h * 0.5f + S(15);
        }
        ImGui::Dummy(ImVec2(box, h));
        ImGui::PushStyleColor(ImGuiCol_Text, insideN ? Pal::Gold : Pal::Text2);
        if (insideN) { char t[96]; snprintf(t, sizeof t, "Lara is in trigger #%d (%s)%s", insideIdx, insideOn ? "enabled" : "disabled", insideN > 1 ? " and others" : ""); ImGui::TextUnformatted(t); }
        else ImGui::TextUnformatted("Lara isn't in a trigger.");
        ImGui::PopStyleColor();
        if (interactive) { ImGui::PushStyleColor(ImGuiCol_Text, Pal::Text2); ImGui::TextUnformatted("Click a trigger: left fires, right enables / disables."); ImGui::PopStyleColor(); }
    }
    ImGui::PopFont();
    ImGui::End();
    ImGui::PopStyleColor(2); ImGui::PopStyleVar(3);
}
static void DrawTrigMap(const Snap& s) {
    if (s.tr6) { DrawTrigMap6(s); return; }
    TrigMapView v;
    if (!TriggerMap(v) || v.nx <= 0) return;
    ImGuiIO& io = ImGui::GetIO();
    float box = S(170 + 70 * Ui::trigSize);
    float cell = std::min(box / v.nx, box / v.nz); cell = std::min(cell, S(20));
    float mw = cell * v.nx, mh = cell * v.nz, pad = S(12);
    float m = S(16);
    int cor = Ui::trigCorner;
    ImGui::SetNextWindowPos(ImVec2(cor & 1 ? io.DisplaySize.x - m : m, cor & 2 ? io.DisplaySize.y - m : m), ImGuiCond_Always,
                            ImVec2(cor & 1 ? 1.0f : 0.0f, cor & 2 ? 1.0f : 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(8), S(4)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, Ui::hudOpacity));
    ImGui::PushStyleColor(ImGuiCol_Border, A(Pal::Gold, 0.22f));
    ImGui::Begin("##trigmap", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[96]; snprintf(b, sizeof b, "TRIGGERS  \xC2\xB7  ROOM %d", v.room);
    ImGui::PushFont(Ui::fSmallB); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Gold); ImGui::TextUnformatted(b); ImGui::PopStyleColor(); ImGui::PopFont();
    float w = std::max(mw, S(190));
    ImVec2 o = ImGui::GetCursorScreenPos(); o.x += (w - mw) * 0.5f;
    bool seen[16] = {}; uint8_t qseen = 0;
    for (int x = 0; x < v.nx; ++x)
        for (int z = 0; z < v.nz; ++z) {
            int k = v.kinds[x * v.nz + z] & 0x1F; seen[k & 15] = true;
            ImVec2 a(o.x + x * cell, o.y + (v.nz - 1 - z) * cell), c(a.x + cell, a.y + cell);
            dl->AddRectFilled(ImVec2(a.x + 0.5f, a.y + 0.5f), ImVec2(c.x - 0.5f, c.y - 0.5f), U32(KindColor(k), k >= 4 ? 0.85f : 1.0f), cell * 0.12f);
            if (v.kinds[x * v.nz + z] & 0x80 && k != 3) dl->AddRect(a, c, U32(Pal::Red), 0, 0, S(1.5f));   // trigger on a death floor
            uint8_t q = !kIsTR456 && Ui::qwopShow && x * v.nz + z < (int)v.qwop.size() ? v.qwop[x * v.nz + z] : 0;
            if (q) {                                                  // QWOP spot: violet diamond (filled = low ceiling)
                ImVec2 cc((a.x + c.x) * 0.5f, (a.y + c.y) * 0.5f); float rr = cell * 0.32f;
                ImVec2 dpt[4] = {ImVec2(cc.x, cc.y - rr), ImVec2(cc.x + rr, cc.y), ImVec2(cc.x, cc.y + rr), ImVec2(cc.x - rr, cc.y)};
                if (q & 1) dl->AddConvexPolyFilled(dpt, 4, IM_COL32(190, 120, 255, 230));
                if (q & 2) dl->AddPolyline(dpt, 4, IM_COL32(215, 170, 255, 255), ImDrawFlags_Closed, std::max(1.0f, cell * 0.09f));
                qseen |= q;
            }
        }
    ImGui::Dummy(ImVec2(w, mh));
    // camera view direction (cone) and Lara
    ImVec2 lp(o.x + v.laraX * cell, o.y + (v.nz - v.laraZ) * cell);
    auto dir = [](float deg) { float r = deg * 3.14159265f / 180; return ImVec2(sinf(r), -cosf(r)); };
    if (v.camOk) {
        float len = std::max(mw, mh) * 0.45f;
        ImVec2 d1 = dir(v.camYaw - 30), d2 = dir(v.camYaw + 30), d0 = dir(v.camYaw);
        dl->AddTriangleFilled(lp, lp + d1 * len, lp + d2 * len, U32(ImVec4(1, 1, 1, 0.07f)));
        dl->AddLine(lp, lp + d0 * len, U32(ImVec4(1, 1, 1, 0.45f)), S(1));
    }
    ImVec2 f = dir(v.laraYaw), r(-f.y, f.x); float ar = std::max(S(6), cell * 0.45f);
    dl->AddTriangleFilled(lp + f * ar, lp - f * (ar * 0.6f) + r * (ar * 0.6f), lp - f * (ar * 0.6f) - r * (ar * 0.6f), IM_COL32(255, 255, 255, 240));
    dl->AddCircle(lp, ar * 0.25f, U32(Pal::Bg), 12, S(1));
    // legend: only kinds present in this room
    ImGui::Dummy(ImVec2(0, S(2)));
    ImGui::PushFont(Ui::fSmall);
    {
        ImVec2 p0 = ImGui::GetCursorScreenPos(); float h = ImGui::GetTextLineHeight(), lx = 0, ly = 0;
        for (int k = 2; k <= 14; ++k) {
            if (!seen[k]) continue;
            float tw = ImGui::CalcTextSize(KindShort(k)).x + h * 0.5f + S(5);
            if (lx > 0 && lx + tw > w) { lx = 0; ly += h + S(3); }
            ImVec2 p(p0.x + lx, p0.y + ly);
            dl->AddRectFilled(ImVec2(p.x, p.y + h * 0.25f), ImVec2(p.x + h * 0.5f, p.y + h * 0.75f), U32(KindColor(k)), S(2));
            dl->AddText(ImVec2(p.x + h * 0.5f + S(5), p.y), U32(Pal::Text2), KindShort(k));
            lx += tw + S(10);
        }
        for (int qb = 1; qb <= 2; ++qb) {
            if (!(qseen & qb)) continue;
            const char* nm = qb == 1 ? "QWOP: low ceiling" : "QWOP spot";
            float tw = ImGui::CalcTextSize(nm).x + h * 0.5f + S(5);
            if (lx > 0 && lx + tw > w) { lx = 0; ly += h + S(3); }
            ImVec2 p(p0.x + lx, p0.y + ly), cc(p.x + h * 0.25f, p.y + h * 0.5f); float rr = h * 0.28f;
            ImVec2 dpt[4] = {ImVec2(cc.x, cc.y - rr), ImVec2(cc.x + rr, cc.y), ImVec2(cc.x, cc.y + rr), ImVec2(cc.x - rr, cc.y)};
            if (qb == 1) dl->AddConvexPolyFilled(dpt, 4, IM_COL32(190, 120, 255, 230)); else dl->AddPolyline(dpt, 4, IM_COL32(215, 170, 255, 255), ImDrawFlags_Closed, S(1.3f));
            dl->AddText(ImVec2(p.x + h * 0.5f + S(5), p.y), U32(Pal::Text2), nm);
            lx += tw + S(10);
        }
        ImGui::Dummy(ImVec2(w, lx > 0 || ly > 0 ? ly + h : 0));
    }
    ImGui::PopFont();
    // sector under Lara
    if (!v.here.empty()) {
        ImGui::Dummy(ImVec2(0, S(1)));
        ImGui::PushFont(Ui::fSmall); ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w);
        for (size_t i = 0; i < v.here.size() && i < 8; ++i) {
            ImGui::PushStyleColor(ImGuiCol_Text, i == 0 ? (v.hereKind >= 4 ? KindColor(v.hereKind) : Pal::Text2) : Pal::Text2);
            ImGui::TextUnformatted(i == 0 ? ("Under Lara: " + v.here[0]).c_str() : v.here[i].c_str());
            ImGui::PopStyleColor();
        }
        ImGui::PopTextWrapPos(); ImGui::PopFont();
    }
    ImGui::End();
    ImGui::PopStyleColor(2); ImGui::PopStyleVar(3);
}

// ---------------------------------------------------------------- 3D ghost overlay
struct Cam3 { float p[3], f[3], r[3], u[3], focal; ImVec2 c; };
static bool MakeCam(Cam3& k) {
    float tgt[3]; if (!CameraVectors(k.p, tgt)) return false;
    float f[3] = {tgt[0] - k.p[0], tgt[1] - k.p[1], tgt[2] - k.p[2]};
    float l = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); if (l < 1) return false;
    for (int i = 0; i < 3; ++i) k.f[i] = f[i] / l;
    float rl = sqrtf(k.f[2] * k.f[2] + k.f[0] * k.f[0]); if (rl < 1e-4f) return false;
    k.r[0] = k.f[2] / rl; k.r[1] = 0; k.r[2] = -k.f[0] / rl;                 // TR: x east, y down, z north
    k.u[0] = k.r[1] * k.f[2] - k.r[2] * k.f[1]; k.u[1] = k.r[2] * k.f[0] - k.r[0] * k.f[2]; k.u[2] = k.r[0] * k.f[1] - k.r[1] * k.f[0];
    ImGuiIO& io = ImGui::GetIO();
    k.c = ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    k.focal = k.c.x / tanf(g_ghost.fov * 0.5f * 3.14159265f / 180.0f);
    return true;
}
static bool Proj(const Cam3& k, float x, float y, float z, ImVec2& out, float* depth = nullptr) {
    float d[3] = {x - k.p[0], y - k.p[1], z - k.p[2]};
    float zc = d[0] * k.f[0] + d[1] * k.f[1] + d[2] * k.f[2]; if (zc < 50) return false;
    float xc = d[0] * k.r[0] + d[1] * k.r[1] + d[2] * k.r[2], yc = d[0] * k.u[0] + d[1] * k.u[1] + d[2] * k.u[2];
    out = ImVec2(k.c.x + xc / zc * k.focal, k.c.y - yc / zc * k.focal);
    if (depth) *depth = zc;
    return true;
}
// Lara's real model: every body part placed with its recorded matrix, flat-shaded grey,
// back faces dropped and drawn far-to-near so it reads as one see-through figure.
struct GhostRgb { float x, y, z; };
struct GhostTri { ImVec2 a, b, c; float d; ImU32 col; };
static bool DrawGhostModel(const Cam3& k, float ox, float oy, float oz, const GhostPose& pose, ImDrawList* dl, float alpha, const GhostRgb* tint = nullptr) {
    static std::vector<GhostTri> tris; tris.clear();
    static std::vector<std::array<float, 3>> wv; static std::vector<ImVec2> sv; static std::vector<char> ok;
    float L[3]; for (int i = 0; i < 3; ++i) L[i] = -k.f[i] * 0.75f + k.u[i] * 0.55f - k.r[i] * 0.35f;
    float ll = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]); for (float& x : L) x /= ll;
    GhostRgb base = tint ? *tint : GhostRgb{206, 210, 218};
    int parts = 0;
    for (int i = 0; i < 15; ++i) {
        const GhostMesh* g = GhostMeshGet(pose.mesh[i]); if (!g) continue;
        const int16_t* M = &pose.m[i * 12];
        auto X = [&](const float* v, float* o) {
            for (int r = 0; r < 3; ++r) o[r] = (M[r * 4] * v[0] + M[r * 4 + 1] * v[1] + M[r * 4 + 2] * v[2]) / 16384.0f + M[r * 4 + 3];
            o[0] += ox; o[1] += oy; o[2] += oz; };
        size_t n = g->v.size(); wv.resize(n); sv.resize(n); ok.resize(n);
        for (size_t j = 0; j < n; ++j) { X(g->v[j].data(), wv[j].data()); ok[j] = Proj(k, wv[j][0], wv[j][1], wv[j][2], sv[j]); }
        float cw[3]; X(g->c, cw);
        // which winding faces outwards: majority vote against the part's centre
        int out = 0; std::vector<std::array<float, 3>> nrm(g->tri.size());
        for (size_t t = 0; t < g->tri.size(); ++t) {
            const float *a = wv[g->tri[t][0]].data(), *b = wv[g->tri[t][1]].data(), *c = wv[g->tri[t][2]].data();
            float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            float nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2], nz = e1[0] * e2[1] - e1[1] * e2[0];
            nrm[t] = {nx, ny, nz};
            float m[3] = {(a[0] + b[0] + c[0]) / 3 - cw[0], (a[1] + b[1] + c[1]) / 3 - cw[1], (a[2] + b[2] + c[2]) / 3 - cw[2]};
            if (nx * m[0] + ny * m[1] + nz * m[2] > 0) ++out;
        }
        float sgn = out * 2 >= (int)g->tri.size() ? 1.0f : -1.0f;
        for (size_t t = 0; t < g->tri.size(); ++t) {
            int i0 = g->tri[t][0], i1 = g->tri[t][1], i2 = g->tri[t][2];
            if (!ok[i0] || !ok[i1] || !ok[i2]) continue;
            float* nn = nrm[t].data(); float l = sqrtf(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]); if (l < 1e-3f) continue;
            float nx = nn[0] * sgn / l, ny = nn[1] * sgn / l, nz = nn[2] * sgn / l;
            const float* a = wv[i0].data();
            if (nx * (k.p[0] - a[0]) + ny * (k.p[1] - a[1]) + nz * (k.p[2] - a[2]) <= 0) continue;     // facing away
            float sh = 0.42f + 0.58f * std::max(0.0f, nx * L[0] + ny * L[1] + nz * L[2]);
            float d = 0; for (int q : {i0, i1, i2}) { float dx = wv[q][0] - k.p[0], dy = wv[q][1] - k.p[1], dz = wv[q][2] - k.p[2]; d += dx * k.f[0] + dy * k.f[1] + dz * k.f[2]; }
            tris.push_back({sv[i0], sv[i1], sv[i2], d, IM_COL32((int)(base.x * sh), (int)(base.y * sh), (int)(base.z * sh), (int)(alpha * 255))});
        }
        ++parts;
    }
    if (parts < 8) return false;                     // model not readable: caller draws the simple figure
    std::sort(tris.begin(), tris.end(), [](const GhostTri& a, const GhostTri& b) { return a.d > b.d; });
    ImDrawListFlags fl = dl->Flags; dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (auto& t : tris) dl->AddTriangleFilled(t.a, t.b, t.c, t.col);
    dl->Flags = fl;
    return true;
}
// Ghost behind walls (v6.8): the line from the camera to the ghost goes through the level's room
// sectors; a stretch of 3+ samples (~400 units) that are in no room's open space is a wall or a
// floor. Visible when the head, chest or feet can be seen. Thin things (doors, objects) don't count.
static bool GhostSeen(const Cam3& k, float x, float y, float z) {
    for (float up : {720.0f, 420.0f, 60.0f}) {
        float d[3] = {x - k.p[0], y - up - k.p[1], z - k.p[2]};
        float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (len < 700) return true;
        int n = (int)(len / 136), run = 0; bool blocked = false;
        for (int i = 2; i < n - 1 && !blocked; ++i) {
            float t = (float)i / n;
            if (!OccOpen(k.p[0] + d[0] * t, k.p[1] + d[1] * t, k.p[2] + d[2] * t)) { if (++run >= 3) blocked = true; }
            else run = 0;
        }
        if (!blocked) return true;
    }
    return false;
}
static void DrawGhost3D() {
    Cam3 k; if (!MakeCam(k)) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (g_ghost.calibrate) {          // a ring at the real Lara's feet and a dot at head height
        float lp[3];
        if (LaraWorldPos(lp)) {
            ImVec2 a, b; float dz;
            for (int i = 0; i < 24; ++i) {
                float a0 = i * 6.2831853f / 24, a1 = (i + 1) * 6.2831853f / 24;
                if (Proj(k, lp[0] + cosf(a0) * 200, lp[1], lp[2] + sinf(a0) * 200, a) && Proj(k, lp[0] + cosf(a1) * 200, lp[1], lp[2] + sinf(a1) * 200, b))
                    dl->AddLine(a, b, IM_COL32(255, 200, 80, 230), 2);
            }
            auto now = LaraPoseNow(); GhostRgb gold{255, 196, 90};
            if (!(now && DrawGhostModel(k, lp[0], lp[1], lp[2], *now, dl, 0.40f, &gold)) && Proj(k, lp[0], lp[1] - 700, lp[2], a, &dz))
                dl->AddCircleFilled(a, std::max(3.0f, 60 * k.focal / dz), IM_COL32(255, 200, 80, 160));
        }
    }
    if (g_srState == 2 && !g_srRace.empty()) {   // speedrun: every raced ghost in its color, its name above
        uint32_t t = g_srNowIgt >= g_srStartIgt ? g_srNowIgt - g_srStartIgt : 0;
        bool occ = GhostRoomsReady(); float dt = std::min(0.1f, ImGui::GetIO().DeltaTime);
        for (auto& g : g_srRace) {
            if (!g.path || g.path->empty()) continue;
            bool done = t >= g.path->size();
            const GhostFrame& f = (*g.path)[std::min<size_t>(t, g.path->size() - 1)];
            bool seen = !occ || GhostSeen(k, (float)f.x, (float)f.y, (float)f.z);
            g.vis = seen ? std::min(1.0f, g.vis + dt * 6) : std::max(0.0f, g.vis - dt * 6);
            if (g.vis < 0.02f) continue;
            GhostRgb tint{(float)g.rgb[0], (float)g.rgb[1], (float)g.rgb[2]};
            bool drawn = f.pose && DrawGhostModel(k, (float)f.x, (float)f.y, (float)f.z, *f.pose, dl, (done ? 0.2f : 0.45f) * g.vis, &tint);
            ImVec2 h; float dz;
            if (Proj(k, (float)f.x, (float)f.y - 820, (float)f.z, h, &dz)) {
                if (!drawn) dl->AddCircleFilled(ImVec2(h.x, h.y + 40), std::max(4.0f, 70 * k.focal / dz), IM_COL32(g.rgb[0], g.rgb[1], g.rgb[2], (int)(140 * g.vis)));
                char lb[96]; if (done) { char tm[32]; SrFmt(tm, sizeof tm, g.ticks); snprintf(lb, sizeof lb, "%s  %s", g.name.c_str(), tm); } else snprintf(lb, sizeof lb, "%s", g.name.c_str());
                ImFont* lf = Ui::fSmallB; ImVec2 ts = lf->CalcTextSizeA(lf->FontSize, FLT_MAX, 0, lb);
                ImVec2 a(h.x - ts.x * 0.5f, h.y - ts.y);
                dl->AddRectFilled(ImVec2(a.x - 5, a.y - 2), ImVec2(a.x + ts.x + 5, a.y + ts.y + 2), IM_COL32(18, 18, 20, (int)(150 * g.vis)), 4);
                dl->AddText(lf, lf->FontSize, a, IM_COL32(g.rgb[0], g.rgb[1], g.rgb[2], (int)((done ? 150 : 235) * g.vis)), lb);
            }
        }
    }
    GhostView v; if (!GhostNow(v)) return;
    // path ahead
    ImVec2 prev; bool hp = false;
    for (auto& t : v.trail) {
        ImVec2 q; bool ok = Proj(k, t[0], t[1], t[2], q);
        if (ok && hp) dl->AddLine(prev, q, IM_COL32(200, 205, 215, 90), 2);
        prev = q; hp = ok;
    }
    static float cvis = 1;
    {   bool seen = !GhostRoomsReady() || GhostSeen(k, v.x, v.y, v.z); float dt = std::min(0.1f, ImGui::GetIO().DeltaTime);
        cvis = seen ? std::min(1.0f, cvis + dt * 6) : std::max(0.0f, cvis - dt * 6);
        if (cvis < 0.02f) return; }
    if (v.pose && DrawGhostModel(k, v.x, v.y, v.z, *v.pose, dl, (v.done ? 0.22f : 0.45f) * cvis)) {
        ImVec2 h; if (v.done && Proj(k, v.x, v.y - 800, v.z, h)) dl->AddText(ImVec2(h.x + 8, h.y), IM_COL32(230, 232, 240, 170), "ghost finished");
        return;
    }
    // body: a simple figure built from world points, so it scales and turns with the camera
    float yr = v.yaw * 3.14159265f / 180.0f, fx = sinf(yr), fz = cosf(yr), sx = fz, sz = -fx;   // forward / side
    auto P = [&](float side, float up, float fwd, ImVec2& o) {
        return Proj(k, v.x + sx * side + fx * fwd, v.y - up, v.z + sz * side + fz * fwd, o); };
    ImU32 body = IM_COL32(205, 210, 220, v.done ? 60 : 115), edge = IM_COL32(235, 238, 245, v.done ? 70 : 150);
    ImVec2 head, neck, hipL, hipR, footL, footR, shL, shR, handL, handR, kneeL, kneeR, nose;
    if (!P(0, 690, 0, head) || !P(0, 600, 0, neck)) return;
    float dz; ImVec2 tmp; Proj(k, v.x, v.y - 690, v.z, tmp, &dz);
    float px = k.focal / dz;                                // pixels per world unit at the ghost
    P(-75, 380, 0, hipL); P(75, 380, 0, hipR); P(-70, 0, 0, footL); P(70, 0, 0, footR);
    P(-65, 190, 20, kneeL); P(65, 190, 20, kneeR);
    P(-120, 560, 0, shL); P(120, 560, 0, shR); P(-150, 330, 30, handL); P(150, 330, 30, handR); P(0, 690, 110, nose);
    float limb = std::max(2.0f, 55 * px);
    auto seg = [&](ImVec2 a, ImVec2 b, float w) { dl->AddLine(a, b, body, w); };
    seg(hipL, kneeL, limb); seg(kneeL, footL, limb * 0.85f); seg(hipR, kneeR, limb); seg(kneeR, footR, limb * 0.85f);
    seg(shL, handL, limb * 0.7f); seg(shR, handR, limb * 0.7f);
    ImVec2 torso[4] = {shL, shR, hipR, hipL};
    dl->AddConvexPolyFilled(torso, 4, body);
    dl->AddPolyline(torso, 4, edge, ImDrawFlags_Closed, 1.2f);
    seg(neck, ImVec2((shL.x + shR.x) * 0.5f, (shL.y + shR.y) * 0.5f), limb * 0.6f);
    float hr = std::max(3.0f, 85 * px);
    dl->AddCircleFilled(head, hr, body, 20); dl->AddCircle(head, hr, edge, 20, 1.2f);
    dl->AddLine(head, nose, edge, 1.5f);                     // facing
    // ground ring under the ghost
    ImVec2 a, b;
    for (int i = 0; i < 20; ++i) {
        float a0 = i * 6.2831853f / 20, a1 = (i + 1) * 6.2831853f / 20;
        if (Proj(k, v.x + cosf(a0) * 160, v.y, v.z + sinf(a0) * 160, a) && Proj(k, v.x + cosf(a1) * 160, v.y, v.z + sinf(a1) * 160, b))
            dl->AddLine(a, b, IM_COL32(200, 205, 215, 80), 1.5f);
    }
    if (v.done) dl->AddText(ImVec2(head.x + hr + 4, head.y - 8), IM_COL32(230, 232, 240, 160), "ghost finished");
}

static void DrawHud(const Snap& s) {
    ImGuiIO& io = ImGui::GetIO();
    float m = S(14);
    ImVec2 pos(Ui::hudCorner & 1 ? io.DisplaySize.x - m : m, Ui::hudCorner & 2 ? io.DisplaySize.y - m : m);
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always, ImVec2(Ui::hudCorner & 1 ? 1.0f : 0.0f, Ui::hudCorner & 2 ? 1.0f : 0.0f));
    {   // locked width: the widest line each shown row can reach, so changing numbers never resize the box
        auto tw = [](ImFont* f, const char* t) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, t).x; };
        float w = S(236);
        w = std::max(w, tw(Ui::fBig, "0:00:00.00"));
        if (Ui::hudTotal) w = std::max(w, tw(Ui::fSmall, "Total  0:00:00.00"));
        if (Ui::hudHp) w = std::max(w, tw(Ui::fSmall, "100.0%  \xC2\xB7  1000 HP  \xC2\xB7  LOCKED"));
        if (Ui::hudPos) { w = std::max(w, tw(Ui::fSmall, "X -000000   Y -00000   Z -000000")); w = std::max(w, tw(Ui::fSmall, "Room 000   \xC2\xB7   000\xC2\xB0")); }
        if (Ui::hudCamera) w = std::max(w, tw(Ui::fSmall, "Camera -000.0\xC2\xB0  pitch -00.0\xC2\xB0   \xC2\xB7   Lara 000.0\xC2\xB0"));
        if (Ui::hudSpeed) w = std::max(w, tw(Ui::fSmall, "Speed -000   Fall -000   State 000"));
        if (Ui::hudStats) { w = std::max(w, tw(Ui::fSmall, "Kills 000   Secrets 0/3   Pickups 000")); w = std::max(w, tw(Ui::fSmall, "Ammo 00000   Hits 00000   Medis 000"));
                            w = std::max(w, tw(Ui::fSmall, "Enemies left 000   Items left 000")); }
        w += S(16) * 2 + S(4);
        ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, FLT_MAX));
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16), S(12)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(8), S(5)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, Ui::hudOpacity));
    ImGui::PushStyleColor(ImGuiCol_Border, Pal::Line);
    ImGui::Begin("##hud", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize |
                                    ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[64];
    bool ready = s.activeGame >= 0 && s.versionOk;
    if (!ready || s.title || !s.lara) {
        ImGui::PushFont(Ui::fSmallB); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Gold);
        ImGui::TextUnformatted("TIMMYAKMED'S MOD MENU"); ImGui::PopStyleColor(); ImGui::PopFont();
        Label(!ready ? (s.activeGame >= 0 ? "Unsupported game version" : "Waiting for a game") : "Title screen");
    } else {
        {   // level name, room at the right
            ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
            FitText(dl, Ui::fSmall, p, w - (Ui::hudPos && !s.tr6 ? S(70) : 0), U32(Pal::Text2), Tr(LevelName(s.level)));
            if (Ui::hudPos && !s.tr6) {
                char rn[16]; snprintf(rn, sizeof rn, "%d", s.room);
                ImFont* fb = Ui::fSmallB; float nw = fb->CalcTextSizeA(fb->FontSize, FLT_MAX, 0, rn).x, lw = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, "Room ").x;
                dl->AddText(fb, fb->FontSize, ImVec2(p.x + w - nw, p.y + S(0.5f)), U32(Pal::Gold), rn);
                dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p.x + w - nw - lw, p.y), U32(Pal::Text2), "Room ");
            }
            ImGui::Dummy(ImVec2(w, Ui::fSmall->FontSize));
        }
        if (kIsTR456) { if (Ui::hudTotal) { FmtIgt(b, sizeof b, s.total); ImGui::PushFont(Ui::fBig); ImGui::TextUnformatted(b); ImGui::PopFont(); } }
        else if (Ui::hudTimer) { FmtIgt(b, sizeof b, s.igt); ImGui::PushFont(Ui::fBig); ImGui::TextUnformatted(b); ImGui::PopFont(); }
        if (!kIsTR456 && Ui::hudTotal && s.hasTotal) { FmtIgt(b, sizeof b, s.total); char t[80]; snprintf(t, sizeof t, "Total  %s", b); Label(t, Pal::Text2); }
        if (Ui::hudHp) {
            float pct = s.hp / 10.0f;
            snprintf(b, sizeof b, g_lockHp ? "%.0f%%  locked" : "%.0f%%", pct);
            float tw = Ui::fSmallB->CalcTextSizeA(Ui::fSmallB->FontSize, FLT_MAX, 0, b).x;
            ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = Ui::fSmallB->FontSize;
            ImGui::BeginGroup(); ImGui::PushItemWidth(w - tw - S(10));
            ImGui::BeginChild("##hpb", ImVec2(w - tw - S(10), h), 0, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoScrollbar); HpBar(pct, h); ImGui::EndChild();
            ImGui::PopItemWidth(); ImGui::EndGroup();
            dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, ImVec2(p.x + w - tw, p.y), U32(HpColor(pct)), b);
        }
        if (Ui::hudPos) {
            if (s.tr6) { snprintf(b, sizeof b, "X %.2f   Y %.2f   Z %.2f", s.fx, s.fy, s.fz); Label(b, Pal::Text2); }
            else {
            snprintf(b, sizeof b, "X %d   Y %d   Z %d", s.x, s.y, s.z); Label(b, Pal::Text2);
            snprintf(b, sizeof b, "Facing %.0f\xC2\xB0", s.facing); Label(b, Pal::Text2);
            }
        }
        if (Ui::hudCamera) {
            if (s.camOk) snprintf(b, sizeof b, "Camera %.1f\xC2\xB0  pitch %.1f\xC2\xB0   \xC2\xB7   Lara %.1f\xC2\xB0", s.camYaw, s.camPitch, s.facing);
            else snprintf(b, sizeof b, "Lara %.1f\xC2\xB0", s.facing);
            Label(b, Pal::Text);
        }
        if (Ui::hudSpeed && !s.tr6) { snprintf(b, sizeof b, "Speed %d   Fall %d   State %d", s.speed, s.fall, s.state); Label(b, Pal::Text2); }
        if (Ui::hudStats && !s.tr6) {
            snprintf(b, sizeof b, IsTR2() ? "Kills %u   Secrets %d/3   Pickups %d" : "Kills %u   Secrets %d   Pickups %d", s.kills, s.secrets, s.pickups); Label(b, Pal::Text2);
            snprintf(b, sizeof b, "Ammo %u   Hits %u   Medis %d", s.ammo, s.hits, s.medis); Label(b, Pal::Text2);
            if (s.enemiesLeft >= 0) { snprintf(b, sizeof b, "Enemies left %d   Items left %d", s.enemiesLeft, s.itemsLeft); Label(b, Pal::Text2); }
        }
        if (CmpWiz::step) {
            char t[160];
            const char* w = CmpWiz::mode ? "TRAINING SETUP" : "COMPARE SETUP";
            if (CmpWiz::step == 1) snprintf(t, sizeof t, "%s  \xC2\xB7  press %s to place the start save", w, Keys::vk[Keys::Save] ? KeyName(Keys::vk[Keys::Save]).c_str() : "the save key");
            else if (CmpWiz::step == 2) snprintf(t, sizeof t, "%s  \xC2\xB7  open the menu to pick %s", w, CmpWiz::mode ? "the success point" : "a finish line");
            else snprintf(t, sizeof t, "%s  \xC2\xB7  press ENTER %s", w, CmpWiz::mode ? "where the scenario succeeds" : "at the finish line");
            ImGui::PushFont(Ui::fSemi); ImGui::PushStyleColor(ImGuiCol_Text, Pal::Gold); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(t); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); ImGui::PopFont();
        }
        ChaosInfo ci = ChaosState();
        if (ci.active) {
            char t[160]; int k = snprintf(t, sizeof t, "CHAOS  \xC2\xB7  Lara %d%%", ci.laraPct);
            if (ci.nextSpawn >= 0) k += snprintf(t + k, sizeof t - k, "  \xC2\xB7  enemy in %ds", ci.nextSpawn);
            if (ci.nextTp >= 0) k += snprintf(t + k, sizeof t - k, "  \xC2\xB7  warp in %ds", ci.nextTp);
            ImGui::PushTextWrapPos(0); Label(t, Pal::Red); ImGui::PopTextWrapPos();
        }
    }
    std::string st = PracticeBusy() ? (CompareLoading() || g_practicing ? std::string() : PendingText()) : HudStatus();
    if (!st.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, PracticeBusy() ? Pal::Amber : Pal::Gold);
        ImGui::PushFont(Ui::fSmall); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(st.c_str()); ImGui::PopTextWrapPos(); ImGui::PopFont();
        ImGui::PopStyleColor();
    }
    ImGui::End();
    ImGui::PopStyleColor(2); ImGui::PopStyleVar(3);
}

// ---------------------------------------------------------------- input display
static bool TrainingActive() { CompareInfo t = CompareState(); return g_practicing || (t.mode == 1 && (t.running || t.pending || t.restartIn >= 0)); }
static bool SetupViewing();
static bool InputDisplayWanted(const Snap& s) {
    return Ui::inpShow && !kIsTR456 && s.versionOk && !s.title && s.lara && (Ui::inpAlways || TrainingActive());
}
// edit = menu open: the box can be dragged and shows a frame.
static void DrawInputs(const Snap& s, bool edit) {
    uint32_t in = 0; int scheme = -1; bool ok;
    if (SetupViewing()) { SetupRun r = SetupState(); in = r.shown; scheme = r.scheme; ok = true; }   // the recorded setup's buttons
    else {
        ok = LogicalInputs(in, scheme);          // the player's own keys / buttons, for the scheme in use
        if (!ok) ok = GameInputBits(in);
    }
    ImGuiIO& io = ImGui::GetIO();
    float k = Ui::scale * Ui::inpScale, key = 30 * k, gap = 4 * k, bw = 60 * k;
    struct B { const char* t; uint32_t bit; };
    std::vector<B> bt = {{"JUMP", 0x10}, {"ACTION", 0x40}, {"DRAW", 0x20}, {"ROLL", 0x1000},
                         {"WALK", 0x80}, {"LOOK", 0x200}};   // sidesteps: WALK + a direction
    if (s.activeGame >= 1) bt.push_back({"FLARE", 0x80000});
    if (s.activeGame == 2) { bt.push_back({"CROUCH", 0x20000000}); bt.push_back({"SPRINT", 0x40000000}); }
    // Modern controls: left click (by default) shoots and grabs, its own input (0x2000000). With
    // Tank controls ACTION does both, so the box only shows for Modern.
    if (scheme == 1) bt.push_back({"SHOOT/GRAB", 0x2000000});
    int rows = ((int)bt.size() + 3) / 4;
    float pad = 10 * k;
    float tagH = scheme >= 0 ? Ui::fSmall->FontSize * 0.8f * Ui::inpScale + gap : 0;   // "TANK" / "MODERN" under the arrows
    ImVec2 size(pad * 2 + key * 3 + gap * 2 + gap * 3 + bw * 4 + gap * 3, pad * 2 + std::max(key * 2 + gap + tagH, rows * key + (rows - 1) * gap));
    static bool wasEdit = false;
    ImVec2 want(Ui::inpX * io.DisplaySize.x, Ui::inpY * io.DisplaySize.y);
    want.x = std::min(want.x, io.DisplaySize.x - size.x); want.y = std::min(want.y, io.DisplaySize.y - size.y);
    ImGui::SetNextWindowPos(want, edit && wasEdit ? ImGuiCond_Once : ImGuiCond_Always);
    wasEdit = edit;
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10 * k);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, Ui::hudOpacity * 0.9f));
    ImGui::PushStyleColor(ImGuiCol_Border, edit ? A(Pal::Gold, 0.8f) : A(Pal::Gold, 0.18f));
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    if (!edit) fl |= ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove;
    ImGui::Begin("##inputs", nullptr, fl);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetWindowPos();
    if (edit) {
        ImVec2 p = ImGui::GetWindowPos();
        if (ImGui::IsWindowHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        if (fabsf(p.x - want.x) > 0.5f || fabsf(p.y - want.y) > 0.5f) {
            Ui::inpX = std::max(0.0f, p.x / io.DisplaySize.x); Ui::inpY = std::max(0.0f, p.y / io.DisplaySize.y);
        }
    }
    auto box = [&](ImVec2 a, ImVec2 b, bool on) {
        dl->AddRectFilled(a, b, on ? U32(Pal::Gold) : U32(ImVec4(0.16f, 0.16f, 0.18f, 0.95f)), 6 * k);
        dl->AddRect(a, b, on ? U32(Pal::GoldHi) : U32(Pal::Line), 6 * k, 0, std::max(1.0f, k));
    };
    ImU32 offTxt = U32(Pal::Text2), onTxt = IM_COL32(24, 20, 14, 255);
    // arrows: up on top, left / down / right below
    float ax = o.x + pad, ay = o.y + pad;
    struct Ar { int col, row; uint32_t bit; int dir; } ar[] = {{1, 0, 1, 0}, {0, 1, 4, 3}, {1, 1, 2, 2}, {2, 1, 8, 1}};
    for (auto& r : ar) {
        ImVec2 a(ax + r.col * (key + gap), ay + r.row * (key + gap)), b(a.x + key, a.y + key);
        bool on = (in & r.bit) != 0; box(a, b, on);
        ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float t = key * 0.22f;
        ImU32 col = on ? onTxt : offTxt;
        if (r.dir == 0) dl->AddTriangleFilled(ImVec2(c.x, c.y - t), ImVec2(c.x + t, c.y + t * 0.7f), ImVec2(c.x - t, c.y + t * 0.7f), col);
        if (r.dir == 2) dl->AddTriangleFilled(ImVec2(c.x, c.y + t), ImVec2(c.x - t, c.y - t * 0.7f), ImVec2(c.x + t, c.y - t * 0.7f), col);
        if (r.dir == 3) dl->AddTriangleFilled(ImVec2(c.x - t, c.y), ImVec2(c.x + t * 0.7f, c.y - t), ImVec2(c.x + t * 0.7f, c.y + t), col);
        if (r.dir == 1) dl->AddTriangleFilled(ImVec2(c.x + t, c.y), ImVec2(c.x - t * 0.7f, c.y + t), ImVec2(c.x - t * 0.7f, c.y - t), col);
    }
    float bx = ax + key * 3 + gap * 2 + gap * 3;
    ImFont* f = Ui::fSmallB; float fs = f->FontSize * Ui::inpScale;
    for (size_t i = 0; i < bt.size(); ++i) {
        ImVec2 a(bx + (i % 4) * (bw + gap), ay + (i / 4) * (key + gap)), b(a.x + bw, a.y + key);
        bool on = (in & bt[i].bit) != 0; box(a, b, on);
        float fz = fs; ImVec2 ts = f->CalcTextSizeA(fz, FLT_MAX, 0, bt[i].t);
        if (ts.x > bw - 6 * k) { fz *= (bw - 6 * k) / ts.x; ts = f->CalcTextSizeA(fz, FLT_MAX, 0, bt[i].t); }   // long names shrink to fit
        dl->AddText(f, fz, ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f), on ? onTxt : offTxt, bt[i].t);
    }
    if (!ok) dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(o.x + pad, o.y + size.y - pad - Ui::fSmall->FontSize), U32(Pal::Red), "Inputs unavailable");
    else if (scheme >= 0) {   // which scheme is read, small, bottom left under the arrows
        const char* t = scheme ? "MODERN" : "TANK"; float sz = Ui::fSmall->FontSize * 0.8f * Ui::inpScale;
        float tw = Ui::fSmall->CalcTextSizeA(sz, FLT_MAX, 0, t).x;
        dl->AddText(Ui::fSmall, sz, ImVec2(ax + (key * 3 + gap * 2 - tw) * 0.5f, ay + key * 2 + gap * 2), U32(Pal::Text2), t);
    }
    if (edit) {
        const char* t = "Drag to move";
        ImVec2 ts = Ui::fSmallB->CalcTextSizeA(Ui::fSmallB->FontSize, FLT_MAX, 0, t);
        ImVec2 a(o.x + size.x - ts.x - S(14), o.y - ts.y - S(8));
        dl->PushClipRectFullScreen();
        dl->AddRectFilled(ImVec2(a.x - S(6), a.y - S(3)), ImVec2(a.x + ts.x + S(6), a.y + ts.y + S(3)), U32(Pal::Gold), S(4));
        dl->AddText(Ui::fSmallB, Ui::fSmallB->FontSize, a, IM_COL32(24, 20, 14, 255), t);
        dl->PopClipRect();
    }
    ImGui::End();
    ImGui::PopStyleColor(2); ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------- training bar
static ImVec4 RateColor(float pct) {   // 0% red -> 50% amber -> 100% green
    float t = std::max(0.0f, std::min(1.0f, pct / 100.0f));
    return t < 0.5f ? ImLerp(Pal::Red, Pal::Amber, t * 2) : ImLerp(Pal::Amber, Pal::Green, (t - 0.5f) * 2);
}
static bool SetupUiActive();
static void DrawTrainingBar(const Snap& s, float y0) {
    if (!g_practicing || SetupUiActive() || !s.versionOk || s.title || !s.lara) return;
    ImGuiIO& io = ImGui::GetIO();
    CompareInfo cm = CompareState();
    auto& rs = TrainerRuns();
    bool live = cm.running && cm.mode == 1;
    // stats: the saved trick's lifetime numbers, or this session's
    int ok = 0, n = 0, streak = 0; const char* name = "Training Scenario";
    for (auto& r : rs) { ok += r.ok; streak = r.ok ? streak + 1 : 0; } n = (int)rs.size();
    if (g_trickCur >= 0 && g_trickCur < (int)g_tricks.size()) { const Trick& t = g_tricks[g_trickCur]; ok = t.ok; n = t.n; name = t.name.c_str(); }
    float pct = n ? ok * 100.0f / n : 0;
    char tm[32];
    if (live) FmtSec(tm, sizeof tm, cm.elapsed);
    else if (!rs.empty()) FmtSec(tm, sizeof tm, rs.back().ticks);
    else snprintf(tm, sizeof tm, "0.00s");
    char rate[32], cnt[64], last[64] = "";
    snprintf(rate, sizeof rate, "%.0f%%", pct);
    snprintf(cnt, sizeof cnt, "  clear rate   \xC2\xB7   %d / %d   \xC2\xB7   streak %d", ok, n, streak);
    if (!live && !rs.empty()) snprintf(last, sizeof last, "%s", rs.back().ok ? "SUCCESS" : "FAIL");
    ImFont* fH = Ui::fBig; ImFont* fT = Ui::fHuge; ImFont* fB = Ui::fSemi;
    float wH = fH->CalcTextSizeA(fH->FontSize, FLT_MAX, 0, name).x, wT = fT->CalcTextSizeA(fT->FontSize, FLT_MAX, 0, "000.00s").x, gap = S(14);
    float wR = fB->CalcTextSizeA(fB->FontSize, FLT_MAX, 0, rate).x, wC = fB->CalcTextSizeA(fB->FontSize, FLT_MAX, 0, cnt).x;
    float inner = std::max(wH + gap + wT, wR + wC);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, y0), ImGuiCond_Always, ImVec2(0.5f, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, S(2)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, std::max(0.75f, Ui::hudOpacity)));
    ImGui::PushStyleColor(ImGuiCol_Border, A(Pal::Gold, 0.3f));
    ImGui::Begin("##trnbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize |
                                       ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings);
    ImGui::Dummy(ImVec2(inner, 0));
    float x0 = ImGui::GetCursorPosX();
    {   // trick name + attempt timer
        float y = ImGui::GetCursorPosY(), wt = fT->CalcTextSizeA(fT->FontSize, FLT_MAX, 0, tm).x;
        float left = x0 + (inner - (wH + gap + wT)) * 0.5f;
        ImGui::SetCursorPos(ImVec2(left, y + (fT->FontSize - fH->FontSize) * 0.62f));
        ImGui::PushFont(fH); ImGui::TextUnformatted(name); ImGui::PopFont();
        ImGui::SetCursorPos(ImVec2(left + wH + gap + (wT - wt) * 0.5f, y));
        ImVec4 tc = live ? Pal::Gold : last[0] ? (rs.back().ok ? Pal::Green : Pal::Red) : Pal::Text2;
        ImGui::PushFont(fT); ImGui::PushStyleColor(ImGuiCol_Text, tc); ImGui::TextUnformatted(tm); ImGui::PopStyleColor(); ImGui::PopFont();
    }
    {   // clear rate, red -> green
        ImGui::SetCursorPosX(x0 + (inner - (wR + wC)) * 0.5f);
        ImGui::PushFont(fB);
        ImGui::TextColored(n ? RateColor(pct) : Pal::Text2, "%s", rate); ImGui::SameLine(0, 0);
        ImGui::TextColored(Pal::Text2, "%s", cnt);
        ImGui::PopFont();
    }
    ImVec2 wp = ImGui::GetWindowPos(), wsz = ImGui::GetWindowSize();
    ImGui::End();
    ImGui::PopStyleColor(2); ImGui::PopStyleVar(3);
    char below[96];
    if (cm.pending || PracticeBusy()) snprintf(below, sizeof below, "Loading the start save...");
    else if (!live && last[0]) snprintf(below, sizeof below, "%s   \xC2\xB7   ENTER to stop practicing", last);
    else snprintf(below, sizeof below, "ENTER to stop practicing");
    ImDrawList* fg = ImGui::GetForegroundDrawList(); ImFont* f = Ui::fSemi;
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, below);
    ImVec2 p(wp.x + (wsz.x - ts.x) * 0.5f, wp.y + wsz.y + S(6));
    fg->AddRectFilled(ImVec2(p.x - S(10), p.y - S(3)), ImVec2(p.x + ts.x + S(10), p.y + ts.y + S(3)), U32(Pal::Bg, 0.7f), S(8));
    fg->AddText(f, f->FontSize, p, U32(Pal::Gold), below);
}


// v8.2: where the running game's expansion starts in its level list (0 = none), and its name
static int ExpansionStart() { int g = g_gameIdx; return kIsTR456 ? 0 : g == 0 ? 16 : g == 1 ? 19 : g == 2 ? 21 : 0; }
static const char* ExpansionName() { int g = g_gameIdx; return g == 0 ? "Unfinished Business" : g == 1 ? "The Golden Mask" : "The Lost Artifact"; }
// v8.2: every level of the game as a compact list (two columns when there's room): its number, its
// name and how many things are saved there, shown right away. The level being played is marked.
// Returns the level clicked, or -3.
static int LevelGrid(const Snap& s, const std::map<int, int>& per, const char* one, const char* many) {
    std::vector<int> lv;
    int cnt = LevelSelectCount();
    if (per.count(-1)) lv.push_back(-1);
    for (int l = 0; l < cnt; ++l) if (strcmp(LevelName(l), "?") != 0) lv.push_back(l);
    for (auto& kv : per) if (kv.first >= cnt) lv.push_back(kv.first);
    int total = 0, used = 0; for (auto& kv : per) if (kv.second > 0) { total += kv.second; ++used; }
    {   // summary
        char sm[96];
        if (total) snprintf(sm, sizeof sm, "%d %s in %d level%s", total, total > 1 ? many : one, used, used > 1 ? "s" : "");
        else snprintf(sm, sizeof sm, "Nothing saved yet");
        Label(sm, Pal::Text2);
        ImGui::Dummy(ImVec2(0, S(2)));
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float full = ImGui::GetContentRegionAvail().x, gap = S(14), rowH = S(36);
    int cols = full > S(600) ? 2 : 1; float colW = (full - gap * (cols - 1)) / cols;
    int hit = -3;
    ImFont* fN = Ui::fMed; ImFont* fS = Ui::fSmall; ImFont* fB = Ui::fSmallB;
    // v8.2: the expansion's levels come after a thin line with its name
    int exp = ExpansionStart(); std::vector<int> all = lv, grp[2];
    for (int l : all) grp[exp > 0 && l >= exp && l < cnt ? 1 : 0].push_back(l);
    for (int gi = 0; gi < 2; ++gi) {
    lv = grp[gi]; if (lv.empty()) continue;
    if (gi == 1) {
        ImGui::Dummy(ImVec2(0, S(6)));
        ImVec2 p0 = ImGui::GetCursorScreenPos(); const char* en = ExpansionName();
        ImVec2 ts = fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, en);
        dl->AddText(fS, fS->FontSize, ImVec2(p0.x + S(12), p0.y), U32(Pal::Text2, 0.8f), en);
        dl->AddLine(ImVec2(p0.x + S(24) + ts.x, p0.y + ts.y * 0.5f + 0.5f), ImVec2(p0.x + full, p0.y + ts.y * 0.5f + 0.5f), U32(Pal::Line), S(1));
        ImGui::Dummy(ImVec2(full, ts.y + S(4)));
    }
    int rows = ((int)lv.size() + cols - 1) / cols;
    ImVec2 o = ImGui::GetCursorScreenPos();
    for (int i = 0; i < (int)lv.size(); ++i) {
        int l = lv[i], c = i / rows, r = i % rows;
        auto it = per.find(l); int n = it == per.end() ? 0 : it->second;
        bool cur = l == s.level && !s.title && s.lara;
        ImVec2 a(o.x + c * (colW + gap), o.y + r * rowH), b(a.x + colW, a.y + rowH);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(7700 + l);
        if (ImGui::InvisibleButton("##lv", ImVec2(colW, rowH))) hit = l;
        bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::PopID();
        if (hov) dl->AddRectFilled(a, b, U32(Pal::Line), S(6));
        else if (r + 1 < rows && i + 1 < (int)lv.size()) dl->AddLine(ImVec2(a.x + S(8), b.y - 0.5f), ImVec2(b.x - S(8), b.y - 0.5f), U32(Pal::Line, 0.7f), S(1));
        if (cur) dl->AddRectFilled(ImVec2(a.x, a.y + S(7)), ImVec2(a.x + S(3), b.y - S(7)), U32(Pal::Gold), S(2));
        float ty = a.y + (rowH - fN->FontSize) * 0.5f;
        char num[8]; if (l >= 0) snprintf(num, sizeof num, "%02d", l); else snprintf(num, sizeof num, "--");
        dl->AddText(fS, fS->FontSize, ImVec2(a.x + S(12), a.y + (rowH - fS->FontSize) * 0.5f), U32(Pal::Text2, 0.6f), num);
        // count on the right
        char ct[48]; if (n) snprintf(ct, sizeof ct, "%d %s", n, n > 1 ? many : one); else snprintf(ct, sizeof ct, "none yet");
        ImVec2 cs = fB->CalcTextSizeA(fB->FontSize, FLT_MAX, 0, ct);
        float pr = b.x - S(10), pl = pr - cs.x - S(16), ph = S(22), py = a.y + (rowH - ph) * 0.5f;
        if (n) { dl->AddRectFilled(ImVec2(pl, py), ImVec2(pr, py + ph), U32(Pal::Gold, hov ? 1.0f : 0.9f), ph * 0.5f);
                 dl->AddText(fB, fB->FontSize, ImVec2(pl + S(8), py + (ph - cs.y) * 0.5f), IM_COL32(29, 22, 11, 255), ct); }
        else dl->AddText(fS, fS->FontSize, ImVec2(pr - S(8) - fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, ct).x, a.y + (rowH - fS->FontSize) * 0.5f), U32(Pal::Text2, 0.45f), ct);
        // name (and "playing")
        const char* nm = l >= 0 ? LevelName(l) : "Unknown level";
        float nx = a.x + S(40), maxw = pl - nx - S(10);
        std::string shown = nm;
        const char* tag = cur ? "playing" : nullptr; float tw = tag ? fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, tag).x + S(10) : 0;
        while (shown.size() > 1 && fN->CalcTextSizeA(fN->FontSize, FLT_MAX, 0, shown.c_str()).x + tw > maxw) shown.pop_back();
        if (shown.size() < strlen(nm)) shown += "...";
        dl->AddText(fN, fN->FontSize, ImVec2(nx, ty), n || cur ? U32(Pal::Text) : U32(Pal::Text2, 0.75f), shown.c_str());
        if (tag) dl->AddText(fS, fS->FontSize, ImVec2(nx + fN->CalcTextSizeA(fN->FontSize, FLT_MAX, 0, shown.c_str()).x + S(10), a.y + (rowH - fS->FontSize) * 0.5f + S(1)), U32(Pal::Gold), tag);
    }
    ImGui::SetCursorScreenPos(ImVec2(o.x, o.y + rows * rowH));
    ImGui::Dummy(ImVec2(full, 0));
    }
    return hit;
}
// ---------------------------------------------------------------- Learn Setup
// A setup = start save + the inputs recorded from it, played back with the input overlay.
// v6.0: one folder per setup in <data>\Setups: setup.txt (one line), inputs.bin, thumb.bin and
// start.<ext> (its own copy of the start save). A folder can be shared as it is.
struct Setup { int game = 0; std::string name, save, folder, start, pack, notes, author; int ticks = 0, scheme = -1, level = -1, kind = 0; };   // kind 0 setup, 1 glitch, 2 sequence (v8)
// v8: all three are "Sequences" in the menu; the kind is the sequence's type.
static const char* KindWord(int k) { return k == 2 ? "sequence" : k ? "glitch" : "setup"; }
static const char* KindCap(int k) { return k == 2 ? "Sequence" : k ? "Glitch" : "Setup"; }
static const char* KindUp(int k) { return k == 2 ? "SEQUENCE" : k ? "GLITCH" : "SETUP"; }
static const char* KindDir(int k) { return k == 2 ? "Sequences" : k ? "Glitches" : "Setups"; }
static const char* KindExt(int k) { return k == 2 ? ".tseq" : k ? ".tglitch" : ".tsetup"; }
static bool g_seqPopup = false;      // v8: "Save sequence" window (type + name), after ENTER on a recording
static char g_seqName[64] = ""; static int g_seqKind = 2;
static const char* SchemeWord(int sc) { return sc == 1 ? "Modern" : sc == 0 ? "Tank" : "Unknown"; }
// The full name: "Level - XXXX - Tank Controls" (only XXXX, t.name, is the author's)
static std::string SetupTitle(const Setup& t) {
    const auto& gd = kGames[t.game >= 0 && t.game < 3 ? t.game : 0];   // v8.2: the setup's own game, not the running one
    return std::string(t.level >= 0 && t.level < gd.numLevels ? gd.levels[t.level] : "Unknown level") + " - " + t.name + " - " + SchemeWord(t.scheme) + " Controls";
}
// v8.2: shown with every sequence. One saved before authors were kept is taken as yours.
// v8.1: no names on setups, glitches and sequences. The old author field only tells a download apart:
// "community" (or, from v8.0, a name that isn't the one this PC used to share with).
static bool SetupDownloaded(const Setup& t) {
    std::string a = t.author; for (char& c : a) if (c >= 'A' && c <= 'Z') c += 32;
    std::string me = CommShareName(); for (char& c : me) if (c >= 'A' && c <= 'Z') c += 32;
    return !a.empty() && a != "you" && a != me;
}
static std::vector<Setup> g_setups;
static int g_setupSel = -1, g_setupView = -1;
namespace SuWiz { static int kind = 0; static int step = 0; static uint64_t base = 0; static std::string save; static std::vector<SetupFrame> rec; static int scheme = -1; }
// step 1 = waiting for the start save, 2 = ready to record, 3 = recording, 4 = recorded (ENTER saves)
static bool ParseSetup(const char* line, Setup& t) {
    std::vector<std::string> v; std::string cur;
    for (const char* c = line; *c && *c != '\n' && *c != '\r'; ++c) { if (*c == '|') { v.push_back(cur); cur.clear(); } else cur += *c; }
    v.push_back(cur);
    if (v.size() < 6) return false;
    t.game = atoi(v[0].c_str()); t.name = v[1]; t.save = v[2]; t.ticks = atoi(v[4].c_str()); t.scheme = atoi(v[5].c_str());
    if (v.size() >= 7) t.level = atoi(v[6].c_str());
    if (v.size() >= 8) { int k = atoi(v[7].c_str()); t.kind = k == 2 ? 2 : k ? 1 : 0; }
    if (v.size() >= 9) t.author = v[8];   // v8.2: who recorded it
    if (t.game < 0 || t.game > 2 || t.ticks < 0 || t.level < -1 || t.level > 63) return false;   // v1.0: a broken file is skipped
    if (t.level >= 0) {   // names from before v6.2 started with the level name ("Venice setup 1"): keep only the rest
        std::string ln = LevelName(t.level);
        if (t.name.size() > ln.size() + 1 && t.name.compare(0, ln.size(), ln) == 0 && t.name[ln.size()] == ' ') {
            t.name = t.name.substr(ln.size() + 1); if (!t.name.empty() && t.name[0] >= 'a' && t.name[0] <= 'z') t.name[0] -= 32;
        }
    }
    return true;
}
static void SaveSetup(Setup& t) {
    FILE* f = fopen((t.folder + "setup.txt").c_str(), "w"); if (!f) return;
    for (char& c : t.author) if (c == '|' || c == '\n' || c == '\r') c = ' ';
    fprintf(f, "%d|%s|%s|inputs.bin|%d|%d|%d|%d|%s\n", t.game, t.name.c_str(), t.save.c_str(), t.ticks, t.scheme, t.level, t.kind, t.author.c_str());
    fclose(f);
    std::string np = t.folder + "notes.txt";   // the author's notes, free text
    if (t.notes.empty()) DeleteFileA(np.c_str());
    else if (FILE* nf = fopen(np.c_str(), "wb")) { fwrite(t.notes.data(), 1, t.notes.size(), nf); fclose(nf); }
    if (t.pack.empty()) t.pack = NewPackPath(GameFolder(DataDir() + KindDir(t.kind) + "\\", t.game), SetupTitle(t), KindExt(t.kind));   // v8.2: <kind>\TRn
    PackFolder(t.folder, t.pack);   // the shareable file: Setups\<name>.tsetup
}
static void SaveSetups() { for (auto& t : g_setups) SaveSetup(t); }
static bool WriteSetupFrames(const std::string& path, const std::vector<SetupFrame>& fr) {
    FILE* f = fopen(path.c_str(), "wb"); if (!f) return false;
    uint32_t hdr[2] = {0x53555452u, (uint32_t)sizeof(SetupFrame)};   // "RTUS", frame size
    fwrite(hdr, 4, 2, f); if (!fr.empty()) fwrite(fr.data(), sizeof(SetupFrame), fr.size(), f);
    fclose(f); return true;
}
static bool ReadSetupFrames(const std::string& path, std::vector<SetupFrame>& fr) {
    fr.clear(); FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
    uint32_t hdr[2] = {}; bool ok = fread(hdr, 4, 2, f) == 2 && hdr[0] == 0x53555452u && hdr[1] == sizeof(SetupFrame);
    SetupFrame x; while (ok && fread(&x, sizeof x, 1, f) == 1) fr.push_back(x);
    fclose(f); return ok && !fr.empty();
}
static void WriteThumb(const std::string& path, const std::vector<uint8_t>& rgb, int w, int h) {
    if (rgb.empty()) return;
    FILE* f = fopen(path.c_str(), "wb"); if (!f) return;
    uint32_t hd[3] = {0x424D4854u, (uint32_t)w, (uint32_t)h};   // "THMB"
    fwrite(hd, 4, 3, f); fwrite(rgb.data(), 1, rgb.size(), f); fclose(f);
}
static bool g_commHaveDirtyFlag = false;   // v8.2: the setups changed: the community lists check again
static void LoadSetups() {
    g_commHaveDirtyFlag = true;
    g_setups.clear();
    std::string root = DataDir() + "Setups\\", old = ModDir() + "trr_setups.txt";
    if (FILE* f = fopen(old.c_str(), "r")) {   // setups from before v6.0: give each one its folder
        char line[700]; int n = 0;
        while (fgets(line, sizeof line, f)) {
            Setup t; if (!ParseSetup(line, t)) continue;
            std::vector<std::string> v; std::string cur;   // 4th field: the old inputs file next to the mod
            for (char* c = line; *c && *c != '\n' && *c != '\r'; ++c) { if (*c == '|') { v.push_back(cur); cur.clear(); } else cur += *c; }
            t.folder = NewFolder(CacheDir("Setups"), t.name);
            if (v.size() >= 4) MoveTo(ModDir() + v[3], t.folder + "inputs.bin");
            std::string src = PracticePath(t.save); if (!src.empty()) CopyTo(src, t.folder + "start" + ExtOf(src));
            if (t.level < 0) for (auto& p : g_practice) if (p.name == t.save) t.level = p.level;
            SaveSetup(t); ++n;
        }
        fclose(f); MoveTo(old, old + ".old");
        Log("Moved %d setups into %s", n, root.c_str());
    }
    for (auto& d : ListDirs(root)) {   // v6.0 setup folders: one file each now
        std::string dir = root + d + "\\";
        if (!FileThere(dir + "setup.txt")) continue;
        std::string pk = NewPackPath(root, d, ".tsetup");
        if (PackFolder(dir, pk)) { DeleteFolder(dir); Log("Packed setup folder %s into %s", d.c_str(), pk.c_str()); }
    }
    for (int k = 0; k < 3; ++k) {   // Setups\*.tsetup, Glitches\*.tglitch, Sequences\*.tseq
        std::string base = DataDir() + KindDir(k) + "\\", pat = std::string("*") + KindExt(k);
        CreateDirectoryA(base.c_str(), nullptr);
        ClearCache(KindDir(k));
        // v8.2: the root (older files, moved into their game's folder below) then TR1, TR2, TR3
        std::vector<std::string> dirs = {base}; for (int g = 0; g < 3; ++g) dirs.push_back(GameFolder(base, g));
        std::set<std::string> moved;   // already loaded from the root: not twice
        for (size_t di = 0; di < dirs.size(); ++di)
        for (auto& fn : ListFiles(dirs[di], pat.c_str())) {
            const std::string& rt = dirs[di];
            if (moved.count(rt + fn)) continue;
            std::string dir = NewFolder(CacheDir(KindDir(k)), StemOf(fn)); char line[700] = {};
            if (!UnpackFile(rt + fn, dir)) { Log("Couldn't read %s file %s", KindWord(k), fn.c_str()); DeleteFolder(dir); continue; }
            FILE* f = fopen((dir + "setup.txt").c_str(), "r"); if (!f) { DeleteFolder(dir); continue; }
            bool ok = fgets(line, sizeof line, f) != nullptr; fclose(f);
            Setup t; if (!ok || !ParseSetup(line, t)) { DeleteFolder(dir); continue; }
            t.kind = k; t.folder = dir; t.pack = rt + fn; t.start = FindStart(dir, "start");
            if (di == 0) {   // v8.2: an older file in the root: into its game's folder (its author note goes along)
                std::string to = NewPackPath(GameFolder(base, t.game), StemOf(fn), KindExt(k));
                if (MoveFileA(t.pack.c_str(), to.c_str())) { MoveFileA((t.pack + ".author").c_str(), (to + ".author").c_str()); t.pack = to; moved.insert(to); }
            }
            if (FILE* nf = fopen((dir + "notes.txt").c_str(), "rb")) {
                char nb[4096]; size_t r = fread(nb, 1, sizeof nb - 1, nf); fclose(nf); t.notes.assign(nb, r);
            }
            {   // v8.2: a download from the community: its author comes in a file next to it, kept in the pack from now on
                std::string af = t.pack + ".author";
                if (FILE* a = fopen(af.c_str(), "rb")) {
                    char ab[80] = {}; size_t r = fread(ab, 1, sizeof ab - 1, a); fclose(a); DeleteFileA(af.c_str());
                    std::string au(ab, r); while (!au.empty() && (unsigned char)au.back() <= ' ') au.pop_back();
                    if (!au.empty() && au != t.author) { t.author = au; SaveSetup(t); }
                }
            }
            // v8.2: a file keeps its name: only Rename changes it (this used the running game's level names)
            if (t.level >= 0 && t.game >= 0 && t.game < 3) {   // undo that once: a name made with another game's level name gets its own level back
                for (int g2 = 0; g2 < 3; ++g2) {
                    if (g2 == t.game || t.level >= kGames[g2].numLevels) continue;
                    std::string wrong = Sanitize(std::string(kGames[g2].levels[t.level]) + " - " + t.name + " - " + SchemeWord(t.scheme) + " Controls");
                    std::string right = Sanitize(SetupTitle(t));
                    if (wrong != right && StemOf(fn).compare(0, wrong.size(), wrong) == 0) {
                        std::string np = RenamePack(t.pack, SetupTitle(t), KindExt(k)); if (np != t.pack) { t.pack = np; moved.insert(np); Log("  fixed the file name of %s", right.c_str()); }
                        break;
                    }
                }
            }
            g_setups.push_back(t);
        }
    }
}
static bool SetupSaveExists(const Setup& t) { return !t.start.empty() && FileThere(t.start); }
static bool SetupViewing() { int m = SetupState().mode; return g_setupView >= 0 && m >= 3; }
static bool SetupUiActive() { return SuWiz::step || SetupViewing(); }
static void SetupCreate(int kind) {
    if (SetupViewing()) { SetupStop(); g_setupView = -1; }
    SuWiz::kind = kind;
    SuWiz::base = 0; for (auto& p : g_practice) SuWiz::base = std::max<uint64_t>(SuWiz::base, p.written);
    SuWiz::step = 1; SuWiz::save.clear(); SuWiz::rec.clear();
    CloseMenu();
}
static void SetupView(int i) {
    if (i < 0 || i >= (int)g_setups.size() || PracticeBusy()) return;
    std::vector<SetupFrame> fr;
    if (!ReadSetupFrames(g_setups[i].folder + "inputs.bin", fr)) { Status("Couldn't read this setup's recording."); return; }
    if (SuWiz::step) { if (SuWiz::step == 3) { std::vector<SetupFrame> x; int sc; SetupRecStop(x, sc); } SuWiz::step = 0; }
    if (SetupPlay(g_setups[i].start, SetupTitle(g_setups[i]), fr, g_setups[i].scheme)) { g_setupView = i; CloseMenu(); }
}
static double g_takeoverAt = -100;
static void SuPageShow(int kind, int level);
static int SetupLevelOf(int i);
// v8.2: leaving a replay (BACKSPACE, ENTER...) opens the menu back on the sequences of its level.
static void SetupLeave() {
    int i = g_setupView; SetupStop(); g_setupView = -1; StatusCmp("Left the replay.");
    if (i >= 0 && i < (int)g_setups.size()) { SuPageShow(g_setups[i].kind, SetupLevelOf(i)); OpenMenu(); }
}
static int SetupLevelOf(int i);
static void SuPageShow(int kind, int level);
// Every frame (UI thread).
static bool g_barAim = false, g_barClick = false;   // v8.2: the cursor during a replay, and a click this frame
static void SetupTick() {
    g_barAim = ReplayAimTick(SetupViewing() && !g_menuOpen, g_barClick);
    if (g_stopModesReq) {   // v8.2: another save, level or game was loaded: Compare and Training end
        g_stopModesReq = false;
        CompareInfo ci = CompareState();
        bool trn = g_practicing || (ci.mode == 1 && (ci.running || ci.pending || ci.restartIn >= 0));
        if (trn) { TrainerStop(); g_practicing = false; }
        if (CompareOn()) CompareLeave();
        if (trn) StatusCmp("Training scenario stopped (another save was loaded).");
    }
    if (SuWiz::step == 1) {
        const PracticeSave* n = nullptr;
        for (auto& p : g_practice) if (p.written > SuWiz::base && (!n || p.written > n->written)) n = &p;
        if (n) { SuWiz::save = n->name; SuWiz::step = 2; }
    }
    if (SuWiz::step == 3 && SetupState().mode == 2 && SetupState().tick >= kSuMaxTicks) {   // v8.1: the 1:30 limit
        SetupRecStop(SuWiz::rec, SuWiz::scheme); SuWiz::step = 4;
        StatusCmp("Recording stopped at the 1:30 limit.");
    }
    if (g_setupView >= 0 && SetupState().mode == 6) {   // v8.2: the player took over: the replay stops where it is
        SetupTakeoverStop(); g_setupView = -1; g_takeoverAt = ImGui::GetTime(); StatusCmp("Replay Takeover: you have control.");
    }
    if (g_setupView >= 0 && SetupState().mode == 0) {   // another save was loaded: the replay is over, back to its list
        int i = g_setupView; g_setupView = -1;
        if (!g_menuOpen && i < (int)g_setups.size()) { SuPageShow(g_setups[i].kind, SetupLevelOf(i)); OpenMenu(); }
    }
    static double doneAt = 0;
    if (g_setupView >= 0 && SetupState().mode == 5) {
        if (doneAt == 0) doneAt = ImGui::GetTime();
        else if (ImGui::GetTime() - doneAt >= 2.0 && !PracticeBusy()) {
            int i = g_setupView; doneAt = 0;
            SetupStop(); g_setupView = -1;
            if (i < (int)g_setups.size()) {
                SetupLoadPath(g_setups[i].start, SetupTitle(g_setups[i]));
                SuPageShow(g_setups[i].kind, SetupLevelOf(i));
            }
            OpenMenu();
        }
    } else doneAt = 0;
}
// Record key: start / stop recording.
static void SetupKey() {
    if (SuWiz::step == 2 || SuWiz::step == 4) { if (SetupRecStart(PracticePath(SuWiz::save), SuWiz::save)) SuWiz::step = 3; }
    else if (SuWiz::step == 3) {
        if (SetupState().mode == 1) return;   // still loading
        SetupRecStop(SuWiz::rec, SuWiz::scheme);
        if (SuWiz::rec.size() < 2) { SuWiz::step = 2; StatusCmp("Nothing was recorded: press the key again to start."); }
        else SuWiz::step = 4;
    }
}
// ENTER: save the recorded setup. Returns true when it was for us.
// v8: keep the recording as a sequence of the given type and name. Back to its start, menu on its level.
static void SaveRecorded(int kind, const std::string& name) {
    Snap s = ReadSnap();
    Setup t; t.game = s.activeGame; t.save = SuWiz::save; t.ticks = (int)SuWiz::rec.size(); t.scheme = SuWiz::scheme; t.kind = kind;
    t.author.clear();   // v8.1: recordings carry no name
    int lv = -1; for (auto& p : g_practice) if (p.name == t.save) lv = p.level;
    t.level = lv;
    t.name = name;
    if (t.name.empty()) {
        char nm[96];
        for (int n = 1;; ++n) {   // "Sequence 1", "Sequence 2"... the first one free on this level
            snprintf(nm, sizeof nm, "%s %d", KindCap(t.kind), n); bool used = false;
            for (auto& x : g_setups) if (x.game == t.game && x.level == t.level && x.name == nm) used = true;
            if (!used) break;
        }
        t.name = nm;
    }
    t.folder = NewFolder(CacheDir(KindDir(t.kind)), SetupTitle(t));
    if (!WriteSetupFrames(t.folder + "inputs.bin", SuWiz::rec)) { Status(std::string("Couldn't write the ") + KindWord(t.kind) + " file."); return; }
    std::string src = PracticePath(t.save); if (!src.empty() && CopyTo(src, t.folder + "start" + ExtOf(src))) t.start = t.folder + "start" + ExtOf(src);
    { std::vector<uint8_t> px; int w = 0, h = 0; if (SetupTakeThumb(px, w, h)) WriteThumb(t.folder + "thumb.bin", px, w, h); ForgetThumb(t.folder + "thumb.bin"); }
    g_setups.push_back(t); SaveSetup(g_setups.back()); g_setupSel = (int)g_setups.size() - 1;
    SuWiz::step = 0; SuWiz::rec.clear();
    Status(std::string(KindCap(t.kind)) + " saved: " + SetupTitle(t) + ".");
    SetupLoadPath(t.start, SetupTitle(t));          // back to its start, menu open on its level
    SuPageShow(-1, t.level); OpenMenu();
}
// ENTER: name the recorded sequence (in a window). Returns true when it was for us.
static bool SetupEnter() {
    if (SuWiz::step == 4) {
        g_seqPopup = true; g_seqKind = SuWiz::kind; g_seqName[0] = 0;
        Ui::page = 13; OpenMenu();
        return true;
    }
    if (SuWiz::step) return true;            // ENTER does nothing else during the setup steps
    if (SetupViewing()) { SetupLeave(); return true; }
    return false;
}
// BACKSPACE: cancel the setup steps or leave the playback.
static bool SetupBack() {
    if (SuWiz::step) {
        if (SuWiz::step == 3) { std::vector<SetupFrame> x; int sc; SetupRecStop(x, sc); }
        SuWiz::step = 0; SuWiz::rec.clear(); StatusCmp(std::string(KindCap(SuWiz::kind)) + " creation cancelled."); return true;
    }
    if (SetupViewing()) { SetupLeave(); return true; }
    return false;
}
// Load key: record again / watch again from the start.
static bool SetupLoadKey() {
    if (SuWiz::step == 3 || SuWiz::step == 4) { SetupRecStart(PracticePath(SuWiz::save), SuWiz::save); SuWiz::step = 3; return true; }
    if (SetupViewing() && g_setupView < (int)g_setups.size()) { int i = g_setupView; SetupStop(); SetupView(i); return true; }
    return false;
}
// Box at the top of the screen for the setup steps and the playback.
static void DrawSetupBar(const Snap& s, float y0) {
    bool barClick = g_barClick, aim = g_barAim;
    if (!SetupUiActive() || !s.versionOk || s.title) return;
    ImGuiIO& io = ImGui::GetIO();
    SetupRun r = SetupState();
    std::string rk = KeyName(Keys::vk[Keys::SetupRec]), sk = Keys::vk[Keys::Save] ? KeyName(Keys::vk[Keys::Save]) : std::string("SAVE");
    std::string lk = KeyName(Keys::vk[Keys::Load]);
    const int kd = SuWiz::kind;
    char tag[32] = "", side[48] = "", title[160] = "", sub[160] = ""; ImVec4 tc = Pal::Gold; bool blink = false, prog = false;
    std::vector<std::pair<std::string, std::string>> keys;
    auto fmt = [](char* b, size_t n, int ticks) { int ds = ticks * 10 / 30; snprintf(b, n, "%d:%02d.%d", ds / 600, (ds / 10) % 60, ds % 10); };
    if (SuWiz::step == 1) {
        snprintf(tag, sizeof tag, "CREATE %s", KindUp(kd));
        snprintf(title, sizeof title, "Place a save state where the %s starts", KindWord(kd));
        keys = {{sk, "place it"}, {"BACKSPACE", "cancel"}};
    } else if (SuWiz::step == 2) {
        snprintf(tag, sizeof tag, "CREATE %s", KindUp(kd));
        snprintf(title, sizeof title, "Press %s to start recording", rk.c_str());
        snprintf(sub, sizeof sub, "The start save reloads, then everything you do is recorded.");
        keys = {{rk, "record"}, {"BACKSPACE", "cancel"}};
    } else if (SuWiz::step == 3) {
        snprintf(tag, sizeof tag, "REC"); tc = Pal::Red; blink = true;
        if (r.mode == 1) snprintf(title, sizeof title, "Loading...");
        else { char t[32], m[32]; fmt(t, sizeof t, r.tick); fmt(m, sizeof m, kSuMaxTicks); snprintf(title, sizeof title, "Recording  %s / %s", t, m); }
        snprintf(side, sizeof side, "Do the %s", KindWord(kd));
        keys = {{rk, "stop"}, {lk, "restart"}, {"BACKSPACE", "cancel"}};
    } else if (SuWiz::step == 4) {
        snprintf(tag, sizeof tag, "RECORDED"); tc = Pal::Green;
        char t[32]; fmt(t, sizeof t, (int)SuWiz::rec.size());
        snprintf(title, sizeof title, "%s recorded  \xC2\xB7  %s", KindCap(kd), t);
        keys = {{"ENTER", "name and save it"}, {rk, "record again"}, {"BACKSPACE", "cancel"}};
    } else {
        std::string nm = g_setupView >= 0 && g_setupView < (int)g_setups.size() ? SetupTitle(g_setups[g_setupView]) : std::string("Setup");
        snprintf(tag, sizeof tag, "%s", r.mode == 3 ? "LOADING" : r.mode == 5 ? "FINISHED" : "REPLAY");
        if (SetupSlow()) snprintf(side, sizeof side, "50%% speed");
        if (SetupSeeking() || r.mode == 3) snprintf(side, sizeof side, "Jumping...");
        snprintf(title, sizeof title, "%s", nm.c_str());
        prog = true;
        keys = {{"SPACE", "slow"}, {lk, "restart"}, {"BACKSPACE", "leave"}};
        if (g_suTakeover) keys.push_back({"MOVE / ACTION", "take over"});
        keys.push_back({"CLICK THE BAR", "jump there"});
    }
    ImDrawList* fg = ImGui::GetForegroundDrawList();
    float al = 1.0f;
    auto col = [&](const ImVec4& c, float a = 1) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * a * al)); };
    ImFont* fT = Ui::fBold; ImFont* fS = Ui::fSmall; ImFont* fK = Ui::fSmallB;
    float w = std::max(S(600), fT->CalcTextSizeA(fT->FontSize, FLT_MAX, 0, title).x + S(40));
    {   float kw = S(36);   // v8.2: room for every key hint
        for (auto& k : keys) kw += KbdWidth(k.first.c_str()) + S(5) + fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, k.second.c_str()).x + S(14);
        w = std::max(w, kw); }
    w = std::min(w, io.DisplaySize.x - S(40));
    float padX = S(18), padY = S(14), x0 = io.DisplaySize.x * 0.5f - w * 0.5f;
    float tagH = S(20), rowGap = S(10);
    float h = padY * 2 + tagH + rowGap + fT->FontSize + (sub[0] ? S(4) + fS->FontSize : 0) + (prog ? rowGap + S(16) : 0) + rowGap + fK->FontSize + S(4);
    ImVec2 a(x0, y0), b(x0 + w, y0 + h);
    for (int i = 1; i <= 6; ++i) fg->AddRectFilled(ImVec2(a.x - i * S(2), a.y - i * S(2) + S(8)), ImVec2(b.x + i * S(2), b.y + i * S(2) + S(8)), IM_COL32(0, 0, 0, (int)(14 * (1 - i / 7.f))), S(12) + i * S(2));
    fg->AddRectFilled(a, b, col(Pal::Bg, std::max(0.88f, Ui::hudOpacity)), S(12));
    fg->AddRect(a, b, col(Pal::Line), S(12), 0, S(1));
    float x = a.x + padX, y = a.y + padY;
    {   // tag pill
        ImVec2 ts = fK->CalcTextSizeA(fK->FontSize, FLT_MAX, 0, tag);
        float pw = ts.x + S(16) + (blink ? S(12) : 0);
        ImVec2 pa(x, y), pb(x + pw, y + tagH);
        if (tc.x == Pal::Gold.x && tc.y == Pal::Gold.y) GradBox(fg, pa, pb, tagH * 0.5f, Lift(0xE6C27C, 1), Lift(0xC49A55, 1), Lift(0xA87B3A, 1));
        else fg->AddRectFilled(pa, pb, col(tc, 0.9f), tagH * 0.5f);
        float tx = x + S(8);
        if (blink) { float k = 0.4f + 0.6f * (0.5f + 0.5f * sinf((float)ImGui::GetTime() * 6)); fg->AddCircleFilled(ImVec2(tx + S(3), y + tagH * 0.5f), S(3.5f), IM_COL32(255, 255, 255, (int)(255 * k)), 12); tx += S(12); }
        fg->AddText(fK, fK->FontSize, ImVec2(tx, y + (tagH - ts.y) * 0.5f), IM_COL32(29, 22, 11, 255), tag);
        if (side[0]) fg->AddText(Ui::fBtnS, Ui::fBtnS->FontSize, ImVec2(pb.x + S(10), y + (tagH - Ui::fBtnS->FontSize) * 0.5f), col(Pal::Gold), side);
        if (prog && r.scheme >= 0) {
            const char* sc = r.scheme == 1 ? "Modern controls" : "Tank controls";
            ImVec2 ss = fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, sc);
            fg->AddText(fS, fS->FontSize, ImVec2(b.x - padX - ss.x, y + (tagH - ss.y) * 0.5f), col(Pal::Text2), sc);
        }
        y += tagH + rowGap;
    }
    FitText(fg, fT, ImVec2(x, y), x0 + w - padX - x, col(Pal::Text), title); y += fT->FontSize;
    if (sub[0]) { y += S(4); fg->AddText(fS, fS->FontSize, ImVec2(x, y), col(Pal::Text2), sub); y += fS->FontSize; }
    if (prog) {
        y += rowGap;
        char t0[32], t1[32]; fmt(t0, sizeof t0, std::min(r.tick, r.total)); fmt(t1, sizeof t1, r.total);
        float cy = y + S(8);
        ImVec2 s0 = fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, t0), s1 = fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, t1);
        fg->AddText(fS, fS->FontSize, ImVec2(x, cy - s0.y * 0.5f), col(Pal::Text2), t0);
        fg->AddText(fS, fS->FontSize, ImVec2(b.x - padX - s1.x, cy - s1.y * 0.5f), col(Pal::Text2), t1);
        float bx0 = x + std::max(s0.x, s1.x) + S(12), bx1 = b.x - padX - s1.x - S(12), bh = S(6);
        // v8.2: click anywhere on the bar to jump to that moment; marks where a key (not a direction) goes down
        bool onBar = aim && (r.mode == 4 || r.mode == 3) && r.total > 0 && io.MousePos.x >= bx0 - S(8) && io.MousePos.x <= bx1 + S(8) && fabsf(io.MousePos.y - cy) <= S(14);
        if (aim) fg->AddRectFilled(ImVec2(bx0, cy - bh), ImVec2(bx1, cy + bh), col(Pal::Gold, onBar ? 0.22f : 0.08f), bh);
        fg->AddRectFilled(ImVec2(bx0, cy - bh * 0.5f), ImVec2(bx1, cy + bh * 0.5f), col(Pal::Line), bh * 0.5f);
        std::string markTip; float markX = 0;
        if (r.total > 0) {
            struct KN { uint32_t bit; const char* n; ImVec4 c; };
            static const KN kn[] = {{0x10, "Jump", ImVec4(0.90f, 0.76f, 0.48f, 1)}, {0x40, "Action", ImVec4(0.55f, 0.72f, 1.0f, 1)}, {0x2000000, "Shoot / grab", ImVec4(0.55f, 0.72f, 1.0f, 1)},
                {0x1000, "Roll", ImVec4(0.75f, 0.55f, 1.0f, 1)}, {0x80, "Walk", ImVec4(0.6f, 0.85f, 0.6f, 1)}, {0x20, "Draw", ImVec4(0.93f, 0.45f, 0.4f, 1)},
                {0x200, "Look", ImVec4(0.7f, 0.7f, 0.72f, 1)}, {0x80000, "Flare", ImVec4(1.0f, 0.6f, 0.3f, 1)}, {0x20000000, "Crouch", ImVec4(0.6f, 0.85f, 0.6f, 1)}, {0x40000000, "Sprint", ImVec4(0.6f, 0.85f, 0.6f, 1)}};
            float bestD = S(5);
            for (auto& mk : SetupMarks()) {
                float mx = bx0 + (bx1 - bx0) * std::min(1.0f, (float)mk.first / r.total);
                const KN* first = nullptr; std::string names;
                for (auto& k : kn) if (mk.second & k.bit) { if (!first) first = &k; if (!names.empty()) names += " + "; names += k.n; }
                if (!first) continue;
                fg->AddRectFilled(ImVec2(mx - S(1), cy - S(10)), ImVec2(mx + S(1), cy + S(3)), col(first->c));
                fg->AddCircleFilled(ImVec2(mx, cy - S(11)), S(3), col(first->c), 10);
                if (onBar && fabsf(io.MousePos.x - mx) < bestD) { bestD = fabsf(io.MousePos.x - mx); markTip = names; markX = mx; }
            }
        }
        if (onBar) {
            float fx = std::min(1.0f, std::max(0.0f, (io.MousePos.x - bx0) / (bx1 - bx0)));
            int target = (int)(fx * r.total);
            float mx = bx0 + (bx1 - bx0) * fx;
            char tt[64]; fmt(tt, sizeof tt, target);
            std::string lab = markTip.empty() ? std::string(tt) : std::string(tt) + "  \xC2\xB7  " + markTip;
            if (!markTip.empty()) mx = markX;
            ImVec2 tsz = fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, lab.c_str());
            fg->AddRectFilled(ImVec2(mx - tsz.x * 0.5f - S(6), cy - S(32)), ImVec2(mx + tsz.x * 0.5f + S(6), cy - S(13)), col(Pal::Gold), S(4));
            fg->AddText(fS, fS->FontSize, ImVec2(mx - tsz.x * 0.5f, cy - S(31)), IM_COL32(29, 22, 11, 255), lab.c_str());
            fg->AddLine(ImVec2(mx, cy - S(10)), ImVec2(mx, cy + S(10)), col(Pal::Gold), S(2));
            if (barClick) SetupJump(!markTip.empty() ? (int)((markX - bx0) / (bx1 - bx0) * r.total + 0.5f) : target);
        }
        float f = r.total > 0 ? std::min(1.0f, std::max(0.0f, (float)r.tick / r.total)) : 0;
        if (f > 0) {
            float ex = bx0 + (bx1 - bx0) * f;
            fg->AddRectFilledMultiColor(ImVec2(bx0 + bh * 0.5f, cy - bh * 0.5f), ImVec2(std::max(bx0 + bh * 0.5f, ex - bh * 0.5f), cy + bh * 0.5f), Lift(0xC49A55, 1), Lift(0xE6C27C, 1), Lift(0xE6C27C, 1), Lift(0xC49A55, 1));
            fg->AddCircleFilled(ImVec2(bx0 + bh * 0.5f, cy), bh * 0.5f, Lift(0xC49A55, 1), 12);
            fg->AddCircleFilled(ImVec2(std::max(bx0 + bh * 0.5f, ex - bh * 0.5f), cy), bh * 0.5f, Lift(0xE6C27C, 1), 12);
        }
        y += S(16);
    }
    y += rowGap;
    for (auto& k : keys) {
        float kw = DrawKbd(fg, ImVec2(x, y), k.first.c_str(), col(HexV(0x3A3B41)), col(Pal::Text2));
        x += kw + S(5);
        fg->AddText(fS, fS->FontSize, ImVec2(x, y + (fK->FontSize + S(4) - fS->FontSize) * 0.5f), col(Pal::Text2), k.second.c_str());
        x += fS->CalcTextSizeA(fS->FontSize, FLT_MAX, 0, k.second.c_str()).x + S(14);
    }
    if (prog && g_setupView >= 0 && g_setupView < (int)g_setups.size() && !g_setups[g_setupView].notes.empty()) {   // the author's notes
        const std::string& n = g_setups[g_setupView].notes; ImFont* nf = Ui::fMed; float nw = S(410);
        ImVec2 ns = nf->CalcTextSizeA(nf->FontSize, FLT_MAX, nw, n.c_str());
        float cw = ns.x + S(16) * 2 + S(22);
        ImVec2 qa(io.DisplaySize.x * 0.5f - cw * 0.5f, b.y + S(58)), qb(qa.x + cw, qa.y + ns.y + S(12) * 2);
        fg->AddRectFilled(qa, qb, col(Pal::Bg, 0.88f), S(10));
        fg->AddRect(qa, qb, col(Pal::Line), S(10), 0, S(1));
        {   // note icon
            ImVec2 ip(qa.x + S(16), qa.y + S(14)); ImU32 ic = col(Pal::Gold);
            fg->AddRect(ip, ImVec2(ip.x + S(10), ip.y + S(12)), ic, S(1.5f), 0, S(1.3f));
            fg->AddLine(ImVec2(ip.x + S(2.5f), ip.y + S(4)), ImVec2(ip.x + S(7.5f), ip.y + S(4)), ic, S(1.2f));
            fg->AddLine(ImVec2(ip.x + S(2.5f), ip.y + S(7)), ImVec2(ip.x + S(7.5f), ip.y + S(7)), ic, S(1.2f));
        }
        fg->AddText(nf, nf->FontSize, ImVec2(qa.x + S(16) + S(22), qa.y + S(12)), col(Pal::Text), n.c_str(), nullptr, nw);
    }
}
// v8.2: "Replay Takeover" at the top of the screen for a moment after taking over a replay.
static void DrawTakeoverBanner(float y0) {
    float t = (float)(ImGui::GetTime() - g_takeoverAt); if (t < 0 || t > 2.6f) return;
    float al = t < 0.15f ? t / 0.15f : t > 2.1f ? (2.6f - t) / 0.5f : 1.0f;
    ImDrawList* fg = ImGui::GetForegroundDrawList(); ImGuiIO& io = ImGui::GetIO();
    ImFont* f = Ui::fBold; const char* txt = "Replay Takeover";
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, txt);
    ImVec2 a(io.DisplaySize.x * 0.5f - ts.x * 0.5f - S(26), y0), b(io.DisplaySize.x * 0.5f + ts.x * 0.5f + S(26), y0 + ts.y + S(22));
    fg->AddRectFilled(a, b, U32(Pal::Bg, 0.92f * al), (b.y - a.y) * 0.5f);
    fg->AddRect(a, b, U32(Pal::Gold, al), (b.y - a.y) * 0.5f, 0, S(1.5f));
    fg->AddText(f, f->FontSize, ImVec2(a.x + S(26), a.y + S(11)), U32(Pal::Gold, al), txt);
}
// A setup's level: kept with it, or (older setups) taken from its start save.
namespace SuPage { static bool browse = false; static int lvSel = -2, kind = -1, scheme = 0; }   // kind: type filter, -1 all   // scheme filter: 0 all, 1 Tank, 2 Modern   // View: the level list, then that level's setups or glitches
static int SetupLevel(const Setup& t) {
    if (t.level >= 0) return t.level;
    for (auto& p : g_practice) if (p.name == t.save) return p.level;
    return -1;
}
static int SetupLevelOf(int i) { return i >= 0 && i < (int)g_setups.size() ? SetupLevel(g_setups[i]) : -1; }
static void SuPageShow(int kind, int level) { (void)kind; Ui::page = 13; SuPage::browse = true; SuPage::kind = -1; SuPage::lvSel = level; }
// The Learn page (v8): one Sequences card with Create and View. A sequence's type (setup,
// sequence or glitch) is picked when it's saved.
static void LearnCard(const Snap& s, const int* cnt) {
    int count = cnt[0] + cnt[1] + cnt[2];
    const char* state = SuWiz::step == 3 ? "Recording" : SuWiz::step ? "Setting up" : nullptr;
    if (!state && SetupViewing()) state = "Playing";
    char num[16]; snprintf(num, sizeof num, "%d", count);
    if (BeginCard("learn", "Sequences", 0, state ? state : num)) {
        {   // F6 start > F2 record > ENTER keep
            std::string sk = Keys::vk[Keys::Save] ? KeyName(Keys::vk[Keys::Save]) : std::string("SAVE"), rk = KeyName(Keys::vk[Keys::SetupRec]);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(9), (S(22) - Ui::fSmall->FontSize) * 0.5f));
            KeyHint(sk.c_str(), "start"); ImGui::SameLine(0, S(6)); ChevItem(); ImGui::SameLine(0, S(6));
            KeyHint(rk.c_str(), "record"); ImGui::SameLine(0, S(6)); ChevItem(); ImGui::SameLine(0, S(6));
            KeyHint("ENTER", "name it");
            ImGui::PopStyleVar();
        }
        {   // what's saved, by type
            char t[96]; snprintf(t, sizeof t, "%d setup%s  \xC2\xB7  %d sequence%s  \xC2\xB7  %d glitch%s", cnt[0], cnt[0] == 1 ? "" : "s", cnt[2], cnt[2] == 1 ? "" : "s", cnt[1], cnt[1] == 1 ? "" : "es");
            Label(t, Pal::Text2);
        }
        bool inLevel = !s.title && s.lara;
        char cb[48]; snprintf(cb, sizeof cb, "Create\t%s##c", KeyName(Keys::vk[Keys::SetupRec]).c_str());
        ImGui::BeginDisabled(!inLevel || kIsTR456 || SuWiz::step);
        if (Btn(cb, BtnPrimary, ImVec2(0, S(40)))) SetupCreate(2);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            if (!inLevel) ImGui::SetTooltip("Go into a level to create a sequence");
            else ImGui::SetTooltip("Place a save state, record yourself, then ENTER to name it");
        }
        ImGui::SameLine(0, S(8));
        // v8.0: always open, so the community list can be reached before anything is saved
        if (Btn("View sequences##v", BtnSecondary, ImVec2(0, S(40)))) { SuPage::browse = true; SuPage::kind = -1; SuPage::lvSel = -2; }
        if (count == 0 && ImGui::IsItemHovered()) ImGui::SetTooltip("None saved yet: download some from the community");
        if (SuWiz::step || state) {
            ImGui::SameLine(0, S(8));
            if (Btn(SuWiz::step ? "Cancel creation##x" : "Stop playback##x", BtnSecondary, ImVec2(0, S(40)))) SetupBack();
        }
    }
    EndCard();
}
// ---------------------------------------------------------------- community browser (v7.6)
static void SrMarkDirty();
namespace CommUi { static int game = -1, kind = 0, scheme = -2, level = -1; static bool asked = false; }
// v8.2: what's already in your folders, so the community lists only offer what you don't have.
// A file counts as yours when a setup / glitch / ghost in your folders has the same game, level,
// controls (or category and time) and name. Rebuilt after downloads and on Refresh, so a deleted
// file is offered again.
static std::set<std::string> g_commHave; static bool g_commHaveDirty = true;
static std::string LowerStr(std::string x) { for (char& c : x) if (c >= 'A' && c <= 'Z') c += 32; return x; }
static std::string HaveKeySetup(int game, int level, int scheme, const std::string& name) { return "s|" + std::to_string(game) + "|" + std::to_string(level) + "|" + std::to_string(scheme) + "|" + LowerStr(name); }
static std::string HaveKeyGhost(int game, int level, int cat, uint32_t ticks, const std::string& name) { return "g|" + std::to_string(game) + "|" + std::to_string(level) + "|" + std::to_string(cat) + "|" + std::to_string(ticks) + "|" + LowerStr(name); }
static void CommHaveRebuild() {
    g_commHaveDirty = false; g_commHave.clear();
    if (kIsTR456) return;
    for (auto& t : g_setups) g_commHave.insert(HaveKeySetup(t.game, t.level, t.scheme, t.name));
    for (int g = 0; g < 3; ++g) for (int c = 0; c < 4; ++c) for (auto& x : SrList(c, g)) g_commHave.insert(HaveKeyGhost(x.game, x.level, x.cat, x.ticks, x.name));
}
static bool CommHave(const CommEntry& e) {
    if (g_commHaveDirtyFlag) { g_commHaveDirtyFlag = false; g_commHaveDirty = true; }
    if (g_commHaveDirty) CommHaveRebuild();
    return g_commHave.count(e.kind == 2 ? HaveKeyGhost(e.game, e.level, e.cat, e.ticks, e.name) : HaveKeySetup(e.game, e.level, e.scheme, e.name)) > 0;
}
// v8.1: Share only for your own recordings that aren't in the community list yet. A download is
// marked as one, and anything already in the list (yours or not) has nothing left to share.
static bool CommListedSetup(const Setup& t) {
    for (auto& e : CommList()) if (e.kind != 2 && e.game == t.game && e.level == t.level && e.scheme == t.scheme && LowerStr(e.name) == LowerStr(t.name)) return true;
    return false;
}
static bool CommListedGhost(const SrGhost& g) {
    for (auto& e : CommList()) if (e.kind == 2 && e.game == g.game && e.level == g.level && e.cat == g.cat && e.ticks == g.ticks && LowerStr(e.name) == LowerStr(g.name)) return true;
    return false;
}
static void CommRescanFolders() { LoadSetups(); SrMarkDirty(); g_commHaveDirty = true; }
static void CommAfterDownloads() {
    int r = CommTakeReloads();
    if (r & 1) LoadSetups();
    if (r & 2) SrMarkDirty();
    if (r) g_commHaveDirty = true;
}
static std::string CommSize(uint32_t b) { char t[32]; if (b < 1024 * 1024) snprintf(t, sizeof t, "%u KB", (b + 1023) / 1024); else snprintf(t, sizeof t, "%.1f MB", b / 1048576.0); return t; }
// List state line + Refresh. Returns false while there's nothing to show.
static bool CommHeader() {
    int st = CommState();
    if (st == 0 && !CommUi::asked) { CommUi::asked = true; CommRefresh(); st = 1; }
    if (st == 1) { Label("Loading the community list...", Pal::Text2); return false; }
    if (st == 3) {
        std::string e = "Couldn't load the community list: " + CommError() + ".";
        Label(e.c_str(), Pal::Red);
        if (Btn("Try again", BtnSecondary, ImVec2(0, 0), true)) CommRefresh();
        return false;
    }
    return true;
}
static float CommShareWidth() { return BtnWidth("Sending...", false, true); }
// Share one of your files (click twice: the second click sends it for review).
static void CommShareButton(const std::string& file, const std::string& title, float w, float h) {
    static std::string armed; static double armAt = 0;
    if (ImGui::GetTime() - armAt > 4) armed.clear();
    if (CommState() == 0 && !CommUi::asked) { CommUi::asked = true; CommRefresh(); }
    int st = CommShareState(file);
    bool can = CommCanShare(), on = !file.empty() && armed == file;   // v8.1: no name needed
    const char* why = !can ? (CommState() == 1 ? "Loading the community list..." : "Sharing isn't available right now (the community list didn't load).") : nullptr;
    ImGui::BeginDisabled(why != nullptr || st == 1 || st == 2 || file.empty());
    if (Btn(st == 1 ? "Sending...##sh" : st == 2 ? "Sent##sh" : on ? "Sure?##sh" : st == 3 ? "Retry##sh" : "Share##sh", on ? BtnPrimary : BtnGhost, ImVec2(w, h), h < S(28))) {
        if (on) { armed.clear(); CommShare(file, title); }
        else { armed = file; armAt = ImGui::GetTime(); }
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", why ? why : st == 2 ? "Sent: it shows up in the community list once it's reviewed." : on ? "Click again to send it for review." : "Send it to the community list (it's reviewed first).");
}
static void CommRowButton(const CommEntry& e, float bw) {
    int cs = CommStatus(e.path) == 1 ? 1 : CommHave(e) ? 2 : 0;   // v8.2: "downloaded" = it's in your folders
    ImGui::BeginDisabled(cs != 0);
    if (Btn(cs == 1 ? "Downloading..." : cs == 2 ? "Downloaded" : "Download", cs == 0 ? BtnPrimary : BtnGhost, ImVec2(bw, 0), true)) CommDownload(e);
    ImGui::EndDisabled();
}
static void CommunityLearnCard(const Snap& s) {
    if (kIsTR456) return;
    Sec("comm", [&] {
    std::vector<CommEntry> all = CommList();
    if (CommUi::game < 0) CommUi::game = s.activeGame >= 0 ? s.activeGame : 0;
    std::vector<const CommEntry*> v; int hidden = 0;
    for (auto& e : all) {
        if (e.kind == 2 || e.game != CommUi::game) continue;
        if (CommHave(e)) { ++hidden; continue; }   // v8.2: already in your folders
        if (CommUi::kind && e.kind != (CommUi::kind == 3 ? 3 : CommUi::kind - 1)) continue;   // v8.0: Setups, Glitches, Sequences
        if (CommUi::scheme != -2 && e.scheme != CommUi::scheme) continue;
        if (CommUi::level >= 0 && e.level != CommUi::level) continue;
        v.push_back(&e);
    }
    char rr[32]; snprintf(rr, sizeof rr, "%d", (int)v.size());
    CardReserve("Refresh");
    if (BeginCard("comm", "Community", 0, CommState() == 2 ? rr : nullptr)) {
        if (CardAction("Refresh")) { CommRefresh(); CommRescanFolders();
        }
        if (CommHeader()) {
            static const char* const kG[] = {"TR1", "TR2", "TR3"}, * const kK[] = {"All", "Setups", "Glitches", "Sequences"}, * const kS[] = {"All", "Tank", "Modern"};
            int sc = CommUi::scheme == -2 ? 0 : CommUi::scheme + 1;
            if (TextChips("Game", &CommUi::game, kG, 3)) CommUi::level = -1;
            ImGui::SameLine(0, S(12)); TextChips("Type", &CommUi::kind, kK, 4);
            ImGui::SameLine(0, S(12)); if (TextChips("Controls", &sc, kS, 3)) CommUi::scheme = sc == 0 ? -2 : sc - 1;
            {   // level
                const auto& gd = kGames[CommUi::game];
                std::string cur = CommUi::level >= 0 && CommUi::level < gd.numLevels ? gd.levels[CommUi::level] : "All levels";
                float lw = S(160);
                ImGui::SameLine(0, S(12));
                if (ImGui::GetCursorPosX() + S(40) + lw > ImGui::GetContentRegionMax().x) ImGui::NewLine();
                SelLabel("Level");
                if (BeginSel("##clv", cur.c_str(), std::max(lw, ImGui::GetContentRegionMax().x - ImGui::GetCursorPosX()), ImGuiComboFlags_HeightLarge)) {
                    if (ImGui::Selectable("All levels", CommUi::level < 0)) CommUi::level = -1;
                    for (int l = 0; l < gd.numLevels; ++l) { ImGui::PushID(l); if (ImGui::Selectable(gd.levels[l], CommUi::level == l)) CommUi::level = l; ImGui::PopID(); }
                    EndSel();
                }
            }
            float full = ImGui::GetContentRegionAvail().x;
            if (v.empty()) {   // dashed empty box
                ImVec2 p = ImGui::GetCursorScreenPos(); float h = S(40);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                for (float x = p.x + S(8); x < p.x + full - S(8); x += S(8)) { dl->AddLine(ImVec2(x, p.y), ImVec2(std::min(x + S(4), p.x + full - S(8)), p.y), U32(Pal::Line), 1); dl->AddLine(ImVec2(x, p.y + h), ImVec2(std::min(x + S(4), p.x + full - S(8)), p.y + h), U32(Pal::Line), 1); }
                for (float y = p.y + S(8); y < p.y + h - S(8); y += S(8)) { dl->AddLine(ImVec2(p.x, y), ImVec2(p.x, std::min(y + S(4), p.y + h)), U32(Pal::Line), 1); dl->AddLine(ImVec2(p.x + full, y), ImVec2(p.x + full, std::min(y + S(4), p.y + h)), U32(Pal::Line), 1); }
                const char* t = hidden ? "You already have everything shared here." : "Nothing shared here yet.";
                ImVec2 ts = Ui::fMed->CalcTextSizeA(Ui::fMed->FontSize, FLT_MAX, 0, t);
                dl->AddText(Ui::fMed, Ui::fMed->FontSize, ImVec2(p.x + (full - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), U32(Pal::Text2), t);
                ImGui::Dummy(ImVec2(full, h));
            }
            float bw = BtnWidth("Downloading...", true);
            int shown = 0;
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(10), S(4)));
            for (const CommEntry* e : v) {
                if (++shown > 150) { Label("Showing the first 150: pick a level to see the rest."); break; }
                ImGui::PushID(e->path.c_str());
                const auto& gd = kGames[e->game];
                std::string title = std::string(e->level >= 0 && e->level < gd.numLevels ? gd.levels[e->level] : "Unknown level") + " - " + e->name + " - " + SchemeWord(e->scheme) + " Controls";
                std::string sub = std::string(e->kind == 3 ? "Sequence" : e->kind ? "Glitch" : "Setup") + "  \xC2\xB7  " + CommSize(e->size);
                float rtw = 0;
                float wrapW = full - bw - rtw - S(20) - S(12);
                ImVec2 ts = Ui::fMed->CalcTextSizeA(Ui::fMed->FontSize, FLT_MAX, wrapW, title.c_str());
                float h = S(8) * 2 + ts.y + S(2) + Ui::fSmall->FontSize;
                ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h), U32(Pal::Card2), S(8));
                dl->AddText(Ui::fMed, Ui::fMed->FontSize, ImVec2(p.x + S(10), p.y + S(8)), U32(Pal::Text), title.c_str(), nullptr, wrapW);
                dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p.x + S(10), p.y + S(8) + ts.y + S(2)), U32(Pal::Text2), sub.c_str());
                ImGui::SetCursorScreenPos(ImVec2(p.x + full - S(10) - bw, p.y + (h - S(26)) * 0.5f));
                CommRowButton(*e, bw);
                ImGui::SetCursorScreenPos(p); ImGui::Dummy(ImVec2(full, h));
                ImGui::PopID();
            }
            ImGui::PopStyleVar();
        }
    }
    EndCard();
    });
}
static void PageSetups(const Snap& s) {
    if (!NeedGame(s)) return;
    if (!PracticeAvailable()) { Notice("Practice saves are unavailable for this game version."); return; }
    CommAfterDownloads();
    bool& browse = SuPage::browse; int& lvSel = SuPage::lvSel; const int kind = SuPage::kind;
    static int lastGame = -1; if (lastGame != s.activeGame) { lastGame = s.activeGame; browse = false; lvSel = -2; }
    if (!browse) {
        int cnt[3] = {0, 0, 0}; for (auto& t : g_setups) if (t.game == s.activeGame && t.kind >= 0 && t.kind < 3) cnt[t.kind]++;
        Sec("learn", [&] { LearnCard(s, cnt); });
        SecFlush();
        return;
    }
    std::vector<int> mine; for (int i = 0; i < (int)g_setups.size(); ++i)
        if (g_setups[i].game == s.activeGame && (kind < 0 || g_setups[i].kind == kind) && (SuPage::scheme == 0 || g_setups[i].scheme == SuPage::scheme - 1)) mine.push_back(i);
    // ---- View: levels that have setups (or glitches)
    std::map<int, int> perLevel; for (int i : mine) perLevel[SetupLevel(g_setups[i])]++;
    if (BackLink(lvSel == -2 ? "Learn" : "All levels")) { if (lvSel == -2) browse = false; else lvSel = -2; return; }
    PageHeader(lvSel == -2 ? "Sequences" : lvSel >= 0 ? LevelName(lvSel) : "Unknown level", nullptr);
    {   // type and Tank / Modern filters (levels and list), at the right of the title row
        static const char* const kSch[] = {"All", "Tank", "Modern"};
        static const char* const kTyp[] = {"All", "Setups", "Glitches", "Sequences"};
        float lw = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, "Controls").x + S(6) + SelWidth(kSch, 3);
        float tw = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, "Type").x + S(6) + SelWidth(kTyp, 4);
        HeaderRight(lw + tw + S(14), [&] {
            int ty = SuPage::kind + 1; if (TextChips("Type", &ty, kTyp, 4)) SuPage::kind = ty - 1;
            ImGui::SameLine(0, S(14)); TextChips("Controls", &SuPage::scheme, kSch, 3); });
    }
    if (lvSel == -2) {
        Sec("setuplv", [&] {
        char rr[32]; snprintf(rr, sizeof rr, "%d SAVED", (int)mine.size());
        snprintf(rr, sizeof rr, "%d", (int)mine.size());
        if (BeginCard("setuplv", "Pick a level", 0, rr)) {
            int hit = LevelGrid(s, perLevel, kind < 0 ? "sequence" : KindWord(kind), kind < 0 || kind == 2 ? "sequences" : kind ? "glitches" : "setups");
            if (hit != -3) lvSel = hit;
            if (mine.empty()) { char h[64]; snprintf(h, sizeof h, "No %s saved yet for this game.", kind < 0 ? "sequence" : KindWord(kind)); Hint(h); }
        }
        EndCard();
        });
        CommunityLearnCard(s);   // v8.2: on the Pick a level page
        SecFlush();
        return;
    }
    // ---- the setups (or glitches) of one level
    static char nameBuf[96] = ""; static int renaming = -1, newKind = -1;
    Sec("setups", [&] {
    char rr[32]; snprintf(rr, sizeof rr, "%d", perLevel[lvSel]);
    if (BeginCard("setups", kind < 0 ? "Sequences" : kind == 2 ? "Sequences" : kind ? "Glitches" : "Setups", 0, rr)) {
        char hn[160]; snprintf(hn, sizeof hn, "Click a %s to watch it: its save loads and your inputs play back. BACKSPACE leaves, END watches it again.", kind < 0 ? "sequence" : KindWord(kind));
        Hint(hn);
        {   bool tk = g_suTakeover;   // v8.2
            if (Toggle("Take over from there", &tk)) { g_suTakeover = tk; UiSaveSettings(); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("While a replay plays, press any movement or action key:\nthe replay stops right there and you have control."); }
        ImGui::Dummy(ImVec2(0, S(2)));
        static int delArm = -1; static double delAt = 0;
        if (ImGui::GetTime() - delAt > 3) delArm = -1;
        const float bh = S(54), tw = bh * 16.f / 9.f;   // every row the same size
        if (!perLevel[lvSel]) { char h[96]; snprintf(h, sizeof h, "No %s in this level yet. Create one from the Learn page while playing it.", kind < 0 ? "sequence" : KindWord(kind)); Label(h, Pal::Text2); }
        float full = ImGui::GetContentRegionAvail().x, xw = S(30), rw = BtnWidth("Rename", false, true), nw = BtnWidth("Notes", false, true), shw = kIsTR456 ? 0.f : CommShareWidth() + S(4);
        static int noting = -1; static char noteBuf[2048] = "";
        for (int i : mine) {
            Setup& t = g_setups[i]; if (SetupLevel(t) != lvSel) continue;
            ImGui::PushID(6000 + i);
            bool has = SetupSaveExists(t), on = g_setupView == i && SetupViewing();
            if (renaming == i) {   // only the middle part of "Level - XXXX - Y Controls" can change
                std::string pre = std::string(t.level >= 0 ? LevelName(t.level) : "Unknown level") + "  -", post = std::string("-  ") + SchemeWord(t.scheme) + " Controls";
                ImGui::PushFont(Ui::fMed);
                float pw = ImGui::CalcTextSize(pre.c_str()).x, qw = ImGui::CalcTextSize(post.c_str()).x, sp = ImGui::GetStyle().ItemSpacing.x;
                float y0 = ImGui::GetCursorPosY(), fh = ImGui::GetFrameHeight();
                ImGui::SetCursorPosY(y0 + (fh - ImGui::GetTextLineHeight()) * 0.5f);
                ImGui::TextColored(Pal::Text2, "%s", pre.c_str()); ImGui::SameLine();
                ImGui::SetCursorPosY(y0);
                static const char* const kTy[] = {"Setup", "Glitch", "Sequence"};
                float tyw = SelWidth(kTy, 3);
                ImGui::SetNextItemWidth(std::max(S(80), full - pw - qw - rw - tyw - sp * 4));
                if (ImGui::IsWindowAppearing() || nameBuf[95] == 1) { ImGui::SetKeyboardFocusHere(); nameBuf[95] = 0; }
                bool enter = ImGui::InputTextWithHint("##sun", "Name", nameBuf, 90, ImGuiInputTextFlags_EnterReturnsTrue);
                ImGui::SameLine(); ImGui::SetCursorPosY(y0 + (fh - ImGui::GetTextLineHeight()) * 0.5f);
                ImGui::TextColored(Pal::Text2, "%s", post.c_str());
                ImGui::PopFont(); ImGui::SameLine(); ImGui::SetCursorPosY(y0);
                if (BeginSel("##ty", kTy[newKind < 0 ? t.kind : newKind], tyw)) {
                    for (int q = 0; q < 3; ++q) if (ImGui::Selectable(kTy[q], (newKind < 0 ? t.kind : newKind) == q)) newKind = q;
                    EndSel();
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Type");
                ImGui::SameLine(); ImGui::SetCursorPosY(y0);
                if ((Btn("Save", BtnPrimary, ImVec2(rw, 0)) || enter) && nameBuf[0]) {
                    std::string nn = CleanName(nameBuf);
                    while (!nn.empty() && (nn.back() == ' ' || nn.back() == '-')) nn.pop_back();
                    while (!nn.empty() && (nn[0] == ' ' || nn[0] == '-')) nn.erase(0, 1);
                    if (!nn.empty()) {
                        t.name = nn;
                        if (newKind >= 0 && newKind != t.kind) {   // v8: another type = another folder and extension
                            if (!t.pack.empty()) DeleteFileA(t.pack.c_str());
                            t.pack.clear(); t.kind = newKind;
                        }
                        if (!t.pack.empty()) t.pack = RenamePack(t.pack, SetupTitle(t), KindExt(t.kind));   // the file follows the name
                        else GameFolder(DataDir() + KindDir(t.kind) + "\\", t.game);
                        SaveSetup(t);
                    }
                    newKind = -1;
                    renaming = -1;
                }
                if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { renaming = -1; newKind = -1; }
                ImGui::Dummy(ImVec2(0, S(2)));
            } else {
                // v8: one row = thumbnail, name, small actions at the right
                ImVec2 p0 = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
                float th = S(50), tw2 = th * 16.f / 9.f, pad = S(7);
                float aw = BtnWidth("Rename", true) + BtnWidth("Notes", true) + (kIsTR456 ? 0 : std::max(BtnWidth("Retry", true), BtnWidth("Share", true))) + S(26) + S(6) * 4;
                std::string title = SetupTitle(t);
                float wrapW = full - pad - tw2 - S(12) - aw - S(16);
                ImVec2 tsz = Ui::fMed->CalcTextSizeA(Ui::fMed->FontSize, FLT_MAX, wrapW, title.c_str());
                float rh = std::max(th + pad * 2, tsz.y + Ui::fSmall->FontSize + S(4) + S(20));
                bool rowHov = ImGui::IsMouseHoveringRect(p0, ImVec2(p0.x + full, p0.y + rh));
                dl->AddRectFilled(p0, ImVec2(p0.x + full, p0.y + rh), on ? U32(Pal::Gold, 0.12f) : U32(Pal::Card2), S(8));
                if (rowHov) dl->AddRect(p0, ImVec2(p0.x + full, p0.y + rh), on ? U32(Pal::Gold, 0.5f) : Hex(0x36373D), S(8), 0, S(1));
                {   // thumbnail: the first frame (a dim box when there is none)
                    ImVec2 a(p0.x + pad, p0.y + (rh - th) * 0.5f), b2(a.x + tw2, a.y + th);
                    ImTextureID tex = ThumbTexture(t.folder + "thumb.bin");
                    if (tex) dl->AddImageRounded(tex, a, b2, ImVec2(0, 0), ImVec2(1, 1), has ? IM_COL32(255, 255, 255, 235) : IM_COL32(255, 255, 255, 90), S(5));
                    else {
                        dl->AddRectFilled(a, b2, U32(Pal::Bg), S(5));
                        ImVec2 ts = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, "no preview");
                        dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(a.x + (tw2 - ts.x) * .5f, a.y + (th - ts.y) * .5f), U32(Pal::Dim), "no preview");
                    }
                }
                float tx = p0.x + pad + tw2 + S(12), ty = p0.y + (rh - tsz.y - Ui::fSmall->FontSize - S(3)) * 0.5f;
                dl->AddText(on ? Ui::fSemi : Ui::fMed, Ui::fMed->FontSize, ImVec2(tx, ty), U32(has ? Pal::Text : Pal::Text2), title.c_str(), nullptr, wrapW);
                {
                    char sub[200]; int k = snprintf(sub, sizeof sub, "%s  \xC2\xB7  %s controls", KindCap(t.kind), SchemeWord(t.scheme));
                    if (t.ticks > 0) k += snprintf(sub + k, sizeof sub - k, "  \xC2\xB7  %.1fs", t.ticks / 30.0);
                    if (!has) snprintf(sub + k, sizeof sub - k, "  \xC2\xB7  start save missing");
                    else if (on) snprintf(sub + k, sizeof sub - k, "  \xC2\xB7  playing");
                    dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(tx, ty + tsz.y + S(3)), U32(!has ? Pal::Red : on ? Pal::Gold : Pal::Text2), sub);
                }
                ImGui::SetCursorScreenPos(p0);
                ImGui::BeginDisabled(!has || PracticeBusy());
                if (ImGui::InvisibleButton("##b", ImVec2(full - aw - S(8), rh))) { g_setupSel = i; SetupView(i); }
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                    if (!has) ImGui::SetTooltip("%s\nIts start save \"%s\" is missing.", title.c_str(), t.save.c_str());
                    else if (!t.notes.empty()) { ImGui::BeginTooltip(); ImGui::TextUnformatted("Click to watch it"); ImGui::Separator(); ImGui::PushTextWrapPos(S(420)); ImGui::TextUnformatted(t.notes.c_str()); ImGui::PopTextWrapPos(); ImGui::EndTooltip(); }
                    else ImGui::SetTooltip("Click to watch it");
                }
                float bx = p0.x + full - S(8) - aw + S(6), by = p0.y + (rh - S(26)) * 0.5f;
                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                if (Btn("Rename", BtnSecondary, ImVec2(0, 0), true)) { renaming = i; newKind = -1; noting = -1; snprintf(nameBuf, 90, "%s", t.name.c_str()); nameBuf[95] = 1; }
                ImGui::SameLine(0, S(6));
                {
                    ImVec2 np0 = ImGui::GetCursorScreenPos(); float nw2 = BtnWidth("Notes", true);
                    if (Btn("Notes##n", BtnSecondary, ImVec2(0, 0), true)) {
                        if (noting == i) noting = -1; else { noting = i; renaming = -1; snprintf(noteBuf, sizeof noteBuf, "%s", t.notes.c_str()); }
                    }
                    if (!t.notes.empty())   // a gold dot: this one has notes
                        dl->AddCircleFilled(ImVec2(np0.x + nw2 - S(4), np0.y + S(4)), S(3), U32(Pal::Gold), 12);
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip(t.notes.empty() ? "Add notes" : "Edit the notes");
                }
                if (!kIsTR456) {   // v8.0: sequences too; v8.1: only your own recordings
                    float sw = std::max(BtnWidth("Retry", true), BtnWidth("Share", true)); ImGui::SameLine(0, S(6));
                    bool dlx = SetupDownloaded(t), listed = !dlx && CommListedSetup(t), tooLong = t.ticks > kSuMaxTicks;
                    if (!dlx && !listed && !tooLong) CommShareButton(t.pack, SetupTitle(t), sw, S(26));
                    else { ImGui::Dummy(ImVec2(sw, S(26))); if (ImGui::IsItemHovered()) ImGui::SetTooltip(dlx ? "Downloaded from the community: it can't be shared again" : listed ? "Already in the community list" : "Longer than 1:30: too long to share"); }
                }
                ImGui::SameLine(0, S(6));
                {
                    float xw = S(26); ImVec2 a = ImGui::GetCursorScreenPos();
                    bool del = ImGui::InvisibleButton("##del", ImVec2(xw, xw));
                    bool hv = ImGui::IsItemHovered();
                    if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    if (hv || delArm == i) dl->AddRectFilled(a, ImVec2(a.x + xw, a.y + xw), delArm == i ? U32(Pal::Red, 0.35f) : U32(ImVec4(1, 1, 1, 0.07f)), S(6));
                    ImVec2 c(a.x + xw * 0.5f, a.y + xw * 0.5f); float r = S(4); ImU32 xc = U32(delArm == i ? Pal::Red : hv ? Pal::Text : Pal::Text2);
                    dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), xc, S(1.5f)); dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), xc, S(1.5f));
                    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + rh)); ImGui::Dummy(ImVec2(full, 0));
                    if (del) {
                        if (delArm == i) {
                            DeleteFolder(t.folder); ForgetThumb(t.folder + "thumb.bin"); if (!t.pack.empty()) DeleteFileA(t.pack.c_str());
                            g_setups.erase(g_setups.begin() + i); g_commHaveDirtyFlag = true;
                            if (g_setupView == i) { SetupStop(); g_setupView = -1; } else if (g_setupView > i) --g_setupView;
                            if (g_setupSel == i) g_setupSel = -1; else if (g_setupSel > i) --g_setupSel;
                            delArm = -1; ImGui::PopID(); break;
                        }
                        delArm = i; delAt = ImGui::GetTime();
                    }
                    if (hv) { char tt[48]; snprintf(tt, sizeof tt, delArm == i ? "Click again to delete this %s" : "Delete", KindWord(t.kind)); ImGui::SetTooltip("%s", tt); }
                }
                if (noting == i) {   // notes editor under the row
                    ImGui::PushFont(Ui::fMed);
                    ImGui::InputTextMultiline("##notes", noteBuf, sizeof noteBuf, ImVec2(full, S(110)));
                    ImGui::PopFont();
                    if (Btn("Save notes", BtnPrimary, ImVec2(0, 0), true)) {
                        std::string nn = noteBuf; while (!nn.empty() && (nn.back() == '\n' || nn.back() == '\r' || nn.back() == ' ')) nn.pop_back();
                        t.notes = nn; SaveSetup(t); noting = -1;
                    }
                    ImGui::SameLine();
                    if (Btn("Cancel", BtnGhost, ImVec2(0, 0), true)) noting = -1;
                    ImGui::SameLine(); Hint("Shown under the replay box while it plays.");
                    ImGui::Dummy(ImVec2(0, S(4)));
                }
            }
            ImGui::PopID();
        }
    }
    EndCard();
    });
    SecFlush();
}
// ---------------------------------------------------------------- Speedrun (Fun)
// Category, then level, then that level's ghosts and the race.
namespace Sr { static int stage = 0, cat = 0, level = -1, show = 2; static char name[48] = ""; static int color = 0;
               static std::vector<SrGhost> list; static int listCat = -1, listGame = -1; static bool dirty = true; static double clearedAt = 0; }
static const uint8_t kSrColors[8][3] = {{230, 190, 90}, {90, 200, 240}, {240, 100, 100}, {120, 220, 130}, {190, 130, 240}, {245, 150, 70}, {240, 240, 245}, {250, 120, 200}};
static void SrRefresh(int game) {
    if (!Sr::dirty && Sr::listCat == Sr::cat && Sr::listGame == game) return;
    Sr::list = SrList(Sr::cat, game); Sr::listCat = Sr::cat; Sr::listGame = game; Sr::dirty = false;
}
static std::vector<SrGhost> SrRaceFor(int level) {   // the ghosts to race: All / Top 1 / Top 5, with their paths
    std::vector<SrGhost> r; int cap = Sr::show == 0 ? 1000 : Sr::show == 1 ? 1 : 5;
    for (auto& g : Sr::list) {
        if (g.level != level || (int)r.size() >= cap) continue;
        SrGhost x; if (SrRead(g.file, x, true) && x.path) r.push_back(x);
    }
    return r;
}
static void SrMarkDirty() { Sr::dirty = true; }
static void DashedEmpty(const char* t) {
    float full = ImGui::GetContentRegionAvail().x, h = S(40);
    ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 c = U32(Pal::Line, 1.4f);
    for (float x = p.x + S(6); x < p.x + full - S(6); x += S(8)) { float e = std::min(x + S(4), p.x + full - S(6)); dl->AddLine(ImVec2(x, p.y), ImVec2(e, p.y), c, 1); dl->AddLine(ImVec2(x, p.y + h), ImVec2(e, p.y + h), c, 1); }
    for (float y = p.y + S(6); y < p.y + h - S(6); y += S(8)) { float e = std::min(y + S(4), p.y + h - S(6)); dl->AddLine(ImVec2(p.x, y), ImVec2(p.x, e), c, 1); dl->AddLine(ImVec2(p.x + full, y), ImVec2(p.x + full, e), c, 1); }
    ImVec2 ts = Ui::fMed->CalcTextSizeA(Ui::fMed->FontSize, FLT_MAX, 0, t);
    dl->AddText(Ui::fMed, Ui::fMed->FontSize, ImVec2(p.x + (full - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), U32(Pal::Text2), t);
    ImGui::Dummy(ImVec2(full, h));
}
static void CommunityGhostCard(const Snap& s) {
    if (kIsTR456) return;
    Sec("srcomm", [&] {
    std::vector<CommEntry> all = CommList(), v;
    int hidden = 0;
    for (auto& e : all) if (e.kind == 2 && e.game == s.activeGame && e.level == Sr::level && e.cat == Sr::cat) { if (CommHave(e)) ++hidden; else v.push_back(e); }   // v8.2: not the ones you have
    std::sort(v.begin(), v.end(), [](const CommEntry& a, const CommEntry& b) { return a.ticks < b.ticks; });
    char rr[32]; snprintf(rr, sizeof rr, "%d", (int)v.size());
    CardReserve("Refresh");
    if (BeginCard("srcomm", "Community ghosts", 0, CommState() == 2 ? rr : nullptr)) {
        if (CardAction("Refresh")) { CommRefresh(); CommRescanFolders();
        }
        static const char* const kc[] = {kSrCat[0], kSrCat[1], kSrCat[2], kSrCat[3]};
        if (TextChips("Category##cg", &Sr::cat, kc, 4)) Sr::dirty = true;
        if (CommHeader()) {
            if (v.empty()) { char t[96]; if (hidden) snprintf(t, sizeof t, "You already have every ghost shared for %s.", LevelName(Sr::level)); else snprintf(t, sizeof t, "No ghosts shared for %s yet.", LevelName(Sr::level)); DashedEmpty(t); }
            float bw = BtnWidth("Downloading...", true), full = ImGui::GetContentRegionAvail().x;
            int rank = 0;
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(6), S(4)));
            for (auto& e : v) {
                ImGui::PushID(e.path.c_str());
                char tm[32]; SrFmt(tm, sizeof tm, e.ticks);
                ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList(); float h = S(44);
                dl->AddRectFilled(p, ImVec2(p.x + full, p.y + h), U32(Pal::Card2), S(8));
                char rk[8]; snprintf(rk, sizeof rk, "#%d", ++rank);
                dl->AddText(Ui::fSemi, Ui::fSemi->FontSize, ImVec2(p.x + S(10), p.y + (h - Ui::fSemi->FontSize) * 0.5f), U32(Pal::Text2), rk);
                float adw = 0;
                FitText(dl, Ui::fSemi, ImVec2(p.x + S(54), p.y + S(5)), full - S(54) - bw - S(120) - adw, U32(Pal::Text), e.name.c_str());
                std::string sub = CommSize(e.size);
                dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p.x + S(54), p.y + S(6) + Ui::fSemi->FontSize), U32(Pal::Text2), sub.c_str());
                float tw = Ui::fVal->CalcTextSizeA(Ui::fVal->FontSize, FLT_MAX, 0, tm).x;
                dl->AddText(Ui::fVal, Ui::fVal->FontSize, ImVec2(p.x + full - S(10) - bw - S(14) - tw - adw, p.y + (h - Ui::fVal->FontSize) * 0.5f), U32(Pal::Text), tm);
                ImGui::SetCursorScreenPos(ImVec2(p.x + full - S(10) - bw, p.y + (h - S(26)) * 0.5f));
                CommRowButton(e, bw);
                ImGui::SetCursorScreenPos(p); ImGui::Dummy(ImVec2(full, h));
                ImGui::PopID();
            }
            ImGui::PopStyleVar();
        }
    }
    EndCard();
    });
}
static void PageSpeedrun(const Snap& s) {
    CommAfterDownloads();
    if (!NeedGame(s)) return;
    if (kIsTR456) { Notice("Speedrun is for Tomb Raider I-III for now."); return; }
    SrRefresh(s.activeGame);
    int st = g_srState;
    // a cleared run waiting to be kept as a ghost
    if (st == 3) {
        Sec("srsave", [&] {
        char tm[32]; SrFmt(tm, sizeof tm, g_srTicks);
        char ttl[96]; snprintf(ttl, sizeof ttl, "Level cleared in %s", tm);
        if (BeginCard("srsave", ttl, 0, kSrCat[g_srCat])) {
            int better = 0; for (auto& g : Sr::list) if (g.level == g_srLevel && g.ticks <= g_srTicks) ++better;
            char t[160]; snprintf(t, sizeof t, "%s in %s. That's #%d of the saved ghosts for this level.", LevelName(g_srLevel), tm, better + 1);
            ImGui::PushFont(Ui::fMed); ImGui::TextUnformatted(t); ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, S(4)));
            Label("Name of the ghost", Pal::Text2);
            ImGui::PushFont(Ui::fMed); ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            ImGui::InputTextWithHint("##srn", "Name", Sr::name, sizeof Sr::name); ImGui::PopFont();
            Label("Color", Pal::Text2);
            for (int i = 0; i < 8; ++i) {
                if (i) ImGui::SameLine(0, S(8));
                ImVec2 p = ImGui::GetCursorScreenPos(); float r = S(13);
                ImGui::PushID(9100 + i);
                if (ImGui::InvisibleButton("##c", ImVec2(r * 2, r * 2))) Sr::color = i;
                ImGui::PopID();
                ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 c(p.x + r, p.y + r);
                dl->AddCircleFilled(c, r * 0.8f, IM_COL32(kSrColors[i][0], kSrColors[i][1], kSrColors[i][2], 255), 24);
                if (Sr::color == i) dl->AddCircle(c, r, U32(Pal::Text), 24, S(2));
            }
            ImGui::Dummy(ImVec2(0, S(4)));
            if (Btn("Save ghost", BtnPrimary)) {
                std::string nm = CleanName(Sr::name); if (nm.empty()) nm = "Run";
                std::string f = SpeedrunSaveGhost(nm, kSrColors[Sr::color]);
                if (f.empty()) Status("Couldn't save the ghost.");
                else { Status("Ghost saved: " + nm + " (" + tm + ")."); Sr::cat = g_srCat; Sr::level = g_srLevel; Sr::stage = 2; Sr::dirty = true; }
                g_srState = 0; g_srRace.clear();
            }
            ImGui::SameLine();
            if (Btn("Discard", BtnGhost)) { g_srState = 0; g_srRace.clear(); }
        }
        EndCard();
        });
    }
    if (Sr::stage == 0) Sr::stage = 1;   // v8: the category is picked in the level list and in the Race card
    if (Sr::stage == 1) {
        static const char* const kc[] = {kSrCat[0], kSrCat[1], kSrCat[2], kSrCat[3]};
        PageHeader("Speedrun", nullptr);
        float fw = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, "Category").x + S(6) + SelWidth(kc, 4);
        HeaderRight(fw, [&] { if (TextChips("Category", &Sr::cat, kc, 4)) Sr::dirty = true; });
        Sec("srlv", [&] {
        std::map<int, int> per; for (auto& g : Sr::list) per[g.level]++;
        if (BeginCard("srlv", "Pick a level")) {
            int hit = LevelGrid(s, per, "ghost", "ghosts");
            if (hit > 0) { Sr::level = hit; Sr::stage = 2; }
            else if (hit == 0) Status("Lara's Home can't be started from the level select.");
        }
        EndCard();
        });
        SecFlush(); return;
    }
    // ---- one level: start, race settings, its ghosts
    int lv = Sr::level;
    if (BackLink("All levels")) { Sr::stage = 1; return; }
    PageHeader(LevelName(lv), nullptr);
    {
        const char* pl = SpeedrunOn() && g_srLevel == lv ? "Running" : "Speedrun";
        HeaderRight(PillWidth(pl), [&] { Pill(pl); });
    }
    std::vector<int> mine; for (int i = 0; i < (int)Sr::list.size(); ++i) if (Sr::list[i].level == lv) mine.push_back(i);
    Sec("srgo", [&] {
    if (BeginCard("srgo", "Race")) {
        static const char* const kc[] = {kSrCat[0], kSrCat[1], kSrCat[2], kSrCat[3]};
        static const char* const opt[3] = {"All", "Top 1", "Top 5"};
        if (TextChips("Category", &Sr::cat, kc, 4)) Sr::dirty = true;
        ImGui::SameLine(0, S(12));
        TextChips("Ghosts", &Sr::show, opt, 3);
        bool can = s.versionOk && g_hooksOk && !PracticeBusy() && lv > 0;
        const char* go = SpeedrunOn() ? "Restart the run" : "Start the run";
        float gw = BtnWidth(go) + (SpeedrunOn() ? BtnWidth("Stop") + S(6) : 0);
        ImGui::SameLine(ImGui::GetContentRegionMax().x - gw);
        ImGui::BeginDisabled(!can);
        if (Btn(go, BtnPrimary)) {
            if (g_practicing) StopPracticing();
            g_cmp.on = false; if (SetupViewing()) { SetupStop(); g_setupView = -1; }
            SpeedrunStart(Sr::cat, lv, SrRaceFor(lv)); CloseMenu();
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Starts the level from its beginning. The timer is the level's own clock.");
        if (SpeedrunOn()) { ImGui::SameLine(0, S(6)); if (Btn("Stop")) SpeedrunStop(); }
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(9), (S(22) - Ui::fSmall->FontSize) * 0.5f));
        KeyHint(KeyName(Keys::vk[Keys::Load]).c_str(), "restart"); ImGui::SameLine(0, S(14)); KeyHint("BACKSPACE", "stop");
        ImGui::PopStyleVar();
    }
    EndCard();
    });
    Sec("srgh", [&] {
    char rr[32]; snprintf(rr, sizeof rr, "%d ghost%s", (int)mine.size(), mine.size() == 1 ? "" : "s");
    if (BeginCard("srgh", "Ranking", 0, rr)) {
        if (mine.empty()) Label("No ghost yet. Clear the level and save your run.");
        static int delArm = -1; static double delAt = 0;
        if (ImGui::GetTime() - delAt > 3) delArm = -1;
        float full = ImGui::GetContentRegionAvail().x, bh = S(40);
        float shw = kIsTR456 ? 0.f : std::max(BtnWidth("Retry", true), BtnWidth("Share", true)) + S(4), xw = S(26);
        uint32_t best = mine.empty() ? 0 : Sr::list[mine[0]].ticks;
        int rank = 0;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(6), S(4)));
        for (int i : mine) {
            const SrGhost& g = Sr::list[i]; ++rank;
            ImGui::PushID(9300 + i);
            ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
            bool raced = Sr::show == 0 || rank <= (Sr::show == 1 ? 1 : 5);
            dl->AddRectFilled(p, ImVec2(p.x + full, p.y + bh), rank == 1 ? U32(Pal::Gold, 0.10f) : U32(Pal::Card2), S(8));
            if (ImGui::IsMouseHoveringRect(p, ImVec2(p.x + full, p.y + bh))) dl->AddRect(p, ImVec2(p.x + full, p.y + bh), U32(Pal::Line), S(8));
            char rk[8]; snprintf(rk, sizeof rk, "#%d", rank);
            ImFont* f = Ui::fSemi; float ty = p.y + (bh - f->FontSize) * 0.5f;
            dl->AddText(f, f->FontSize, ImVec2(p.x + S(10), ty), U32(rank == 1 ? Pal::Gold : Pal::Text2), rk);
            dl->AddCircleFilled(ImVec2(p.x + S(54), p.y + bh * 0.5f), S(4.5f), IM_COL32(g.rgb[0], g.rgb[1], g.rgb[2], (int)(255 * ImGui::GetStyle().Alpha)), 16);
            // from the right: delete, share, delta, time
            float rx = p.x + full - S(8);
            float tx = rx - xw - S(8) - shw - S(14) - S(52) - S(14);
            {   char tmw[32]; SrFmt(tmw, sizeof tmw, g.ticks);
                FitText(dl, f, ImVec2(p.x + S(72), ty), tx - Ui::fVal->CalcTextSizeA(Ui::fVal->FontSize, FLT_MAX, 0, tmw).x - S(12) - p.x - S(72), U32(raced ? Pal::Text : Pal::Text2), g.name.c_str()); }
            char tm[32]; SrFmt(tm, sizeof tm, g.ticks); ImFont* fb = Ui::fVal;
            float tw = fb->CalcTextSizeA(fb->FontSize, FLT_MAX, 0, tm).x;
            dl->AddText(fb, fb->FontSize, ImVec2(tx - tw, p.y + (bh - fb->FontSize) * 0.5f), U32(rank == 1 ? Pal::Gold : Pal::Text), tm);
            if (rank > 1) {
                char d[32]; SrFmt(d, sizeof d, g.ticks - best); char dd[40]; snprintf(dd, sizeof dd, "+%s", strncmp(d, "0:", 2) ? d : d + 2);
                float dw = Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, dd).x;
                dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(tx + S(14) + S(52) - dw, p.y + (bh - Ui::fSmall->FontSize) * 0.5f), U32(Pal::Text2), dd);
            }
            ImGui::Dummy(ImVec2(full, bh));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(raced ? "Races with you" : "Not in the race (only the top ones are)");
            ImVec2 back = ImGui::GetCursorScreenPos();
            if (!kIsTR456) {
                ImGui::SetCursorScreenPos(ImVec2(rx - xw - S(8) - shw, p.y + (bh - S(26)) * 0.5f));
                if (CommShareState(g.file) == 2) {
                    ImGui::AlignTextToFramePadding(); ImGui::SetCursorPosY(ImGui::GetCursorPosY() - S(2));
                    Label("Sent", Pal::Green);
                } else if (g.ticks > kSrMaxTicks) { ImGui::Dummy(ImVec2(shw, S(26))); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Longer than 20 minutes: too long to share"); }
                else if (!CommListedGhost(g)) CommShareButton(g.file, g.name, shw, S(26));   // v8.1: not one already in the list (a download)
            }
            ImGui::SetCursorScreenPos(ImVec2(rx - xw, p.y + (bh - xw) * 0.5f));
            {
                ImVec2 a = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton("##del", ImVec2(xw, xw))) {
                    if (delArm == i) { DeleteFileA(g.file.c_str()); Sr::dirty = true; delArm = -1; ImGui::SetCursorScreenPos(back); ImGui::PopID(); break; }
                    delArm = i; delAt = ImGui::GetTime();
                }
                bool hv = ImGui::IsItemHovered();
                if (hv) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip(delArm == i ? "Click again to delete this ghost" : "Delete"); }
                if (hv || delArm == i) dl->AddRectFilled(a, ImVec2(a.x + xw, a.y + xw), delArm == i ? U32(Pal::Red, 0.35f) : U32(ImVec4(1, 1, 1, 0.07f)), S(6));
                ImVec2 c(a.x + xw * 0.5f, a.y + xw * 0.5f); float r = S(4);
                ImU32 xc = U32(delArm == i ? Pal::Red : hv ? Pal::Text : Pal::Text2);
                dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), xc, S(1.5f)); dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), xc, S(1.5f));
            }
            ImGui::SetCursorScreenPos(back);
            ImGui::PopID();
        }
        ImGui::PopStyleVar();
    }
    EndCard();
    });
    CommunityGhostCard(s);
    SecFlush();
}
// Top of the screen during a run: category and level, the run's clock, the best ghost.
static void DrawSpeedrunBar(const Snap& s, float y0) {
    int st = g_srState; if (st < 1 || st > 4 || !s.versionOk) return;
    if (st == 3 && Sr::clearedAt == 0) Sr::clearedAt = ImGui::GetTime();
    if (st != 3) Sr::clearedAt = 0;
    if (st == 3 && ImGui::GetTime() - Sr::clearedAt > 1.5 && !g_menuOpen && Sr::clearedAt > 0) {   // open the menu to save the ghost
        Sr::clearedAt = -1; Ui::page = 14; snprintf(Sr::name, sizeof Sr::name, "%s", ""); OpenMenu();
    }
    ImGuiIO& io = ImGui::GetIO();
    uint32_t t = st == 3 ? g_srTicks : st == 2 && g_srNowIgt >= g_srStartIgt ? g_srNowIgt - g_srStartIgt : 0;
    char head[96], big[32], below[160];
    snprintf(head, sizeof head, "%s  \xC2\xB7  %s", kSrCat[g_srCat], g_srLevel >= 0 ? LevelName(g_srLevel) : "");
    if (st == 1) snprintf(big, sizeof big, "Loading...");
    else if (st == 4) snprintf(big, sizeof big, "STOPPED");
    else SrFmt(big, sizeof big, t);
    uint32_t best = 0; const char* bestName = nullptr; for (auto& g : g_srRace) if (!best || g.ticks < best) { best = g.ticks; bestName = g.name.c_str(); }
    std::string lk = KeyName(Keys::vk[Keys::Load]);
    if (st == 3) snprintf(below, sizeof below, "LEVEL CLEARED");
    else if (st == 4) snprintf(below, sizeof below, "%s   \xC2\xB7   %s to try again   \xC2\xB7   BACKSPACE to leave", g_srStopWhy.c_str(), lk.c_str());
    else if (best) { char bt[32]; SrFmt(bt, sizeof bt, best); snprintf(below, sizeof below, "Best ghost: %s %s   \xC2\xB7   %s restarts   \xC2\xB7   BACKSPACE stops", bestName, bt, lk.c_str()); }
    else snprintf(below, sizeof below, "No ghost yet   \xC2\xB7   %s restarts   \xC2\xB7   BACKSPACE stops", lk.c_str());
    ImFont* fH = Ui::fSemi; ImFont* fT = Ui::fHuge;
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, y0), ImGuiCond_Always, ImVec2(0.5f, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, std::max(0.75f, Ui::hudOpacity)));
    ImGui::PushStyleColor(ImGuiCol_Border, A(Pal::Gold, 0.3f));
    {   // fixed width, so the ticking clock never resizes it
        float w = std::max(fH->CalcTextSizeA(fH->FontSize, FLT_MAX, 0, head).x, fT->CalcTextSizeA(fT->FontSize, FLT_MAX, 0, "00:00.00").x) + S(48);
        ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, FLT_MAX));
    }
    ImGui::Begin("##srbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize |
                                      ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings);
    auto centered = [&](ImFont* f, const char* txt, ImVec4 col) {
        float w = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, txt).x;
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - w) * 0.5f);
        ImGui::PushFont(f); ImGui::PushStyleColor(ImGuiCol_Text, col); ImGui::TextUnformatted(txt); ImGui::PopStyleColor(); ImGui::PopFont();
    };
    centered(fH, head, Pal::Gold);
    centered(fT, big, st == 3 ? Pal::Green : st == 4 ? Pal::Red : Pal::Text);
    ImVec2 wp = ImGui::GetWindowPos(), wsz = ImGui::GetWindowSize();
    ImGui::End();
    ImGui::PopStyleColor(2); ImGui::PopStyleVar(2);
    ImDrawList* fg = ImGui::GetForegroundDrawList(); ImFont* f = st == 3 ? Ui::fBig : Ui::fSemi;
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, below);
    ImVec2 p(wp.x + (wsz.x - ts.x) * 0.5f, wp.y + wsz.y + S(9));
    fg->AddRectFilled(ImVec2(p.x - S(10), p.y - S(3)), ImVec2(p.x + ts.x + S(10), p.y + ts.y + S(3)), U32(Pal::Bg, 0.7f), S(8));
    fg->AddText(f, f->FontSize, p, U32(st == 3 ? Pal::Green : Pal::Gold), below);
}
// BACKSPACE during a run: stop it. Returns true when it was for us.
static bool SpeedrunBack() { int st = g_srState; if (st == 1 || st == 2 || st == 4) { SpeedrunStop(); StatusCmp("Speedrun stopped."); return true; } return false; }
// ENTER does nothing during a run (it must not reach the other modes).
static bool SpeedrunBusy() { int st = g_srState; return st == 1 || st == 2 || st == 4; }
static bool SpeedrunLoadKey() { int st = g_srState; if (st == 1 || st == 2 || st == 4) { SpeedrunRestart(); return true; } return false; }
// ---------------------------------------------------------------- compare bar
// Top of the screen while comparing: the live attempt timer and both routes' results.
static void DrawCompareBar(const Snap& s, float y0) {
    if (!Ui::cmpBar || !CompareOn() || g_practicing || SetupUiActive() || g_srState || !s.versionOk || s.title || !s.lara) return;
    ImGuiIO& io = ImGui::GetIO();
    CompareInfo cm = CompareState();
    auto& runs = CompareRuns();
    uint32_t best[2] = {0, 0}; int cnt[2] = {0, 0};
    for (auto& r : runs) { if (!cnt[r.route] || r.ticks < best[r.route]) best[r.route] = r.ticks; cnt[r.route]++; }
    bool live = cm.running && cm.mode == 0;
    int route = live ? cm.runRoute : g_cmp.route;
    char tm[32];
    if (live) FmtSec(tm, sizeof tm, cm.elapsed);
    else if (!runs.empty() && runs.back().route == route) FmtSec(tm, sizeof tm, runs.back().ticks);   // last result stays up
    else snprintf(tm, sizeof tm, "0.00s");
    char head[16]; snprintf(head, sizeof head, "Route %s", route ? "B" : "A");
    std::string key = KeyName(Keys::vk[Keys::Load]);
    char below[96];
    if (cm.pending) snprintf(below, sizeof below, "Loading the start save...");
    else snprintf(below, sizeof below, "%s to %s   \xC2\xB7   ENTER to stop comparing", key.c_str(), live || !runs.empty() ? "restart" : "start");
    // best times: fastest route green, slowest red
    char bt[2][48]; ImVec4 bc[2] = {Pal::Text2, Pal::Text2};
    for (int r = 0; r < 2; ++r) {
        char b1[32]; if (cnt[r]) FmtSec(b1, sizeof b1, best[r]); else snprintf(b1, sizeof b1, "\xE2\x80\x94");
        snprintf(bt[r], sizeof bt[r], "%s best  %s", r ? "B" : "A", b1);
    }
    ImVec4 hc = Pal::Text;
    if (cnt[0] && cnt[1] && best[0] != best[1]) { int f = best[0] < best[1] ? 0 : 1; bc[f] = Pal::Green; bc[f ^ 1] = Pal::Red; hc = bc[route]; }
    ImFont* fH = Ui::fBig; ImFont* fT = Ui::fHuge; ImFont* fB = Ui::fSemi;
    const char* sep = "    \xC2\xB7    ";
    float wH = fH->CalcTextSizeA(fH->FontSize, FLT_MAX, 0, head).x, wT = fT->CalcTextSizeA(fT->FontSize, FLT_MAX, 0, "000.00s").x, gap = S(14);
    float w0 = fB->CalcTextSizeA(fB->FontSize, FLT_MAX, 0, bt[0]).x, ws = fB->CalcTextSizeA(fB->FontSize, FLT_MAX, 0, sep).x,
          w1 = fB->CalcTextSizeA(fB->FontSize, FLT_MAX, 0, bt[1]).x;
    float inner = std::max(wH + gap + wT, w0 + ws + w1);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, y0), ImGuiCond_Always, ImVec2(0.5f, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, S(2)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, std::max(0.75f, Ui::hudOpacity)));
    ImGui::PushStyleColor(ImGuiCol_Border, A(Pal::Gold, 0.3f));
    ImGui::Begin("##cmpbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize |
                                       ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings);
    ImGui::Dummy(ImVec2(inner, 0));
    float x0 = ImGui::GetCursorPosX();
    {   // "Route X" + timer (timer has a fixed width so the box doesn't jump while it counts)
        float y = ImGui::GetCursorPosY(), wt = fT->CalcTextSizeA(fT->FontSize, FLT_MAX, 0, tm).x;
        float left = x0 + (inner - (wH + gap + wT)) * 0.5f;
        ImGui::SetCursorPos(ImVec2(left, y + (fT->FontSize - fH->FontSize) * 0.62f));
        ImGui::PushFont(fH); ImGui::PushStyleColor(ImGuiCol_Text, hc); ImGui::TextUnformatted(head); ImGui::PopStyleColor(); ImGui::PopFont();
        ImGui::SetCursorPos(ImVec2(left + wH + gap + (wT - wt) * 0.5f, y));
        ImGui::PushFont(fT); ImGui::PushStyleColor(ImGuiCol_Text, live ? Pal::Gold : Pal::Text2); ImGui::TextUnformatted(tm); ImGui::PopStyleColor(); ImGui::PopFont();
    }
    {   // both best times
        ImGui::SetCursorPosX(x0 + (inner - (w0 + ws + w1)) * 0.5f);
        ImGui::PushFont(fB);
        ImGui::TextColored(bc[0], "%s", bt[0]); ImGui::SameLine(0, 0);
        ImGui::TextColored(Pal::Dim, "%s", sep); ImGui::SameLine(0, 0);
        ImGui::TextColored(bc[1], "%s", bt[1]);
        ImGui::PopFont();
    }
    ImVec2 wp = ImGui::GetWindowPos(), wsz = ImGui::GetWindowSize();
    ImGui::End();
    ImGui::PopStyleColor(2); ImGui::PopStyleVar(3);
    // hint right below the box, in the live timer's gold
    ImDrawList* fg = ImGui::GetForegroundDrawList(); ImFont* f = Ui::fSemi;
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, below);
    ImVec2 p(wp.x + (wsz.x - ts.x) * 0.5f, wp.y + wsz.y + S(6));
    fg->AddRectFilled(ImVec2(p.x - S(10), p.y - S(3)), ImVec2(p.x + ts.x + S(10), p.y + ts.y + S(3)), U32(Pal::Bg, 0.7f), S(8));
    fg->AddText(f, f->FontSize, p, U32(Pal::Gold), below);
}

// ---------------------------------------------------------------- free camera: pick the finish tile
static bool MakeCamFrom(Cam3& k, const float* pos, float yaw, float pitch) {
    float cp = cosf(pitch);
    k.f[0] = sinf(yaw) * cp; k.f[1] = -sinf(pitch); k.f[2] = cosf(yaw) * cp;
    for (int i = 0; i < 3; ++i) k.p[i] = pos[i];
    float rl = sqrtf(k.f[2] * k.f[2] + k.f[0] * k.f[0]); if (rl < 1e-4f) return false;
    k.r[0] = k.f[2] / rl; k.r[1] = 0; k.r[2] = -k.f[0] / rl;
    k.u[0] = k.r[1] * k.f[2] - k.r[2] * k.f[1]; k.u[1] = k.r[2] * k.f[0] - k.r[0] * k.f[2]; k.u[2] = k.r[0] * k.f[1] - k.r[1] * k.f[0];
    ImGuiIO& io = ImGui::GetIO();
    k.c = ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    k.focal = k.c.x / tanf(g_ghost.fov * 0.5f * 3.14159265f / 180.0f);
    return true;
}
static bool InQuad(const ImVec2* q, ImVec2 p) {
    float s = 0;
    for (int i = 0; i < 4; ++i) {
        ImVec2 a = q[i], b = q[(i + 1) & 3];
        float c = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        if (c != 0) { if (s == 0) s = c; else if ((c > 0) != (s > 0)) return false; }
    }
    return true;
}
// One floor tile (1024 x 1024 world units) as a glowing outline.
static void DrawTile(ImDrawList* dl, const Cam3& k, float x0, float z0, float y, ImU32 rgb, float strength, bool fill) {
    ImVec2 q[4]; float xs[4] = {x0, x0 + 1024, x0 + 1024, x0}, zs[4] = {z0, z0, z0 + 1024, z0 + 1024};
    for (int i = 0; i < 4; ++i) if (!Proj(k, xs[i], y - 4, zs[i], q[i])) return;
    int r = rgb & 0xFF, g = (rgb >> 8) & 0xFF, b = (rgb >> 16) & 0xFF;
    if (fill) dl->AddConvexPolyFilled(q, 4, IM_COL32(r, g, b, (int)(70 * strength)));
    for (int w = 4; w >= 1; --w) dl->AddPolyline(q, 4, IM_COL32(r, g, b, (int)(strength * (w == 1 ? 255 : 50))), ImDrawFlags_Closed, (float)w * 3.0f - 1.0f);
}
// A floor square drawn on the real floor (ramps and TR3 triangles), when we know which square it is.
static void DrawSq(ImDrawList* dl, const Cam3& k, const FcRoom* m, int i, float x0, float z0, float y, ImU32 rgb, float strength, bool fill) {
    if (!m || i < 0 || i >= (int)m->floor.size()) { DrawTile(dl, k, x0, z0, y, rgb, strength, fill); return; }
    const int N = 4; ImVec2 q[4 * N];
    float cx[4] = {1, 1022, 1022, 1}, cz[4] = {1, 1, 1022, 1022};
    for (int e = 0; e < 4; ++e)
        for (int j = 0; j < N; ++j) {
            float t = (float)j / N, lx = cx[e] + (cx[(e + 1) & 3] - cx[e]) * t, lz = cz[e] + (cz[(e + 1) & 3] - cz[e]) * t;
            if (!Proj(k, x0 + lx, FcFloorY(*m, i, lx, lz) - 4, z0 + lz, q[e * N + j])) return;
        }
    int r = rgb & 0xFF, g = (rgb >> 8) & 0xFF, b = (rgb >> 16) & 0xFF;
    if (fill) dl->AddConcavePolyFilled(q, 4 * N, IM_COL32(r, g, b, (int)(70 * strength)));
    for (int w = 4; w >= 1; --w) dl->AddPolyline(q, 4 * N, IM_COL32(r, g, b, (int)(strength * (w == 1 ? 255 : 50))), ImDrawFlags_Closed, (float)w * 3.0f - 1.0f);
}
// The room square at tile sx / sz whose floor is nearest height y.
static const FcRoom* FindSq(const std::vector<FcRoom>* rooms, int sx, int sz, float y, int& idx) {
    const FcRoom* best = nullptr; float bd = 1e30f; idx = -1;
    if (!rooms) return nullptr;
    for (auto& m : *rooms) {
        if (!m.nx) continue;
        int xx = sx - (m.rx >> 10), zz = sz - (m.rz >> 10);
        if (xx < 0 || zz < 0 || xx >= m.nx || zz >= m.nz) continue;
        int i = xx * m.nz + zz; if (m.floor[i] == -127) continue;
        float d = fabsf(FcFloorY(m, i, 512, 512) - y);
        if (d < bd) { bd = d; best = &m; idx = i; }
    }
    return best;
}
static void FreecamFrame(const Snap& s) {
    int res = FreecamTick();
    FcView v = FreecamView();
    bool trn = CmpWiz::mode == 1;
    if (res == -1) { FreecamStop(); CmpWiz::step = 0; Status(trn ? "Training setup cancelled." : "Compare setup cancelled."); return; }
    if (res == 1) {
        if (!v.sel) StatusCmp("Pick a finish first: hold right click and left click a tile, an enemy or an item.");
        else {
            CompareCfg& c = ModeCfg(trn ? 1 : 0);
            if (v.selKind && v.targets) {
                int obj = 0; for (auto& t : *v.targets) if (t.idx == v.selItem) obj = t.obj;
                c.goal = v.selKind == 1 ? 6 : 7; c.room = v.selItem; c.anim = obj; c.sx = v.selX; c.sz = v.selZ; c.sy = kNoY;
            } else { c.goal = 1; c.room = v.selRoom; c.sx = v.selX; c.sz = v.selZ; c.sy = (int)v.selY; }
            c.captured = true;
            FreecamStop(); CmpWiz::step = 0;
            const char* what = c.goal == 6 ? "Finish set on that enemy" : c.goal == 7 ? "Finish set on that item" : "Finish tile set";
            if (trn) {   // v8: the "Save Training Scenario" window
                g_trickCur = -1; g_scenFreecam = true; g_scenName[0] = 0; g_scenPopup = true;
                Ui::page = 11; OpenMenu(); StatusCmp(std::string(what) + ". Name the scenario and choose what counts as a fail.");
                return;
            }
            g_cmp.on = true; CompareClear(); g_cmp.route = 0;   // v8.1: Route A starts right away
            g_startOnClose = 1; StatusCmp(std::string(what) + ". Route A starts.");
            return;
        }
    }
    if (!v.on) return;
    Cam3 k; if (!MakeCamFrom(k, v.pos, v.yaw, v.pitch)) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImGuiIO& io = ImGui::GetIO();
    // hovered tile: the closest floor tile under the mouse (only while aiming)
    bool hov = false; int hr = -1, hi = -1, hx = 0, hz = 0; float hy = 0, best = 1e30f;
    if (v.aiming && v.rooms) {
        int cx = (int)v.pos[0] >> 10, cz = (int)v.pos[2] >> 10; const int R = 28;
        for (int r = 0; r < (int)v.rooms->size(); ++r) {
            const FcRoom& m = (*v.rooms)[r]; if (!m.nx) continue;
            int bx = m.rx >> 10, bz = m.rz >> 10;
            int x0 = std::max(0, cx - R - bx), x1 = std::min(m.nx - 1, cx + R - bx), z0 = std::max(0, cz - R - bz), z1 = std::min(m.nz - 1, cz + R - bz);
            for (int xx = x0; xx <= x1; ++xx)
                for (int zz = z0; zz <= z1; ++zz) {
                    int i = xx * m.nz + zz; int f = m.floor[i];
                    if (f == -127 || m.pit[i]) continue;
                    float wx = (float)(m.rx + xx * 1024), wz = (float)(m.rz + zz * 1024);
                    float lxs[4] = {1, 1022, 1022, 1}, lzs[4] = {1, 1, 1022, 1022}, ys[4], ymax = -1e30f;
                    for (int c = 0; c < 4; ++c) { ys[c] = FcFloorY(m, i, lxs[c], lzs[c]); ymax = std::max(ymax, ys[c]); }
                    if (ymax < v.pos[1]) continue;                               // floors above the camera face away
                    float y = FcFloorY(m, i, 512, 512);
                    ImVec2 q[4]; bool ok = true;
                    for (int c = 0; c < 4 && ok; ++c) ok = Proj(k, wx + lxs[c], ys[c], wz + lzs[c], q[c]);
                    if (!ok || !InQuad(q, io.MousePos)) continue;
                    float dx = wx + 512 - v.pos[0], dy = y - v.pos[1], dz = wz + 512 - v.pos[2], d = dx * dx + dy * dy + dz * dz;
                    if (d < best) { best = d; hov = true; hr = r; hi = i; hx = (m.rx >> 10) + xx; hz = (m.rz >> 10) + zz; hy = y; }
                }
        }
    }
    // enemies and items: a marker each; one under the mouse wins over the floor tile behind it
    int ht = -1; float htd = 1e30f;
    auto tpos = [](const FcTarget& t, float* o) { o[0] = t.x; o[1] = t.y - (t.kind == 1 ? 420.0f : 60.0f); o[2] = t.z; };
    if (v.targets) {
        for (int i = 0; i < (int)v.targets->size(); ++i) {
            const FcTarget& t = (*v.targets)[i]; float w[3]; tpos(t, w); ImVec2 sp; float dep = 0;
            if (!Proj(k, w[0], w[1], w[2], sp, &dep) || dep < 64 || dep > 24000) continue;
            float rad = std::max(S(16), std::min(S(60), (t.kind == 1 ? 420.0f : 180.0f) * k.focal / dep));
            if (v.aiming) {
                float dx = sp.x - io.MousePos.x, dy = sp.y - io.MousePos.y, d2 = dx * dx + dy * dy;
                if (d2 < rad * rad && d2 < htd) { htd = d2; ht = i; }
            }
        }
    }
    if (ht >= 0) hov = false;
    if (v.click) { if (ht >= 0) FreecamSelectTarget((*v.targets)[ht].idx); else if (hov) FreecamSelect(hr, hx, hz, hy); }
    {   int si; const FcRoom* sm = FindSq(v.rooms, (int)v.start[0] >> 10, (int)v.start[2] >> 10, v.start[1], si);
        DrawSq(dl, k, sm, si, (float)(((int)v.start[0] >> 10) << 10), (float)(((int)v.start[2] >> 10) << 10), v.start[1], IM_COL32(110, 220, 120, 255), 1.0f, true); }
    if (v.targets) {
        float pulse = 0.75f + 0.25f * sinf((float)ImGui::GetTime() * 5.0f);
        for (int i = 0; i < (int)v.targets->size(); ++i) {
            const FcTarget& t = (*v.targets)[i]; float w[3]; tpos(t, w); ImVec2 sp; float dep = 0;
            if (!Proj(k, w[0], w[1], w[2], sp, &dep) || dep < 64 || dep > 24000) continue;
            bool selT = v.sel && v.selKind && v.selItem == t.idx, hovT = i == ht;
            float rad = std::max(S(8), std::min(S(26), (t.kind == 1 ? 260.0f : 120.0f) * k.focal / dep));
            ImU32 col = t.kind == 1 ? IM_COL32(235, 80, 70, 255) : IM_COL32(240, 200, 90, 255);
            float a = selT ? pulse : hovT ? 1.0f : 0.55f;
            int r = col & 0xFF, g = (col >> 8) & 0xFF, b = (col >> 16) & 0xFF;
            if (t.kind == 1) {   // enemy: ring with a cross
                dl->AddCircleFilled(sp, rad, IM_COL32(r, g, b, (int)(40 * a)), 24);
                dl->AddCircle(sp, rad, IM_COL32(r, g, b, (int)(255 * a)), 24, S(selT ? 3.0f : 2.0f));
                float q = rad * 0.45f;
                dl->AddLine(ImVec2(sp.x - q, sp.y - q), ImVec2(sp.x + q, sp.y + q), IM_COL32(r, g, b, (int)(255 * a)), S(2));
                dl->AddLine(ImVec2(sp.x - q, sp.y + q), ImVec2(sp.x + q, sp.y - q), IM_COL32(r, g, b, (int)(255 * a)), S(2));
            } else {             // item: diamond
                ImVec2 d[4] = {ImVec2(sp.x, sp.y - rad), ImVec2(sp.x + rad, sp.y), ImVec2(sp.x, sp.y + rad), ImVec2(sp.x - rad, sp.y)};
                dl->AddConvexPolyFilled(d, 4, IM_COL32(r, g, b, (int)(50 * a)));
                dl->AddPolyline(d, 4, IM_COL32(r, g, b, (int)(255 * a)), ImDrawFlags_Closed, S(selT ? 3.0f : 2.0f));
            }
            if (selT) dl->AddCircle(sp, rad + S(7), IM_COL32(r, g, b, (int)(200 * pulse)), 32, S(2));
            if (selT || hovT) {
                const char* nm = t.kind == 1 ? EnemyName(t.obj) : PickupName(t.obj); if (!nm) nm = "Enemy";
                char lb[96]; snprintf(lb, sizeof lb, "%s%s", selT ? (t.kind == 1 ? "FINISH: kill " : "FINISH: pick up ") : "", nm);
                ImFont* f = Ui::fSemi; ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, lb);
                ImVec2 p(sp.x - ts.x * 0.5f, sp.y - rad - S(10) - ts.y);
                dl->AddRectFilled(ImVec2(p.x - S(8), p.y - S(3)), ImVec2(p.x + ts.x + S(8), p.y + ts.y + S(3)), U32(Pal::Bg, 0.8f), S(6));
                dl->AddText(f, f->FontSize, p, selT ? col : U32(Pal::Text), lb);
            }
        }
    }
    if (v.sel && !v.selKind) {
        float pulse = 0.75f + 0.25f * sinf((float)ImGui::GetTime() * 5.0f);
        int si; const FcRoom* sm = FindSq(v.rooms, v.selX, v.selZ, v.selY, si);
        DrawSq(dl, k, sm, si, (float)(v.selX << 10), (float)(v.selZ << 10), v.selY, IM_COL32(235, 70, 60, 255), pulse, true);
    }
    if (hov && !(v.sel && !v.selKind && hx == v.selX && hz == v.selZ)) DrawSq(dl, k, hr >= 0 ? &(*v.rooms)[hr] : nullptr, hi, (float)(hx << 10), (float)(hz << 10), hy, IM_COL32(240, 240, 240, 255), 0.8f, false);
    // banner
    ImDrawList* fg = ImGui::GetForegroundDrawList();
    const char* t1 = "SELECT FINISH LINE";
    const char* t2 = v.sel ? (CmpWiz::mode == 1 ? "ENTER to confirm   \xC2\xB7   BACKSPACE to cancel   \xC2\xB7   Hold RIGHT CLICK to use the mouse"
                                                : "ENTER to confirm   \xC2\xB7   BACKSPACE to cancel   \xC2\xB7   Hold RIGHT CLICK to use the mouse")
                           : "BACKSPACE to cancel   \xC2\xB7   Hold RIGHT CLICK to use the mouse";
    const char* t3 = "WASD move   \xC2\xB7   Q / E down / up   \xC2\xB7   SHIFT faster   \xC2\xB7   mouse to look";
    ImFont* f1 = Ui::fHuge; ImFont* f2 = Ui::fSemi; ImFont* f3 = Ui::fSmall;
    ImVec2 s1 = f1->CalcTextSizeA(f1->FontSize, FLT_MAX, 0, t1), s2 = f2->CalcTextSizeA(f2->FontSize, FLT_MAX, 0, t2), s3 = f3->CalcTextSizeA(f3->FontSize, FLT_MAX, 0, t3);
    float w = std::max(s1.x, std::max(s2.x, s3.x)) + S(48), h = s1.y + s2.y + s3.y + S(30);
    ImVec2 a(io.DisplaySize.x * 0.5f - w * 0.5f, S(16)), b(a.x + w, a.y + h);
    fg->AddRectFilled(a, b, U32(Pal::Bg, 0.88f), S(12)); fg->AddRect(a, b, U32(Pal::Gold, 0.4f), S(12), 0, S(1));
    float y = a.y + S(10);
    fg->AddText(f1, f1->FontSize, ImVec2(io.DisplaySize.x * 0.5f - s1.x * 0.5f, y), U32(Pal::Gold), t1); y += s1.y + S(4);
    fg->AddText(f2, f2->FontSize, ImVec2(io.DisplaySize.x * 0.5f - s2.x * 0.5f, y), U32(Pal::Text), t2); y += s2.y + S(4);
    fg->AddText(f3, f3->FontSize, ImVec2(io.DisplaySize.x * 0.5f - s3.x * 0.5f, y), U32(Pal::Dim), t3);
    {   // what to click, right below the box, in the title's gold
        const char* t4 = "Click on a floor tile, an enemy or an item"; ImFont* f4 = Ui::fBig;
        ImVec2 s4 = f4->CalcTextSizeA(f4->FontSize, FLT_MAX, 0, t4), p(io.DisplaySize.x * 0.5f - s4.x * 0.5f, b.y + S(8));
        fg->AddRectFilled(ImVec2(p.x - S(12), p.y - S(4)), ImVec2(p.x + s4.x + S(12), p.y + s4.y + S(4)), U32(Pal::Bg, 0.75f), S(8));
        fg->AddText(f4, f4->FontSize, p, U32(Pal::Gold), t4);
    }
    if (!v.aiming) {   // crosshair
        ImVec2 c(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
        fg->AddCircle(c, S(4), IM_COL32(255, 255, 255, 160), 16, S(1.5f));
    }
}

// ---------------------------------------------------------------- main entry

// ---------------------------------------------------------------- v8: "Find any action" in the title bar
namespace Find { static char buf[64] = ""; static int sel = 0; }
static void DrawFind(const Snap& s, ImVec2 wp, float ww, float hh) {
    (void)ww;
    float fw = S(230), fh = S(32), fx = g_findRight - fw, fy = wp.y + (hh - fh) * 0.5f;
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool focused = ImGui::GetActiveID() == ImGui::GetID("##find");
    dl->AddRectFilled(ImVec2(fx, fy), ImVec2(fx + fw, fy + fh), U32(Pal::Panel), S(8));
    dl->AddRect(ImVec2(fx, fy), ImVec2(fx + fw, fy + fh), focused ? U32(Pal::Gold, 0.6f) : Hex(0x34353B), S(8), 0, S(1));
    {   // magnifier
        ImVec2 c(fx + S(10) + S(6), fy + fh * 0.5f - S(1)); ImU32 ic = Hex(0x8F8B84);
        dl->AddCircle(c, S(4.6f), ic, 16, S(1.5f));
        dl->AddLine(ImVec2(c.x + S(3.4f), c.y + S(3.4f)), ImVec2(c.x + S(6.5f), c.y + S(6.5f)), ic, S(1.5f));
    }
    const char* kk = "CTRL K"; float kw = KbdWidth(kk), kh = Ui::fSmallB->FontSize + S(4);
    if (!Find::buf[0]) DrawKbd(dl, ImVec2(fx + fw - S(10) - kw, fy + (fh - kh) * 0.5f), kk, Hex(0x3A3B41), U32(Pal::Text2));
    float ix = fx + S(10) + S(14) + S(8);
    ImGui::SetCursorScreenPos(ImVec2(ix, fy + S(1)));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0)); ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0, 0, 0, 0)); ImGui::PushStyleColor(ImGuiCol_TextDisabled, HexV(0x8F8B84));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, (fh - S(2) - Ui::fMed->FontSize) * 0.5f));
    ImGui::PushFont(Ui::fMed);
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_K, false)) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(fx + fw - S(10) - (Find::buf[0] ? 0 : kw + S(8)) - ix);
    bool enter = ImGui::InputTextWithHint("##find", "Find any action", Find::buf, sizeof Find::buf, ImGuiInputTextFlags_EnterReturnsTrue);
    bool active = ImGui::IsItemActive();
    ImGui::PopFont(); ImGui::PopStyleVar(2); ImGui::PopStyleColor(4);
    if (active && ImGui::IsKeyPressed(ImGuiKey_Escape)) { Find::buf[0] = 0; return; }
    if (!Find::buf[0]) { Find::sel = 0; return; }
    // what can be found: every page, plus a few one-click actions
    struct It { const char* name; int page; int act; };
    static const It items[] = {
        {"Overview", 0, 0}, {"Level select", 0, 0}, {"Finish level", 0, 0}, {"Lara", 1, 0}, {"Player: health and movement", 1, 0}, {"Weapons", 1, 0}, {"Inventory and items", 1, 0},
        {"Saves", 4, 0}, {"Save states", 4, 0}, {"Compare two routes", 10, 0}, {"Training", 11, 0}, {"Learn: setups and glitches", 13, 0}, {"Community setups", 13, 0},
        {"Triggers", 12, 0}, {"Spawn enemies", 5, 0}, {"Chaos", 9, 0}, {"Speedrun and ghosts", 14, 0}, {"HUD", 6, 0}, {"Input display", 6, 0}, {"Trigger map", 6, 0},
        {"Files and folders", 6, 0}, {"Controls and keys", 6, 0}, {"Settings", 8, 0},
        {"Save state now", -1, 1}, {"Full health", -1, 2}, {"Give all weapons", -1, 3}, {"Give level pickups", -1, 4}, {"Create a sequence", -1, 5}, {"Record a setup or glitch", -1, 6}};
    auto has = [](const char* hay, const char* nd) {
        for (const char* h = hay; *h; ++h) { const char* a = h; const char* b = nd;
            while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { ++a; ++b; }
            if (!*b) return true; }
        return false; };
    bool inLevel = s.versionOk && !s.title && s.lara;
    std::vector<const It*> hits;
    for (auto& it : items) {
        if (!has(it.name, Find::buf)) continue;
        if (kIsTR456 && (it.page == 9 || it.page == 13 || it.page == 14 || it.act >= 5)) continue;
        if (it.act && !inLevel) continue;
        hits.push_back(&it); if (hits.size() >= 8) break;
    }
    if (active && ImGui::IsKeyPressed(ImGuiKey_DownArrow)) Find::sel = std::min(Find::sel + 1, (int)hits.size() - 1);
    if (active && ImGui::IsKeyPressed(ImGuiKey_UpArrow)) Find::sel = std::max(Find::sel - 1, 0);
    if (Find::sel >= (int)hits.size()) Find::sel = 0;
    const It* run = nullptr;
    ImGui::SetNextWindowPos(ImVec2(fx, fy + fh + S(4)));
    ImGui::SetNextWindowSize(ImVec2(fw, 0));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Pal::Card); ImGui::PushStyleColor(ImGuiCol_Border, HexV(0x34353B));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(6), S(6))); ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(8));
    ImGui::Begin("##findres", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize);
    if (hits.empty()) Label("Nothing found");
    for (int i = 0; i < (int)hits.size(); ++i) {
        ImGui::PushID(i); ImGui::PushFont(Ui::fMed);
        char t[96]; snprintf(t, sizeof t, "%s", hits[i]->name);   // v8.2: no arrow after page names (the font has no such sign: it showed "?")
        if (ImGui::Selectable(t, i == Find::sel, 0, ImVec2(fw - S(12), S(28)))) run = hits[i];
        ImGui::PopFont(); ImGui::PopID();
    }
    ImGui::End();
    ImGui::PopStyleVar(2); ImGui::PopStyleColor(2);
    if (enter && !hits.empty()) run = hits[Find::sel];
    if (!run) return;
    Find::buf[0] = 0; Find::sel = 0;
    if (run->page >= 0) { if (Ui::page != run->page) { Ui::page = run->page; Ui::pageAnim = 0; } if (run->page == 13) SuPage::browse = false; return; }
    switch (run->act) {
    case 1: if (!PracticeBusy() && PracticeAvailable()) { char nm[128]; snprintf(nm, sizeof nm, "%s %s", LevelName(s.level), FmtTime(s.igt).c_str()); StartCapture(nm); } break;
    case 2: SetHpNow(1000); break;
    case 3: RequestGive(1); break;
    case 4: RequestGive(4); break;
    case 5: SetupCreate(2); break;
    case 6: SetupCreate(2); break;
    }
}

// ---------------------------------------------------------------- v8 dialogs
// A centred card over the menu, with the rest dimmed. Call between the menu's Begin/End.
static bool BeginDialog(const char* id, float w) {
    if (!ImGui::IsPopupOpen(id)) ImGui::OpenPopup(id);
    ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    ImGui::SetNextWindowPos(ImVec2(wp.x + ws.x * 0.5f, wp.y + ws.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(22), S(20)));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(14));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, S(1));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(Pal::Card.x, Pal::Card.y, Pal::Card.z, 1));
    ImGui::PushStyleColor(ImGuiCol_Border, Pal::Line);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0, 0, 0, 0.6f));
    bool r = ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleColor(3); ImGui::PopStyleVar(3);
    if (r) {
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddText(Ui::fBold, Ui::fBold->FontSize, p, U32(Pal::Text), ImGui::FindRenderedTextEnd(id) == id ? "" : std::string(id, ImGui::FindRenderedTextEnd(id)).c_str());
        ImGui::Dummy(ImVec2(0, Ui::fBold->FontSize + S(4)));
    }
    return r;
}
static void EndDialog() { ImGui::EndPopup(); }
// Two lines of facts: "Start   Wall - spike corridor · The Great Wall"
static void DialogFact(const char* k, const std::string& v) {
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = Ui::fMed->FontSize + S(4);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p.x, p.y + (h - Ui::fSmall->FontSize) * 0.5f), U32(Pal::Text2), k);
    FitText(dl, Ui::fMed, ImVec2(p.x + S(76), p.y + S(2)), w - S(76), U32(Pal::Text), v.c_str());
    ImGui::Dummy(ImVec2(w, h));
}
// "Level  -  [ name ]  -  Tank Controls": only the middle is typed. Returns true on ENTER.
static bool NameRow(const char* id, const char* lv, char* buf, size_t n, const char* hint) {
    int sc = ControlScheme();
    std::string pre = std::string(lv && *lv ? lv : "Unknown level") + "  -", post = sc >= 0 ? std::string("-  ") + (sc ? "Modern" : "Tank") + " Controls" : std::string();
    ImGui::PushFont(Ui::fMed);
    float pw = ImGui::CalcTextSize(pre.c_str()).x, qw = post.empty() ? 0 : ImGui::CalcTextSize(post.c_str()).x, sp = S(8);
    float avail = ImGui::GetContentRegionAvail().x;
    if (pw > avail * 0.4f) pw = avail * 0.4f;
    float y0 = ImGui::GetCursorPosY(), fh = ImGui::GetFrameHeight();
    ImVec2 p = ImGui::GetCursorScreenPos();
    FitText(ImGui::GetWindowDrawList(), Ui::fMed, ImVec2(p.x, p.y + (fh - Ui::fMed->FontSize) * 0.5f), pw, U32(Pal::Text2), pre.c_str());
    ImGui::Dummy(ImVec2(pw, fh)); ImGui::SameLine(0, sp); ImGui::SetCursorPosY(y0);
    ImGui::SetNextItemWidth(std::max(S(80), ImGui::GetContentRegionAvail().x - (post.empty() ? 0 : qw + sp)));
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    bool enter = ImGui::InputTextWithHint(id, hint, buf, n, ImGuiInputTextFlags_EnterReturnsTrue);
    if (!post.empty()) { ImGui::SameLine(0, sp); ImGui::SetCursorPosY(y0 + (fh - ImGui::GetTextLineHeight()) * 0.5f); ImGui::TextColored(Pal::Text2, "%s", post.c_str()); }
    ImGui::PopFont();
    ImGui::SetCursorPosY(y0 + fh + ImGui::GetStyle().ItemSpacing.y);
    return enter;
}
// Buttons at the right of the dialog's last row. Returns 1 for the primary one, 2 for the other.
static int DialogButtons(const char* primary, const char* other, bool canPrimary) {
    float w1 = BtnWidth(primary), w2 = BtnWidth(other), gap = S(8);
    ImGui::Dummy(ImVec2(0, S(4)));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - w1 - w2 - gap);
    int r = 0;
    if (Btn(other, BtnSecondary)) r = 2;
    ImGui::SameLine(0, gap);
    ImGui::BeginDisabled(!canPrimary);
    if (Btn(primary, BtnPrimary)) r = 1;
    ImGui::EndDisabled();
    return r;
}
static const int kTimeLimits[] = {0, 10, 15, 20, 30, 45, 60, 90, 120, 180};
static void TimeLimitSel(int* v) {
    static const char* names[] = {"No limit", "0:10", "0:15", "0:20", "0:30", "0:45", "1:00", "1:30", "2:00", "3:00"};
    int cur = 0; for (int i = 0; i < 10; ++i) if (kTimeLimits[i] <= *v) cur = i;
    float rowH = S(30); ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, sw = SelWidth(names, 10);
    ImGui::GetWindowDrawList()->AddText(Ui::fMed, Ui::fMed->FontSize, ImVec2(p.x, p.y + (rowH - Ui::fMed->FontSize) * 0.5f), U32(Pal::Text), "Time limit");
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - sw, p.y));
    if (BeginSel("##tlim", names[cur], sw)) {
        for (int i = 0; i < 10; ++i) { ImGui::PushID(i); if (ImGui::Selectable(names[i], i == cur)) *v = kTimeLimits[i]; if (i == cur) ImGui::SetItemDefaultFocus(); ImGui::PopID(); }
        EndSel();
    }
}
// v8: after ENTER at the finish line of a new Training Scenario.
static void ScenarioDialog(const Snap& s) {
    if (!g_scenPopup) return;
    CompareCfg& c = g_trn;
    if (!BeginDialog("Save Training Scenario##scen", S(520))) return;
    // v8.2: just the name and the one fail option (dying always fails, no time limit)
    const char* lv = ""; for (auto& p : g_practice) if (p.name == c.saveName) lv = LevelName(p.level);
    if (!g_scenName[0]) {
        if (c.goal == 6 || c.goal == 7) snprintf(g_scenName, sizeof g_scenName, "%s %s", c.goal == 6 ? "Kill" : "Get", TargetName(c));
        else snprintf(g_scenName, sizeof g_scenName, "%s", CompareGoalName(c.goal));
    }
    bool enter = NameRow("##scn", lv, g_scenName, sizeof g_scenName, "Name of the scenario");
    ImGui::Dummy(ImVec2(0, S(2)));
    Toggle("Fail when Lara takes damage", &g_trnOpt.failOnDamage);
    g_trnOpt.timeLimit = 0;
    int b = DialogButtons("Save scenario", "Cancel", g_scenName[0] != 0);
    if (b == 1 || (enter && g_scenName[0])) {
        Trick tk; tk.game = s.activeGame; tk.name = CleanName(g_scenName); tk.cfg = c;
        tk.failDmg = g_trnOpt.failOnDamage; tk.timeLimit = g_trnOpt.timeLimit; tk.level = TrickLevel(tk); tk.scheme = ControlScheme();
        TrickFolder(tk);
        if (!g_pendThumb.empty()) { WriteThumb(tk.folder + "thumb.bin", g_pendThumb, g_pendThumbW, g_pendThumbH); g_pendThumb.clear(); }
        SaveTrick(tk); g_trn.savePath = tk.cfg.savePath;
        g_tricks.push_back(tk); g_trickCur = (int)g_tricks.size() - 1; g_trnSeen = TrainerRuns().size();
        g_scenName[0] = 0; g_scenPopup = false;
        ImGui::CloseCurrentPopup();
        ReloadStartAndMenu(1, "Saved Training Scenario: " + TrickTitle(tk) + ".");
    } else if (b == 2) {   // back to setting up the finish line
        g_scenPopup = false; ImGui::CloseCurrentPopup();
        c.captured = false; CmpWiz::mode = 1; CmpWiz::step = 2;
        if (g_scenFreecam && !kIsTR456) { CloseMenu(); if (FreecamStart()) { CmpWiz::step = 5; StatusCmp("Select the finish line."); } else OpenMenu(); }
        if (CmpWiz::step == 2) Status("Pick the finish line again.");
    }
    EndDialog();
}
// v8: after ENTER on a recorded sequence: its type and its name.
static void SequenceDialog(const Snap& s) {
    if (!g_seqPopup) return;
    if (SuWiz::step != 4) { g_seqPopup = false; return; }
    if (!BeginDialog("Save sequence##seq", S(520))) return;
    const char* lv = ""; for (auto& p : g_practice) if (p.name == SuWiz::save) lv = LevelName(p.level);
    char len[32]; { int ds = (int)SuWiz::rec.size() * 10 / 30; snprintf(len, sizeof len, "%d:%02d.%d", ds / 600, (ds / 10) % 60, ds % 10); }
    DialogFact("Start", SuWiz::save + (*lv ? std::string("  \xC2\xB7  ") + lv : std::string()));
    DialogFact("Length", len);
    ImGui::Dummy(ImVec2(0, S(4)));
    ImGui::PushFont(Ui::fHead); ImGui::TextUnformatted("Type"); ImGui::PopFont();
    {   // Setup / Sequence / Glitch
        static const struct { const char* l; int k; } kT[] = {{"Setup##t0", 0}, {"Sequence##t2", 2}, {"Glitch##t1", 1}};
        float w3 = (ImGui::GetContentRegionAvail().x - S(8) * 2) / 3;
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine(0, S(8));
            if (Btn(kT[i].l, g_seqKind == kT[i].k ? BtnPrimary : BtnSecondary, ImVec2(w3, 0))) g_seqKind = kT[i].k;
        }
    }
    ImGui::Dummy(ImVec2(0, S(4)));
    ImGui::PushFont(Ui::fHead); ImGui::TextUnformatted("Name"); ImGui::PopFont();
    bool enter = NameRow("##sqn", lv, g_seqName, sizeof g_seqName, "Name of the sequence");
    int b = DialogButtons("Save sequence", "Cancel", true);
    if (b == 1 || enter) {
        std::string nn = CleanName(g_seqName);
        while (!nn.empty() && (nn.back() == ' ' || nn.back() == '-')) nn.pop_back();
        while (!nn.empty() && (nn[0] == ' ' || nn[0] == '-')) nn.erase(0, 1);
        g_seqPopup = false; ImGui::CloseCurrentPopup();
        SaveRecorded(g_seqKind, nn);
    } else if (b == 2) {   // back to the recording: ENTER again, or record it again
        g_seqPopup = false; ImGui::CloseCurrentPopup();
        CloseMenu();
        StatusCmp("Not saved yet: ENTER names it, or record it again.");
    }
    (void)s;
    EndDialog();
}
// ---------------------------------------------------------------- Map (v8.1, Main)
// The level in 3D around Lara: drag to turn, right-drag to move, wheel to zoom.
namespace MapUi { static float yaw = 0.6f, pitch = 0.85f, dist = 9000; static float c[3] = {0, 0, 0}; static bool follow = true, showItems = true, showEnemies = true, showTrigs = true, init = false, textured = true; static int selRoom = -1, selK = -1; }
static const float kMapCull = 1.0f;   // which screen winding is a room face's front
static ImU32 MapTrigCol(int kind, int state, float a) {
    ImVec4 c = kind == SK_Death ? Pal::Red : kind == SK_Pickup ? Pal::Gold : kind == SK_Switch || kind == SK_Key ? ImVec4(0.55f, 0.72f, 1.0f, 1) :
               kind == SK_Pad || kind == SK_Heavy ? ImVec4(0.75f, 0.55f, 1.0f, 1) : kind == SK_Anti || kind == SK_Antipad ? ImVec4(0.6f, 0.6f, 0.62f, 1) : ImVec4(0.42f, 0.86f, 0.56f, 1);
    if (state == 2) { c.x = c.x * 0.45f + 0.12f; c.y = c.y * 0.45f + 0.12f; c.z = c.z * 0.45f + 0.12f; }
    return U32(c, a);
}
static void MapCanvas(const MapData& m, float w, float h) {
    ImVec2 p0 = ImGui::GetCursorScreenPos(), p1(p0.x + w, p0.y + h);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##map3d", ImVec2(w, h), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    bool hov = ImGui::IsItemHovered(); ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0)) {   // turn: any angle, from above or below
        MapUi::yaw += io.MouseDelta.x * 0.008f; MapUi::pitch = std::max(-1.56f, std::min(1.56f, MapUi::pitch + io.MouseDelta.y * 0.006f));
    }
    float cyw = cosf(MapUi::yaw), syw = sinf(MapUi::yaw), cp = cosf(MapUi::pitch), sp = sinf(MapUi::pitch);
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0)) {   // move the centre with the screen (up / down too)
        float k = MapUi::dist / (h * 0.95f);
        float dx = -io.MouseDelta.x * k, dy = io.MouseDelta.y * k;
        // screen right = (cos yaw, 0, -sin yaw); screen up = (sin yaw sin p, -cos p, cos yaw sin p)
        MapUi::c[0] += dx * cyw + dy * syw * sp; MapUi::c[1] += -dy * cp; MapUi::c[2] += -dx * syw + dy * cyw * sp; MapUi::follow = false;
    }
    if (hov && io.MouseWheel != 0) MapUi::dist = std::max(300.0f, std::min(400000.0f, MapUi::dist * powf(0.85f, io.MouseWheel)));
    if (MapUi::follow || !MapUi::init) { MapUi::c[0] = m.lara[0]; MapUi::c[1] = m.lara[1] - 512; MapUi::c[2] = m.lara[2]; MapUi::init = true; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p0, p1, true);
    dl->AddRectFilled(p0, p1, Hex(0x0E0F11), S(10));
    float f = h * 0.95f, ox = (p0.x + p1.x) * 0.5f, oy = (p0.y + p1.y) * 0.5f, D = MapUi::dist;
    // world (TR: y down) -> screen; returns false behind the camera
    auto P = [&](float x, float y, float z, ImVec2& s, float& depth) {
        float dx = x - MapUi::c[0], u = -(y - MapUi::c[1]), dz = z - MapUi::c[2];
        float X = dx * cyw - dz * syw, Z = dx * syw + dz * cyw;
        float U = Z * sp + u * cp, Zc = Z * cp - u * sp;
        depth = Zc + D; if (depth < 200) return false;
        s = ImVec2(ox + X * f / depth, oy - U * f / depth); return true;
    };
    // polygons, painted far to near
    struct Poly { ImVec2 v[4]; ImVec2 uv[4]; ImU32 col[4]; float d; uint8_t n; int trig; };
    static std::vector<Poly> polys; polys.clear();
    const bool everything = m.lv != nullptr;
    const float R = everything ? 1e9f : 22 * 1024.0f, VR = everything ? 1e9f : 7000;   // the whole level (textured), or around the centre
    float lyFloor = m.lara[1];
    const LvLevel* L = m.lv.get();
    const bool mesh = L && m.meshOf.size() == m.rooms.size() && MapUi::textured;
    ImTextureID tex = mesh ? MapAtlasTex(m.lv) : (ImTextureID)0;
    const bool textured = mesh && tex;
    ImVec2 white = textured ? ImVec2(L->whiteU, L->whiteV) : ImGui::GetDrawListSharedData()->TexUvWhitePixel;
    auto quad = [&](const float (*w)[3], ImU32 col, int trig, float bias) {
        Poly q; float ds = 0;
        for (int i = 0; i < 4; ++i) { float d; if (!P(w[i][0], w[i][1], w[i][2], q.v[i], d)) return; ds += d; q.uv[i] = white; q.col[i] = col; }
        q.d = ds * 0.25f - bias; q.n = 4; q.trig = trig; polys.push_back(q);
    };
    if (textured) {
        static std::vector<ImVec2> ps; static std::vector<float> pd; static std::vector<uint8_t> pok;
        for (size_t ri = 0; ri < m.rooms.size(); ++ri) {
            int fi = m.meshOf[ri]; if (fi < 0 || fi >= (int)L->rooms.size()) continue;
            const LvRoom& rr = L->rooms[fi];
            if (rr.x > MapUi::c[0] + R || rr.x + rr.nx * 1024 < MapUi::c[0] - R || rr.z > MapUi::c[2] + R || rr.z + rr.nz * 1024 < MapUi::c[2] - R) continue;
            if (rr.yt > MapUi::c[1] + VR || rr.yb < MapUi::c[1] - VR) continue;
            bool water = (rr.flags & 1) != 0;
            ps.resize(rr.nverts); pd.resize(rr.nverts); pok.resize(rr.nverts);
            for (int k = 0; k < rr.nverts; ++k) pok[k] = P(rr.v[k * 3], rr.v[k * 3 + 1], rr.v[k * 3 + 2], ps[k], pd[k]);
            for (const LvFace& f : rr.f) {
                bool ok = true; float cx = 0, cy = 0, cz = 0, ds = 0;
                for (int q = 0; q < f.n; ++q) { int k = f.v[q]; if (!pok[k]) { ok = false; break; } cx += rr.v[k * 3]; cy += rr.v[k * 3 + 1]; cz += rr.v[k * 3 + 2]; ds += pd[k]; }
                if (!ok) continue;
                cx /= f.n; cy /= f.n; cz /= f.n;
                if (fabsf(cy - MapUi::c[1]) > VR || fabsf(cx - MapUi::c[0]) > R || fabsf(cz - MapUi::c[2]) > R) continue;
                ImVec2 a0 = ps[f.v[0]], a1 = ps[f.v[1]], a2 = ps[f.v[2]];
                float area = (a1.x - a0.x) * (a2.y - a0.y) - (a2.x - a0.x) * (a1.y - a0.y);
                if (!f.twoSided && area * kMapCull <= 0) continue;   // faces seen from behind (ceilings from above, far walls)
                Poly q; q.n = f.n; q.trig = -1; q.d = ds / f.n;
                const LvTex* t = f.tex < L->tex.size() ? &L->tex[f.tex] : nullptr;
                for (int i = 0; i < f.n; ++i) {
                    int k = f.v[i]; q.v[i] = ps[k];
                    q.uv[i] = t ? ImVec2(t->u[i], t->v[i]) : white;
                    uint32_t c = rr.col[k];
                    if (water) { int r_ = (c & 255) * 7 / 10, g_ = ((c >> 8) & 255) * 9 / 10, b_ = std::min(255, (int)((c >> 16) & 255) * 11 / 10); c = (uint32_t)r_ | (g_ << 8) | (b_ << 16) | 0xFF000000u; }
                    q.col[i] = c;
                }
                polys.push_back(q);
            }
        }
        // triggers and death sectors as coloured squares just above their floor
        if (MapUi::showTrigs)
            for (size_t ri = 0; ri < m.rooms.size(); ++ri) {
                const MapRoom& r = m.rooms[ri]; if (!r.nx || r.trig.empty()) continue;
                if (r.rx > MapUi::c[0] + R || r.rx + r.nx * 1024 < MapUi::c[0] - R || r.rz > MapUi::c[2] + R || r.rz + r.nz * 1024 < MapUi::c[2] - R) continue;
                for (int xx = 0; xx < r.nx; ++xx) for (int zz = 0; zz < r.nz; ++zz) {
                    int k = xx * r.nz + zz; int tr = r.trig[k]; bool death = r.kind[k] == SK_Death;
                    if (tr < 0 && !death) continue;
                    int fl = r.floor[k]; if (fl == -127) continue;
                    float y = fl * 256.0f - 24, x = (float)(r.rx + xx * 1024), z = (float)(r.rz + zz * 1024);
                    if (fabsf(y - MapUi::c[1]) > VR) continue;
                    ImU32 col = tr >= 0 ? MapTrigCol(m.trigs[tr].kind, m.trigs[tr].state, 0.62f) : U32(Pal::Red, 0.55f);
                    const float fw[4][3] = {{x + 40, y, z + 40}, {x + 984, y, z + 40}, {x + 984, y, z + 984}, {x + 40, y, z + 984}};
                    quad(fw, col, tr, 60);
                }
            }
    } else
    for (size_t ri = 0; ri < m.rooms.size(); ++ri) {
        const MapRoom& r = m.rooms[ri]; if (!r.nx) continue;
        if (r.rx > MapUi::c[0] + R || r.rx + r.nx * 1024 < MapUi::c[0] - R || r.rz > MapUi::c[2] + R || r.rz + r.nz * 1024 < MapUi::c[2] - R) continue;
        int x0 = std::max(0, (int)((MapUi::c[0] - R - r.rx) / 1024)), x1 = std::min(r.nx - 1, (int)((MapUi::c[0] + R - r.rx) / 1024));
        int z0 = std::max(0, (int)((MapUi::c[2] - R - r.rz) / 1024)), z1 = std::min(r.nz - 1, (int)((MapUi::c[2] + R - r.rz) / 1024));
        for (int xx = x0; xx <= x1; ++xx)
            for (int zz = z0; zz <= z1; ++zz) {
                int k = xx * r.nz + zz; int fl = r.floor[k]; if (fl == -127) continue;
                float y = fl * 256.0f; if (fabsf(y - MapUi::c[1]) > VR) continue;
                float x = (float)(r.rx + xx * 1024), z = (float)(r.rz + zz * 1024);
                // floor: grey by height (higher = lighter), water rooms blue, triggers in their colour
                float t = std::max(-1.0f, std::min(1.0f, (lyFloor - y) / 4096.0f));
                int g = (int)(70 + t * 40) + (((xx + zz) & 1) ? 6 : 0);
                ImU32 col = r.water ? IM_COL32(40, 80 + g / 3, 120 + g / 2, 235) : IM_COL32(g, g, g + 4, 240);
                int tr = r.trig.empty() ? -1 : r.trig[k];
                if (r.kind[k] == SK_Death) col = U32(Pal::Red, 0.75f);
                if (tr >= 0 && MapUi::showTrigs) col = MapTrigCol(m.trigs[tr].kind, m.trigs[tr].state, 0.85f);
                const float fw[4][3] = {{x, y, z}, {x + 1024, y, z}, {x + 1024, y, z + 1024}, {x, y, z + 1024}};
                quad(fw, col, tr >= 0 && MapUi::showTrigs ? tr : -1, 0);
                // walls and steps up: faces on the edges towards a wall or a higher floor
                static const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& d : dirs) {
                    int nx = xx + d[0], nz = zz + d[1]; float top;
                    if (nx < 0 || nz < 0 || nx >= r.nx || nz >= r.nz) continue;
                    int nk = nx * r.nz + nz; int nf = r.floor[nk];
                    if (nf == -127) { if (r.door[nk]) continue; top = std::max((float)r.ceil[k] * 256.0f, y - 2048.0f); }
                    else if (nf < fl) top = nf * 256.0f; else continue;
                    if (y - top < 64) continue;
                    float ax, az, bx, bz;   // the shared edge
                    if (d[0] == 1) { ax = x + 1024; az = z; bx = x + 1024; bz = z + 1024; }
                    else if (d[0] == -1) { ax = x; az = z; bx = x; bz = z + 1024; }
                    else if (d[1] == 1) { ax = x; az = z + 1024; bx = x + 1024; bz = z + 1024; }
                    else { ax = x; az = z; bx = x + 1024; bz = z; }
                    const float ww[4][3] = {{ax, y, az}, {bx, y, bz}, {bx, top, bz}, {ax, top, az}};
                    int sh = d[0] ? 48 : 38;
                    quad(ww, r.water ? IM_COL32(30, 60, 90, 140) : IM_COL32(sh, sh, sh + 6, 150), -1, 0);
                }
            }
    }
    std::sort(polys.begin(), polys.end(), [](const Poly& a, const Poly& b) { return a.d > b.d; });
    const size_t cap = textured ? 120000 : 14000;
    if (polys.size() > cap) polys.erase(polys.begin(), polys.begin() + (polys.size() - cap));   // keep the nearest
    int hovTrig = -1;
    if (textured) dl->PushTextureID(tex);
    for (auto& q : polys) {
        if (q.n == 4) {
            dl->PrimReserve(6, 4); ImDrawIdx i0 = (ImDrawIdx)dl->_VtxCurrentIdx;
            dl->PrimWriteIdx(i0); dl->PrimWriteIdx((ImDrawIdx)(i0 + 1)); dl->PrimWriteIdx((ImDrawIdx)(i0 + 2));
            dl->PrimWriteIdx(i0); dl->PrimWriteIdx((ImDrawIdx)(i0 + 2)); dl->PrimWriteIdx((ImDrawIdx)(i0 + 3));
            for (int i = 0; i < 4; ++i) dl->PrimWriteVtx(q.v[i], q.uv[i], q.col[i]);
        } else {
            dl->PrimReserve(3, 3); ImDrawIdx i0 = (ImDrawIdx)dl->_VtxCurrentIdx;
            dl->PrimWriteIdx(i0); dl->PrimWriteIdx((ImDrawIdx)(i0 + 1)); dl->PrimWriteIdx((ImDrawIdx)(i0 + 2));
            for (int i = 0; i < 3; ++i) dl->PrimWriteVtx(q.v[i], q.uv[i], q.col[i]);
        }
        if (q.trig >= 0 && hov) {   // the nearest trigger square under the mouse wins (drawn last)
            ImVec2 mp = io.MousePos; bool in = true; float s0 = 0;
            for (int i = 0; i < 4 && in; ++i) { ImVec2 a = q.v[i], b = q.v[(i + 1) & 3]; float cr = (b.x - a.x) * (mp.y - a.y) - (b.y - a.y) * (mp.x - a.x); if (i == 0) s0 = cr; else if ((cr > 0) != (s0 > 0)) in = false; }
            if (in) hovTrig = q.trig;
        }
    }
    if (textured) dl->PopTextureID();
    // v8.2: the floor tile under the mouse (click: teleport Lara there, or fire its trigger)
    int pickRoom = -1, pickK = -1; float pickD = 1e30f; ImVec2 pq[4];
    if (hov && !ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3) && !ImGui::IsMouseDragging(ImGuiMouseButton_Right, 3)) {
        ImVec2 mp = io.MousePos;
        for (size_t ri = 0; ri < m.rooms.size(); ++ri) {
            const MapRoom& r = m.rooms[ri]; if (!r.nx) continue;
            for (int xx = 0; xx < r.nx; ++xx) for (int zz = 0; zz < r.nz; ++zz) {
                int k = xx * r.nz + zz; int fl = r.floor[k]; if (fl == -127) continue;
                float y = fl * 256.0f, x = (float)(r.rx + xx * 1024), z = (float)(r.rz + zz * 1024);
                if (fabsf(y - MapUi::c[1]) > VR) continue;
                ImVec2 q[4]; float ds = 0, d; bool ok = true;
                const float cw[4][2] = {{x, z}, {x + 1024, z}, {x + 1024, z + 1024}, {x, z + 1024}};
                for (int i = 0; i < 4 && ok; ++i) { ok = P(cw[i][0], y, cw[i][1], q[i], d); ds += d; }
                if (!ok || ds * 0.25f >= pickD) continue;
                bool in = true; float s0 = 0;
                for (int i = 0; i < 4 && in; ++i) { ImVec2 a = q[i], b = q[(i + 1) & 3]; float cr = (b.x - a.x) * (mp.y - a.y) - (b.y - a.y) * (mp.x - a.x); if (i == 0) s0 = cr; else if ((cr > 0) != (s0 > 0)) in = false; }
                if (!in) continue;
                pickD = ds * 0.25f; pickRoom = (int)ri; pickK = k; for (int i = 0; i < 4; ++i) pq[i] = q[i];
            }
        }
        if (pickRoom >= 0) {
            dl->AddQuad(pq[0], pq[1], pq[2], pq[3], IM_COL32(255, 255, 255, 230), S(2));
            if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) && io.MouseDragMaxDistanceSqr[0] < 16) {
                MapUi::selRoom = pickRoom; MapUi::selK = pickK; ImGui::OpenPopup("##maptile");
            }
        }
    }
    // the things, on top
    std::string tip; float best = S(12) * S(12);
    auto mark = [&](float x, float y, float z, ImU32 col, float rad, const std::string& name, bool diamond) {
        ImVec2 s, g; float d, d2;
        if (!P(x, y, z, s, d)) return;
        if (P(x, y + 0, z, g, d2)) {}
        float r2 = std::max(S(3.5f), std::min(S(9), rad * f / d));
        if (diamond) { dl->AddQuadFilled(ImVec2(s.x, s.y - r2), ImVec2(s.x + r2, s.y), ImVec2(s.x, s.y + r2), ImVec2(s.x - r2, s.y), col); dl->AddQuad(ImVec2(s.x, s.y - r2), ImVec2(s.x + r2, s.y), ImVec2(s.x, s.y + r2), ImVec2(s.x - r2, s.y), IM_COL32(0, 0, 0, 200), 1.5f); }
        else { dl->AddCircleFilled(s, r2, col, 16); dl->AddCircle(s, r2, IM_COL32(0, 0, 0, 200), 16, 1.5f); }
        float dx = io.MousePos.x - s.x, dy = io.MousePos.y - s.y;
        if (hov && dx * dx + dy * dy < best) { best = dx * dx + dy * dy; tip = name; }
    };
    for (auto& t : m.things) {
        if (fabsf(t.y - MapUi::c[1]) > VR + 1024) continue;
        if (t.kind == 1 && MapUi::showEnemies) { char dd[32]; snprintf(dd, sizeof dd, "  \xC2\xB7  %.0f m", sqrtf((t.x - m.lara[0]) * (t.x - m.lara[0]) + (t.z - m.lara[2]) * (t.z - m.lara[2])) / 1024.0f); mark(t.x, t.y - 300, t.z, U32(ImVec4(0.93f, 0.36f, 0.32f, 1)), 260, t.name + dd, false); }
        if (t.kind == 2 && MapUi::showItems) { char dd[32]; snprintf(dd, sizeof dd, "  \xC2\xB7  %.0f m", sqrtf((t.x - m.lara[0]) * (t.x - m.lara[0]) + (t.z - m.lara[2]) * (t.z - m.lara[2])) / 1024.0f); mark(t.x, t.y - 120, t.z, U32(Pal::Gold), 200, t.name + dd, true); }
    }
    {   // Lara: her model from this level (gold, drawn over everything), else an arrow; a pulsing ring at her feet
        float lx = m.lara[0], ly = m.lara[1], lz = m.lara[2];
        ImVec2 c; float d;
        if (P(lx, ly, lz, c, d)) {
            float pr = std::max(S(9), std::min(S(40), 520 * f / d)), pulse = 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 4);
            dl->AddCircleFilled(c, pr, U32(Pal::Gold, 0.18f + 0.12f * pulse), 28);
            dl->AddCircle(c, pr, U32(Pal::Gold, 0.9f), 28, S(2));
        }
        bool model = false;
        if (m.pose) {
            Cam3 k; k.focal = f; k.c = ImVec2(ox, oy);
            k.f[0] = syw * cp; k.f[1] = sp; k.f[2] = cyw * cp;
            k.r[0] = cyw; k.r[1] = 0; k.r[2] = -syw;
            k.u[0] = syw * sp; k.u[1] = -cp; k.u[2] = cyw * sp;
            for (int i = 0; i < 3; ++i) k.p[i] = MapUi::c[i] - k.f[i] * MapUi::dist;
            GhostRgb gold{255, 205, 120};
            model = DrawGhostModel(k, lx, ly, lz, *m.pose, dl, 1.0f, &gold);
        }
        ImVec2 s, a, b2;
        float fx = sinf(m.laraYaw), fz = cosf(m.laraYaw), ay = ly - 60;
        if (!model && P(lx + fx * 700, ay, lz + fz * 700, s, d) && P(lx - fx * 380 + fz * 420, ay, lz - fz * 380 - fx * 420, a, d) && P(lx - fx * 380 - fz * 420, ay, lz - fz * 380 + fx * 420, b2, d)) {
            dl->AddTriangleFilled(s, a, b2, U32(Pal::Gold)); dl->AddTriangle(s, a, b2, IM_COL32(0, 0, 0, 220), 1.5f);
        }
        if (P(lx, ly - 400, lz, c, d)) { float dx = io.MousePos.x - c.x, dy = io.MousePos.y - c.y; if (hov && dx * dx + dy * dy < best * 4) { best = dx * dx + dy * dy; tip = "Lara"; } }
    }
    dl->PopClipRect();
    dl->AddRect(p0, p1, U32(Pal::Line), S(10), 0, S(1));
    if (hov && !ImGui::IsItemActive()) {
        if (!tip.empty()) ImGui::SetTooltip("%s", tip.c_str());
        else if (hovTrig >= 0 && hovTrig < (int)m.trigs.size()) {
            const MapTrig& t = m.trigs[hovTrig];
            ImGui::SetTooltip("%s\n%s", t.text.c_str(), t.state == 2 ? "Already triggered" : t.state == 1 ? "Not triggered yet" : "");
        }
    }
    if (ImGui::BeginPopup("##maptile")) {   // v8.2: what to do with the clicked tile
        int ri = MapUi::selRoom, k = MapUi::selK;
        if (ri < 0 || ri >= (int)m.rooms.size() || k < 0 || k >= (int)m.rooms[ri].floor.size()) ImGui::CloseCurrentPopup();
        else {
            const MapRoom& r = m.rooms[ri]; int sx = k / r.nz, sz = k % r.nz, tr = r.trig.empty() ? -1 : r.trig[k];
            ImGui::PushFont(Ui::fSemi); ImGui::Text("Room %d  \xC2\xB7  tile %d, %d", ri, sx, sz); ImGui::PopFont();
            if (tr >= 0 && tr < (int)m.trigs.size()) {
                const MapTrig& t = m.trigs[tr];
                ImGui::PushFont(Ui::fSmall); ImGui::TextColored(Pal::Text2, "%s\n%s", t.text.c_str(), t.state == 2 ? "Already triggered" : t.state == 1 ? "Not triggered yet" : ""); ImGui::PopFont();
            }
            ImGui::Dummy(ImVec2(0, S(4)));
            if (Btn("Teleport Lara here", BtnPrimary, ImVec2(0, S(28)), true)) { MapTeleport(ri, sx, sz, r.floor[k] * 256); ImGui::CloseCurrentPopup(); }
            if (tr >= 0) { ImGui::SameLine(0, S(6)); if (Btn("Fire this trigger", BtnSecondary, ImVec2(0, S(28)), true)) { MapFireTrigger(m.trigs[tr].room, m.trigs[tr].sx, m.trigs[tr].sz); ImGui::CloseCurrentPopup(); } }
            ImGui::SameLine(0, S(6)); if (Btn("Cancel", BtnGhost, ImVec2(0, S(28)), true)) ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    {   // in the corners: the flip map switch, and how the rooms are drawn
        ImVec2 back = ImGui::GetCursorScreenPos();
        if (m.hasFlips && textured) {
            const char* lb = g_mapOtherFlip ? "Flipmap: other state" : "Flipmap: as in game";
            float bw = BtnWidth(lb, true) + S(4);
            ImGui::SetCursorScreenPos(ImVec2(p1.x - bw - S(10), p0.y + S(10)));
            if (Btn(lb, g_mapOtherFlip ? BtnPrimary : BtnSecondary, ImVec2(bw, S(26)), true)) g_mapOtherFlip = !g_mapOtherFlip;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("This level has flip maps (rooms that change).\nClick to see the rooms the game isn't showing right now.");
        }
        const char* note = m.lvState == 0 ? "Loading the level's rooms and textures..." : m.lvState == 2 ? "Level file not found: simple view" : nullptr;
        if (note) dl->AddText(Ui::fSmall, Ui::fSmall->FontSize, ImVec2(p0.x + S(12), p1.y - S(12) - Ui::fSmall->FontSize), U32(Pal::Text2), note);
        ImGui::SetCursorScreenPos(back);
    }
}
static void PageMap(const Snap& s) {
    if (!NeedGame(s)) return;
    if (kIsTR456) { Notice("The map isn't in Tomb Raider IV-VI yet."); return; }
    const MapData* m = MapGet();
    if (!m || s.title) { Notice("Go into a level to see its map."); return; }
    int enemies = 0, items = 0, trigsLeft = 0;
    for (auto& t : m->things) { if (t.kind == 1) ++enemies; else ++items; }
    for (auto& t : m->trigs) if (t.state == 1) ++trigsLeft;
    char cnt[64]; snprintf(cnt, sizeof cnt, "%d enem%s  \xC2\xB7  %d item%s", enemies, enemies == 1 ? "y" : "ies", items, items == 1 ? "" : "s");
    HeaderRight(Ui::fSmall->CalcTextSizeA(Ui::fSmall->FontSize, FLT_MAX, 0, cnt).x, [&] { ImGui::AlignTextToFramePadding(); Label(cnt, Pal::Text2); });
    {   // what shows, and the view
        auto chip = [&](const char* label, bool* v, ImU32 dot) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            float w = BtnWidth(label, true) + S(14);
            if (Btn(label, *v ? BtnSecondary : BtnSecondary, ImVec2(w, S(26)), true)) *v = !*v;
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + S(10), p.y + S(13)), S(4), *v ? dot : U32(Pal::Dim), 12);
            ImGui::SameLine(0, S(6));
        };
        chip("   Items left", &MapUi::showItems, U32(Pal::Gold));
        chip("   Enemies", &MapUi::showEnemies, U32(ImVec4(0.93f, 0.36f, 0.32f, 1)));
        chip("   Triggers", &MapUi::showTrigs, U32(ImVec4(0.42f, 0.86f, 0.56f, 1)));
        float rw = BtnWidth("Follow Lara", true) + BtnWidth("Top view", true) + S(6);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - rw));
        if (Btn("Follow Lara", MapUi::follow ? BtnPrimary : BtnSecondary, ImVec2(0, S(26)), true)) MapUi::follow = !MapUi::follow;
        ImGui::SameLine(0, S(6));
        if (Btn("Top view", BtnSecondary, ImVec2(0, S(26)), true)) { MapUi::pitch = 1.55f; MapUi::follow = true; }
    }
    float w = ImGui::GetContentRegionAvail().x, h = std::max(S(300), ImGui::GetContentRegionAvail().y - S(40));
    MapCanvas(*m, w, h);
    {   // legend
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(9), (S(22) - Ui::fSmall->FontSize) * 0.5f));
        auto key = [&](ImU32 c, const char* t) {
            ImVec2 p = ImGui::GetCursorScreenPos(); ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + S(6)), ImVec2(p.x + S(10), p.y + S(16)), c, S(2));
            ImGui::Dummy(ImVec2(S(12), S(22))); ImGui::SameLine(0, S(4)); ImGui::AlignTextToFramePadding(); Label(t, Pal::Text2); ImGui::SameLine(0, S(14));
        };
        key(MapTrigCol(SK_Trigger, 1, 1), "Trigger"); key(MapTrigCol(SK_Pad, 1, 1), "Pad"); key(MapTrigCol(SK_Switch, 1, 1), "Switch / keyhole");
        key(MapTrigCol(SK_Pickup, 1, 1), "Pickup trigger"); key(MapTrigCol(SK_Trigger, 2, 1), "Already triggered"); key(U32(Pal::Red, 0.75f), "Death");
        char tl[48]; snprintf(tl, sizeof tl, "%d trigger%s left", trigsLeft, trigsLeft == 1 ? "" : "s"); Label(tl, Pal::Text2);
        ImGui::PopStyleVar();
    }
}
static void UiDraw(bool menuOpen) {
    g_testSelN = 0;
    Snap s = ReadSnap();
    CmpWizTick();
    TrickTick();
    SetupTick();
    if (menuOpen && !Ui::wasOpen) {
        Ui::openAnim = Ui::animations ? 0.0f : 1.0f;
        if (!s.title && s.lara) snprintf(Ui::newName, sizeof Ui::newName, "%s %s", LevelName(s.level), FmtTime(s.igt).c_str());
        Ui::renameIdx = Ui::confirmDel = -1;
    }
    if (!menuOpen && Ui::wasOpen) UiSaveSettings();
    Ui::wasOpen = menuOpen;
    if (!menuOpen && FreecamOn()) { FreecamFrame(s); return; }
    if (!menuOpen) {
        if (Ui::hudShow || (PracticeBusy() && !CompareLoading()) || CmpWiz::step) DrawHud(s);
        if (Ui::trigShow && s.versionOk && !s.title && s.lara) DrawTrigMap(s);
        if (s.versionOk && !s.title && s.lara && (g_ghost.on || g_ghost.calibrate || (g_srState == 2 && !g_srRace.empty()))) DrawGhost3D();
        DrawSpeedrunBar(s, RecorderOn() ? S(60) : S(14));
        DrawCompareBar(s, RecorderOn() ? S(60) : S(14));
        DrawTrainingBar(s, RecorderOn() ? S(60) : S(14));
        DrawSetupBar(s, RecorderOn() ? S(60) : S(14));
        DrawTakeoverBanner(ImGui::GetIO().DisplaySize.y * 0.24f);
        if (InputDisplayWanted(s) || (SetupViewing() && s.versionOk && !s.title)) DrawInputs(s, false);
        if (RecorderOn()) {                   // recording badge, top centre
            ImDrawList* bg = ImGui::GetForegroundDrawList(); ImGuiIO& io = ImGui::GetIO();
            char t[64]; snprintf(t, sizeof t, "REC  %.1fs   \xC2\xB7   %s to stop", RecorderTicks() / 30.0, Keys::vk[Keys::Record] ? KeyName(Keys::vk[Keys::Record]).c_str() : "Misc page");
            ImVec2 ts = Ui::fSemi->CalcTextSizeA(Ui::fSemi->FontSize, FLT_MAX, 0, t);
            ImVec2 a(io.DisplaySize.x * 0.5f - ts.x * 0.5f - S(26), S(14)), b2(io.DisplaySize.x * 0.5f + ts.x * 0.5f + S(14), S(14) + ts.y + S(14));
            bg->AddRectFilled(a, b2, IM_COL32(18, 18, 20, 220), S(10));
            if (fmodf((float)ImGui::GetTime(), 1.0f) < 0.6f) bg->AddCircleFilled(ImVec2(a.x + S(16), (a.y + b2.y) * 0.5f), S(5), IM_COL32(230, 60, 60, 255));
            bg->AddText(Ui::fSemi, Ui::fSemi->FontSize, ImVec2(a.x + S(28), a.y + S(7)), IM_COL32(240, 240, 240, 255), t);
        }
        return;
    }
    Ui::openAnim = Approach(Ui::openAnim, 1.0f, 12.0f);
    Ui::pageAnim = Approach(Ui::pageAnim, 1.0f, 14.0f);

    ImGuiIO& io = ImGui::GetIO();
    float ww = S(916), wh = Ui::minimized ? S(54) : S(738);
    ww = std::min(ww, io.DisplaySize.x - 20); if (!Ui::minimized) wh = std::min(wh, io.DisplaySize.y - 20);
    if (Ui::resetPos) { ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f)); Ui::resetPos = false; }
    ImGui::SetNextWindowSize(ImVec2(ww, wh), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, Ui::openAnim);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, A(Pal::Bg, Ui::menuOpacity));
    ImGui::PushStyleColor(ImGuiCol_Border, Pal::Line);
    ImGui::Begin("##toolkit", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                                       ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImVec2 wp = ImGui::GetWindowPos();
    DrawShadow(wp, ImVec2(wp.x + ww, wp.y + wh), ImGui::GetStyle().WindowRounding, Ui::openAnim);
    float hh = S(54), fh = S(32), sw = S(200);
    DrawHeader(s, wp, ww, hh);
    DrawFind(s, wp, ww, hh);
    if (!Ui::minimized) {
        float bodyH = wh - hh - fh;
        // sidebar
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(ImVec2(wp.x + 1, wp.y + hh), ImVec2(wp.x + sw, wp.y + hh + bodyH), U32(Pal::Panel, Ui::menuOpacity));
        dl->AddLine(ImVec2(wp.x + sw, wp.y + hh), ImVec2(wp.x + sw, wp.y + hh + bodyH), U32(Pal::Line), 1);
        ImGui::SetCursorScreenPos(ImVec2(wp.x, wp.y + hh));
        ImGui::BeginChild("##side", ImVec2(sw, bodyH), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
        DrawSidebar(s, bodyH);
        ImGui::EndChild();
        // content
        float slide = (1.0f - Ui::pageAnim) * S(14);
        ImGui::SetCursorScreenPos(ImVec2(wp.x + sw + 1 + slide, wp.y + hh));
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, Ui::openAnim * (0.15f + 0.85f * Ui::pageAnim));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(22), S(20)));
        ImGui::BeginChild("##content", ImVec2(ww - sw - 2, bodyH), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoBackground);
        ImGui::PopStyleVar();
        bool ownTitle = (Ui::page == 14 && !kIsTR456 && s.activeGame >= 0 && s.versionOk) || (Ui::page == 13 && SuPage::browse && s.activeGame >= 0 && s.versionOk && PracticeAvailable());   // v8: back link above the title
        if (!ownTitle) PageHeader(kPages[Ui::page], kPageSub[Ui::page]);
        if (s.tr6 && !(Ui::page <= 1 || (Ui::page >= 3 && Ui::page <= 8) || Ui::page == 10 || Ui::page == 11)) Notice("This page isn't in Tomb Raider VI yet.");
        else switch (Ui::page) {
        case 0: PageOverview(s); break;
        case 1: PageLara(s); break;   // v8: Lara = Player + Weapons + Inventory
        case 2: case 3: PagePlayer(s); break;
        case 4: PageGameplay(s); break; case 5: PageWorld(s); break;
        case 6: case 7: Ui::page = 6; PageHud(s); break;   // v8: HUD = Visuals + Files
        case 8: PageSettings(s); Lay::items.clear(); Ui::page = 7; ImGui::PushID("misc"); PageMisc(s); Lay::items.clear(); ImGui::PopID(); Ui::page = 8; break;
        case 9: PageChaos(s); break;      case 10: PageCompare(s); break;   case 11: PageTrainer(s); break;
        case 12: PageTriggers(s); break; case 13: PageSetups(s); break; case 14: PageSpeedrun(s); break; case 15: PageMap(s); break;
        }
        Lay::items.clear();   // a page that returned early must not leave sections behind
        ImGui::Dummy(ImVec2(0, S(6)));
        if (ImGui::GetScrollMaxY() > 0 && ImGui::GetScrollY() < ImGui::GetScrollMaxY() - 1) {   // fade at the bottom while there's more below
            ImDrawList* cd = ImGui::GetWindowDrawList(); ImVec2 cp = ImGui::GetWindowPos(), cs = ImGui::GetWindowSize();
            cd->PushClipRect(cp, ImVec2(cp.x + cs.x, cp.y + cs.y), false);
            ImU32 c0 = U32(Pal::Bg, 0), c1 = U32(Pal::Bg, 0.95f);
            cd->AddRectFilledMultiColor(ImVec2(cp.x, cp.y + cs.y - S(36)), ImVec2(cp.x + cs.x, cp.y + cs.y), c0, c0, c1, c1);
            cd->PopClipRect();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        DrawFooter(ImVec2(wp.x, wp.y + wh - fh), ww, fh);
        if (s.activeGame >= 0) { ScenarioDialog(s); SequenceDialog(s); }
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    // input display can be dragged while the Visuals or Training page is open
    if (Ui::inpShow && !kIsTR456 && !Ui::minimized && (Ui::page == 6 || Ui::page == 11) && s.versionOk) DrawInputs(s, true);
    else if (Ui::wasEditInputs) UiSaveSettings();
    Ui::wasEditInputs = Ui::inpShow && !kIsTR456 && !Ui::minimized && (Ui::page == 6 || Ui::page == 11) && s.versionOk;
    // TR6: the trigger map stays up while the menu is open, so its triggers can be clicked
    if (s.tr6 && Ui::trigShow && s.versionOk && !s.title && s.lara) DrawTrigMap6(s, true);
}
