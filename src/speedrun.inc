// ======================================================================
// Speedrun (v6.7): run a whole level from its start against saved ghosts.
// Categories: 0 Any% Glitched, 1 Any% Glitchless, 2 Secret% Glitched, 3 Secret% Glitchless
// (the rules are on the runner; the mod times the level and records the ghost).
// A run: the level is started fresh (like the level select), timed with the level's own
// timer from its first frame until the level ends (its "level complete" flag, or the next
// level starting). Lara's path is recorded every tick, like a Compare attempt.
// Ghosts: one file each, <data>\Ghosts\<category>\<Level> - <name> - <time>.tghost
// ======================================================================
static const char* kSrCat[4] = {"Any% Glitched", "Any% Glitchless", "Secret% Glitched", "Secret% Glitchless"};
struct SrGhost {
    std::string name, file; int game = 0, level = 0, cat = 0; uint8_t rgb[3] = {200, 200, 210}; uint32_t ticks = 0; float vis = 1; int ver = 3;   // vis: fades out behind walls
    std::shared_ptr<std::vector<GhostFrame>> path;   // loaded for the race only
};
// game thread <-> render thread
static volatile int g_srState = 0;      // 0 off, 1 waiting for the level to start, 2 running, 3 cleared, 4 stopped
static volatile int g_srLevel = -1, g_srCat = 0, g_srGame = -1;
static volatile uint32_t g_srStartIgt = 0, g_srNowIgt = 0, g_srTicks = 0;
static std::shared_ptr<std::vector<GhostFrame>> g_srPath;     // written by the game thread while running
static std::vector<SrGhost> g_srRace;                         // the ghosts raced (render thread, set before a run)
static std::string g_srStopWhy;
static const uint32_t kSrMaxTicks = 30 * 60 * 20;   // v8.1: a ghost is at most 20 minutes
static volatile bool g_srNeedReload = false; static uint32_t g_srLastIgt = 0;   // waiting for the level to (re)load

static void SpeedrunOnLoaded() {   // a save state was loaded: not a valid run
    if (g_srState == 1 || g_srState == 2) { g_srState = 4; g_srStopWhy = "A save state was loaded"; }
}
// game thread, every Control() frame (TR1-3)
static void SpeedrunFrame() {
    int st = g_srState; if (st != 1 && st != 2) return;
    uintptr_t lara = 0; SafeRead(GB() + G().laraItem, lara);
    int lv = ReadLevel(); CmpStats c = CmpRead();
    if (st == 1) {
        if (g_srNeedReload) {   // the level hasn't been restarted yet (same level, timer still going)
            if (lv != g_srLevel || !lara || c.igt < g_srLastIgt) g_srNeedReload = false;
            g_srLastIgt = c.igt; return;
        }
        if (lv == g_srLevel && lara && c.igt < 90) {
            g_srStartIgt = c.igt; g_srNowIgt = c.igt;
            g_srPath = std::make_shared<std::vector<GhostFrame>>();
            g_srState = 2;
        }
        return;
    }
    uint32_t t = c.igt >= g_srStartIgt ? c.igt - g_srStartIgt : 0;
    if (lv != g_srLevel) {   // the next level began without the flag being seen: the level was cleared
        if (lv == g_srLevel + 1 && g_srPath && !g_srPath->empty()) { g_srTicks = (uint32_t)g_srPath->size() - 1; g_srState = 3; }
        else { g_srState = 4; g_srStopWhy = "The level changed"; }
        return;
    }
    if (!lara) return;
    g_srNowIgt = c.igt;
    if (t >= kSrMaxTicks) { g_srState = 4; g_srStopWhy = "Ghosts stop at the 20-minute limit"; return; }   // v8.1
    auto path = g_srPath;
    if (path && t < 30 * 60 * 60) {   // one sample per tick (gaps filled by sliding), at most an hour
        int x = *(int*)(lara + Off::X), y = *(int*)(lara + Off::Y), z = *(int*)(lara + Off::Z);
        GhostFrame f{x, y, z, *(int16_t*)(lara + Off::RotY), *(int16_t*)(lara + 0x18), ReadPose(lara, path->empty() ? nullptr : path->back().pose)};
        if (path->empty()) path->push_back(f);
        size_t last = path->size() - 1;
        if (t > last) {
            GhostFrame a = path->back(); int gap = (int)(t - last);
            for (int k = 1; k < gap && gap < 300; ++k) {
                GhostFrame m = k * 2 < gap ? a : f;
                m.x = a.x + (int)((int64_t)(f.x - a.x) * k / gap); m.y = a.y + (int)((int64_t)(f.y - a.y) * k / gap);
                m.z = a.z + (int)((int64_t)(f.z - a.z) * k / gap); m.roty = (int16_t)(a.roty + (int16_t)(f.roty - a.roty) * k / gap);
                path->push_back(m);
            }
            path->push_back(f);
        }
    }
    int done = 0; if (G().deadFlag) SafeRead(GB() + G().deadFlag, done);
    if (done) { g_srTicks = t; g_srState = 3; }
}

