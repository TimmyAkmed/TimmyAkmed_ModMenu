// ======================================================================
// Chaos mode (v1.1). Settings are made in the menu (also on the title
// screen); when armed, a chaos session starts with the next New Game and
// lasts until the game is back on the title screen.
// Everything runs on the game thread inside the Control() hook:
//   ChaosBeforeFrame()  timed events + snapshot of Lara/enemies
//   (the game's own frame)
//   ChaosAfterFrame()   speed changes and gravity:
//     faster = run the object's own control routine extra times
//              (enemies: OBJECT+0x18, Lara: LaraControl),
//     slower = undo some frames (restore position/animation fields).
// ======================================================================
static ChaosCfg g_chaos;
static volatile bool g_chaosActive = false;
static volatile int  g_chaosCmd = 0;          // 1 start now, 2 stop
volatile bool g_sawTitle = false;       // title screen seen since the last level frame
static uint32_t g_rng = 0x9E3779B9u;
static int Rnd(int n) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return n > 0 ? (int)(g_rng % (uint32_t)n) : 0; }

static uint32_t g_cxNextSpawn = 0, g_cxNextTp = 0, g_cxNextLara = 0, g_cxNextGift = 0, g_cxIgt = 0;
static int g_cxLaraPct = 100, g_cxLevel = -1;
static std::vector<int> g_cxSpawned;           // items chaos created this level
static std::vector<uint8_t> g_cxTough;         // per item: health already scaled
static float g_cxAcc[2048];                    // per item speed accumulator
static float g_cxLaraAcc = 0;

struct CxSnap { int16_t idx; uint8_t anim[10]; int16_t speed, fall, room; uint8_t pos[18]; uint16_t flags; };
static std::vector<CxSnap> g_cxSnaps;
static CxSnap g_cxLaraSnap; static bool g_cxLaraSnapOk = false;

static void CxTake(CxSnap& s, int idx, const uint8_t* it) {
    s.idx = (int16_t)idx; memcpy(s.anim, it + 0x12, 10);
    s.speed = *(const int16_t*)(it + 0x22); s.fall = *(const int16_t*)(it + 0x24); s.room = *(const int16_t*)(it + 0x1C);
    memcpy(s.pos, it + 0x58, 18); s.flags = *(const uint16_t*)(it + 0x1E4);
}
static void CxRestore(const CxSnap& s, uint8_t* it) {
    memcpy(it + 0x12, s.anim, 10);
    *(int16_t*)(it + 0x22) = s.speed; *(int16_t*)(it + 0x24) = s.fall;
    memcpy(it + 0x58, s.pos, 18);
    uint16_t& f = *(uint16_t*)(it + 0x1E4); f = (uint16_t)((f & ~8) | (s.flags & 8));
}
static uintptr_t CxItems() { uintptr_t p = 0; SafeRead(GB() + G().items, p); return p; }
static uint8_t* CxItem(int i) { uintptr_t p = CxItems(); return p ? (uint8_t*)(p + (size_t)i * It::ItemSize) : nullptr; }
static bool CxIsEnemy(const uint8_t* it, int idx, int16_t laraNum) {
    if (idx == laraNum) return false;
    int16_t obj = *(const int16_t*)(it + 0x10);
    if (obj <= 0 || obj >= G().numObj) return false;
    uint8_t fl = *(const uint8_t*)(GB() + G().objects + obj * Sp::ObjSize + Sp::ObjFlags);
    return (fl & 2) && *(const int16_t*)(it + 0x26) > 0;
}
// Items to look at: the level's own items plus anything spawned since.
static void CxCandidates(std::vector<int>& v) {
    v.clear(); int count = 0; SafeRead(GB() + G().itemCount, count);
    if (count < 0 || count > 1024) count = 0;
    for (int i = 0; i < count; ++i) v.push_back(i);
    for (int n : g_spawned) if (n >= count && n < 2048) v.push_back(n);
}
// Enemies still to kill in the level, for the overview too.
static int CountEnemiesLeft() {
    uintptr_t b = GB(); if (!b || !CxItems()) return 0;
#ifdef TR456
    {   // TR4/5: OBJECT 0xED0 bytes, +0x50 bit 1 = intelligent. Enemies not brought in yet still count.
        int16_t laraNum = -1; SafeRead(b + G().laraNum, laraNum);
        int count = 0; SafeRead(b + G().itemCount, count); if (count < 0 || count > 1024) count = 0;
        int n = 0;
        for (int i = 0; i < count; ++i) {
            uint8_t* it = CxItem(i); if (!it || i == laraNum) continue;
            int16_t obj = 0, hp = 0; uint16_t f2 = 0;
            if (!SafeRead((uintptr_t)it + 0x10, obj) || !SafeRead((uintptr_t)it + 0x26, hp) || !SafeRead((uintptr_t)it + 0x2C, f2)) break;
            if (obj <= 0 || obj >= G().numObj || hp <= 0 || (f2 & 0x8000)) continue;
            uint8_t fl = 0; SafeRead(b + G().objects + (uintptr_t)obj * 0xED0 + 0x50, fl);
            if (fl & 2) ++n;
        }
        return n;
    }
#endif
    int16_t laraNum = -1; SafeRead(b + G().laraNum, laraNum);
    std::vector<int> v; CxCandidates(v); int n = 0;
    for (int i : v) {
        uint8_t* it = CxItem(i);
        int16_t obj = *(int16_t*)(it + 0x10);
        if (g_gameIdx == 1 && (obj == 22 || obj == 23)) continue;
        // TR1: invisible = gone. TR2/TR3 place most enemies invisible until a trigger brings
        // them in, so there an invisible enemy with health left still counts as left to kill.
        if (CxIsEnemy(it, i, laraNum) && (g_gameIdx != 0 || ((*(uint16_t*)(it + 0x1E4) >> 1) & 3) != 3)) ++n;
    }
    return n;
}
static int CxAlive() {
    int n = 0;
    for (int i : g_cxSpawned) { uint8_t* it = CxItem(i); if (it && *(int16_t*)(it + 0x26) > 0) ++n; }
    return n;
}
static bool ChaosSupported() { return G().laraControl != 0; }

