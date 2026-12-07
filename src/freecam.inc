// ======================================================================
// Free camera (v4.4, TR1-3): while it's on, the game's per-frame update is
// skipped (everything freezes) and the mod writes the game camera itself.
// Used by "Train a new trick" to pick the finish tile with the mouse.
// Camera: GAME_VECTOR pos at G().camera (x, y, z int32, room int16 at +0xC),
// target at +0x10 (room at +0x1C).
// ======================================================================
namespace Fc {
    static volatile bool on = false;
    static float pos[3], yaw = 0, pitch = 0; static int room = -1;
    static float start[3]; static bool sel = false; static int selRoom = -1, selX = 0, selZ = 0; static float selY = 0;
    static std::vector<FcRoom> rooms;
    static uint8_t camBackup[0x20]; static bool haveBackup = false;
    static bool aiming = false, click = false;
    static int writes = 0;
    static int selKind = 0, selItem = -1; static std::vector<FcTarget> targets;
}
// Living enemies and items still lying around, as finish line choices.
static void FcLoadTargets() {
    Fc::targets.clear();
    int16_t laraNum = -1; SafeRead(GB() + G().laraNum, laraNum);
    std::vector<int> v; CxCandidates(v);
    for (int i : v) {
        uint8_t* it = CxItem(i); if (!it || i == laraNum) continue;
        int16_t obj = 0, hp = 0, rm = 0; uint16_t fl = 0; int x = 0, y = 0, z = 0;
        if (!SafeRead((uintptr_t)it + 0x10, obj) || !SafeRead((uintptr_t)it + 0x26, hp) || !SafeRead((uintptr_t)it + 0x1C, rm) ||
            !SafeRead((uintptr_t)it + 0x1E4, fl) || !SafeRead((uintptr_t)it + Off::X, x) || !SafeRead((uintptr_t)it + Off::Y, y) || !SafeRead((uintptr_t)it + Off::Z, z)) continue;
        if (rm < 0 || rm == 255) continue;
        bool hidden = ((fl >> 1) & 3) == 3;
        FcTarget t; t.idx = i; t.obj = obj; t.x = (float)x; t.y = (float)y; t.z = (float)z;
        // TR2 / TR3 keep enemies hidden until a trigger brings them in: they can still be picked
        if (CxIsEnemy(it, i, laraNum) && hp > 0 && (!hidden || g_gameIdx != 0)) t.kind = 1;
        else if (IsPickup(obj) && !hidden) t.kind = 2;     // hidden pickup = already taken
        else continue;
        Fc::targets.push_back(t);
    }
}
static bool FreecamOn() { return Fc::on; }
// phd_LookAt(x, y, z, tx, ty, tz, roll): builds the view the game draws with (and keeps the
// previous one for the remaster's frame interpolation). Same code in TR1 / TR2 / TR3.
static const uintptr_t kLookAt[3] = {0x68DB0, 0x99C20, 0xE7860};
static const uint8_t kLookAtBytes[16] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x20,0x41};
typedef void (*LookAt_t)(int, int, int, int, int, int, int16_t);
static LookAt_t FcLookAtFn() {
    if (kIsTR456 || g_gameIdx < 0 || g_gameIdx > 2) return nullptr;
    uint8_t b[16]; if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(GB() + kLookAt[g_gameIdx]), b, 16, nullptr) || memcmp(b, kLookAtBytes, 16)) return nullptr;
    return (LookAt_t)(GB() + kLookAt[g_gameIdx]);
}
// Which room holds this point (its square isn't a wall and the point is between floor and ceiling).
static int FcRoomAt(float x, float y, float z) {
    for (int r = 0; r < (int)Fc::rooms.size(); ++r) {
        const FcRoom& m = Fc::rooms[r];
        int xx = ((int)x - m.rx) >> 10, zz = ((int)z - m.rz) >> 10;
        if (x < m.rx || z < m.rz || xx < 0 || zz < 0 || xx >= m.nx || zz >= m.nz) continue;
        int i = xx * m.nz + zz; int f = m.floor[i], c = m.ceil[i];
        if (f == -127) continue;
        if (y >= c * 256 && y <= f * 256) return r;      // no margin: water surfaces and trapdoor holes are shared edges
    }
    return -1;
}
// The floor's slope entry in the level's floor data, if the square has one.
static void FcFloorSlope(uintptr_t fd, uint16_t index, uint16_t& type, uint16_t& data) {
    int16_t w[64] = {}; if (!ReadWords(fd + index * 2, w, 64)) return;
    int i = 0;
    for (int guard = 0; guard < 16 && i < 60; ++guard) {
        uint16_t t = (uint16_t)w[i++]; int fn = t & 0x1F; bool end = t & 0x8000;
        if (fn == 2 || fn == 7 || fn == 8 || (fn >= 11 && fn <= 14)) { type = t; data = (uint16_t)w[i]; return; }
        if (fn == 4) { ++i; for (int g = 0; g < 32 && i < 62; ++g) { uint16_t a = (uint16_t)w[i++]; if (((a >> 10) & 0xF) == 1) { if ((uint16_t)w[i++] & 0x8000) break; } else if (a & 0x8000) break; } }
        else if (fn == 1 || fn == 3 || (fn >= 7 && fn <= 18)) ++i;
        if (end) break;
    }
}
static bool FcLoadRoomsTo(std::vector<FcRoom>& out);
static bool FcLoadRooms() { return FcLoadRoomsTo(Fc::rooms); }
static bool FcLoadRoomsTo(std::vector<FcRoom>& out) {
    std::vector<FcRoom>& rooms_ = out; rooms_.clear();
    uintptr_t b = GB(), rooms = 0; uint16_t count = 0;
    uintptr_t fd = 0; SafeRead(b + G().floorData, fd);
    if (!G().roomsPtr || !SafeRead(b + G().roomsPtr, rooms) || !rooms || !SafeRead(b + G().roomCount, count) || !count || count > 2048) return false;
    rooms_.resize(count);
    for (int i = 0; i < count; ++i) {
        uintptr_t r = rooms + (uintptr_t)i * Off::RoomSize, floors = 0; FcRoom& m = rooms_[i];
        int16_t nz = 0, nx = 0;
        if (!SafeRead(r + 0x10, floors) || !floors || !SafeRead(r + 0x28, m.rx) || !SafeRead(r + 0x30, m.rz) ||
            !SafeRead(r + 0x3C, nz) || !SafeRead(r + 0x3E, nx) || nx <= 0 || nz <= 0 || nx > 128 || nz > 128) { m.nx = m.nz = 0; continue; }
        m.nx = nx; m.nz = nz;
        std::vector<uint8_t> raw((size_t)nx * nz * 12);
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)floors, raw.data(), raw.size(), nullptr)) { m.nx = m.nz = 0; continue; }
        m.floor.resize(nx * nz); m.ceil.resize(nx * nz); m.pit.resize(nx * nz);
        for (int k = 0; k < nx * nz; ++k) { m.floor[k] = (int8_t)raw[k * 12 + 9]; m.ceil[k] = (int8_t)raw[k * 12 + 11]; m.pit[k] = raw[k * 12 + 8] != 0xFF; }
        m.fType.assign(nx * nz, 0); m.fData.assign(nx * nz, 0);
        if (fd) for (int k = 0; k < nx * nz; ++k) {
            uint16_t index = *(uint16_t*)&raw[k * 12]; if (!index || m.floor[k] == -127) continue;
            FcFloorSlope(fd, index, m.fType[k], m.fData[k]);
        }
    }
    return true;
}
static void FcWriteCamera(bool gameThread = false) {
    if (!Fc::on || !GameReady() || !G().camera) return;
    uintptr_t c = GB() + G().camera;
    float cp = cosf(Fc::pitch), f[3] = {sinf(Fc::yaw) * cp, -sinf(Fc::pitch), cosf(Fc::yaw) * cp};
    int p[3] = {(int)Fc::pos[0], (int)Fc::pos[1], (int)Fc::pos[2]};
    int t[3] = {(int)(Fc::pos[0] + f[0] * 1024), (int)(Fc::pos[1] + f[1] * 1024), (int)(Fc::pos[2] + f[2] * 1024)};
    int16_t rm = (int16_t)Fc::room;
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)c, p, 12, nullptr);
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)(c + 0x10), t, 12, nullptr);
    if (rm >= 0) { WriteProcessMemory(GetCurrentProcess(), (LPVOID)(c + 0x0C), &rm, 2, nullptr); WriteProcessMemory(GetCurrentProcess(), (LPVOID)(c + 0x1C), &rm, 2, nullptr); }
    if (gameThread) {
        static int warned = 0;
        LookAt_t fn = FcLookAtFn();
        if (fn) fn(p[0], p[1], p[2], t[0], t[1], t[2], 0);
        else if (!warned++) Log("  freecam: LookAt not found, the view can't move");
    }
    if (Fc::writes < 3 && gameThread) { ++Fc::writes; Log("  freecam: camera %d %d %d room %d", p[0], p[1], p[2], rm); }
}
static bool FreecamStart() {
    if (kIsTR456 || !GameReady() || !G().camera) return false;
    float p[3], t[3]; if (!CameraVectors(p, t)) return false;
    if (!FcLoadRooms()) { Log("  freecam: rooms unreadable"); return false; }
    ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(GB() + G().camera), Fc::camBackup, sizeof Fc::camBackup, nullptr); Fc::haveBackup = true;
    int16_t cr = -1; SafeRead(GB() + G().camera + 0x0C, cr);
    for (int i = 0; i < 3; ++i) Fc::pos[i] = p[i];
    float dx = t[0] - p[0], dy = t[1] - p[1], dz = t[2] - p[2];
    Fc::yaw = atan2f(dx, dz); Fc::pitch = -atan2f(dy, sqrtf(dx * dx + dz * dz));
    Fc::room = FcRoomAt(p[0], p[1], p[2]); if (Fc::room < 0) Fc::room = cr;
    if (!LaraWorldPos(Fc::start)) for (int i = 0; i < 3; ++i) Fc::start[i] = p[i];
    FcLoadTargets(); Fc::selKind = 0; Fc::selItem = -1;
    Fc::sel = false; Fc::writes = 0; Fc::aiming = Fc::click = false;
    Fc::on = true;
    Log("  freecam on: %d rooms, camera room %d, %d enemies / items to pick", (int)Fc::rooms.size(), Fc::room, (int)Fc::targets.size());
    return true;
}
static void FreecamStop() {
    if (!Fc::on) return;
    Fc::on = false;
    if (Fc::haveBackup && GameReady()) WriteProcessMemory(GetCurrentProcess(), (LPVOID)(GB() + G().camera), Fc::camBackup, sizeof Fc::camBackup, nullptr);
    Fc::haveBackup = false; Fc::aiming = false;
    ImGui::GetIO().MouseDrawCursor = g_menuOpen;
    Log("  freecam off");
}
static void FreecamSelectTarget(int idx) {
    for (auto& t : Fc::targets) if (t.idx == idx) {
        Fc::sel = true; Fc::selKind = t.kind; Fc::selItem = idx; Fc::selRoom = -1;
        Fc::selX = (int)t.x >> 10; Fc::selZ = (int)t.z >> 10; Fc::selY = t.y; }
}
static void FreecamSelect(int room, int sx, int sz, float y) { Fc::selKind = 0; Fc::selItem = -1; Fc::sel = true; Fc::selRoom = room; Fc::selX = sx; Fc::selZ = sz; Fc::selY = y; }
static FcView FreecamView() {
    FcView v; v.on = Fc::on; for (int i = 0; i < 3; ++i) { v.pos[i] = Fc::pos[i]; v.start[i] = Fc::start[i]; }
    v.yaw = Fc::yaw; v.pitch = Fc::pitch; v.aiming = Fc::aiming; v.click = Fc::click;
    v.sel = Fc::sel; v.selRoom = Fc::selRoom; v.selX = Fc::selX; v.selZ = Fc::selZ; v.selY = Fc::selY; v.rooms = &Fc::rooms;
    v.selKind = Fc::selKind; v.selItem = Fc::selItem; v.targets = &Fc::targets;
    return v;
}
// Render thread, every frame while the menu is closed: keyboard / mouse.
// Returns 1 = confirm (ENTER), -1 = cancel (BACKSPACE), 0 = keep going.
static int FreecamTick() {
    if (!Fc::on) return 0;
    if (!GameReady()) { FreecamStop(); return -1; }
    bool fg = GetForegroundWindow() == g_hwnd;
    static bool prevL = false, prevEnter = true, prevBack = true;
    auto down = [&](int vk) { return fg && (GetAsyncKeyState(vk) & 0x8000) != 0; };
    bool enter = down(VK_RETURN), back = down(VK_BACK), L = down(VK_LBUTTON), R = down(VK_RBUTTON);
    int res = 0;
    if (enter && !prevEnter) res = 1;
    if (back && !prevBack) res = -1;
    prevEnter = enter; prevBack = back;
    Fc::click = L && !prevL && R; prevL = L;
    float dt = std::min(0.1f, ImGui::GetIO().DeltaTime);
    // mouse: look around, or (right button held) a free cursor to aim at a tile
    RECT rc; POINT ctr{0, 0};
    if (g_hwnd && GetClientRect(g_hwnd, &rc)) { ctr.x = (rc.left + rc.right) / 2; ctr.y = (rc.top + rc.bottom) / 2; ClientToScreen(g_hwnd, &ctr); }
    POINT cur; GetCursorPos(&cur);
    static bool wasAiming = true;
    Fc::aiming = R;
    ImGui::GetIO().MouseDrawCursor = R;
    if (R) {
        ClipCursor(nullptr);   // the game may keep the mouse locked in place
        // the menu only gets mouse messages while it's open: feed the cursor position ourselves
        POINT cp = cur; if (g_hwnd) ScreenToClient(g_hwnd, &cp);
        ImGui::GetIO().AddMousePosEvent((float)cp.x, (float)cp.y);
    }
    if (fg && !R) {
        if (!wasAiming) {
            Fc::yaw += (cur.x - ctr.x) * 0.0025f;
            Fc::pitch -= (cur.y - ctr.y) * 0.0025f;
            Fc::pitch = std::max(-1.5f, std::min(1.5f, Fc::pitch));
        }
        if (g_origSetCursorPos) g_origSetCursorPos(ctr.x, ctr.y); else SetCursorPos(ctr.x, ctr.y);
    }
    wasAiming = R || !fg;
    // keyboard: WASD fly, Q / E down / up, SHIFT faster
    float sp = (down(VK_SHIFT) ? 9000.0f : 2500.0f) * dt;
    float cp = cosf(Fc::pitch), f[3] = {sinf(Fc::yaw) * cp, -sinf(Fc::pitch), cosf(Fc::yaw) * cp}, r[3] = {cosf(Fc::yaw), 0, -sinf(Fc::yaw)};
    float mv[3] = {0, 0, 0};
    auto add = [&](const float* d, float s) { for (int i = 0; i < 3; ++i) mv[i] += d[i] * s; };
    if (down('W')) add(f, sp); if (down('S')) add(f, -sp);
    if (down('D')) add(r, sp); if (down('A')) add(r, -sp);
    if (down('E') || down(VK_SPACE)) mv[1] -= sp;
    if (down('Q') || down(VK_CONTROL)) mv[1] += sp;
    if (mv[0] || mv[1] || mv[2]) {
        // move axis by axis so the camera slides along walls instead of stopping.
        // A closed door (or trapdoor) turns its squares into wall: the camera may go through
        // up to 2.5 squares of wall when there's open space on the other side.
        for (int a = 0; a < 3; ++a) {
            if (!mv[a]) continue;
            float n[3] = {Fc::pos[0], Fc::pos[1], Fc::pos[2]}; n[a] += mv[a];
            int rm = FcRoomAt(n[0], n[1], n[2]);
            if (rm >= 0) { Fc::pos[a] = n[a]; Fc::room = rm; continue; }
            float dir = mv[a] > 0 ? 1.0f : -1.0f;
            for (float d = 128; d <= 2560; d += 128) {
                float q[3] = {n[0], n[1], n[2]}; q[a] += dir * d;
                if (FcRoomAt(q[0], q[1], q[2]) >= 0) { Fc::pos[a] = n[a]; break; }   // keep the last room while inside the wall
            }
        }
    }
    FcWriteCamera();
    return res;
}

// Rooms for the ghost wall test (ui.inc GhostSeen): loaded again whenever the level (re)loads.
static int g_occLevel = -1; static uintptr_t g_occRooms = 0; static uint16_t g_occCount = 0; static double g_occTry = 0;
static bool GhostRoomsReady() {
    if (FreecamOn() || kIsTR456) return !Fc::rooms.empty();
    int lv = ReadLevel(); uintptr_t rp = 0; uint16_t cnt = 0;
    if (G().roomsPtr) { SafeRead(GB() + G().roomsPtr, rp); SafeRead(GB() + G().roomCount, cnt); }
    if (lv != g_occLevel || rp != g_occRooms || cnt != g_occCount) {   // level (re)loaded: read its rooms again
        double now = GetTickCount64() / 1000.0; if (now - g_occTry < 0.25) return false;
        g_occTry = now; g_occLevel = lv; g_occRooms = rp; g_occCount = cnt;
        if (!rp || !cnt || !FcLoadRooms()) { Fc::rooms.clear(); g_occLevel = -1; }
    }
    return !Fc::rooms.empty();
}
static bool OccOpen(float x, float y, float z) { return FcRoomAt(x, y, z) >= 0; }
