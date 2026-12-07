// ======================================================================
// Compare timing (v1.3), ghost replay + trick trainer + auto-reload (v1.4).
// An "attempt" loads a practice save and is timed in game ticks (30 per
// second) until a finish line is reached. Checked on the game thread
// every Control() frame. Every attempt records Lara's path (one sample per
// tick) so it can be shown as a ghost in the next attempts.
//   mode 0: Compare (Route A / Route B)     mode 1: Trick trainer
// ======================================================================
#include <unordered_map>
#include <mutex>
static bool PracticeBusy();
static void SampleLaraPose(uintptr_t lara);
static CompareCfg g_cmp, g_trn;
static TrainerCfg g_trnOpt;
static AutoReloadCfg g_autoReload;
static GhostCfg g_ghost;
static volatile bool g_cmpPending = false, g_cmpRunning = false;
static volatile int g_cmpPendingMode = 0;
static int g_cmpMode = 0;
static uint32_t g_cmpStartIgt = 0, g_cmpNowIgt = 0;
static int g_cmpLevel = -1, g_cmpBaseKills = 0, g_cmpBasePickups = 0, g_cmpBaseSecrets = 0, g_cmpRunRoute = 0, g_cmpPrevHp = -1;
static std::vector<CompareRun> g_cmpRuns;
static std::vector<TrainResult> g_trnRuns;
static std::shared_ptr<std::vector<GhostFrame>> g_cmpPath;        // path of the running attempt
static std::shared_ptr<std::vector<GhostFrame>> g_ghostRef;       // path the ghost replays
static double g_restartAt = 0;                                    // render thread: restart / reload at this time
static int g_restartKind = 0;                                     // 1 compare, 2 trainer, 3 last save
static int g_hpPrev = -1;                                         // auto-reload: Lara's health last frame
std::vector<uint8_t> g_lastBlob; std::string g_lastName;

static int CountBits16(uint16_t m) { int n = 0; for (int i = 0; i < 16; ++i) n += (m >> i) & 1; return n; }
struct CmpStats { uint32_t igt = 0, kills = 0; int pickups = 0, secrets = 0; };
#ifdef TR456
// TR4/5 have no pickup counter: count each frame where Lara's inventory (weapons, ammo,
// medipacks, flares, puzzle items, keys) grows.
static int g_pk456 = 0; static long g_invSum456 = -1;
static long InvSum456() {
    uintptr_t li = GB() + G().laraInfo; long s = 0;
    for (int i = 0; i < G().numInv; ++i) {
        const InvField& f = G().inv[i];
        if (f.kind == 0) { int8_t v = 0; SafeRead(li + f.off, v); s += v ? 1 : 0; }
        else { int16_t v = 0; SafeRead(li + f.off, v); if (v > 0) s += v; }
    }
    for (int i = 0; i < 14; ++i) { uint8_t v = 0; SafeRead(li + 0x172 + i, v); s += v; }
    uint16_t k = 0; SafeRead(li + 0x180, k); s += CountBits16(k);
    return s;
}
#endif
#ifdef TR456
static int g_pk6 = 0; static long g_invSum6 = -1;
static int g_tr6SpotR = 300;   // "Reach a spot" radius (game units)
#endif
static CmpStats CmpRead() {
    CmpStats c;
#ifdef TR456
    if (IsTR6()) {   // 60/s frame counter -> 30/s ticks; pickups = frames where the inventory grows
        uint32_t fr = 0; SafeRead(GB() + G().tr6Timer, fr); c.igt = fr / 2;
        long s = 0; for (auto& it : Tr6Inventory()) s += it.count > 0 ? it.count : 0;
        if (g_invSum6 >= 0 && s > g_invSum6) ++g_pk6; g_invSum6 = s;
        c.pickups = g_pk6; return c;
    }
    {
        uintptr_t st = GB() + G().stats; uint16_t kills = 0; uint8_t sec = 0;
        // the level timer (statistics time) only runs on real game frames; GameTimer is also bumped
        // by other loops (e.g. fly-by cameras), which made the ghost freeze and then jump ahead
        uint32_t lt = 0; SafeRead(GB() + G().levelTimer, lt);
        if (lt) c.igt = lt; else SafeRead(GB() + G().gameTimer, c.igt);
        SafeRead(st + 0x14, kills); SafeRead(st + 0x16, sec);
        c.kills = kills; c.secrets = sec;
        long s = InvSum456(); if (g_invSum456 >= 0 && s > g_invSum456) ++g_pk456; g_invSum456 = s;
        c.pickups = g_pk456; return c;
    }
#endif
    uintptr_t st = GB() + G().stats; uint16_t sec = 0; uint8_t pk = 0;
    SafeRead(st, c.igt); SafeRead(st + 0xC, c.kills); SafeRead(st + 0x14, sec); SafeRead(st + 0x16, pk);
    c.secrets = CountBits16(sec); c.pickups = pk; return c;
}
static const char* kCmpGoal[] = {"Reach a room", "Reach a spot", "Start an animation", "Pick up an item", "Kill an enemy", "Find a secret", "Kill this enemy", "Pick up this item"};
// TR6 has no rooms or animation numbers: goal 0 is "Enter a trigger" (cfg.room = trigger number),
// goal 1 "Reach a spot" (cfg.sx / sz / anim hold the x / y / z float bits); 2, 4, 5 aren't offered.
static CompareCfg& ModeCfg(int m) { return m ? g_trn : g_cmp; }

