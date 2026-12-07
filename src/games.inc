// ======================================================================
// Per-game addresses (v1.0). One table for each of tomb1/2/3.dll
// (tomb123.exe "Patch 4 Update 2"). TR2 values were found by hand; TR1 and
// TR3 were matched function-by-function against TR2 and checked by hand.
// The remaster uses one ITEM layout (0xE50 bytes) and OBJECT layout (0x8F8)
// for all three games, so item/object field offsets are shared.
// ======================================================================
#include "names.inc"

static const char* const kTr1Levels[] = {
    "Lara's Home", "Caves", "City of Vilcabamba", "Lost Valley", "Tomb of Qualopec", "St. Francis' Folly",
    "Colosseum", "Palace Midas", "The Cistern", "Tomb of Tihocan", "City of Khamoon", "Obelisk of Khamoon",
    "Sanctuary of the Scion", "Natla's Mines", "Atlantis", "The Great Pyramid", "Return to Egypt",
    "Temple of the Cat", "Atlantean Stronghold", "The Hive"};
static const char* const kTr2LevelsAll[] = {
    "Lara's Home", "The Great Wall", "Venice", "Bartoli's Hideout", "Opera House",
    "Offshore Rig", "Diving Area", "40 Fathoms", "Wreck of the Maria Doria",
    "Living Quarters", "The Deck", "Tibetan Foothills", "Barkhang Monastery",
    "Catacombs of the Talion", "Ice Palace", "Temple of Xian", "Floating Islands",
    "The Dragon's Lair", "Home Sweet Home", "The Cold War", "Fool's Gold", "Furnace of the Gods", "Kingdom",
    "Nightmare in Vegas"};
static const char* const kTr3Levels[] = {
    "Lara's House", "Jungle", "Temple Ruins", "The River Ganges", "Caves of Kaliya", "Coastal Village",
    "Crash Site", "Madubu Gorge", "Temple of Puna", "Thames Wharf", "Aldwych", "Lud's Gate", "City",
    "Nevada Desert", "High Security Compound", "Area 51", "Antarctica", "RX-Tech Mines",
    "Lost City of Tinnos", "Meteorite Cavern", "All Hallows", "Highland Fling", "Willard's Lair",
    "Shakespeare Cliff", "Sleeping with the Fishes", "It's a Madhouse!", "Reunion"};

struct WeaponDef { const char* name; int16_t weapon, ammo; };
struct GameDef {
    const char* dll; const char* ext; const char* shortName;
    // hooks
    uintptr_t control; uint8_t controlBytes[15];
    uintptr_t invFrame; uint8_t invFrameBytes[16]; int invFrameSteal;
    // saving / loading
    uintptr_t createSaveInfo, saveToSlot, slotListRet;
    uintptr_t invChosen, passportMode, passportSlot, deadFlag, loadFade, invMode, hostPtr;
    int16_t passportOption;
    // live data
    uintptr_t laraItem, laraNum, level, title, stats, saveGame;
    int levelIsByte;
    int blobTime, blobLevel;            // offsets inside a 0x3800 save slot
    uintptr_t perLevelTimer; int perLevelStride;   // 0 = unknown (no total time)
    // items / objects / rooms
    uintptr_t items, itemCount, nextItemFree, objects, roomCount;
    uintptr_t addItem, showPickup, pickupEvents, secretsReward;
    uintptr_t initItem, addActive, activeHead, enableAI, itemNewRoom;
    // content
    const char* const* levels; int numLevels;
    const char* const* objNames; int numObj;
    WeaponDef weapons[8]; int numWeapons;
    int16_t smallMedi, largeMedi, flares;
    // chaos mode: LaraControl() and the byte the game sets while it runs (0 = not found yet)
    uintptr_t laraControl, laraCtlFlag;
    // camera (GAME_VECTOR pos, target at +0x10), floor data (int16*), rooms (ROOM*, 0xA8 each)
    uintptr_t camera, floorData, roomsPtr;
    // ghost model: int16** meshes, and Lara's 15 current mesh pointers (lara.mesh_ptrs)
    uintptr_t meshes, laraMeshPtrs;
    // ANIM* anims (0x28 each: frame_ptr, rate u8, frame_size u8, ... frame_base +0x14), int32* bones (4 per bone)
    uintptr_t anims, bones;
    // TestTriggers(int16_t* data, int heavy): runs one trigger's actions
    uintptr_t testTriggers;
    // TR4-6 only: LARA_INFO base, its inventory fields, the level and total timers, the
    // object-name table (char*[] in the dll) and the first puzzle item object / count
    uintptr_t laraInfo = 0;
    const struct InvField* inv = nullptr; int numInv = 0;
    uintptr_t levelTimer = 0, gameTimer = 0, objNamePtrs = 0;
    int16_t puzzle0 = 0; int numPuzzles = 0, key0 = 0, numKeys = 0;
    // bytes stolen by the per-frame hook (0 = 15); TR6: player actor pointer, current map name, frame counter
    int controlSteal = 0;
    uintptr_t tr6Player = 0, tr6Map = 0, tr6Timer = 0;
};
// Inventory counters in LARA_INFO (TR4-6): kind 0 = weapon (char, set W_PRESENT|W_AMMO1),
// 1 = counter (short, += per * count), 2 = puzzle slot (char, += count)
struct InvField { int16_t obj; int16_t off; int8_t kind; int16_t per; };