// ---- files
// v8.2: Ghosts\TRn\<category>\ (ghosts from before are moved there the first time a list is read)
static std::string SrDir(int cat, int game) { std::string d = GameFolder(DataDir() + "Ghosts\\", game); d += kSrCat[cat]; d += "\\"; CreateDirectoryA(d.c_str(), nullptr); return d; }
static bool SrRead(const std::string& file, struct SrGhost& g, bool withPath);
static void SrMoveOldGhosts() {
    static bool done = false; if (done) return; done = true;
    int n = 0;
    for (int c = 0; c < 4; ++c) {
        std::string old = DataDir() + "Ghosts\\" + kSrCat[c] + "\\";
        if (GetFileAttributesA(old.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((old + "*.tghost").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                 SrGhost g; if (!SrRead(old + fd.cFileName, g, false)) continue;
                 std::string st = fd.cFileName; st = st.substr(0, st.size() - 7);
                 std::string to = NewPackPath(SrDir(c, g.game), st, ".tghost");
                 if (MoveFileA((old + fd.cFileName).c_str(), to.c_str())) ++n; } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryA(old.c_str());   // only when it's empty
    }
    if (n) Log("Moved %d ghosts into their game folders", n);
}
static void SrFmt(char* b, size_t n, uint32_t ticks) {   // 1:23.45
    uint32_t cs = ticks * 100 / 30; snprintf(b, n, "%u:%02u.%02u", cs / 6000, cs / 100 % 60, cs % 100);
}
// ---- ghost file v2 (v6.8): every value stored as the change from the frame before (small numbers),
// the pose kept on every 4th frame when the frames between can be blended from it (fast moves are
// kept as they are), and the whole frame list compressed with Windows own LZMS (cabinet.dll). About 10x
// smaller than v1. v1 files are still read.
typedef BOOL(WINAPI* CmpCreate_t)(DWORD, void*, void**); typedef BOOL(WINAPI* CmpClose_t)(void*);
typedef BOOL(WINAPI* CmpRun_t)(void*, const void*, SIZE_T, void*, SIZE_T, SIZE_T*);
struct SrCab { CmpCreate_t cc = nullptr, dc = nullptr; CmpClose_t ccl = nullptr, dcl = nullptr; CmpRun_t c = nullptr, d = nullptr; bool tried = false; };
static SrCab& Cab() {
    static SrCab k;
    if (!k.tried) {
        k.tried = true; HMODULE m = LoadLibraryA("cabinet.dll");
        if (m) {
            k.cc = (CmpCreate_t)GetProcAddress(m, "CreateCompressor"); k.dc = (CmpCreate_t)GetProcAddress(m, "CreateDecompressor");
            k.ccl = (CmpClose_t)GetProcAddress(m, "CloseCompressor"); k.dcl = (CmpClose_t)GetProcAddress(m, "CloseDecompressor");
            k.c = (CmpRun_t)GetProcAddress(m, "Compress"); k.d = (CmpRun_t)GetProcAddress(m, "Decompress");
        }
        if (!(k.cc && k.dc && k.ccl && k.dcl && k.c && k.d)) { k.cc = nullptr; Log("  ghosts: cabinet.dll compression not available, saving uncompressed"); }
    }
    return k;
}
static const DWORD kLzms = 5;   // COMPRESS_ALGORITHM_LZMS
static bool SrCompress(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    SrCab& k = Cab(); if (!k.cc || in.empty()) return false;
    void* h = nullptr; if (!k.cc(kLzms, nullptr, &h)) return false;
    SIZE_T need = 0; k.c(h, in.data(), in.size(), nullptr, 0, &need);
    bool ok = false;
    if (need) { out.resize(need); SIZE_T got = 0; ok = k.c(h, in.data(), in.size(), out.data(), out.size(), &got) != 0; out.resize(got); }
    k.ccl(h); return ok && !out.empty() && out.size() < in.size();
}
static bool SrDecompress(const std::vector<uint8_t>& in, size_t rawSize, std::vector<uint8_t>& out) {
    SrCab& k = Cab(); if (!k.cc) return false;
    void* h = nullptr; if (!k.dc(kLzms, nullptr, &h)) return false;
    out.resize(rawSize); SIZE_T got = 0;
    bool ok = k.d(h, in.data(), in.size(), out.data(), out.size(), &got) && got == rawSize;
    k.dcl(h); return ok;
}
static void SrPutV(std::vector<uint8_t>& b, int32_t v) {   // zigzag varint
    uint32_t u = ((uint32_t)v << 1) ^ (uint32_t)(v >> 31);
    while (u >= 0x80) { b.push_back((uint8_t)(u | 0x80)); u >>= 7; }
    b.push_back((uint8_t)u);
}
static bool SrGetV(const std::vector<uint8_t>& b, size_t& o, int32_t& v) {
    uint32_t u = 0; int sh = 0;
    while (true) { if (o >= b.size() || sh > 28) return false; uint8_t c = b[o++]; u |= (uint32_t)(c & 0x7F) << sh; if (!(c & 0x80)) break; sh += 7; }
    v = (int32_t)(u >> 1) ^ -(int32_t)(u & 1); return true;
}
// Bone rotation <-> quaternion. A pose matrix (14-bit fixed point) is first made a clean rotation
// (the game's in-between frames are slightly squashed), then turned into x, y, z of a unit
// quaternion with w >= 0, kept at 11 bits each (about 0.1 degree).
static void SrMatToQ(const int16_t* m, float q[4]) {
    double r[3][3], h[3][3];
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r[i][j] = m[i * 4 + j] / 16384.0;
    for (int it = 0; it < 6; ++it) {   // polar decomposition: R = (R + R^-T) / 2
        double c[3][3];   // cofactors = det * R^-T
        c[0][0] = r[1][1] * r[2][2] - r[1][2] * r[2][1]; c[0][1] = r[1][2] * r[2][0] - r[1][0] * r[2][2]; c[0][2] = r[1][0] * r[2][1] - r[1][1] * r[2][0];
        c[1][0] = r[0][2] * r[2][1] - r[0][1] * r[2][2]; c[1][1] = r[0][0] * r[2][2] - r[0][2] * r[2][0]; c[1][2] = r[0][1] * r[2][0] - r[0][0] * r[2][1];
        c[2][0] = r[0][1] * r[1][2] - r[0][2] * r[1][1]; c[2][1] = r[0][2] * r[1][0] - r[0][0] * r[1][2]; c[2][2] = r[0][0] * r[1][1] - r[0][1] * r[1][0];
        double det = r[0][0] * c[0][0] + r[0][1] * c[0][1] + r[0][2] * c[0][2];
        if (fabs(det) < 1e-6) break;
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) h[i][j] = 0.5 * (r[i][j] + c[i][j] / det);
        memcpy(r, h, sizeof r);
    }
    double t = r[0][0] + r[1][1] + r[2][2], w, x, y, z;
    if (t > 0) { double s = sqrt(t + 1) * 2; w = s / 4; x = (r[2][1] - r[1][2]) / s; y = (r[0][2] - r[2][0]) / s; z = (r[1][0] - r[0][1]) / s; }
    else if (r[0][0] > r[1][1] && r[0][0] > r[2][2]) { double s = sqrt(1 + r[0][0] - r[1][1] - r[2][2]) * 2; w = (r[2][1] - r[1][2]) / s; x = s / 4; y = (r[0][1] + r[1][0]) / s; z = (r[0][2] + r[2][0]) / s; }
    else if (r[1][1] > r[2][2]) { double s = sqrt(1 + r[1][1] - r[0][0] - r[2][2]) * 2; w = (r[0][2] - r[2][0]) / s; x = (r[0][1] + r[1][0]) / s; y = s / 4; z = (r[1][2] + r[2][1]) / s; }
    else { double s = sqrt(1 + r[2][2] - r[0][0] - r[1][1]) * 2; w = (r[1][0] - r[0][1]) / s; x = (r[0][2] + r[2][0]) / s; y = (r[1][2] + r[2][1]) / s; z = s / 4; }
    double n = sqrt(w * w + x * x + y * y + z * z); if (n < 1e-9) { w = 1; x = y = z = 0; n = 1; }
    if (w < 0) n = -n;
    q[0] = (float)(w / n); q[1] = (float)(x / n); q[2] = (float)(y / n); q[3] = (float)(z / n);
}
static void SrQToMat(const float q[4], int16_t* m) {
    float w = q[0], x = q[1], y = q[2], z = q[3];
    float r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
                  2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
                  2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) m[i * 4 + j] = (int16_t)lroundf(std::clamp(r[i * 3 + j] * 16384.0f, -32767.0f, 32767.0f));
}
static void SrQFromInts(const int32_t* v, float q[4]) {
    float x = v[0] / 2048.0f, y = v[1] / 2048.0f, z = v[2] / 2048.0f;
    q[0] = sqrtf(std::max(0.0f, 1 - x * x - y * y - z * z)); q[1] = x; q[2] = y; q[3] = z;
    float n = sqrtf(q[0] * q[0] + x * x + y * y + z * z); for (int k = 0; k < 4; ++k) q[k] /= n;
}
// Pose between a (t = 0) and c (t = 1): rotations blended as quaternions, offsets in a line.
static void SrBlendPose(const GhostPose& a, const GhostPose& c, float t, GhostPose& out) {
    out = a;
    for (int k = 0; k < 15; ++k) {
        float qa[4], qc[4], q[4]; SrMatToQ(&a.m[k * 12], qa); SrMatToQ(&c.m[k * 12], qc);
        float dot = qa[0] * qc[0] + qa[1] * qc[1] + qa[2] * qc[2] + qa[3] * qc[3], sg = dot < 0 ? -1.0f : 1.0f, nn = 0;
        for (int j = 0; j < 4; ++j) { q[j] = (1 - t) * qa[j] + t * sg * qc[j]; nn += q[j] * q[j]; }
        nn = sqrtf(nn); if (nn < 1e-6f) continue;
        for (int j = 0; j < 4; ++j) q[j] /= nn;
        int16_t* m = &out.m[k * 12]; SrQToMat(q, m);
        for (int i : {3, 7, 11}) m[i] = (int16_t)lroundf(a.m[k * 12 + i] + (c.m[k * 12 + i] - a.m[k * 12 + i]) * t);
    }
}
// The frames between a and b can be blended from those two when every one of them has a pose with
// the same meshes, and the blend is within ~15 degrees and 96 units of the real pose on every bone
// (fast moves fail this and are stored as they are).
static bool SrCanBlend(const std::vector<GhostFrame>& fr, size_t a, size_t b) {
    if (!fr[a].pose || !fr[b].pose || fr[a].pose->mesh != fr[b].pose->mesh) return false;
    GhostPose g;
    for (size_t i = a + 1; i < b; ++i) {
        const GhostPose* x = fr[i].pose.get(); if (!x || x->mesh != fr[a].pose->mesh) return false;
        SrBlendPose(*fr[a].pose, *fr[b].pose, (float)(i - a) / (float)(b - a), g);
        for (int k = 0; k < 15; ++k) {
            float qg[4], qx[4]; SrMatToQ(&g.m[k * 12], qg); SrMatToQ(&x->m[k * 12], qx);
            if (fabsf(qg[0] * qx[0] + qg[1] * qx[1] + qg[2] * qx[2] + qg[3] * qx[3]) < 0.99144f) return false;
            for (int t : {3, 7, 11}) if (abs(g.m[k * 12 + t] - x->m[k * 12 + t]) > 96) return false;
        }
    }
    return true;
}
// Frame list -> bytes. kind: 0 no pose, 1 new pose (each bone's quaternion and offset, as changes
// from the last stored pose), 2 same pose as the last frame that wasn't blended, 3 pose blended
// from the nearest unblended frames before and after (not stored: up to 3 frames out of 4).
static void SrEncode(const std::vector<GhostFrame>& fr, std::vector<uint8_t>& b) {
    b.reserve(fr.size() * 32);
    std::vector<uint8_t> blend(fr.size(), 0);
    for (size_t i = 0; i < fr.size();) {
        size_t step = 1;
        for (size_t span : {4, 2}) if (i + span < fr.size() && SrCanBlend(fr, i, i + span)) { step = span; break; }
        for (size_t k = i + 1; k < i + step; ++k) blend[k] = 1;
        i += step;
    }
    int px = 0, py = 0, pz = 0; int16_t pr = 0, pa = 0;
    int32_t last[15][6] = {}; int16_t lastMesh[15] = {};
    const GhostPose* prev = nullptr;   // pose of the last frame that wasn't blended
    for (size_t i = 0; i < fr.size(); ++i) {
        const GhostFrame& x = fr[i];
        SrPutV(b, x.x - px); SrPutV(b, x.y - py); SrPutV(b, x.z - pz); SrPutV(b, (int16_t)(x.roty - pr)); SrPutV(b, (int16_t)(x.anim - pa));
        px = x.x; py = x.y; pz = x.z; pr = x.roty; pa = x.anim;
        uint8_t kind = blend[i] ? 3 : !x.pose ? 0 : x.pose.get() == prev ? 2 : 1;
        b.push_back(kind);
        if (kind == 1) {
            for (int k = 0; k < 15; ++k) {
                const int16_t* m = &x.pose->m[k * 12]; float q[4]; SrMatToQ(m, q);
                int32_t v[6] = {(int32_t)lroundf(q[1] * 2048), (int32_t)lroundf(q[2] * 2048), (int32_t)lroundf(q[3] * 2048), m[3], m[7], m[11]};
                for (int c = 0; c < 6; ++c) { SrPutV(b, v[c] - last[k][c]); last[k][c] = v[c]; }
            }
            for (int k = 0; k < 15; ++k) { SrPutV(b, (int16_t)(x.pose->mesh[k] - lastMesh[k])); lastMesh[k] = x.pose->mesh[k]; }
        }
        if (x.pose && kind != 3) prev = x.pose.get();
    }
}
static bool SrDecode(const std::vector<uint8_t>& b, uint32_t n, std::vector<GhostFrame>& out) {
    size_t o = 0; int32_t v[5] = {}; int px = 0, py = 0, pz = 0; int16_t pr = 0, pa = 0;
    int32_t last[15][6] = {}; int16_t lastMesh[15] = {};
    std::shared_ptr<const GhostPose> prev; std::vector<uint8_t> blend(n, 0);
    out.clear(); out.reserve(n);
    for (uint32_t i = 0; i < n; ++i) {
        for (int k = 0; k < 5; ++k) if (!SrGetV(b, o, v[k])) return false;
        px += v[0]; py += v[1]; pz += v[2]; pr = (int16_t)(pr + v[3]); pa = (int16_t)(pa + v[4]);
        if (o >= b.size()) return false;
        uint8_t kind = b[o++]; if (kind > 3) return false;
        GhostFrame x{px, py, pz, pr, pa, nullptr};
        if (kind == 1) {
            auto ps = std::make_shared<GhostPose>(); int32_t d;
            for (int k = 0; k < 15; ++k) {
                for (int c = 0; c < 6; ++c) { if (!SrGetV(b, o, d)) return false; last[k][c] += d; }
                float q[4]; SrQFromInts(last[k], q); int16_t* m = &ps->m[k * 12]; SrQToMat(q, m);
                m[3] = (int16_t)last[k][3]; m[7] = (int16_t)last[k][4]; m[11] = (int16_t)last[k][5];
            }
            for (int k = 0; k < 15; ++k) { if (!SrGetV(b, o, d)) return false; lastMesh[k] = (int16_t)(lastMesh[k] + d); ps->mesh[k] = lastMesh[k]; }
            prev = ps;
        }
        if (kind == 3) blend[i] = 1;
        if (kind == 1 || kind == 2) x.pose = prev;
        out.push_back(x);
    }
    for (size_t i = 0; i < n;) {   // fill each run of blended frames from the frames around it
        if (!blend[i]) { ++i; continue; }
        size_t a = i, e = i; while (e < n && blend[e]) ++e;
        if (a == 0 || e >= n || !out[a - 1].pose || !out[e].pose) { for (size_t k = a; k < e; ++k) out[k].pose = a ? out[a - 1].pose : nullptr; i = e; continue; }
        const GhostPose &pa0 = *out[a - 1].pose, &pc = *out[e].pose; float span = (float)(e - (a - 1));
        for (size_t k = a; k < e; ++k) { auto ps = std::make_shared<GhostPose>(); SrBlendPose(pa0, pc, (float)(k - (a - 1)) / span, *ps); out[k].pose = ps; }
        i = e;
    }
    return true;
}
static bool SrWrite(const SrGhost& g, const std::vector<GhostFrame>& fr) {
    std::vector<uint8_t> raw, packed; SrEncode(fr, raw);
    uint8_t method = SrCompress(raw, packed) ? 1 : 0;
    const std::vector<uint8_t>& body = method ? packed : raw;
    FILE* f = fopen(g.file.c_str(), "wb"); if (!f) return false;
    uint32_t hd[6] = {0x53484754u, 3, (uint32_t)g.game, (uint32_t)g.level, (uint32_t)g.cat, g.ticks};
    fwrite(hd, 4, 6, f); fwrite(g.rgb, 1, 3, f);
    uint16_t nl = (uint16_t)std::min<size_t>(g.name.size(), 200); fwrite(&nl, 2, 1, f); fwrite(g.name.data(), 1, nl, f);
    uint32_t sz[3] = {(uint32_t)fr.size(), (uint32_t)raw.size(), (uint32_t)body.size()};
    fwrite(sz, 4, 3, f); fwrite(&method, 1, 1, f);
    if (!body.empty()) fwrite(body.data(), 1, body.size(), f);
    bool ok = fclose(f) == 0;
    if (!ok) DeleteFileA(g.file.c_str());
    else Log("  ghost saved: %u frames, %u bytes (%s)", sz[0], sz[2] + 40 + nl, method ? "LZMS" : "uncompressed");
    return ok;
}
// Reads a ghost file: the header only, or with its path too.
static bool SrRead(const std::string& file, SrGhost& g, bool withPath) {
    FILE* f = fopen(file.c_str(), "rb"); if (!f) return false;
    uint32_t hd[6] = {}; bool ok = fread(hd, 4, 6, f) == 6 && hd[0] == 0x53484754u && hd[1] >= 1 && hd[1] <= 3 && hd[4] < 4;
    uint16_t nl = 0;
    if (ok) ok = fread(g.rgb, 1, 3, f) == 3 && fread(&nl, 2, 1, f) == 1 && nl <= 200;
    if (ok) { g.name.resize(nl); ok = nl == 0 || fread(&g.name[0], 1, nl, f) == nl; }
    if (ok) { g.game = (int)hd[2]; g.level = (int)hd[3]; g.cat = (int)hd[4]; g.ticks = hd[5]; g.file = file; g.ver = (int)hd[1]; }
    if (ok && withPath && hd[1] >= 2) {   // v2 (v6.9) and v3 share the layout
        uint32_t sz[3] = {}; uint8_t method = 0;
        ok = fread(sz, 4, 3, f) == 3 && fread(&method, 1, 1, f) == 1 && method <= 1 && sz[0] < 30 * 60 * 120 && sz[1] <= sz[0] * 600u + 64 && sz[1] < 64u << 20 && sz[2] < 64u << 20;   // v1.0: sizes a real ghost can have (a broken file can't ask for huge memory)
        std::vector<uint8_t> body, raw;
        if (ok) { body.resize(sz[2]); ok = sz[2] == 0 || fread(body.data(), 1, sz[2], f) == sz[2]; }
        if (ok) { if (method) ok = SrDecompress(body, sz[1], raw); else raw.swap(body); }
        auto path = std::make_shared<std::vector<GhostFrame>>();
        if (ok) ok = SrDecode(raw, sz[0], *path);
        if (ok) g.path = path;
    }
    if (ok && withPath && hd[1] == 1) {
        uint32_t n = 0; ok = fread(&n, 4, 1, f) == 1 && n < 30 * 60 * 120;
        auto path = std::make_shared<std::vector<GhostFrame>>(); path->reserve(n);
        std::shared_ptr<const GhostPose> prev;
        for (uint32_t i = 0; ok && i < n; ++i) {
            int32_t p[3]; int16_t q[2]; uint8_t kind = 0;
            ok = fread(p, 4, 3, f) == 3 && fread(q, 2, 2, f) == 2 && fread(&kind, 1, 1, f) == 1 && kind <= 2; if (!ok) break;
            GhostFrame x{p[0], p[1], p[2], q[0], q[1], nullptr};
            if (kind == 1) {
                auto ps = std::make_shared<GhostPose>();
                ok = fread(ps->m.data(), 2, ps->m.size(), f) == ps->m.size() && fread(ps->mesh.data(), 2, ps->mesh.size(), f) == ps->mesh.size();
                prev = ps;
            }
            if (kind) x.pose = prev;
            path->push_back(x);
        }
        if (ok) g.path = path;
    }
    fclose(f); return ok;
}
// Every ghost of a category for this game (headers only), fastest first.
static std::vector<SrGhost> SrList(int cat, int game) {
    SrMoveOldGhosts();
    std::vector<SrGhost> v; std::string d = SrDir(cat, game);
    for (auto& fn : ListFiles(d, "*.tghost")) {
        SrGhost g; if (!SrRead(d + fn, g, false)) continue;
        if (g.ver < 3) {   // older ghost: rewrite it in the current, smaller format (same file)
            SrGhost full;
            if (SrRead(d + fn, full, true) && full.path) {
                std::string tmp = d + fn + ".new"; SrGhost w = full; w.file = tmp;
                if (SrWrite(w, *full.path) && MoveFileExA(tmp.c_str(), (d + fn).c_str(), MOVEFILE_REPLACE_EXISTING)) { g.ver = 3; Log("  ghost converted to v3: %s", fn.c_str()); }
                else DeleteFileA(tmp.c_str());
            }
        }
        if (g.game == game && g.cat == cat) v.push_back(g);
    }
    std::sort(v.begin(), v.end(), [](const SrGhost& a, const SrGhost& b) { return a.ticks < b.ticks; });
    return v;
}