// ---- Lara's model for the ghost ---------------------------------------
// The remaster keeps each item's body-part matrices at ITEM+0x820 (15 x 3x4 ints,
// rotation scaled by 1<<14, offset <<14), relative to the item's position. We record
// Lara's every tick, plus which model each part uses (lara.mesh_ptrs -> mesh index).
static std::unordered_map<uintptr_t, int16_t> g_meshIdx;            // game thread
static uintptr_t g_meshIdxBase = 0; static int g_meshIdxLevel = -1;
// TR4/5: objects are 0xED0 bytes and every mesh has two entries in the mesh pointer array
// (Lara's part j is meshes[mesh_index + 2 * j]); her drawn body-part matrices are floats at ITEM+0x1868.
#ifdef TR456
static const size_t kObjSize = 0xED0; static const int kMeshStep = 2;
#else
static const size_t kObjSize = 0x8F8; static const int kMeshStep = 1;
#endif
static int16_t MeshIndexOf(uintptr_t ptr) {
    uintptr_t base = 0; if (!G().meshes || !SafeRead(GB() + G().meshes, base) || !base) return -1;
    int lv = ReadLevel();
    if (base != g_meshIdxBase || lv != g_meshIdxLevel) {
        g_meshIdx.clear(); g_meshIdxBase = base; g_meshIdxLevel = lv;
        for (int o = 0; o < G().numObj; ++o) {
            uintptr_t ob = GB() + G().objects + (uintptr_t)o * kObjSize; int16_t n = 0, mi = 0;
            if (!SafeRead(ob, n) || !SafeRead(ob + 2, mi) || n <= 0 || n > 64 || mi < 0) continue;
            for (int j = 0; j < n * kMeshStep; ++j) { uintptr_t q = 0; if (SafeRead(base + (uintptr_t)(mi + j) * 8, q) && q) g_meshIdx.emplace(q, (int16_t)(mi + j)); }
        }
    }
    auto it = g_meshIdx.find(ptr); return it == g_meshIdx.end() ? (int16_t)-1 : it->second;
}
// Pose built from the animation itself (anim + frame + the skeleton), the way the game
// poses Lara. Used for TR2 / TR3 frames; independent of what the renderer last drew.
struct GMat { double m[12]; };
static GMat GMul(const GMat& a, const GMat& b) {
    GMat r; for (int i = 0; i < 3; ++i) { for (int j = 0; j < 3; ++j) r.m[i * 4 + j] = a.m[i * 4] * b.m[j] + a.m[i * 4 + 1] * b.m[4 + j] + a.m[i * 4 + 2] * b.m[8 + j];
        r.m[i * 4 + 3] = a.m[i * 4] * b.m[3] + a.m[i * 4 + 1] * b.m[7] + a.m[i * 4 + 2] * b.m[11] + a.m[i * 4 + 3]; } return r; }
static GMat GRot(int ax, double ang) {
    GMat r{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}}; double c = cos(ang), s = sin(ang);
    if (ax == 0) { r.m[5] = c; r.m[6] = -s; r.m[9] = s; r.m[10] = c; }
    else if (ax == 1) { r.m[0] = c; r.m[2] = s; r.m[8] = -s; r.m[10] = c; }
    else { r.m[0] = c; r.m[1] = -s; r.m[4] = s; r.m[5] = c; }
    return r; }
static GMat GTr(double x, double y, double z) { GMat r{{1, 0, 0, x, 0, 1, 0, y, 0, 0, 1, z}}; return r; }
static GMat GYXZ(int16_t y, int16_t x, int16_t z) { const double K = 6.283185307179586 / 65536;
    return GMul(GMul(GRot(1, y * K), GRot(0, x * K)), GRot(2, z * K)); }
