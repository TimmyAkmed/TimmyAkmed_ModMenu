// ======================================================================
// Fly mode (v7.2, TR1-3): a hotkey puts Lara in a swim anywhere in the level, faster than a
// normal swim, through walls, floors and doors. While it's on the game's LaraControl() is
// skipped (detour) and the mod moves her with the swim controls: forward / back tilt her down /
// up, left / right turn, jump swims. No collision, no triggers, no air bar. Off again: in water
// she keeps swimming, elsewhere she falls from where she is.
// LaraControl(int16 item) and lara.water_status (int16) per game:
// ======================================================================
static const uintptr_t kFlyCtl[3] = {0x27890, 0x51110, 0x73FE0};
static const uintptr_t kFlyWater[3] = {0x310E8C, 0x345FCC, 0x3A1ECC};   // vehicle (TR2/3): +0x1C, -1 = none
static const uint8_t kFlyCtlBytes[3][15] = {
    {0x48,0x89,0x5C,0x24,0x18, 0x48,0x89,0x6C,0x24,0x20, 0x66,0x89,0x4C,0x24,0x08},
    {0x48,0x89,0x5C,0x24,0x10, 0x48,0x89,0x6C,0x24,0x18, 0x48,0x89,0x74,0x24,0x20},
    {0x48,0x89,0x5C,0x24,0x10, 0x48,0x89,0x6C,0x24,0x18, 0x48,0x89,0x74,0x24,0x20}};
