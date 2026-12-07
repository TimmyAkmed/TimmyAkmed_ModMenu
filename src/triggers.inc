// ======================================================================
// Trigger list + fire a trigger + finish the level (v1.7).
// The list is every trigger sector of every room (floor data parsed with
// ParseSector from trigmap.inc). Firing copies the trigger into a buffer as a
// plain "trigger" (type 0, so pads, switches, keys... need nothing) and hands it
// to the game's own TestTriggers(data, heavy=0) on the game thread, so items,
// cameras, flip maps, secrets, music and level ends all behave as in game.
// Finish level = the same flag the game's END LEVEL trigger sets (G().deadFlag).
// ======================================================================
typedef void(*TestTriggers_t)(int16_t*, int, int);   // TR4-6: (data, heavy, heavy flags); TR1-3 ignore the 3rd
struct TrigRef { int room, sx, sz; uint16_t fd; int y; };
static std::vector<TriggerEntry> g_trigList;          // UI thread
static std::vector<TrigRef> g_trigRefs;
static int g_trigKey = -1; static uintptr_t g_trigFdPtr = 0;
static std::mutex g_trigMx;
static volatile bool g_trigFireReq = false, g_trigGoReq = false, g_finishReq = false;
static TrigRef g_trigReq;

static const std::vector<TriggerEntry>& LevelTriggers() {
    uintptr_t b = GB(), rooms = 0, fd = 0; uint16_t count = 0;
    if (!GameReady() || !G().roomsPtr || !SafeRead(b + G().roomsPtr, rooms) || !rooms || !SafeRead(b + G().floorData, fd) || !fd) {
        g_trigList.clear(); g_trigRefs.clear(); g_trigKey = -1; return g_trigList; }
    SafeRead(b + G().roomCount, count);
    int key = g_gameIdx * 100000 + ReadLevel() * 1000 + count;
    if (key == g_trigKey && fd == g_trigFdPtr) return g_trigList;
    g_trigKey = key; g_trigFdPtr = fd;
    std::vector<TriggerEntry> list; std::vector<TrigRef> refs;
    for (int room = 0; room < count && room < 2048; ++room) {
        uintptr_t r = rooms + (uintptr_t)room * Off::RoomSize, floors = 0; int16_t nz = 0, nx = 0;
        if (!SafeRead(r + 0x10, floors) || !floors || !SafeRead(r + 0x3C, nz) || !SafeRead(r + 0x3E, nx) || nx <= 0 || nz <= 0 || nx > 128 || nz > 128) continue;
        std::vector<uint8_t> raw((size_t)nx * nz * 12);
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)floors, raw.data(), raw.size(), nullptr)) continue;
        for (int xx = 0; xx < nx; ++xx)
            for (int zz = 0; zz < nz; ++zz) {
                const uint8_t* f = raw.data() + (size_t)(xx * nz + zz) * 12;
                uint16_t idx = *(const uint16_t*)f; if (!idx) continue;
                SecInfo si = ParseSector(fd, idx, (int8_t)f[9]);
                if (si.kind < SK_Trigger || si.actions.empty()) continue;
                TriggerEntry e; e.room = room; e.sx = xx; e.sz = zz; e.kind = si.kind; e.timer = si.timer; e.oneshot = si.oneshot; e.death = si.death;
                for (auto& a : si.actions) { e.actions.push_back(ActionText(a.first, a.second)); e.actTypes.push_back(a.first); }
                list.push_back(std::move(e));
                refs.push_back({room, xx, zz, idx, (int)(int8_t)f[9] * 256});
            }
    }
    g_trigList = std::move(list);
    std::lock_guard<std::mutex> lk(g_trigMx); g_trigRefs = std::move(refs);
    return g_trigList;
}
static void FireTrigger(int i) {
    std::lock_guard<std::mutex> lk(g_trigMx);
    if (i < 0 || i >= (int)g_trigRefs.size()) return;
    g_trigReq = g_trigRefs[i]; g_trigFireReq = true;
}
static void GoToTrigger(int i) {
    std::lock_guard<std::mutex> lk(g_trigMx);
    if (i < 0 || i >= (int)g_trigRefs.size()) return;
    g_trigReq = g_trigRefs[i]; g_trigGoReq = true;
}
static void FinishLevel() { g_finishReq = true; }