// matrices of the 15 parts for one key frame (relative to the item position, item rotation included)
static bool KeyPose(uintptr_t frame, int words, uintptr_t bones, int16_t ry, int16_t rx, int16_t rz, GMat* out) {
    if (words < 12 || words > 200) return false;
    int16_t w[200]; if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)frame, w, words * 2, nullptr)) return false;
    int32_t b[14 * 4]; if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)bones, b, sizeof b, nullptr)) return false;
    int rp = 9; const double K = 6.283185307179586 / 1024;
    auto next = [&](GMat& r) {
        if (rp >= words) return false;
        uint16_t a = (uint16_t)w[rp]; int mode = a >> 14;
        if (mode == 0) { if (rp + 1 >= words) return false; uint16_t c = (uint16_t)w[rp + 1]; rp += 2;
            int x = (a & 0x3ff0) >> 4, y = ((a & 0xf) << 6) | (c >> 10), z = c & 0x3ff;
            r = GMul(GMul(GRot(1, y * K), GRot(0, x * K)), GRot(2, z * K)); }
        else { rp += 1; r = GRot(mode == 1 ? 0 : mode == 2 ? 1 : 2, (a & 0x3ff) * K); }
        return true; };
    GMat cur = GMul(GYXZ(ry, rx, rz), GTr(w[6], w[7], w[8])), r;
    if (!next(r)) return false;
    cur = GMul(cur, r); out[0] = cur;
    GMat stack[16]; int sp = 0;
    for (int i = 1; i < 15; ++i) {
        int fl = b[(i - 1) * 4];
        if (fl & 1) { if (sp > 0) cur = stack[--sp]; }
        if (fl & 2) { if (sp < 16) stack[sp++] = cur; }
        if (abs(b[(i - 1) * 4 + 1]) > 2000 || abs(b[(i - 1) * 4 + 2]) > 2000 || abs(b[(i - 1) * 4 + 3]) > 2000) return false;
        cur = GMul(cur, GTr(b[(i - 1) * 4 + 1], b[(i - 1) * 4 + 2], b[(i - 1) * 4 + 3]));
        if (!next(r)) return false;
        cur = GMul(cur, r); out[i] = cur;
    }
    return true;
}
static int g_poseFail = 0, g_poseAnim = 0, g_poseMem = 0;
static int g_cmpCalls = 0, g_cmpMaxGap = 0, g_cmpGapRoom = -1, g_cmpGapLogs = 0; static uint32_t g_cmpPrevGT = 0;           // diagnostics for the log
static bool AnimPose(uintptr_t lara, GhostPose& p) {
    if (g_gameIdx == 0 || !G().anims || !G().bones) return false;      // TR1 frames use another layout
    uintptr_t A = 0, B = 0; if (!SafeRead(GB() + G().anims, A) || !A || !SafeRead(GB() + G().bones, B) || !B) return false;
    int16_t anim = 0, frm = 0, rx = 0, ry = 0, rz = 0, objN = 0; int32_t boneIdx = 0;
    SafeRead(lara + 0x18, anim); SafeRead(lara + 0x1A, frm); SafeRead(lara + 0x64, rx); SafeRead(lara + 0x66, ry); SafeRead(lara + 0x68, rz);
    uintptr_t ob = GB() + G().objects;                                   // Lara is object 0
    if (!SafeRead(ob, objN) || objN != 15 || !SafeRead(ob + 4, boneIdx) || boneIdx < 0) return false;
    if (anim < 0 || anim > 5000) return false;
    uintptr_t an = A + (uintptr_t)anim * 0x28, fp = 0; uint8_t rate = 0; int8_t size = 0; int16_t fbase = 0, fend = 0;
    if (!SafeRead(an, fp) || !fp || !SafeRead(an + 8, rate) || !SafeRead(an + 9, size) || !SafeRead(an + 0x14, fbase) || !SafeRead(an + 0x16, fend)) return false;
    if (rate == 0 || size <= 0) return false;
    int rel = frm - fbase; if (rel < 0) rel = 0;
    int idx = rel / rate, frac = rel % rate, r = rate;
    if (frac && (idx + 1) * rate > fend - fbase) r = std::max(1, (fend - fbase) - idx * rate);
    uintptr_t f1 = fp + (uintptr_t)idx * size * 2, f2 = f1 + (uintptr_t)size * 2;
    GMat m1[15], m2[15];
    uintptr_t bones = B + (uintptr_t)boneIdx * 4;
    if (!KeyPose(f1, size, bones, ry, rx, rz, m1)) return false;
    double t = 0;
    if (frac && frac < r && KeyPose(f2, size, bones, ry, rx, rz, m2)) t = (double)frac / r;
    for (int i = 0; i < 15; ++i)
        for (int k = 0; k < 12; ++k) {
            double v = m1[i].m[k] * (1 - t) + (t > 0 ? m2[i].m[k] * t : 0);
            p.m[i * 12 + k] = (int16_t)lround((k & 3) == 3 ? std::clamp(v, -30000.0, 30000.0) : std::clamp(v * 16384, -32767.0, 32767.0));
        }
    return true;
}
static std::shared_ptr<const GhostPose> ReadPose(uintptr_t lara, const std::shared_ptr<const GhostPose>& prev) {
    if (!G().laraMeshPtrs) return nullptr;
    auto p = std::make_shared<GhostPose>();
    bool fromAnim = AnimPose(lara, *p);
#ifdef TR456
    if (!fromAnim) {   // float 3x4 matrices; the translation may be relative to Lara or absolute
        float fm[15 * 12]; int ip[3];
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(lara + 0x1868), fm, sizeof fm, nullptr) ||
            !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(lara + Off::X), ip, sizeof ip, nullptr)) { ++g_poseFail; return prev; }
        float d0 = 0, d1 = 0;
        for (int r = 0; r < 3; ++r) { d0 += fm[r * 4 + 3] * fm[r * 4 + 3]; float d = fm[r * 4 + 3] - ip[r]; d1 += d * d; }
        bool absolute = d1 < d0;
        static int logged = 0;
        if (logged < 3) { ++logged;
            Log("  ghost pose: hips row %.3f %.3f %.3f %.1f | %.3f %.3f %.3f %.1f | %.3f %.3f %.3f %.1f, Lara at %d %d %d -> %s",
                fm[0], fm[1], fm[2], fm[3], fm[4], fm[5], fm[6], fm[7], fm[8], fm[9], fm[10], fm[11], ip[0], ip[1], ip[2], absolute ? "absolute" : "relative"); }
        for (int i = 0; i < 15; ++i) {
            const float* a = fm + i * 12;
            for (int r = 0; r < 3; ++r) {
                double n2 = 0; for (int c = 0; c < 3; ++c) n2 += (double)a[r * 4 + c] * a[r * 4 + c];
                if (!(n2 > 0.7 && n2 < 1.3)) { ++g_poseFail; return prev; }
                for (int c = 0; c < 3; ++c) p->m[i * 12 + r * 4 + c] = (int16_t)lround(std::clamp(a[r * 4 + c] * 16384.0, -32767.0, 32767.0));
                double t = a[r * 4 + 3] - (absolute ? ip[r] : 0);
                if (!(t > -6000 && t < 6000)) { ++g_poseFail; return prev; }
                p->m[i * 12 + r * 4 + 3] = (int16_t)lround(t);
            }
        }
        fromAnim = false; ++g_poseMem;
        for (int i = 0; i < 15; ++i) {
            uintptr_t mp = 0; SafeRead(GB() + G().laraMeshPtrs + (uintptr_t)i * 8, mp);
            p->mesh[i] = mp ? MeshIndexOf(mp) : (int16_t)-1;
            int16_t mi = 0;
            if (p->mesh[i] < 0 && SafeRead(GB() + G().objects + 2, mi) && mi >= 0) p->mesh[i] = (int16_t)(mi + i * kMeshStep);
        }
        if (prev && prev->m == p->m && prev->mesh == p->mesh) return prev;
        return p;
    }