#ifdef TR456
#include "games456.inc"
#else
static const GameDef kGames[3] = {
    {   // ---------------- Tomb Raider I
        "tomb1.dll", ".tr1save", "TR1",
        0x8700, {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x6C,0x24,0x10,0x48,0x89,0x74,0x24,0x18},
        0x19EE0, {0x40,0x55,0x41,0x54,0x41,0x57,0x48,0x83,0xEC,0x60,0x41,0xBF,0x0A,0x00,0x00,0x00}, 16,
        0x38780, 0x194F0, 0x191B0,
        0xE2E54, 0xFD718, 0xFD71C, 0xFD750, 0x29D9C4, 0xF96A0, 0x3F2170,
        0x47,
        0x311030, 0x310E80, 0xE2AB8, 0xFD748, 0x4C5410, 0x4C4E00,
        0,
        0x610, 0x628,
        0x4C4E20, 0x30,
        0x3F2178, 0x3C1B20, 0x3C1B24, 0x3F21A0, 0x3F2030,
        0x1DD80, 0x4BE50, 0, 0,
        0x1ED40, 0, 0x3C0914, 0x2D7C0, 0x1F010,
        kTr1Levels, 20, kObjNames1, (int)(sizeof(kObjNames1) / sizeof(kObjNames1[0])),
        {{"Pistols", 84, 0}, {"Shotgun", 85, 89}, {"Magnums", 86, 90}, {"Uzis", 87, 91}}, 4,
        93, 94, 0,
        0, 0,
        0x3F2040, 0x3F1E60, 0x3F2168,
        0x3F1E68, 0x310EE8,
        0x3F2180, 0x3EE4C0,
        0x9AB0,
    },
    {   // ---------------- Tomb Raider II
        "tomb2.dll", ".tr2save", "TR2",
        0xCA90, {0x48,0x89,0x5C,0x24,0x10,0x48,0x89,0x6C,0x24,0x18,0x48,0x89,0x74,0x24,0x20},
        0x351D0, {0x40,0x55,0x41,0x54,0x48,0x83,0xEC,0x68,0x41,0xBC,0x0A,0x00,0x00,0x00}, 14,
        0x61270, 0x253C0, 0x2502B,
        0x113F14, 0x132BF0, 0x132BF4, 0x1330B8, 0x2D3450, 0x1160C8, 0x3FD330,
        0x78,
        0x346170, 0x345FC0, 0x132B58, 0x1330B0, 0x4FA5EC, 0x4F9FE0,
        1,
        0x60C, 0x624,
        0x4F9FE0 + 0x20, 0x30,
        0x4F9FC0, 0x3FD1B4, 0x3F6BA0, 0x427380, 0x3FD1B0,
        0x38D80, 0x7ACF0, 0x76920, 0x26080,
        0x3C080, 0x3C430, 0x3F598A, 0x55CB0, 0x3C4A0,
        kTr2LevelsAll, 24, kObjNames2, (int)(sizeof(kObjNames2) / sizeof(kObjNames2[0])),
        {{"Pistols", 135, 0}, {"Shotgun", 136, 143}, {"Automatic pistols", 137, 144}, {"Uzis", 138, 145},
         {"Harpoon gun", 139, 146}, {"M16", 140, 147}, {"Grenade launcher", 141, 148}}, 7,
        149, 150, 151,
        0x51110, 0x132B5E,
        0x3FD2A0, 0x3FCFD8, 0x427360,
        0x3F9650, 0x346028,
        0x427368, 0x3F95A0,
        0xE1E0,
    },
    {   // ---------------- Tomb Raider III
        "tomb3.dll", ".tr3save", "TR3",
        0x20BB0, {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x6C,0x24,0x10,0x48,0x89,0x74,0x24,0x18},
        0x49670, {0x40,0x55,0x41,0x54,0x48,0x83,0xEC,0x68,0x41,0xBC,0x0A,0x00,0x00,0x00}, 14,
        0x9C890, 0x3CCA0, 0x3C960,
        0x16AD88, 0x18E218, 0x18E21C, 0x18E690, 0x32F334, 0x16BA58, 0x461098,
        0x91,
        0x3A2070, 0x3A1EC0, 0x18E16C, 0x18E684, 0x55E6A8, 0x55DE00,
        0,
        0x8A8, 0x8D2,
        0x55DE84, 0x40,
        0x48B168, 0x460310, 0x451440, 0x48B180, 0x460290,
        0x4DAC0, 0xC3880, 0, 0,
        0x51A40, 0x51E10, 0, 0x85600, 0x51E80,
        kTr3Levels, 27, kObjNames3, (int)(sizeof(kObjNames3) / sizeof(kObjNames3[0])),
        {{"Pistols", 160, 0}, {"Shotgun", 161, 169}, {"Desert Eagle", 162, 170}, {"Uzis", 163, 171},
         {"Harpoon gun", 164, 172}, {"MP5", 165, 173}, {"Rocket launcher", 166, 174}, {"Grenade launcher", 167, 175}}, 8,
        176, 177, 178,
        0, 0,
        0x4610C0, 0x4600B8, 0x461140,
        0x45A8A0, 0x3A1F28,
        0x48B170, 0x4610A0,
        0x22BB0,
    },
};

