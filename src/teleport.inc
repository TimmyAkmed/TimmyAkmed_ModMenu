// ======================================================================
// Position bookmarks + teleport (v0.8). Runs inside Control() (game thread).
// Moves Lara with the game's own ItemNewRoom(item, room) [G().itemNewRoom],
// which relinks her into the target room's item list. Her pose (animation,
// state, speeds, airborne flag) is restored too, so she lands as she was.
// Rooms: array ptr tomb2+0x427360 (0xA8 each), count u16 tomb2+0x3FD1B0.
// Hotkeys: Home = quick mark, End = back to quick mark.
// ======================================================================
typedef void(*ItemNewRoom_t)(int16_t, int16_t);
static std::vector<Bookmark> g_marks;
static Bookmark g_quick; static bool g_quickSet = false;
static volatile int g_tpReq = -1;          // index into g_marks, -2 = quick mark
static volatile int g_markReq = 0;         // 1 = new named bookmark, 2 = quick mark
static std::string g_markName;

static std::string MarksPath() { return g_modDir + "bookmarks.txt"; }
static void SaveMarks() {
    FILE* f = fopen(MarksPath().c_str(), "w"); if (!f) return;
    for (auto& m : g_marks)
        fprintf(f, "G%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s\n", m.game, m.level, m.x, m.y, m.z, m.room, m.roty,
                m.anim[0], m.anim[1], m.anim[2], m.anim[3], m.anim[4], m.speed, m.fall, m.gravity, m.name.c_str());
    fclose(f);
}
static void LoadMarks() {
    g_marks.clear();
    FILE* f = fopen(MarksPath().c_str(), "r"); if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        Bookmark m; int v[14]; int n = 0;
        const char* p = line; m.game = 1;                 // lines without "G<n>|" are from v0.8 (TR2)
        if (*p == 'G') { int g = 0, k = 0; if (sscanf(p, "G%d|%n", &g, &k) != 1 || !k) continue; m.game = g; p += k; }
        if (sscanf(p, "%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%n", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7],
                   &v[8], &v[9], &v[10], &v[11], &v[12], &v[13], &n) != 14 || !n) continue;
        m.level = v[0]; m.x = v[1]; m.y = v[2]; m.z = v[3]; m.room = v[4]; m.roty = v[5];
        for (int i = 0; i < 5; ++i) m.anim[i] = v[6 + i];
        m.speed = v[11]; m.fall = v[12]; m.gravity = v[13];
        m.name = p + n; while (!m.name.empty() && (m.name.back() == '\n' || m.name.back() == '\r')) m.name.pop_back();
        g_marks.push_back(m);
    }
    fclose(f);
}
static bool CaptureMark(Bookmark& m) {
#ifdef TR456
    if (IsTR6()) return Tr6CaptureMark(m);
#endif
    uintptr_t lara = 0;
    if (!SafeRead(GB() + G().laraItem, lara) || !lara) return false;
    m.game = g_gameIdx; m.level = ReadLevel();
    m.x = *(int*)(lara + Off::X); m.y = *(int*)(lara + Off::Y); m.z = *(int*)(lara + Off::Z);
    m.room = *(int16_t*)(lara + 0x1C); m.roty = *(int16_t*)(lara + Off::RotY);
    for (int i = 0; i < 5; ++i) m.anim[i] = *(int16_t*)(lara + 0x12 + i * 2);
    m.speed = *(int16_t*)(lara + 0x22); m.fall = *(int16_t*)(lara + 0x24);
    m.gravity = (*(uint16_t*)(lara + Off::Flags) >> 3) & 1;
    return true;
}
static bool ApplyMark(const Bookmark& m) {
#ifdef TR456
    if (IsTR6()) return Tr6ApplyMark(m);
#endif
    uintptr_t b = GB(), lara = 0; uint16_t rooms = 0; int16_t laraNum = -1, hp = 0;
    if (!SafeRead(b + G().laraItem, lara) || !lara) return false;
    int lv = ReadLevel(); SafeRead(b + G().roomCount, rooms); SafeRead(b + G().laraNum, laraNum);
    SafeRead(lara + Off::Hp, hp);
    if (m.game != g_gameIdx) { Status(std::string("That spot is in ") + GameLong(m.game) + "."); return false; }
    if (lv != m.level) { Status(std::string("That spot is in ") + LevelName(m.level) + "."); return false; }
    if (m.room < 0 || m.room >= rooms || laraNum < 0) { Status("Teleport failed: bad room."); return false; }
    if (hp <= 0) { Status("Lara is dead: can't teleport."); return false; }
    *(int*)(lara + Off::X) = m.x; *(int*)(lara + Off::Y) = m.y; *(int*)(lara + Off::Z) = m.z;
    *(int16_t*)(lara + Off::RotY) = m.roty;
    for (int i = 0; i < 5; ++i) *(int16_t*)(lara + 0x12 + i * 2) = m.anim[i];
    *(int16_t*)(lara + 0x22) = m.speed; *(int16_t*)(lara + 0x24) = m.fall;
    uint16_t& fl = *(uint16_t*)(lara + Off::Flags); fl = (uint16_t)((fl & ~8) | (m.gravity ? 8 : 0));
    if (*(int16_t*)(lara + 0x1C) != m.room) ((ItemNewRoom_t)(b + G().itemNewRoom))(laraNum, (int16_t)m.room);
    Log("Teleport to %d,%d,%d room %d", m.x, m.y, m.z, m.room);
    return true;
}
static void ProcessTeleport() {
    int mr = g_markReq;
    if (mr) {
        g_markReq = 0; Bookmark m;
        if (!CaptureMark(m)) Status("Can't mark: Lara not loaded.");
        else if (mr == 2) { g_quick = m; g_quickSet = true; m.name = "Quick spot"; Status("Quick spot marked (End to return)."); }
        else { m.name = g_markName.empty() ? std::string(LevelName(m.level)) + " spot" : g_markName;
               for (char& c : m.name) if (c == '|' || c == '\n') c = ' ';
               g_marks.push_back(m); SaveMarks(); Status("Bookmarked: " + m.name); }
    }
    int tr = g_tpReq;
    if (tr != -1) {
        g_tpReq = -1;
        if (tr == -2) { if (!g_quickSet) Status("No quick spot yet: press Home to mark one."); else if (ApplyMark(g_quick)) Status("Back to quick spot."); }
        else if (tr >= 0 && tr < (int)g_marks.size() && ApplyMark(g_marks[tr])) Status("Teleported to " + g_marks[tr].name + ".");
    }
}