#endif
    int32_t m[15 * 12];
    if (!fromAnim && !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(lara + 0x820), m, sizeof m, nullptr)) { ++g_poseFail; return prev; }
    for (int i = 0; i < 15 && !fromAnim; ++i) {
        const int32_t* a = m + i * 12;
        for (int r = 0; r < 3; ++r) {
            double n2 = 0; for (int c = 0; c < 3; ++c) n2 += (double)a[r * 4 + c] * a[r * 4 + c];
            if (n2 < 14000.0 * 14000.0 || n2 > 18800.0 * 18800.0) { ++g_poseFail; return prev; }   // not a rotation: keep the last pose
            for (int c = 0; c < 3; ++c) p->m[i * 12 + r * 4 + c] = (int16_t)std::clamp(a[r * 4 + c], -32767, 32767);
            int t = a[r * 4 + 3] >> 14; if (t < -6000 || t > 6000) { ++g_poseFail; return prev; }
            p->m[i * 12 + r * 4 + 3] = (int16_t)t;
        }
    }
    if (fromAnim) ++g_poseAnim; else ++g_poseMem;
    for (int i = 0; i < 15; ++i) {
        uintptr_t mp = 0; SafeRead(GB() + G().laraMeshPtrs + (uintptr_t)i * 8, mp);
        p->mesh[i] = mp ? MeshIndexOf(mp) : (int16_t)-1;
        int16_t mi = 0;                                                   // unknown model: Lara's default part
        if (p->mesh[i] < 0 && SafeRead(GB() + G().objects + 2, mi) && mi >= 0) p->mesh[i] = (int16_t)(mi + i);
    }
    if (prev && prev->m == p->m && prev->mesh == p->mesh) return prev;
    return p;
}
// Model data, parsed once per level (render thread).
static std::unordered_map<int, std::shared_ptr<GhostMesh>> g_meshCache;
static uintptr_t g_meshCacheBase = 0; static int g_meshCacheLevel = -1;
#include "ghostmesh.inc"
static const GhostMesh* GhostMeshGet(int idx) {
    if (idx < 0 || !GameReady() || !G().meshes) return nullptr;
    uintptr_t base = 0; if (!SafeRead(GB() + G().meshes, base) || !base) return nullptr;
    int lv = ReadLevel();
    if (base != g_meshCacheBase || lv != g_meshCacheLevel) { g_meshCache.clear(); g_meshCacheBase = base; g_meshCacheLevel = lv; }
    auto it = g_meshCache.find(idx);
    if (it == g_meshCache.end()) {
        uintptr_t mp = 0; std::shared_ptr<GhostMesh> g;
        if (SafeRead(base + (uintptr_t)idx * 8, mp) && mp) g = ParseMesh(mp);
        if (g) Log("  ghost model part %d: %d points, %d triangles", idx, (int)g->v.size(), (int)g->tri.size());
        else Log("  ghost model part %d: could not be read", idx);
        it = g_meshCache.emplace(idx, g).first;
    }
    return it->second.get();
}

static void PickGhost() {
    g_ghostRef.reset();
    const CompareRun* best = nullptr;
    for (auto& r : g_cmpRuns) {
        if (!r.path || r.path->size() < 2) continue;
        bool want = g_ghost.source == 3 ? true : g_ghost.source == 2 ? true : r.route == g_ghost.source;
        if (!want) continue;
        if (g_ghost.source == 3) best = &r;                              // last attempt
        else if (!best || r.ticks < best->ticks) best = &r;             // best of A / B / both
    }
    if (best) g_ghostRef = best->path;
}
static void ScheduleRestart(int kind, int delayMs) { g_restartKind = kind; g_restartAt = Now() + delayMs / 1000.0; }