// ---- game thread (Control hook)
static void ProcessTriggerRequests() {
    uintptr_t b = GB();
    if (g_finishReq) {
        g_finishReq = false;
        if (kIsTR456 && G().testTriggers) {      // TR4-6: run an END LEVEL trigger action through the game
            static int16_t fin[4] = {(int16_t)0x8004, 0x3E00, (int16_t)(0x8000 | (7 << 10)), 0};
            ((TestTriggers_t)(b + G().testTriggers))(fin, 0, 0);
            Status("Finishing the level..."); Log("Finish level requested (END LEVEL trigger)");
        } else if (G().deadFlag) { *(int*)(b + G().deadFlag) = 1; Status("Finishing the level..."); Log("Finish level requested"); }
    }
    if (!g_trigFireReq && !g_trigGoReq) return;
    TrigRef t; { std::lock_guard<std::mutex> lk(g_trigMx); t = g_trigReq; }
    bool fire = g_trigFireReq, go = g_trigGoReq; g_trigFireReq = g_trigGoReq = false;
    uintptr_t fd = 0; if (!SafeRead(b + G().floorData, fd) || !fd) return;
    if (go) {
        uintptr_t rooms = 0; SafeRead(b + G().roomsPtr, rooms);
        int rx = 0, rz = 0; uintptr_t r = rooms + (uintptr_t)t.room * Off::RoomSize;
        if (rooms && SafeRead(r + 0x28, rx) && SafeRead(r + 0x30, rz)) {
            Bookmark m; if (CaptureMark(m)) {
                m.x = rx + t.sx * 1024 + 512; m.z = rz + t.sz * 1024 + 512; m.y = t.y; m.room = t.room;
                m.speed = 0; m.fall = 0; m.gravity = 0;
                if (ApplyMark(m)) Status("Moved Lara to room " + std::to_string(t.room) + ".");
            }
        }
    }
    if (!fire) return;
    if (!G().testTriggers) { Status("Firing triggers isn't available in this game yet."); return; }
    int16_t w[96] = {}; if (!ReadWords(fd + t.fd * 2, w, 96)) return;
    int i = 0, at = -1;
    for (int guard = 0; guard < 16 && i < 90; ++guard) {          // find the trigger entry in the sector's floor data
        uint16_t v = (uint16_t)w[i]; int fn = v & 0x1F; bool end = v & 0x8000;
        if (fn == 4) { at = i; break; }
        ++i;
        if (fn == 1 || fn == 2 || fn == 3 || (fn >= 7 && fn <= 18)) ++i;
        if (end) break;
    }
    if (at < 0) { Status("That trigger couldn't be read."); return; }
    static int16_t buf[100];
    uint16_t head = (uint16_t)w[at]; int type = (head >> 8) & 0x3F;
    buf[0] = (int16_t)((head & 0x00FF) | 0x8000);                 // plain trigger, last entry of the sector
    buf[1] = w[at + 1];
    int n = 2, j = at + 2; bool skip = type == 2 || type == 3 || type == 4;   // switch / key / pickup: first action is that item
    bool any = false;
    for (int g = 0; g < 40 && j < 94; ++g) {
        uint16_t a = (uint16_t)w[j++]; int act = (a >> 10) & 0xF; bool e = a & 0x8000;
        bool two = act == 1 || (kIsTR456 && act == 12);            // camera (TR4-6 also flyby): extra word
        uint16_t a2 = 0; if (two) { a2 = (uint16_t)w[j++]; e = a2 & 0x8000; }
        if (skip) { skip = false; if (e) break; continue; }
        buf[n++] = (int16_t)a; if (two) buf[n++] = (int16_t)a2;
        any = true;
        if (e) break;
    }
    if (!any) { Status("This trigger only works its own switch / keyhole: nothing else to fire."); return; }
    // make sure the list ends
    { int k = n - 1; buf[k] = (int16_t)((uint16_t)buf[k] | 0x8000); }
    Log("Fire trigger: room %d sector %d,%d (type %d, %d words)", t.room, t.sx, t.sz, type, n);
    ((TestTriggers_t)(b + G().testTriggers))(buf, 0, 0);
    Status("Trigger fired (room " + std::to_string(t.room) + ").");
}

// ---- QWOP (v2.0): Lara running with the "in the air" flag still set.
// Found from recordings: a running jump that turns back into a run (anim 92)
// before she lands keeps gravity on; the run then never clears it, fall speed
// climbs (+6, then +1 per tick past 128) and she keeps jump speed (75).
static volatile bool g_qwopReq = false;
static void StartQwop() { g_qwopReq = true; }
static void CancelQwop() { g_qwopReq = false; }
static bool QwopArmed() { return g_qwopReq; }
static bool QwopActive() {
    uintptr_t lara = 0; if (!GameReady() || !SafeRead(GB() + G().laraItem, lara) || !lara) return false;
    int16_t st = 0; uint16_t fl = 0; SafeRead(lara + 0x12, st); SafeRead(lara + 0x1E4, fl);
    return st == 1 && (fl & 8);
}
static void ProcessQwop() {
    if (!g_qwopReq) return;
    if (g_menuOpen) return;                                             // armed: wait for the menu to close...
    uint32_t in = 0; SafeRead(GB() + kInputVar[g_gameIdx], in);
    if (!(in & 1)) return;                                              // ...and for forward to be held
    g_qwopReq = false;
    uintptr_t b = GB(), lara = 0, A = 0; int16_t hp = 0, fb = 0;
    if (!SafeRead(b + G().laraItem, lara) || !lara || !SafeRead(lara + 0x26, hp) || hp <= 0) { Status("QWOP: Lara isn't ready."); return; }
    if (!G().anims || !SafeRead(b + G().anims, A) || !A || !SafeRead(A + 0x14, fb)) { Status("QWOP isn't available in this game."); return; }
    *(int16_t*)(lara + 0x18) = 0;  *(int16_t*)(lara + 0x1A) = fb;      // run animation, first frame
    *(int16_t*)(lara + 0x12) = 1;  *(int16_t*)(lara + 0x14) = 1; *(int16_t*)(lara + 0x16) = 0;   // state / goal: run
    *(int16_t*)(lara + 0x22) = 75; *(int16_t*)(lara + 0x24) = 0;       // jump speed, no fall yet
    *(uint16_t*)(lara + 0x1E4) |= 8;                                    // "in the air" flag stays on
    Log("QWOP started"); Status("QWOP started: keep holding forward.");
}