#endif
// Which game is running (0..2), from tomb123.exe; -1 if unknown.
static int ActiveGameIdx() {
    int a = -1; uintptr_t exe = (uintptr_t)GetModuleHandleA(nullptr);
    ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(exe + Off::ExeActiveGame), &a, sizeof a, nullptr);
    return (a >= 0 && a <= 2) ? a : -1;
}
static int g_gameIdx = 1;                       // game the tables below refer to this frame
#ifdef TR456
static const char* GameLong(int i) { return i == 0 ? "Tomb Raider IV" : i == 1 ? "Tomb Raider V" : i == 2 ? "Tomb Raider VI" : "?"; }
static const char* GameTag(int i) { return i == 0 ? "TR4" : i == 1 ? "TR5" : "TR6"; }
static const bool kIsTR456 = true;
#else
static const char* GameLong(int i) { return i == 0 ? "Tomb Raider I" : i == 1 ? "Tomb Raider II" : i == 2 ? "Tomb Raider III" : "?"; }
static const char* GameTag(int i) { return i == 0 ? "TR1" : i == 1 ? "TR2" : "TR3"; }
static const bool kIsTR456 = false;
#endif
static bool IsTR2() { return !kIsTR456 && g_gameIdx == 1; }
static bool IsTR6() { return kIsTR456 && g_gameIdx == 2; }
static const GameDef& G() { return kGames[g_gameIdx]; }
static uintptr_t GB() { return (uintptr_t)GetModuleHandleA(G().dll); }
static bool GameCodeMatches(int i) {
    uintptr_t b = (uintptr_t)GetModuleHandleA(kGames[i].dll);
    if (!b || !kGames[i].control) return false;
    const uint8_t* c = (const uint8_t*)(b + kGames[i].control);
    int n = kGames[i].controlSteal ? kGames[i].controlSteal : 15;
    // first byte may already be our jmp (FF 25) once hooked
    return memcmp(c, kGames[i].controlBytes, n) == 0 || (c[0] == 0xFF && c[1] == 0x25);
}
#ifdef TR456
static const char* Tr6MapFile();
#endif
static int ReadLevel() {
    int v = 0; uintptr_t b = GB();
#ifdef TR456
    if (IsTR6()) return Tr6MapIndex(Tr6MapFile());   // TR6: the loaded map, numbered as in kTr6Files
#endif
    if (G().levelIsByte) { uint8_t x = 0; ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(b + G().level), &x, 1, nullptr); v = x; }
    else ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(b + G().level), &v, 4, nullptr);
    return v;
}
#ifdef TR456
static const char* ObjNameTR456(int o);
#endif
static std::string PrettyObjName(int o) {
    if (o < 0 || o >= G().numObj) return "Object #" + std::to_string(o);
#ifdef TR456
    return ObjNameTR456(o);
#endif
    std::string s = G().objNames[o], r; bool up = true;
    for (char c : s) {
        if (c == '_') { r += ' '; up = false; continue; }
        r += up ? c : (char)tolower((unsigned char)c); up = false;
    }
    // strip a trailing " item"
    if (r.size() > 5 && r.compare(r.size() - 5, 5, " item") == 0) r.resize(r.size() - 5);
    return r;
}