// First frame of a loaded practice save (called from the Control() hook).
static void SetupOnLoaded(); static void SpeedrunOnLoaded();
static void CompareOnLoaded() {
    g_hpPrev = -1; SetupOnLoaded(); SpeedrunOnLoaded();
    if (!g_cmpPending) { if (g_cmpRunning) { g_cmpRunning = false; (g_cmpMode == 0 ? StatusCmp : Status)("Attempt cancelled (another save was loaded)."); } return; }
    g_cmpPending = false; g_cmpMode = g_cmpPendingMode;
#ifdef TR456
    g_invSum6 = -1; g_pk6 = 0;
#endif
    CmpStats c = CmpRead();
    g_cmpStartIgt = c.igt; g_cmpNowIgt = c.igt; g_cmpLevel = ReadLevel(); g_cmpPrevHp = -1;
    g_cmpBaseKills = (int)c.kills; g_cmpBasePickups = c.pickups; g_cmpBaseSecrets = c.secrets;
    g_cmpRunRoute = g_cmp.route; g_cmpRunning = true; g_poseFail = g_poseAnim = g_poseMem = 0; g_cmpCalls = g_cmpMaxGap = 0; g_cmpGapRoom = -1;
    g_cmpPath = std::make_shared<std::vector<GhostFrame>>();
    if (g_cmpMode == 0) { PickGhost(); StatusCmp(std::string("Compare: Route ") + (g_cmpRunRoute ? "B" : "A") + " \xE2\x80\x94 go!"); }
    else { g_ghostRef.reset(); StatusCmp("Trainer: go!"); }
}
static void FinishTrainer(bool ok, uint32_t ticks, const char* why) {
    g_cmpRunning = false;
    g_trnRuns.push_back({ok, ticks});
    int n = (int)g_trnRuns.size(), s = 0; for (auto& r : g_trnRuns) s += r.ok;
    char b[200]; snprintf(b, sizeof b, "Trainer: %s%s \xC2\xB7 %d/%d (%d%%)%s", ok ? "success" : "fail", why, s, n, n ? s * 100 / n : 0,
                          g_trnOpt.autoRestart ? "" : " \xC2\xB7 load key for the next attempt");
    StatusCmp(b);
    if (g_trnOpt.autoRestart) ScheduleRestart(2, g_trnOpt.delayMs);
}
static void CompareFinish(uint32_t t) {
    if (t == 0) {   // already over the finish line at the start: not a real attempt
        g_cmpRunning = false;
        (g_cmpMode == 0 ? StatusCmp : Status)("Lara is already past the finish line in the start save: set the finish further on.");
        return;
    }
    if (g_cmpMode == 1) { FinishTrainer(true, t, ""); return; }
    g_cmpRunning = false;
    CompareRun r; r.route = g_cmpRunRoute; r.ticks = t; r.path = g_cmpPath;
    {   // ghost diagnostics
        int withPose = 0, meshOk = 0; std::string ids;
        if (g_cmpPath) for (auto& f : *g_cmpPath) if (f.pose) ++withPose;
        if (g_cmpPath && !g_cmpPath->empty() && g_cmpPath->back().pose)
            for (int i = 0; i < 15; ++i) { int id = g_cmpPath->back().pose->mesh[i]; if (id >= 0) ++meshOk; ids += std::to_string(id) + " "; }
        Log("  ghost: %d/%d ticks posed (anim %d, memory %d, failed %d), body parts found %d/15: %s",
            withPose, g_cmpPath ? (int)g_cmpPath->size() : 0, g_poseAnim, g_poseMem, g_poseFail, meshOk, ids.c_str());
        Log("  ghost: %d samples taken, biggest clock jump %d ticks (room %d)", g_cmpCalls, g_cmpMaxGap, g_cmpGapRoom);
    }
    g_cmpRuns.push_back(r);
    uint32_t best[2] = {UINT32_MAX, UINT32_MAX};
    for (auto& q : g_cmpRuns) best[q.route] = std::min(best[q.route], q.ticks);
    char b[160];
    snprintf(b, sizeof b, "Compare: Route %s %.2fs (%u frames)%s", r.route ? "B" : "A", r.ticks / 30.0, r.ticks,
             r.ticks == best[r.route] ? " \xE2\x80\x94 new best" : "");
    StatusCmp(b);
    FILE* f = fopen((g_modDir + "compare_log.csv").c_str(), "a");
    if (f) {
        SYSTEMTIME st; GetLocalTime(&st);
        fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d,%s,%s,%s,%c,%u,%.2f\n", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                G().shortName, g_cmp.saveName.c_str(), kCmpGoal[g_cmp.goal], r.route ? 'B' : 'A', r.ticks, r.ticks / 30.0);
        fclose(f);
    }
}