// ---- render thread
static bool SpeedrunOn() { int s = g_srState; return s == 1 || s == 2; }
static bool SpeedrunUiActive() { int s = g_srState; return s >= 1 && s <= 3; }
// Starts the level and the race against `race` (the ghosts with their paths).
static void SpeedrunStart(int cat, int level, std::vector<SrGhost> race) {
    g_srRace = std::move(race); g_srCat = cat; g_srLevel = level; g_srGame = g_gameIdx; g_srTicks = 0; g_srStopWhy.clear();
    g_srLastIgt = 0xFFFFFFFFu; g_srNeedReload = true; g_srState = 1;
    RequestLevelStart(level);
}
static void SpeedrunStop() { if (g_srState) { g_srState = 0; g_srRace.clear(); } }
static void SpeedrunRestart() { if (g_srState == 1 || g_srState == 2 || g_srState == 4) { g_srLastIgt = 0xFFFFFFFFu; g_srNeedReload = true; g_srState = 1; RequestLevelStart(g_srLevel); } }
// Saves the cleared run as a ghost. Returns the file, or "" on failure.
static std::string SpeedrunSaveGhost(const std::string& name, const uint8_t rgb[3]) {
    if (g_srState != 3 || !g_srPath) return "";
    SrGhost g; g.name = name; g.game = g_srGame; g.level = g_srLevel; g.cat = g_srCat; g.ticks = g_srTicks;
    for (int i = 0; i < 3; ++i) g.rgb[i] = rgb[i];
    char tm[32]; SrFmt(tm, sizeof tm, g.ticks); for (char* c = tm; *c; ++c) if (*c == ':') *c = '.';
    g.file = NewPackPath(SrDir(g.cat, g.game), std::string(LevelName(g.level)) + " - " + name + " - " + tm, ".tghost");
    std::vector<GhostFrame> fr = *g_srPath;
    if (fr.size() > g.ticks + 1) fr.resize(g.ticks + 1);
    return SrWrite(g, fr) ? g.file : std::string();
}