static void ChaosStart(const char* why) {
    g_chaosActive = true;
    g_cxIgt = 0; SafeRead(GB() + G().stats, g_cxIgt);
    g_rng ^= (uint32_t)GetTickCount64() * 2654435761u;
    g_cxNextSpawn = g_cxIgt + 30 * std::max(3, g_chaos.spawnEvery);
    g_cxNextTp = g_cxIgt + 30 * std::max(3, g_chaos.tpEvery);
    g_cxNextLara = g_cxIgt + 30 * 3;
    g_cxNextGift = g_cxIgt + 30 * std::max(3, g_chaos.giftEvery);
    g_cxLaraPct = 100; g_cxLaraAcc = 0;
    Status(std::string("Chaos mode started") + why);
}
static void ChaosStop(const char* why) {
    if (!g_chaosActive) return;
    g_chaosActive = false; g_cxLaraPct = 100;
    Status(std::string("Chaos mode ended") + why);
}

static const char* GiftName(int o) { return PickupName(o); }
static void ChaosGift() {
    std::vector<int> pool;
    for (int i = 0; i < G().numWeapons; ++i) { pool.push_back(G().weapons[i].weapon); if (G().weapons[i].ammo) pool.push_back(G().weapons[i].ammo); }
    pool.push_back(G().smallMedi); pool.push_back(G().largeMedi); if (G().flares) pool.push_back(G().flares);
    int o = pool[Rnd((int)pool.size())];
    uintptr_t b = GB();
    ((DisplayPickup_t)(b + G().showPickup))(o, nullptr);
    ((AddItem_t)(b + G().addItem))(o);
    Status(std::string("Chaos gift: ") + GiftName(o));
}
static void ChaosTeleport(uint8_t* lara) {
    int16_t room = *(int16_t*)(lara + 0x1C);
    int lx = *(int*)(lara + 0x58), lz = *(int*)(lara + 0x60);
    std::vector<int> ok;
    for (int i = 1; i <= g_spotCount; ++i) {
        const LaraSpot& s = g_spots[(g_spotHead - i) & 511];
        long long dx = s.x - lx, dz = s.z - lz;
        if (s.room == room && dx * dx + dz * dz >= 1024LL * 1024) ok.push_back((g_spotHead - i) & 511);
    }
    if (ok.empty()) return;                      // nowhere known in this room yet
    const LaraSpot& s = g_spots[ok[Rnd((int)ok.size())]];
    *(int*)(lara + 0x58) = s.x; *(int*)(lara + 0x5C) = s.y; *(int*)(lara + 0x60) = s.z;
    *(int16_t*)(lara + 0x66) = (int16_t)Rnd(65536);
    Status("Chaos: whoosh!");
}
static void ChaosSpawn() {
    if (CxAlive() >= g_chaos.spawnMax) return;
    auto v = ListSpawnable(); if (v.empty()) return;
    size_t before = g_spawned.size();
    g_spawnObj = v[Rnd((int)v.size())]; g_spawnDist = 1 + Rnd(3); g_spawnCount = 1;
    ProcessSpawn();
    for (size_t i = before; i < g_spawned.size(); ++i) g_cxSpawned.push_back(g_spawned[i]);
}