static void CompareFrame() {
    uintptr_t lara = 0; if (!SafeRead(GB() + G().laraItem, lara) || !lara) return;
    int16_t hp = *(int16_t*)(lara + 0x26);
    // ---- auto-reload on fail (outside trainer attempts, which handle their own fails)
    bool trainerRun = g_cmpRunning && g_cmpMode == 1;
    if (g_autoReload.on && !trainerRun && !g_loadArmed && !g_wantLoad && g_restartAt == 0 && g_hpPrev > 0 && !g_lastBlob.empty()) {
        bool died = hp <= 0, hurt = g_autoReload.onDamage && hp < g_hpPrev;
        if (died || hurt) { ScheduleRestart(g_cmp.on && !g_cmp.saveName.empty() ? 1 : 3, g_autoReload.delayMs);
                            (g_cmp.on && !g_cmp.saveName.empty() ? StatusCmp : Status)(died ? "Lara died: reloading..." : "Lara got hurt: reloading..."); }
    }
    g_hpPrev = hp;
    if (g_ghost.calibrate) SampleLaraPose(lara);
    if (!g_cmpRunning) return;
    CompareCfg& cfg = ModeCfg(g_cmpMode);
    CmpStats c = CmpRead(); g_cmpNowIgt = c.igt;
    uint32_t t = c.igt >= g_cmpStartIgt ? c.igt - g_cmpStartIgt : 0;
    int16_t room = *(int16_t*)(lara + 0x1C), anim = *(int16_t*)(lara + 0x18);
    int x = *(int*)(lara + Off::X), y = *(int*)(lara + Off::Y), z = *(int*)(lara + Off::Z);
    // record the path, one sample per game tick
    if (g_cmpPath && t < 30 * 60 * 20) {
        GhostFrame f{x, y, z, *(int16_t*)(lara + Off::RotY), anim, ReadPose(lara, g_cmpPath->empty() ? nullptr : g_cmpPath->back().pose)};
        ++g_cmpCalls;
        uint32_t gt = 0; SafeRead(GB() + G().gameTimer, gt);
        if (g_cmpPath->empty()) { g_cmpPath->push_back(f); g_cmpPrevGT = gt; }
        size_t last = g_cmpPath->size() - 1;
        if (t > last) {
            // the clock moved more than one tick since the last sample: fill the gap by sliding
            // between the two samples instead of repeating the old one (that froze the ghost)
            GhostFrame a = g_cmpPath->back(); int gap = (int)(t - last);
            if (gap > g_cmpMaxGap) { g_cmpMaxGap = gap; g_cmpGapRoom = room; }
            if (gap > 3 && g_cmpGapLogs < 12) { ++g_cmpGapLogs;
                Log("  Compare: clock jumped %d ticks at once in room %d (game timer +%d)", gap, room, (int)(gt - g_cmpPrevGT)); }
            for (int k = 1; k < gap; ++k) {
                GhostFrame m = k * 2 < gap ? a : f;
                m.x = a.x + (int)((int64_t)(f.x - a.x) * k / gap);
                m.y = a.y + (int)((int64_t)(f.y - a.y) * k / gap);
                m.z = a.z + (int)((int64_t)(f.z - a.z) * k / gap);
                m.roty = (int16_t)(a.roty + (int16_t)(f.roty - a.roty) * k / gap);
                g_cmpPath->push_back(m);
            }
            g_cmpPath->push_back(f);
        }
        g_cmpPrevGT = gt;
    }
    if (ReadLevel() != g_cmpLevel) { g_cmpRunning = false; (g_cmpMode == 0 ? StatusCmp : Status)("Attempt stopped (level changed)."); return; }
    if (hp <= 0) {
        if (g_cmpMode == 1) FinishTrainer(false, t, " (died)");
        else { g_cmpRunning = false; StatusCmp("Compare: Lara died, attempt not counted.");
               if (g_autoReload.on) ScheduleRestart(1, g_autoReload.delayMs); }
        return;
    }
    if (g_cmpMode == 1) {
        if (g_trnOpt.failOnDamage && g_cmpPrevHp > 0 && hp < g_cmpPrevHp) { FinishTrainer(false, t, " (hurt)"); return; }
        if (g_trnOpt.timeLimit > 0 && t > (uint32_t)g_trnOpt.timeLimit * 30) { FinishTrainer(false, t, " (too slow)"); return; }
    }
    g_cmpPrevHp = hp;
    bool done = false;
    switch (cfg.goal) {
    case 0: done = room == cfg.room; break;
    case 1: done = (x >> 10) == cfg.sx && (z >> 10) == cfg.sz &&
                   (cfg.sy != kNoY ? abs(y - cfg.sy) < 640 : room == cfg.room); break;   // a tile picked in the free camera: by height, not room
    case 2: done = anim == cfg.anim; break;
    case 3: done = c.pickups > g_cmpBasePickups; break;
    case 4: done = (int)c.kills > g_cmpBaseKills; break;
    case 5: done = c.secrets > g_cmpBaseSecrets; break;
    case 6: case 7: {   // one enemy / item picked in the free camera (item index in room, object id in anim)
        uint8_t* it = CxItem(cfg.room); int16_t obj = -1, ihp = 1, irm = 0; uint16_t fl = 0;
        if (!it || !SafeRead((uintptr_t)it + 0x10, obj) || obj != cfg.anim) break;
        SafeRead((uintptr_t)it + 0x26, ihp); SafeRead((uintptr_t)it + 0x1C, irm); SafeRead((uintptr_t)it + 0x1E4, fl);
        done = cfg.goal == 6 ? ihp <= 0 : (((fl >> 1) & 3) == 3 || irm == 255 || irm < 0);
        break; }
    }
    if (!done) return;
    CompareFinish(t);
}

