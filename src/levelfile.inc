// ======================================================================
// Level files (v8.2, TR1-3): the rooms' real geometry and textures for the 3D map, read
// from the level file the game loaded (1\DATA\*.PHD, 2\DATA\*.TR2, 3\DATA\*.TR2).
// Plain C++ (no Windows): the test harness reads the same files.
// ======================================================================
struct LvFace { uint16_t v[4]; uint8_t n; uint8_t twoSided; uint16_t tex; };
struct LvRoom {
    int x = 0, z = 0, yb = 0, yt = 0, nx = 0, nz = 0; int16_t alt = -1, flags = 0; int nverts = 0;
    std::vector<float> v;          // world x, y, z per vertex
    std::vector<uint32_t> col;     // vertex light as a colour (IM_COL32 order: r | g << 8 | b << 16 | a << 24)
    std::vector<LvFace> f;
    std::vector<int8_t> floor;     // sector floor heights (clicks), nx * nz
};
struct LvTex { uint16_t attr = 0, tile = 0; float u[4] = {}, v[4] = {}; };
struct LvLevel {
    int game = -1; std::string path; std::vector<LvRoom> rooms; std::vector<LvTex> tex;
    int pages = 0, aw = 0, ah = 0; std::vector<uint32_t> atlas;   // RGBA pages, 8 across; the page after the last is white
    float whiteU = 0, whiteV = 0;
};
namespace Lv {
struct Rd {
    const uint8_t* p; size_t n, o = 0; bool bad = false;
    Rd(const std::vector<uint8_t>& b) : p(b.data()), n(b.size()) {}
    bool need(size_t k) { if (bad || o + k > n) { bad = true; return false; } return true; }
    template <class T> T get() { T t{}; if (need(sizeof(T))) { memcpy(&t, p + o, sizeof(T)); o += sizeof(T); } return t; }
    void skip(size_t k) { if (need(k)) o += k; }
    void skipArr(size_t each) { uint32_t c = get<uint32_t>(); if (c > 50000000u) { bad = true; return; } skip((size_t)c * each); }
};
static bool ReadFile(const std::string& path, std::vector<uint8_t>& out) {
    FILE* fp = fopen(path.c_str(), "rb"); if (!fp) return false;
    fseek(fp, 0, SEEK_END); long sz = ftell(fp); fseek(fp, 0, SEEK_SET);
    if (sz <= 0 || sz > 64 * 1024 * 1024) { fclose(fp); return false; }
    out.resize((size_t)sz); bool ok = fread(out.data(), 1, out.size(), fp) == out.size(); fclose(fp); return ok;
}
static uint32_t Rgba(int r, int g, int b, int a) { return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24); }
}  // namespace Lv