static std::vector<int> g_cxEnemies;
static void ChaosBeforeFrame(int demo) {
    if (demo) { g_cxSnaps.clear(); g_cxEnemies.clear(); g_cxLaraSnapOk = false; return; }   // title-screen demos
    int cmd = g_chaosCmd; g_chaosCmd = 0;
    if (cmd == 1) ChaosStart(" (this level).");
    if (cmd == 2) ChaosStop(".");
    int level = ReadLevel() + g_gameIdx * 1000;
    if (g_sawTitle) {      // first level frame after the title screen: a New Game?
        g_sawTitle = false;
        uint32_t igt = 0; SafeRead(GB() + G().stats, igt);
        if (g_chaos.armed && ChaosSupported() && ReadLevel() == 1 && igt < 30 * 5 && !g_loadArmed) ChaosStart(" (new game).");
    }
    if (level != g_cxLevel) { g_cxLevel = level; g_cxSpawned.clear(); g_cxTough.assign(2048, 0); memset(g_cxAcc, 0, sizeof g_cxAcc); }
    g_cxSnaps.clear(); g_cxEnemies.clear(); g_cxLaraSnapOk = false;
    if (!g_chaosActive) return;
    uintptr_t b = GB(); uint8_t* lara = nullptr; { uintptr_t l = 0; SafeRead(b + G().laraItem, l); lara = (uint8_t*)l; }
    if (!lara || !CxItems()) return;
    int16_t laraNum = -1; SafeRead(b + G().laraNum, laraNum);
    uint32_t igt = 0; SafeRead(b + G().stats, igt); g_cxIgt = igt;
    bool alive = *(int16_t*)(lara + 0x26) > 0;
    if (alive) {
        if (g_chaos.spawnOn && igt >= g_cxNextSpawn) { g_cxNextSpawn = igt + 30 * std::max(3, g_chaos.spawnEvery); ChaosSpawn(); }
        if (g_chaos.tpOn && igt >= g_cxNextTp && !(*(uint16_t*)(lara + 0x1E4) & 8)) {
            g_cxNextTp = igt + 30 * std::max(3, g_chaos.tpEvery); ChaosTeleport(lara); }
        if (g_chaos.giftsOn && igt >= g_cxNextGift) { g_cxNextGift = igt + 30 * std::max(3, g_chaos.giftEvery); ChaosGift(); }
        if (g_chaos.laraSpeedOn && igt >= g_cxNextLara) {
            static const int steps[] = {40, 60, 80, 125, 150, 200, 250};
            int p; do { p = steps[Rnd(7)]; } while (p == g_cxLaraPct);
            g_cxLaraPct = p; g_cxNextLara = igt + 30 * std::max(3, g_chaos.laraEvery);
            Status("Chaos: Lara speed " + std::to_string(p) + "%");
        }
        if (!g_chaos.laraSpeedOn) g_cxLaraPct = 100;
    }
    // enemies in play this frame
    std::vector<int> cand; CxCandidates(cand);
    for (int i : cand) {
        uint8_t* it = CxItem(i);
        if (!(*(uint16_t*)(it + 0x1E4) & 1) || !CxIsEnemy(it, i, laraNum)) continue;   // active enemies only
        if (g_chaos.toughOn && i < 2048 && !g_cxTough[i]) {
            g_cxTough[i] = 1; int hp = *(int16_t*)(it + 0x26) * g_chaos.toughPct / 100;
            *(int16_t*)(it + 0x26) = (int16_t)std::max(1, std::min(32000, hp));
        }
        g_cxEnemies.push_back(i);
        if (g_chaos.enemySpeedOn && g_chaos.enemySpeed < 100) { CxSnap s; CxTake(s, i, it); g_cxSnaps.push_back(s); }
    }
    if (alive) { CxTake(g_cxLaraSnap, laraNum, lara); g_cxLaraSnapOk = true; }
}