#ifdef TR456
// TR6 version, called from the TR6 per-frame hook.
static void CompareFrame6() {
    float hpf = 0; if (!Tr6InGame() || !Tr6GetHp(hpf)) return;
    int hp = (int)(hpf * 10 + 0.5f);
    bool trainerRun = g_cmpRunning && g_cmpMode == 1;
    if (g_autoReload.on && !trainerRun && !g_loadArmed && !g_wantLoad && g_restartAt == 0 && g_hpPrev > 0 && !g_lastBlob.empty()) {
        bool died = hp <= 0, hurt = g_autoReload.onDamage && hp < g_hpPrev;
        if (died || hurt) { ScheduleRestart(g_cmp.on && !g_cmp.saveName.empty() ? 1 : 3, g_autoReload.delayMs);
                            (g_cmp.on && !g_cmp.saveName.empty() ? StatusCmp : Status)(died ? "Lara died: reloading..." : "Lara got hurt: reloading..."); }
    }
    g_hpPrev = hp;
    if (!g_cmpRunning) return;
    CompareCfg& cfg = ModeCfg(g_cmpMode);
    CmpStats c = CmpRead(); g_cmpNowIgt = c.igt;
    uint32_t t = c.igt >= g_cmpStartIgt ? c.igt - g_cmpStartIgt : 0;
    if (ReadLevel() != g_cmpLevel) { g_cmpRunning = false; (g_cmpMode == 0 ? StatusCmp : Status)("Attempt stopped (level changed)."); return; }
    if (hp <= 0) {
        if (g_cmpMode == 1) FinishTrainer(false, t, " (died)");
        else { g_cmpRunning = false; StatusCmp("Compare: Lara died, attempt not counted.");
               if (g_autoReload.on) ScheduleRestart(1, g_autoReload.delayMs); }
        return;
    }
    if (g_cmpMode == 1) {
        if (g_trnOpt.failOnDamage && g_cmpPrevHp > 0 && hp < g_cmpPrevHp) { FinishTrainer(false, t, " (hurt)"); return; }
        if (g_trnOpt.timeLimit > 0 && t > (uint32_t)g_trnOpt.timeLimit * 30) { FinishTrainer(false, t, " (too slow)"); return; }
    }
    g_cmpPrevHp = hp;
    bool done = false;
    switch (cfg.goal) {
    case 0: done = Tr6LaraInTrigger(cfg.room); break;
    case 1: {
        uintptr_t pl = Tr6Player(); float x = 0, y = 0, z = 0, gx, gy, gz;
        memcpy(&gx, &cfg.sx, 4); memcpy(&gy, &cfg.sz, 4); memcpy(&gz, &cfg.anim, 4);
        if (pl && SafeRead(pl + 0x40, x) && SafeRead(pl + 0x44, y) && SafeRead(pl + 0x48, z))
            { float r = (float)g_tr6SpotR; done = (x - gx) * (x - gx) + (y - gy) * (y - gy) < r * r && fabsf(z - gz) < std::max(250.0f, r); }
        break; }
    case 3: done = c.pickups > g_cmpBasePickups; break;
    }
    if (done) CompareFinish(t);
}
#endif

// ---- UI side
static CompareInfo CompareState() {
    CompareInfo c; c.running = g_cmpRunning; c.pending = g_cmpPending; c.mode = g_cmpMode;
    c.elapsed = g_cmpRunning && g_cmpNowIgt >= g_cmpStartIgt ? g_cmpNowIgt - g_cmpStartIgt : 0;
    c.runRoute = g_cmpRunRoute; c.restartIn = g_restartAt > 0 ? (float)std::max(0.0, g_restartAt - Now()) : -1;
    return c;
}
static std::vector<CompareRun>& CompareRuns() { return g_cmpRuns; }
static std::vector<TrainResult>& TrainerRuns() { return g_trnRuns; }
static const char* CompareGoalName(int g) {
#ifdef TR456
    if (IsTR6() && g == 0) return "Enter a trigger";
#endif
    return g >= 0 && g < 8 ? kCmpGoal[g] : "?";
}
// Remember where Lara is now as the finish line (room / spot / animation).
static bool CompareCapture(CompareCfg& cfg) {
    if (!GameReady()) return false;
#ifdef TR456
    if (IsTR6()) {
        uintptr_t pl = Tr6Player(); float p[3];
        if (!pl || !Tr6InGame() || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(pl + 0x40), p, 12, nullptr)) return false;
        if (cfg.goal == 0) {
            int idx = Tr6TriggerUnderLara();
            if (idx < 0) { Status("Lara isn't standing in a trigger. Turn on the trigger map to see them."); return false; }
            cfg.room = idx; cfg.captured = true; return true;
        }
        memcpy(&cfg.sx, &p[0], 4); memcpy(&cfg.sz, &p[1], 4); memcpy(&cfg.anim, &p[2], 4); cfg.room = 0; cfg.captured = true;
        return true;
    }