typedef void(*FlyLaraCtl_t)(int16_t);
namespace Fly {
    static volatile bool want = false;      // asked for (hotkey / button)
    static volatile bool on = false;        // flying now (game thread)
    static volatile int speedPct = 150;     // of a normal swim's top speed (200)
    static FlyLaraCtl_t tramp[3] = {};
    static uintptr_t hookedBase[3] = {};
    static int speed = 0;                   // swim speed, like the game's fall speed under water
    static int16_t swimAnim = -1, treadAnim = -1, fallAnim = -1;
    static int animLevel = -1;
    static std::vector<FcRoom> rooms; static int roomsLevel = -1; static uintptr_t roomsPtr = 0;
    static std::vector<uint8_t> alt;          // flip-map rooms not in use (another room's flipped_room, ROOM +0x64)
    static int lastOk[4] = {0, 0, 0, -1};     // last spot in open space (x, y, z, room)
    static int prevCam[6] = {}; static bool havePrevCam = false;
    static int16_t hp = 1000;                 // her health when flying started: kept (nothing hurts her)
    static uintptr_t lara = 0; static int level = -1;
    static const char* why = nullptr;       // why flying couldn't start / stopped
    static volatile bool modern = false;    // Modern controls: move with the direction keys, look with the mouse
    static volatile float camYaw = 0, camPitch = -0.25f;   // the view while flying (radians, pitch + = looking down)
    static int camRoom = -1;
    static double dir[3] = {0, 0, 1};          // last direction moved in (keeps gliding when keys are let go)
}
static void FlyControl(int16_t n);
template <int I> static void HookedLaraCtlT(int16_t n) { g_gameIdx = I; if (Fly::on) FlyControl(n); else Fly::tramp[I](n); }
static void* const kFlyHooks[3] = {(void*)&HookedLaraCtlT<0>, (void*)&HookedLaraCtlT<1>, (void*)&HookedLaraCtlT<2>};
static bool FlyHook() {
    int i = g_gameIdx; if (kIsTR456 || i < 0 || i > 2) return false;
    uintptr_t b = GB(); if (!b) return false;
    uint8_t* t = (uint8_t*)(b + kFlyCtl[i]);
    if (Fly::hookedBase[i] == b && IsOurJump(t)) return true;
    if (memcmp(t, kFlyCtlBytes[i], 15) != 0) { static int warned = 0; if (!warned++) Log("  fly: LaraControl not found (other game version)"); return false; }
    Fly::tramp[i] = (FlyLaraCtl_t)Detour(t, 15, kFlyHooks[i]);
    if (!Fly::tramp[i]) return false;
    Fly::hookedBase[i] = b; Log("  fly: LaraControl hooked (%s)", G().shortName);
    return true;
}
// Lara's anims: the first looping one with this state (anims are 0x28 bytes; state at +0x0A,
// frame base / end at +0x14 / +0x16, next anim / frame at +0x18 / +0x1A).
static int16_t FlyFindAnim(int16_t state) {
    uintptr_t A = 0; if (!G().anims || !SafeRead(GB() + G().anims, A) || !A) return -1;
    int16_t loose = -1;
    for (int a = 0; a < 260; ++a) {
        uintptr_t an = A + (uintptr_t)a * 0x28; int16_t st = 0, next = 0; uintptr_t fp = 0;
        if (!SafeRead(an, fp) || !fp || !SafeRead(an + 0x0A, st) || !SafeRead(an + 0x18, next)) break;
        if (st != state) continue;
        if (next == a) return (int16_t)a;
        if (loose < 0) loose = (int16_t)a;
    }
    return loose;
}
static void FlySetAnim(uintptr_t lara, int16_t anim, int16_t state) {
    uintptr_t A = 0; int16_t fb = 0;
    if (anim < 0 || !SafeRead(GB() + G().anims, A) || !A || !SafeRead(A + (uintptr_t)anim * 0x28 + 0x14, fb)) return;
    *(int16_t*)(lara + 0x18) = anim; *(int16_t*)(lara + 0x1A) = fb;
    *(int16_t*)(lara + 0x12) = state; *(int16_t*)(lara + 0x14) = state; *(int16_t*)(lara + 0x16) = 0;
}
static void FlyStepAnim(uintptr_t lara) {
    uintptr_t A = 0; if (!SafeRead(GB() + G().anims, A) || !A) return;
    int16_t anim = *(int16_t*)(lara + 0x18), fe = 0, next = 0, nf = 0;
    uintptr_t an = A + (uintptr_t)anim * 0x28;
    if (!SafeRead(an + 0x16, fe) || !SafeRead(an + 0x18, next) || !SafeRead(an + 0x1A, nf)) return;
    int16_t f = (int16_t)(*(int16_t*)(lara + 0x1A) + 1);
    if (f > fe) { *(int16_t*)(lara + 0x18) = next; f = nf; }
    *(int16_t*)(lara + 0x1A) = f;
}
static int FlyRoomAt(const std::vector<FcRoom>& R, int cur, float x, float y, float z) {
    auto in = [&](int r) {
        const FcRoom& m = R[r]; int xx = ((int)x - m.rx) >> 10, zz = ((int)z - m.rz) >> 10;
        if (x < m.rx || z < m.rz || xx < 0 || zz < 0 || xx >= m.nx || zz >= m.nz) return false;
        int i = xx * m.nz + zz; int f = m.floor[i], c = m.ceil[i];
        return f != -127 && y >= c * 256 && y <= f * 256;
    };
    auto ok = [&](int r) { return r < (int)Fly::alt.size() ? !Fly::alt[r] : true; };
    if (cur >= 0 && cur < (int)R.size() && ok(cur) && in(cur)) return cur;
    for (int r = 0; r < (int)R.size(); ++r) if (ok(r) && in(r)) return r;
    return -1;
}
// v8: a room whose sector grid holds x / z (walls included), for when she's inside a wall.
// The game reads the sector under Lara in her room without checking the bounds (enemies
// looking for her box), so her room must always hold her x / z: else it reads past the
// room's sectors and can crash.
static int FlyRoomXZ(const std::vector<FcRoom>& R, int cur, float x, float y, float z) {
    auto inXZ = [&](int r) {
        const FcRoom& m = R[r]; if (!m.nx || !m.nz || x < m.rx || z < m.rz) return false;
        int xx = ((int)x - m.rx) >> 10, zz = ((int)z - m.rz) >> 10;
        return xx >= 0 && zz >= 0 && xx < m.nx && zz < m.nz;
    };
    auto ok = [&](int r) { return r < (int)Fly::alt.size() ? !Fly::alt[r] : true; };
    auto spanY = [&](int r) {   // between the room's highest ceiling and lowest floor
        const FcRoom& m = R[r]; int lo = 127, hi = -127;
        for (size_t i = 0; i < m.floor.size(); ++i) { if (m.floor[i] == -127) continue; lo = std::min(lo, (int)m.ceil[i]); hi = std::max(hi, (int)m.floor[i]); }
        return lo <= hi && y >= lo * 256 && y <= hi * 256;
    };
    bool curOk = cur >= 0 && cur < (int)R.size() && ok(cur) && inXZ(cur);
    if (curOk && spanY(cur)) return cur;
    int any = curOk ? cur : -1;
    for (int r = 0; r < (int)R.size(); ++r) {
        if (!ok(r) || !inXZ(r)) continue;
        if (spanY(r)) return r;
        if (any < 0) any = r;
    }
    return any;
}
static bool FlyRoomIsWater(int r) {
    uintptr_t rooms = 0; uint16_t fl = 0;
    if (r < 0 || !SafeRead(GB() + G().roomsPtr, rooms) || !rooms) return false;
    SafeRead(rooms + (uintptr_t)r * Off::RoomSize + Off::RoomFlags, fl); return fl & 1;
}
static void FlyKeepHp(uintptr_t lara) { if (Fly::on && lara && *(int16_t*)(lara + Off::Hp) < Fly::hp) *(int16_t*)(lara + Off::Hp) = Fly::hp; }
// Game thread, inside LaraControl's place: one tick of flying.
static void FlyControl(int16_t n) {
    uintptr_t b = GB(), lara = 0; SafeRead(b + G().laraItem, lara);
    if (!lara) return;
    FlyKeepHp(lara);
    uint32_t in = 0; int scheme = -1;
    if (!LogicalInputs(in, scheme)) { GameInputBits(in); scheme = ControlScheme(); }
    Fly::modern = scheme == 1;
    int16_t& rx = *(int16_t*)(lara + 0x64); int16_t& ry = *(int16_t*)(lara + 0x66); int16_t& rz = *(int16_t*)(lara + 0x68);
    rz = 0;
    int top = 200 * Fly::speedPct / 100;
    const double PI = 3.14159265358979;
    double dir[3] = {0, 0, 0}; bool push = false;
    if (Fly::modern) {   // direction keys move relative to the view, the mouse turns the view
        double cy = Fly::camYaw, cp = Fly::camPitch;
        double f[3] = {sin(cy) * cos(cp), sin(cp), cos(cy) * cos(cp)}, r[3] = {cos(cy), 0, -sin(cy)};
        double fw = ((in & 1) ? 1 : 0) - ((in & 2) ? 1 : 0), sd = ((in & 8) ? 1 : 0) - ((in & 4) ? 1 : 0);
        for (int i = 0; i < 3; ++i) dir[i] = f[i] * fw + r[i] * sd;
        if (in & 0x10) dir[1] -= 1;                                                           // jump: straight up
        double l = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (l > 1e-6) {
            for (double& d : dir) d /= l; push = true;
            int16_t ty = (int16_t)lround(atan2(dir[0], dir[2]) * 32768.0 / PI);
            int16_t tp = (int16_t)lround(std::max(-1.4, std::min(1.4, asin(-dir[1]))) * 32768.0 / PI);
            int16_t dy = (int16_t)(ty - ry); ry = (int16_t)(ry + std::max(-1820, std::min(1820, (int)dy)));   // turn up to 10 degrees a tick
            int dp = tp - rx; rx = (int16_t)(rx + std::max(-910, std::min(910, dp)));
        } else rx = (int16_t)(rx - rx / 8);
    } else {             // tank: like swimming
        if (in & 4) ry = (int16_t)(ry - 820); if (in & 8) ry = (int16_t)(ry + 820);          // ~4.5 degrees a tick
        if (in & 1) rx = (int16_t)std::max(-14560, rx - 400); if (in & 2) rx = (int16_t)std::min(14560, rx + 400);   // up to 80 degrees
        push = (in & 0x10) != 0;
        double yaw = ry * PI / 32768.0, pitch = rx * PI / 32768.0;
        dir[0] = sin(yaw) * cos(pitch); dir[1] = -sin(pitch); dir[2] = cos(yaw) * cos(pitch);
    }
    if (push) Fly::speed = std::min(top, Fly::speed + std::max(8, top / 16));
    else Fly::speed = std::max(0, Fly::speed - std::max(6, top / 20));
    double v = Fly::speed / 4.0;
    int& x = *(int*)(lara + Off::X); int& y = *(int*)(lara + Off::Y); int& z = *(int*)(lara + Off::Z);
    const int ox = x, oy = y, oz = z;
    if (!Fly::modern || push) { Fly::dir[0] = dir[0]; Fly::dir[1] = dir[1]; Fly::dir[2] = dir[2]; }
    x += (int)lround(Fly::dir[0] * v); y += (int)lround(Fly::dir[1] * v); z += (int)lround(Fly::dir[2] * v);
    *(int16_t*)(lara + Off::Speed) = 0; *(int16_t*)(lara + Off::Fall) = 0;
    *(uint16_t*)(lara + Off::Flags) &= (uint16_t)~8;                                          // no gravity
    *(int16_t*)(b + kFlyWater[g_gameIdx]) = 0;                                               // no air bar
    // room: the one holding her now (kept while she's inside a wall)
    int16_t cur = *(int16_t*)(lara + Off::Room);
    int r = FlyRoomAt(Fly::rooms, cur, (float)x, (float)y - 350, (float)z);
    if (r >= 0) { Fly::lastOk[0] = x; Fly::lastOk[1] = y; Fly::lastOk[2] = z; Fly::lastOk[3] = r; }
    else {   // inside a wall: still a room whose grid holds her, else she stays where she was
        r = FlyRoomXZ(Fly::rooms, cur, (float)x, (float)y - 350, (float)z);
        if (r < 0) { x = ox; y = oy; z = oz; Fly::speed = 0; r = FlyRoomXZ(Fly::rooms, cur, (float)x, (float)y - 350, (float)z); }
    }
    if (r >= 0 && r != cur && G().itemNewRoom) ((ItemNewRoom_t)(b + G().itemNewRoom))(n, (int16_t)r);
    // swim when moving, tread water when still
    bool moving = Fly::speed > 0;
    int16_t want = moving ? Fly::swimAnim : Fly::treadAnim, st = moving ? 17 : 13;
    if (want >= 0 && *(int16_t*)(lara + 0x12) != st) FlySetAnim(lara, want, st);
    else FlyStepAnim(lara);
}
static void FlyLand(uintptr_t lara, const char* why) {
    Fly::on = false; Fly::want = false; Fly::why = why;
    if (!lara) return;
    uintptr_t b = GB();
    {   int x = *(int*)(lara + Off::X), y = *(int*)(lara + Off::Y), z = *(int*)(lara + Off::Z); int16_t cur = *(int16_t*)(lara + Off::Room);
        int r = FlyRoomAt(Fly::rooms, cur, (float)x, (float)y - 350, (float)z);
        if (r < 0 && Fly::lastOk[3] >= 0) {   // stopped inside a wall or floor: back to the last open spot
            *(int*)(lara + Off::X) = Fly::lastOk[0]; *(int*)(lara + Off::Y) = Fly::lastOk[1]; *(int*)(lara + Off::Z) = Fly::lastOk[2]; r = Fly::lastOk[3];
        }
        int16_t laraNum = -1; SafeRead(b + G().laraNum, laraNum);
        if (r >= 0 && r != cur && laraNum >= 0 && G().itemNewRoom) ((ItemNewRoom_t)(b + G().itemNewRoom))(laraNum, (int16_t)r);
    }
    int16_t room = *(int16_t*)(lara + Off::Room);
    if (FlyRoomIsWater(room)) {   // keep swimming
        *(int16_t*)(b + kFlyWater[g_gameIdx]) = 1;
        *(int16_t*)(lara + Off::Fall) = (int16_t)std::min(200, Fly::speed);
    } else {                      // fall from here
        *(int16_t*)(lara + 0x64) = 0; *(int16_t*)(lara + 0x68) = 0;
        if (Fly::fallAnim >= 0) FlySetAnim(lara, Fly::fallAnim, 9);
        *(int16_t*)(lara + Off::Speed) = 0; *(int16_t*)(lara + Off::Fall) = 0;
        *(uint16_t*)(lara + Off::Flags) |= 8;
    }
    Status("Fly mode off.");
}
// Game thread, every frame before the game's update: starts and stops flying.
static void FlyFrame() {
    if (kIsTR456) return;
    uintptr_t b = GB(), lara = 0; SafeRead(b + G().laraItem, lara);
    int lv = ReadLevel();
    if (Fly::on && (lara != Fly::lara || lv != Fly::level)) { Fly::on = false; Fly::want = false; }   // level (re)loaded
    if (Fly::on && lara) {
        FlyKeepHp(lara);
        int16_t hp = 0; SafeRead(lara + Off::Hp, hp);
        if (hp <= 0) { FlyLand(lara, "Lara died"); return; }
        if (!Fly::want) FlyLand(lara, nullptr);
        return;
    }
    if (!Fly::want) return;
    // start
    Fly::why = nullptr;
    if (!lara || lv <= 0) { Fly::want = false; Fly::why = "Go into a level first"; return; }
    int16_t hp = 0; SafeRead(lara + Off::Hp, hp);
    if (hp <= 0) { Fly::want = false; Fly::why = "Lara is dead"; return; }
    if (g_gameIdx > 0) { int16_t veh = -1; SafeRead(b + kFlyWater[g_gameIdx] + 0x1C, veh); if (veh != -1) { Fly::want = false; Fly::why = "Get off the vehicle first"; return; } }
    if (!FlyHook()) { Fly::want = false; Fly::why = "Not available in this game version"; return; }
    uintptr_t rp = 0; SafeRead(b + G().roomsPtr, rp);
    {   // read every time: a flip map changes the rooms
        if (!FcLoadRoomsTo(Fly::rooms)) { Fly::want = false; Fly::why = "Couldn't read the level's rooms"; return; }
        Fly::roomsLevel = lv; Fly::roomsPtr = rp;
    }
    {   uintptr_t rr = 0; uint16_t cnt = 0; SafeRead(b + G().roomsPtr, rr); SafeRead(b + G().roomCount, cnt);
        Fly::alt.assign(cnt, 0);
        for (int i = 0; rr && i < cnt; ++i) { int16_t fr = -1; SafeRead(rr + (uintptr_t)i * Off::RoomSize + 0x64, fr); if (fr >= 0 && fr < cnt) Fly::alt[fr] = 1; }
    }
    if (Fly::animLevel != lv) {
        Fly::swimAnim = FlyFindAnim(17); Fly::treadAnim = FlyFindAnim(13); Fly::fallAnim = FlyFindAnim(9); Fly::animLevel = lv;
        Log("  fly: swim anim %d, tread anim %d, fall anim %d", Fly::swimAnim, Fly::treadAnim, Fly::fallAnim);
    }
    Fly::speed = 0; Fly::lara = lara; Fly::level = lv; Fly::camRoom = -1; Fly::havePrevCam = false;
    Fly::lastOk[0] = *(int*)(lara + Off::X); Fly::lastOk[1] = *(int*)(lara + Off::Y); Fly::lastOk[2] = *(int*)(lara + Off::Z); Fly::lastOk[3] = *(int16_t*)(lara + Off::Room);
    {   float cp[3], ct[3];   // start the view where the game's camera looks from
        if (CameraVectors(cp, ct)) { float dx = ct[0] - cp[0], dy = ct[1] - cp[1], dz = ct[2] - cp[2]; Fly::camYaw = atan2f(dx, dz); Fly::camPitch = std::max(-1.2f, std::min(1.2f, atan2f(dy, sqrtf(dx * dx + dz * dz)))); }
        else { Fly::camYaw = *(int16_t*)(lara + 0x66) * 3.14159265f / 32768.0f; Fly::camPitch = 0.25f; } }
    *(int16_t*)(lara + 0x64) = 0;
    if (Fly::treadAnim >= 0) FlySetAnim(lara, Fly::treadAnim, 13);
    Fly::hp = std::max<int16_t>(hp, 1); Fly::on = true;
    Status("Fly mode: jump to swim, forward / back to dive / rise, left / right to turn.");
}
// ---- input / render thread
static void FlyToggle() { if (kIsTR456) return; Fly::want = !Fly::want; }
static bool FlyActive() { return Fly::on; }
static const char* FlyWhy() { return Fly::why; }
// Game thread (inside the game's GetCursorPos): with Modern controls the mouse turns the fly view;
// the game is handed the centre so its own camera doesn't turn.
static bool FlyMouse(LPPOINT p) {
    if (!Fly::on || !Fly::modern || g_menuOpen || !g_centerSet || !g_origGetCursorPos) return false;
    POINT c; if (!g_origGetCursorPos(&c)) return false;
    float yaw = Fly::camYaw + (c.x - g_centerX) * 0.0025f, pitch = Fly::camPitch + (c.y - g_centerY) * 0.0025f;
    Fly::camYaw = yaw; Fly::camPitch = std::max(-1.45f, std::min(1.45f, pitch));
    p->x = g_centerX; p->y = g_centerY; return true;
}
// Game thread, after the game's frame: the view follows Lara without colliding (it goes through
// walls with her). Tank: behind her. Modern: where the mouse points. Pulled in when the spot
// behind her is inside a wall.
static void FlyCamera() {
    if (!Fly::on || !G().camera) return;
    uintptr_t b = GB(), lara = 0; SafeRead(b + G().laraItem, lara); if (!lara) return;
    FlyKeepHp(lara);
    float lx = (float)*(int*)(lara + Off::X), ly = (float)*(int*)(lara + Off::Y) - 350, lz = (float)*(int*)(lara + Off::Z);
    int16_t lroom = *(int16_t*)(lara + Off::Room);
    if (!Fly::modern) {   // ease the view in behind her
        float ty = *(int16_t*)(lara + 0x66) * 3.14159265f / 32768.0f, tp = 0.30f - *(int16_t*)(lara + 0x64) * 3.14159265f / 32768.0f * 0.6f;
        float d = ty - Fly::camYaw; while (d > 3.14159265f) d -= 6.2831853f; while (d < -3.14159265f) d += 6.2831853f;
        Fly::camYaw = Fly::camYaw + d * 0.12f; Fly::camPitch = Fly::camPitch + (tp - Fly::camPitch) * 0.12f;
    }
    float cy = Fly::camYaw, cp = Fly::camPitch, f[3] = {sinf(cy) * cosf(cp), sinf(cp), cosf(cy) * cosf(cp)};
    float dist = 1500, pos[3]; int room = -1;
    for (int k = 0; k <= 10; ++k) {   // the farthest spot behind her that is in open space
        float dd = dist * (1.0f - k / 10.0f);
        for (int i = 0; i < 3; ++i) pos[i] = (i == 0 ? lx : i == 1 ? ly : lz) - f[i] * dd;
        room = FlyRoomAt(Fly::rooms, Fly::camRoom, pos[0], pos[1], pos[2]);
        if (room >= 0) break;
    }
    if (room < 0) room = lroom;   // pos is Lara's own spot here: her room holds it
    Fly::camRoom = room;
    uintptr_t c = b + G().camera;
    int p[3] = {(int)pos[0], (int)pos[1], (int)pos[2]}, t[3] = {(int)lx, (int)ly, (int)lz};
    int16_t rm = (int16_t)room;
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)c, p, 12, nullptr);
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)(c + 0x0C), &rm, 2, nullptr);
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)(c + 0x10), t, 12, nullptr);
    WriteProcessMemory(GetCurrentProcess(), (LPVOID)(c + 0x1C), &lroom, 2, nullptr);
    // The remaster draws in-between frames from the previous and the current view (each LookAt
    // call shifts them). The game's own camera already made one this frame: replace both with ours.
    LookAt_t fn = FcLookAtFn();
    if (fn) {
        if (Fly::havePrevCam) fn(Fly::prevCam[0], Fly::prevCam[1], Fly::prevCam[2], Fly::prevCam[3], Fly::prevCam[4], Fly::prevCam[5], 0);
        else fn(p[0], p[1], p[2], t[0], t[1], t[2], 0);
        fn(p[0], p[1], p[2], t[0], t[1], t[2], 0);
    }
    for (int i = 0; i < 3; ++i) { Fly::prevCam[i] = p[i]; Fly::prevCam[3 + i] = t[i]; } Fly::havePrevCam = true;
}