typedef void(*ItemControl_t)(int16_t);
typedef void(*LaraControl_t)(int16_t);
static void ChaosAfterFrame(int demo) {
    if (!g_chaosActive || demo) return;
    uintptr_t b = GB(); uintptr_t l = 0; SafeRead(b + G().laraItem, l); uint8_t* lara = (uint8_t*)l;
    if (!lara || !CxItems()) return;
    int16_t laraNum = -1; SafeRead(b + G().laraNum, laraNum);
    // ---- enemies
    if (g_chaos.enemySpeedOn && g_chaos.enemySpeed != 100) {
        float f = g_chaos.enemySpeed / 100.0f;
        if (f > 1) {
            for (int i : g_cxEnemies) {
                if (i >= 2048) continue;
                g_cxAcc[i] += f - 1;
                while (g_cxAcc[i] >= 1) {
                    g_cxAcc[i] -= 1;
                    uint8_t* it = CxItem(i);
                    if (!(*(uint16_t*)(it + 0x1E4) & 1) || !CxIsEnemy(it, i, laraNum)) { g_cxAcc[i] = 0; break; }
                    int16_t obj = *(int16_t*)(it + 0x10);
                    ItemControl_t ctl = *(ItemControl_t*)(b + G().objects + obj * Sp::ObjSize + Sp::ObjControl);
                    if (ctl) ctl((int16_t)i);
                }
            }
        } else {
            for (auto& s : g_cxSnaps) {
                if (s.idx >= 2048) continue;
                g_cxAcc[s.idx] += f;
                if (g_cxAcc[s.idx] >= 1) { g_cxAcc[s.idx] -= 1; continue; }      // this frame counts
                uint8_t* it = CxItem(s.idx);
                if (*(int16_t*)(it + 0x1C) == s.room && CxIsEnemy(it, s.idx, laraNum)) CxRestore(s, it);
            }
        }
    }
    // ---- Lara
    if (!g_cxLaraSnapOk || *(int16_t*)(lara + 0x26) <= 0) return;
    int16_t prevFall = g_cxLaraSnap.fall;
    if (g_cxLaraPct > 100 && G().laraControl) {
        g_cxLaraAcc += (g_cxLaraPct - 100) / 100.0f;
        while (g_cxLaraAcc >= 1 && *(int16_t*)(lara + 0x26) > 0) {
            g_cxLaraAcc -= 1;
            int16_t r0 = *(int16_t*)(lara + 0x1C);
            if (G().laraCtlFlag) *(uint8_t*)(b + G().laraCtlFlag) = 1;
            ((LaraControl_t)(b + G().laraControl))(laraNum);
            if (G().laraCtlFlag) *(uint8_t*)(b + G().laraCtlFlag) = 0;
            (void)r0;
        }
    } else if (g_cxLaraPct < 100) {
        g_cxLaraAcc += g_cxLaraPct / 100.0f;
        if (g_cxLaraAcc >= 1) g_cxLaraAcc -= 1;
        else if (*(int16_t*)(lara + 0x1C) == g_cxLaraSnap.room) CxRestore(g_cxLaraSnap, lara);
    }
    // ---- moon gravity: while airborne, falling speed builds up more slowly
    if (g_chaos.moonOn && (*(uint16_t*)(lara + 0x1E4) & 8)) {
        int16_t& fall = *(int16_t*)(lara + 0x24);
        if (fall > prevFall && (g_cxLaraSnap.flags & 8)) fall = (int16_t)(prevFall + (fall - prevFall) * g_chaos.moonPct / 100);
    }
}

// ---- UI side
static ChaosInfo ChaosState() {
    ChaosInfo c; c.active = g_chaosActive; c.supported = ChaosSupported(); c.laraPct = g_cxLaraPct;
    auto sec = [](uint32_t t) { return t > g_cxIgt ? (int)((t - g_cxIgt + 29) / 30) : 0; };
    if (g_chaosActive) {
        if (g_chaos.spawnOn) c.nextSpawn = sec(g_cxNextSpawn);
        if (g_chaos.tpOn) c.nextTp = sec(g_cxNextTp);
        if (g_chaos.laraSpeedOn) c.nextLara = sec(g_cxNextLara);
        if (g_chaos.giftsOn) c.nextGift = sec(g_cxNextGift);
        c.alive = (int)g_cxSpawned.size();
    }
    return c;
}
static void ChaosStartNow() { g_chaosCmd = 1; }
static void ChaosStopNow() { g_chaosCmd = 2; }