#endif
    uintptr_t lara = 0; if (!SafeRead(GB() + G().laraItem, lara) || !lara) return false;
    int16_t room = 0, anim = 0; int x = 0, z = 0;
    SafeRead(lara + 0x1C, room); SafeRead(lara + 0x18, anim); SafeRead(lara + Off::X, x); SafeRead(lara + Off::Z, z);
    cfg.room = room; cfg.anim = anim; cfg.sx = x >> 10; cfg.sz = z >> 10; cfg.sy = kNoY; cfg.captured = true;
    return true;
}
static void AttemptStart(int mode) {
    if (PracticeBusy()) return;
    CompareCfg& cfg = ModeCfg(mode);
    std::string path = cfg.savePath;
    if (path.empty() || GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
        { path.clear(); for (auto& p : g_practice) if (p.name == cfg.saveName) path = p.path; }
    if (path.empty()) { Status("Pick a start save first."); return; }
    std::vector<uint8_t> b;
    if (!ReadBlobFile(path, b)) { Status("Could not read the start save."); return; }
    g_cmpRunning = false; g_cmpPending = true; g_cmpPendingMode = mode; g_restartAt = 0;
    StartLoad(b, cfg.saveName);
}
static void CompareStart() { AttemptStart(0); }
static void TrainerStart() { AttemptStart(1); }
static void CompareClear() { g_cmpRuns.clear(); g_ghostRef.reset(); }
static void TrainerClear() { g_trnRuns.clear(); }
// Load key while practicing a trick: start the attempt over. It counts as a fail only after 3 seconds.
static void TrainerRestart() {
    if (PracticeBusy()) return;
    if (g_cmpRunning && g_cmpMode == 1) {
        uint32_t t = g_cmpNowIgt >= g_cmpStartIgt ? g_cmpNowIgt - g_cmpStartIgt : 0;
        if (t >= 90) FinishTrainer(false, t, " (restarted)");
        else g_cmpRunning = false;
    }
    AttemptStart(1);
}
static void TrainerStop() { g_cmpRunning = false; g_cmpPending = false; g_restartAt = 0; }
// Load key during a Compare attempt: stop it without counting it.
static void CompareStop() { g_cmpRunning = false; g_restartAt = 0; StatusCmp("Compare: attempt stopped, not counted."); }
// ENTER while comparing: leave the comparison (results stay in the Results card).
static void CompareLeave() {
    if (g_cmpMode == 0) { g_cmpRunning = false; if (g_cmpPendingMode == 0) g_cmpPending = false; }
    g_restartAt = 0; g_cmp.on = false;
    StatusCmp("Left the comparison. Results stay on the Compare page; turn \"Compare keys in game\" back on to continue.");
}
static bool CompareLoading() { return g_cmpPending && g_cmpPendingMode == 0; }
static bool CompareOn() { return g_cmp.on; }
// Swap key: switch route and restart from the start save right away.
static void SwapCompareRoute() {
    g_cmp.route ^= 1;
    StatusCmp(std::string("Compare: Route ") + (g_cmp.route ? "B" : "A") + ".");
    AttemptStart(0);
}
// Render thread, every frame: scheduled restarts / reloads.
static void TickAutoReload() {
    if (g_restartAt <= 0 || Now() < g_restartAt || PracticeBusy()) return;
    int k = g_restartKind; g_restartAt = 0;
    if (k == 1) AttemptStart(0);
    else if (k == 2) AttemptStart(1);
    else if (k == 3 && !g_lastBlob.empty()) StartLoad(g_lastBlob, g_lastName);
}

// ---- ghost for the 3D overlay: Lara of the reference attempt at the current time
static bool GhostNow(GhostView& v) {
    if (!g_ghost.on || !g_cmpRunning || g_cmpMode != 0) return false;
    auto ref = g_ghostRef; if (!ref || ref->empty()) return false;
    uint32_t t = g_cmpNowIgt >= g_cmpStartIgt ? g_cmpNowIgt - g_cmpStartIgt : 0;
    v.done = t >= ref->size();
    const GhostFrame& f = (*ref)[std::min<size_t>(t, ref->size() - 1)];
    v.x = f.x; v.y = f.y; v.z = f.z; v.yaw = (uint16_t)f.roty * 360.0f / 65536.0f; v.pose = f.pose;
    v.trail.clear();
    for (size_t i = t; i < ref->size() && i < t + 90; i += 3) v.trail.push_back({(float)(*ref)[i].x, (float)(*ref)[i].y, (float)(*ref)[i].z});
    return true;
}
// Camera for projecting the ghost: position and look-at target (world units).
static bool CameraVectors(float* pos, float* tgt) {
    uintptr_t c = GB() + G().camera; int p[3], t[3];
    if (!GameReady() || !G().camera || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)c, p, 12, nullptr) ||
        !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(c + 0x10), t, 12, nullptr)) return false;
    for (int i = 0; i < 3; ++i) { pos[i] = (float)p[i]; tgt[i] = (float)t[i]; }
    return true;
}
// Lara as she is right now (used to line the ghost up with her while calibrating).
static std::shared_ptr<const GhostPose> g_laraPoseNow;            // written on the game thread
static std::mutex g_laraPoseMx;
static void SampleLaraPose(uintptr_t lara) {
    auto p = ReadPose(lara, nullptr);
    std::lock_guard<std::mutex> lk(g_laraPoseMx); g_laraPoseNow = p;
}
static std::shared_ptr<const GhostPose> LaraPoseNow() { std::lock_guard<std::mutex> lk(g_laraPoseMx); return g_laraPoseNow; }
static bool LaraWorldPos(float* p) {
    uintptr_t lara = 0; int x = 0, y = 0, z = 0;
    if (!GameReady() || !SafeRead(GB() + G().laraItem, lara) || !lara) return false;
    SafeRead(lara + Off::X, x); SafeRead(lara + Off::Y, y); SafeRead(lara + Off::Z, z);
    p[0] = (float)x; p[1] = (float)y; p[2] = (float)z; return true;
}
static bool CompareRunning() { return g_cmpRunning; }
