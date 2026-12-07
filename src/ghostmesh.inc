#ifdef TR456
// TR4/5 keep meshes as structs: +0 centre (3 shorts), +0xA vertex count (low byte), +0xE quad count,
// +0x10 quads (0xC each: 4 vertex indices, texture, flags), +0x18 triangle count, +0x20 triangles
// (0xA each: 3 indices, texture, flags), +0x30 vertices (0x18 each, x y z shorts first).
static std::shared_ptr<GhostMesh> ParseMesh(uintptr_t mp) {
    int16_t c[3]; uint8_t nv = 0; uint16_t nq = 0, nt = 0; uintptr_t vp = 0, qp = 0, tp = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)mp, c, 6, nullptr) || !SafeRead(mp + 0xA, nv) || !SafeRead(mp + 0xE, nq) ||
        !SafeRead(mp + 0x18, nt) || !SafeRead(mp + 0x10, qp) || !SafeRead(mp + 0x20, tp) || !SafeRead(mp + 0x30, vp) || !vp || nv == 0) return nullptr;
    if (nq > 4000 || nt > 4000) return nullptr;
    auto g = std::make_shared<GhostMesh>();
    for (int i = 0; i < 3; ++i) g->c[i] = c[i];
    std::vector<int16_t> vv((size_t)nv * 12);
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)vp, vv.data(), vv.size() * 2, nullptr)) return nullptr;
    for (int i = 0; i < nv; ++i) g->v.push_back({(float)vv[i * 12], (float)vv[i * 12 + 1], (float)vv[i * 12 + 2]});
    std::vector<uint16_t> q((size_t)nq * 6), t((size_t)nt * 5);
    if (nq && (!qp || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)qp, q.data(), q.size() * 2, nullptr))) return nullptr;
    if (nt && (!tp || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)tp, t.data(), t.size() * 2, nullptr))) return nullptr;
    for (int i = 0; i < nq; ++i) { const uint16_t* f = &q[i * 6]; if (f[0] >= nv || f[1] >= nv || f[2] >= nv || f[3] >= nv) return nullptr;
        g->tri.push_back({f[0], f[1], f[2]}); g->tri.push_back({f[0], f[2], f[3]}); }
    for (int i = 0; i < nt; ++i) { const uint16_t* f = &t[i * 5]; if (f[0] >= nv || f[1] >= nv || f[2] >= nv) return nullptr;
        g->tri.push_back({f[0], f[1], f[2]}); }
    return g->tri.empty() ? nullptr : g;
}
#else
// Parses one classic mesh (as kept in game memory) into vertices and triangles.
static std::shared_ptr<GhostMesh> ParseMesh(uintptr_t mp) {
    auto R = [&](int w, int16_t& o) { return SafeRead(mp + (uintptr_t)w * 2, o); };
    int16_t c[3], nv = 0;
    for (int i = 0; i < 3; ++i) if (!R(i, c[i])) return nullptr;
    if (!R(5, nv) || nv <= 0 || nv > 3000) return nullptr;
    auto g = std::make_shared<GhostMesh>();
    for (int i = 0; i < 3; ++i) g->c[i] = c[i];
    std::vector<int16_t> vv(nv * 3);
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(mp + 12), vv.data(), vv.size() * 2, nullptr)) return nullptr;
    for (int i = 0; i < nv; ++i) g->v.push_back({(float)vv[i * 3], (float)vv[i * 3 + 1], (float)vv[i * 3 + 2]});
    int w = 6 + nv * 3; int16_t nn = 0;
    if (!R(w, nn) || nn > 3000 || nn < -3000) return nullptr;
    w += 1 + (nn > 0 ? nn * 3 : -nn);
    const int stride[4] = {5, 4, 5, 4}, corners[4] = {4, 3, 4, 3};      // textured quads/tris, coloured quads/tris
    for (int l = 0; l < 4; ++l) {
        int16_t n = 0; if (!R(w, n) || n < 0 || n > 4000) return nullptr;
        ++w;
        std::vector<int16_t> f(n * stride[l]);
        if (n && !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(mp + (uintptr_t)w * 2), f.data(), f.size() * 2, nullptr)) return nullptr;
        for (int i = 0; i < n; ++i) {
            const int16_t* q = &f[i * stride[l]];
            for (int k = 0; k < corners[l]; ++k) if ((uint16_t)q[k] >= (uint16_t)nv) return nullptr;
            g->tri.push_back({(uint16_t)q[0], (uint16_t)q[1], (uint16_t)q[2]});
            if (corners[l] == 4) g->tri.push_back({(uint16_t)q[0], (uint16_t)q[2], (uint16_t)q[3]});
        }
        w += n * stride[l];
    }
    return g->tri.empty() ? nullptr : g;
}

#endif