// ---- level select kit (v6.8): a level started from the level select (or a Speedrun) gets every
// pickup placed in the earlier levels of its campaign (no keys, puzzles or quest items), added
// with the game's own Inv_AddItem on the level's first frame. Levels that take Lara's guns
// (Natla's Mines, Offshore Rig) get no weapons; High Security Compound gets nothing.
#ifndef TR456
#include "startkit_tables.inc"
static void StartKitFrame() {
    int want = g_kitLevel; if (!want) return;
    int lv = ReadLevel();
    if (lv != want) { if (lv != g_kitFrom) g_kitLevel = 0; return; }   // another level came up: drop it
    uintptr_t lara = 0; SafeRead(GB() + G().laraItem, lara); if (!lara) return;
    g_kitLevel = 0;
    const int16_t* k = nullptr;
    if (g_gameIdx == 0 && want < 20) k = kTr1Kit[want];
    else if (g_gameIdx == 1 && want < 24) k = kTr2Kit[want];
    else if (g_gameIdx == 2 && want < 27) k = kTr3Kit[want];
    SetLevelOutfit(want);   // v8.2: the level's own outfit (set again now that the level runs)
    if (g_gameIdx == 2 && want >= 5 && want <= 20) {   // v8.2: India counts as done, so the world map never offers it again
        uint32_t wp = 0;   // savegame world progress: 0x20 India, 0x40 South Pacific, 0x80 London, 0x100 Nevada
        if (SafeRead(GB() + 0x55E784, wp) && !(wp & 0x20)) { *(volatile uint32_t*)(GB() + 0x55E784) = wp | 0x20; Log("  level select: India marked complete on the world map"); }
    }
    if (!k || !G().addItem) return;
    AddItem_t add = (AddItem_t)(GB() + G().addItem); int n = 0;
    for (int i = 0; i + 1 < 40 && k[i]; i += 2) for (int j = 0; j < k[i + 1]; ++j) { add(k[i]); ++n; }
    // v8.2: quest items the story has Lara carry into this level
    int q[4] = {0, 0, 0, 0}, nq = 0;
    if (g_gameIdx == 0) {   // TR1 scion: 1 after Tomb of Qualopec, 2 after Tomb of Tihocan, none after the Sanctuary
        int sc = (want >= 5 && want <= 9) ? 1 : (want >= 10 && want <= 12) ? 2 : 0;
        for (int i = 0; i < sc; ++i) q[nq++] = 143;
    } else if (g_gameIdx == 2 && want <= 20) {   // TR3: the Infada Stone after the Caves of Kaliya, every artefact from Antarctica
        // to Tinnos; none in Meteorite Cavern (they are placed there), all of them again in All Hallows
        if (want == 19) {}
        else if (want >= 16) { q[nq++] = 240; q[nq++] = 241; q[nq++] = 242; q[nq++] = 243; }
        else if (want >= 5) q[nq++] = 240;
    }
    for (int i = 0; i < nq; ++i) { add(q[i]); ++n; }
    if (n) Log("  level select: gave %d pickups from the earlier levels", n);
}
#else
static void StartKitFrame() {}
#endif