// game: 0 TR1, 1 TR2, 2 TR3. roomsOnly: stop after the rooms (enough to recognise the level).
static bool LvLoad(const std::string& path, LvLevel& L, bool roomsOnly = false) {
    using namespace Lv;
    std::vector<uint8_t> buf; if (!ReadFile(path, buf)) return false;
    Rd r(buf); L = LvLevel(); L.path = path;
    uint32_t ver = r.get<uint32_t>();
    int g = ver == 0x20 ? 0 : ver == 0x2D ? 1 : (ver == 0xFF180038u || ver == 0xFF080038u || ver == 0xFF180034u) ? 2 : -1;
    if (g < 0) return false;
    L.game = g;
    std::vector<uint8_t> pal8(768, 0); size_t tex8 = 0, tex16 = 0; uint32_t ntiles = 0;
    if (g > 0) { for (int i = 0; i < 768; ++i) pal8[i] = r.get<uint8_t>(); r.skip(1024); }
    ntiles = r.get<uint32_t>(); if (ntiles > 64) return false;
    tex8 = r.o; r.skip((size_t)ntiles * 65536);
    if (g > 0) { tex16 = r.o; r.skip((size_t)ntiles * 131072); }
    r.get<uint32_t>();
    uint16_t nrooms = r.get<uint16_t>(); if (r.bad || nrooms == 0 || nrooms > 2048) return false;
    L.rooms.resize(nrooms);
    const int vsz = g == 0 ? 8 : 12;
    for (int i = 0; i < nrooms && !r.bad; ++i) {
        LvRoom& R = L.rooms[i];
        R.x = r.get<int32_t>(); R.z = r.get<int32_t>(); R.yb = r.get<int32_t>(); R.yt = r.get<int32_t>();
        uint32_t words = r.get<uint32_t>(); size_t start = r.o, end = start + (size_t)words * 2;
        if (!r.need((size_t)words * 2)) break;
        int16_t nv = r.get<int16_t>(); if (nv < 0) { r.bad = true; break; }
        R.nverts = nv; R.v.resize((size_t)nv * 3); R.col.resize(nv);
        for (int k = 0; k < nv; ++k) {
            int16_t x = r.get<int16_t>(), y = r.get<int16_t>(), z = r.get<int16_t>(), l1 = r.get<int16_t>();
            uint16_t attr = 0, c2 = 0; if (g > 0) { attr = r.get<uint16_t>(); c2 = r.get<uint16_t>(); }
            R.v[k * 3] = (float)(R.x + x); R.v[k * 3 + 1] = (float)y; R.v[k * 3 + 2] = (float)(R.z + z);
            int cr, cg, cb;
            if (g == 2) {   // TR3: 15-bit colour
                cr = ((c2 >> 10) & 31) * 255 / 31; cg = ((c2 >> 5) & 31) * 255 / 31; cb = (c2 & 31) * 255 / 31;
                cr = std::min(255, cr * 3 / 2 + 30); cg = std::min(255, cg * 3 / 2 + 30); cb = std::min(255, cb * 3 / 2 + 30);
            } else {        // 0 bright .. 8191 dark
                int l = std::max(0, std::min(8191, (int)l1)); int v = 255 - l * 200 / 8191; cr = cg = cb = std::max(40, std::min(255, v + 20));
            }
            (void)attr; R.col[k] = Rgba(cr, cg, cb, 255);
        }
        for (int pass = 0; pass < 2; ++pass) {   // rectangles, then triangles
            int16_t c = r.get<int16_t>(); if (c < 0) { r.bad = true; break; }
            int corners = pass == 0 ? 4 : 3;
            for (int k = 0; k < c; ++k) {
                LvFace f{}; f.n = (uint8_t)corners;
                for (int q = 0; q < corners; ++q) f.v[q] = r.get<uint16_t>();
                uint16_t t = r.get<uint16_t>(); f.tex = t & 0x7FFF; f.twoSided = g == 2 && (t & 0x8000);
                bool ok = true; for (int q = 0; q < corners; ++q) if (f.v[q] >= nv) ok = false;
                if (ok) R.f.push_back(f);
            }
        }
        r.o = end;   // sprites and anything else in the room data
        uint16_t np = r.get<uint16_t>(); r.skip((size_t)np * 32);
        R.nz = r.get<uint16_t>(); R.nx = r.get<uint16_t>();
        if (R.nx > 256 || R.nz > 256) { r.bad = true; break; }
        R.floor.resize((size_t)R.nx * R.nz);
        for (size_t k = 0; k < R.floor.size(); ++k) { r.skip(5); R.floor[k] = r.get<int8_t>(); r.skip(2); }
        if (g == 0) r.skip(2); else if (g == 1) r.skip(6); else r.skip(4);
        uint16_t nl = r.get<uint16_t>(); r.skip((size_t)nl * (g == 0 ? 18 : 24));
        uint16_t ns = r.get<uint16_t>(); r.skip((size_t)ns * (g == 0 ? 18 : 20));
        R.alt = r.get<int16_t>(); R.flags = r.get<int16_t>();
        if (g == 2) r.skip(3);
    }
    if (r.bad) return false;
    if (roomsOnly) return true;
    // on to the object textures
    r.skipArr(2);   // floor data
    r.skipArr(2);   // mesh data
    r.skipArr(4);   // mesh pointers
    r.skipArr(32);  // animations
    r.skipArr(6);   // state changes
    r.skipArr(8);   // anim dispatches
    r.skipArr(2);   // anim commands
    r.skipArr(4);   // mesh trees
    r.skipArr(2);   // frames
    r.skipArr(18);  // moveables
    r.skipArr(32);  // static meshes
    auto readTex = [&]() {
        uint32_t n = r.get<uint32_t>(); if (n > 100000) { r.bad = true; return; }
        L.tex.resize(n);
        for (uint32_t i = 0; i < n && !r.bad; ++i) {
            LvTex& t = L.tex[i]; t.attr = r.get<uint16_t>(); t.tile = r.get<uint16_t>() & 0x7FFF;
            for (int k = 0; k < 4; ++k) {
                uint8_t xc = r.get<uint8_t>(), xp = r.get<uint8_t>(), yc = r.get<uint8_t>(), yp = r.get<uint8_t>();
                t.u[k] = xp + (xc >= 128 ? 1.0f : 0.0f); t.v[k] = yp + (yc >= 128 ? 1.0f : 0.0f);
            }
        }
    };
    if (g < 2) readTex();
    r.skipArr(16);  // sprite textures
    r.skipArr(8);   // sprite sequences
    if (g == 0 && !L.tex.empty()) {   // TR1: the palette is further on
        r.skipArr(16);   // cameras
        r.skipArr(16);   // sound sources
        uint32_t nb = r.get<uint32_t>(); r.skip((size_t)nb * 20);
        r.skipArr(2);    // overlaps
        r.skip((size_t)nb * 12);   // zones
        r.skipArr(2);    // animated textures
        r.skipArr(22);   // items
        r.skip(8192);    // light table
        for (int i = 0; i < 768; ++i) pal8[i] = r.get<uint8_t>();
        for (auto& c : pal8) c = (uint8_t)std::min(255, c * 4);
    }
    if (g == 2) {
        r.skipArr(16);   // cameras
        r.skipArr(16);   // sound sources
        uint32_t nb = r.get<uint32_t>(); r.skip((size_t)nb * 8);
        r.skipArr(2);    // overlaps
        r.skip((size_t)nb * 20);   // zones
        r.skipArr(2);    // animated textures
        readTex();
    }
    if (r.bad || L.tex.empty()) return false;
    // atlas: 8 pages across, then one white page
    L.pages = (int)ntiles; int slots = L.pages + 1;
    L.aw = 2048; L.ah = ((slots + 7) / 8) * 256;
    L.atlas.assign((size_t)L.aw * L.ah, 0);
    for (int p = 0; p < slots; ++p) {
        int ox = (p % 8) * 256, oy = (p / 8) * 256;
        for (int y = 0; y < 256; ++y) {
            uint32_t* row = &L.atlas[(size_t)(oy + y) * L.aw + ox];
            for (int x = 0; x < 256; ++x) {
                uint32_t c;
                if (p == L.pages) c = 0xFFFFFFFFu;
                else if (g == 0) { uint8_t i = buf[tex8 + (size_t)p * 65536 + y * 256 + x]; c = i ? Rgba(pal8[i * 3], pal8[i * 3 + 1], pal8[i * 3 + 2], 255) : 0; }
                else { uint16_t w; memcpy(&w, &buf[tex16 + (size_t)p * 131072 + (y * 256 + x) * 2], 2);
                       c = (w & 0x8000) ? Rgba(((w >> 10) & 31) * 255 / 31, ((w >> 5) & 31) * 255 / 31, (w & 31) * 255 / 31, 255) : 0; }
                row[x] = c;
            }
        }
    }
    for (auto& t : L.tex) {
        int p = std::min<int>(t.tile, L.pages - 1); float ox = (float)((p % 8) * 256), oy = (float)((p / 8) * 256);
        for (int k = 0; k < 4; ++k) { t.u[k] = (ox + t.u[k]) / L.aw; t.v[k] = (oy + t.v[k]) / L.ah; }
    }
    L.whiteU = ((L.pages % 8) * 256 + 128.0f) / L.aw; L.whiteV = ((L.pages / 8) * 256 + 128.0f) / L.ah;
    return true;
}
