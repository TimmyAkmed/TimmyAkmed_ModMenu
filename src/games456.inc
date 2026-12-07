// ======================================================================
// Tomb Raider IV-VI Remastered (tomb456.exe, tomb4/5/6.dll), first port (v3.0).
// Addresses are offsets into each game dll. Found by hand in tomb4.dll and
// matched in tomb5.dll (same engine: ITEM_INFO 0x24C8 bytes, ROOM 0x130,
// LARA_INFO 0x1C0 with lara_item right after it).
//   ControlPhase(nframes, demo)      tomb4+0x101E0   tomb5+0xDB00
//   lara (LARA_INFO, item_number at +0) 0x4F3D80    0x4EE680
//   lara_item (ITEM_INFO*)           0x4F3F40        0x4EE840
//   gfCurrentLevel (u8)              0x664F10        0x65EB80
//   items (ITEM_INFO*)               0x69ABE0        0x66D0E8
//   rooms (ROOM*), number_rooms      0x664F08/0x661750  0x65EB68/0x65B230
//   ItemNewRoom(item, room)          0x407C0         0x46560
//   GameTimer (total, ticks)         0x66100C        0x65AB18
//   savegame.Level.Timer             0x68F3A4        0x65EDE4
//   savegame.Game stats (0x18)       0x68F38C        0x65EDCC
//   host interface pointer           0x664E48        0x66D0E0
//   savegame struct (0xA470)         0x68F160        0x65EBA0   (+0x22C game timer, +0x26B level)
//   sgSaveGame()                     0x7DB40         0x7FB40
//   SaveToSlot(slot) -> host+0xC8    0xA62B0         0x9EF90
//   floor_data (int16*)              0x664510        0x65EAA0   (ROOM +0x10 FLOOR_INFO* 12 bytes, +0x6C flags)
//   TestTriggers(data, heavy, flags) 0x12FC0         0x10CF0
//   camera (pos, target at +0x10)    0x664D80        0x66D020
//   object name table (char*[])      0x12B870        0x127490
//   objects (OBJECT, 0xED0 each; +0x50 bit 0 = loaded in this level)
//   LARA_INFO +0x172 puzzle item counts (u8), +0x180 key bits (u16)
// There is no level timer in TR4/TR5 (0x68F3A4 is the race timer), so the
// menu times the level itself from GameTimer.
// ======================================================================
static const char* const kTr4Levels[] = {
    "Title", "Angkor Wat", "Race for the Iris", "The Tomb of Seth", "Burial Chambers", "Valley of the Kings", "KV5",
    "Temple of Karnak", "The Great Hypostyle Hall", "Sacred Lake", "(unused)", "Tomb of Semerkhet", "Guardian of Semerkhet",
    "Desert Railroad", "Alexandria", "Coastal Ruins", "Pharos, Temple of Isis", "Cleopatra's Palaces", "Catacombs",
    "Temple of Poseidon", "The Lost Library", "Hall of Demetrius", "City of the Dead", "Trenches", "Chambers of Tulun",
    "Street Bazaar", "Citadel Gate", "Citadel", "The Sphinx Complex", "(unused)", "Underneath the Sphinx",
    "Menkaure's Pyramid", "Inside Menkaure's Pyramid", "The Mastabas", "The Great Pyramid", "Khufu's Queens Pyramids",
    "Inside the Great Pyramid", "Temple of Horus", "Temple of Horus (2)", "Office", "The Times Exclusive"};
static const char* const kTr5Levels[] = {
    "Title", "Streets of Rome", "Trajan's Markets", "The Colosseum", "The Base", "The Submarine", "Deepsea Dive",
    "Sinking Submarine", "Gallows Tree", "Labyrinth", "Old Mill", "The 13th Floor", "Escape with the Iris",
    "Security Breach", "Red Alert!"};
// TR6 "levels" are its map files; the menu numbers them in story order (0 = main menu).
static const char* const kTr6Files[] = {"FRONTEND", "PARIS1", "PARIS1A", "PARIS1B", "PARIS1C", "PARIS2_1", "PARIS2_2", "PARIS2_3", "PARIS2B", "PARIS2C", "PARIS2D", "PARIS2E", "PARIS2F", "PARIS2G", "PARIS2H", "PARIS3", "PARIS4", "PARIS4A", "PARIS5", "PARIS5A", "PARIS5_1", "PARIS5_2", "PARIS5_3", "PARIS5_4", "PARIS5_5", "PARIS6", "PRAGUE1", "PRAGUE2", "PRAGUE3", "PRAGUE3A", "PRAGUE4", "PRAGUE4A", "PRAGUE5", "PRAGUE5A", "PRAGUE6", "PRAGUE6A"};
static const char* const kTr6Levels[] = {"Main menu", "Parisian Back Streets", "Derelict Apartment Block", "Industrial Rooftops", "Margot Carvier's Apartment", "Parisian Ghetto (1)", "Parisian Ghetto (2)", "Parisian Ghetto (3)", "The Serpent Rouge", "Rennes' Pawnshop", "Willowtree Herbalist", "St. Aicard's Church", "Caf\xC3\xA9 Metro", "St. Aicard's Graveyard", "Bouchard's Hideout", "Louvre Storm Drains", "Louvre Galleries", "Galleries Under Siege", "Tomb of Ancients", "The Archaeological Dig", "The Hall of Seasons", "Neptune's Hall", "Wrath of the Beast", "The Sanctuary of Flame", "The Breath of Hades", "Von Croy's Apartment", "The Strahov Fortress", "The Bio-Research Facility", "The Sanitarium", "Maximum Containment Area", "Aquatic Research Area", "The Vault of Trophies", "Boaz Returns", "The Lost Domain", "Eckhardt's Lab", "Eckhardt's Lab (finale)"};

// LARA_INFO offsets (same in TR4 and TR5): weapons +0x160.., puzzle items +0x172..,
// medipacks/flares +0x18A.., ammo +0x190..
static const InvField kTr4Inv[] = {
    {349, 0x160, 0, 0}, {351, 0x161, 0, 0}, {353, 0x162, 0, 0}, {356, 0x163, 0, 0}, {361, 0x165, 0, 0}, {366, 0x166, 0, 0},
    {352, 0x192, 1, 30}, {367, 0x194, 1, 6}, {354, 0x196, 1, 36}, {355, 0x198, 1, 36},
    {362, 0x19C, 1, 4}, {363, 0x19E, 1, 4}, {364, 0x1A0, 1, 4}, {357, 0x1A2, 1, 10}, {358, 0x1A4, 1, 10}, {359, 0x1A6, 1, 10},
    {369, 0x18A, 1, 1}, {368, 0x18C, 1, 1}, {373, 0x18E, 1, 12},
};
static const InvField kTr5Inv[] = {
    {334, 0x160, 0, 0}, {336, 0x161, 0, 0}, {338, 0x162, 0, 0}, {341, 0x163, 0, 0}, {345, 0x164, 0, 0}, {347, 0x166, 0, 0},
    {337, 0x192, 1, 30}, {348, 0x194, 1, 6}, {339, 0x196, 1, 36}, {340, 0x198, 1, 36}, {346, 0x19A, 1, 30},
    {342, 0x1A2, 1, 10}, {343, 0x1A4, 1, 10},
    {350, 0x18A, 1, 1}, {349, 0x18C, 1, 1}, {355, 0x18E, 1, 12},
};

static GameDef MakeTr4() {
    GameDef d{};
    d.dll = "tomb4.dll"; d.ext = ".tr4save"; d.shortName = "TR4";
    d.control = 0x101E0; { const uint8_t c[15] = {0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x81,0xEC,0xE8,0x01,0x00,0x00}; memcpy(d.controlBytes, c, 15); }
    d.hostPtr = 0x664E48;
    d.laraItem = 0x4F3F40; d.laraNum = 0x4F3D80; d.laraInfo = 0x4F3D80;
    d.level = 0x664F10; d.levelIsByte = 1;
    d.stats = 0x68F38C; d.levelTimer = 0x68F3A4; d.gameTimer = 0x66100C;
    d.items = 0x69ABE0; d.objects = 0x69AC00; d.roomCount = 0x661750; d.roomsPtr = 0x664F08;
    d.itemNewRoom = 0x407C0;
    d.floorData = 0x664510; d.testTriggers = 0x12FC0; d.camera = 0x664D80; d.itemCount = 0x661754;
    d.createSaveInfo = 0x7DB40; d.saveToSlot = 0xA62B0; d.saveGame = 0x68F160; d.blobTime = 0x22C; d.blobLevel = 0x26B;
    d.levels = kTr4Levels; d.numLevels = (int)(sizeof(kTr4Levels) / sizeof(kTr4Levels[0]));
    d.objNamePtrs = 0x12B870; d.numObj = 465;
    d.meshes = 0x664E38; d.laraMeshPtrs = 0x4F3DD8;   // ghost: mesh pointer array (2 per mesh), lara.mesh_ptrs
    d.weapons[0] = {"Pistols", 349, 0}; d.weapons[1] = {"Uzis", 351, 352}; d.weapons[2] = {"Shotgun", 353, 354};
    d.weapons[3] = {"Crossbow", 356, 357}; d.weapons[4] = {"Grenade gun", 361, 362}; d.weapons[5] = {"Revolver", 366, 367};
    d.numWeapons = 6;
    d.smallMedi = 369; d.largeMedi = 368; d.flares = 373;
    d.inv = kTr4Inv; d.numInv = (int)(sizeof(kTr4Inv) / sizeof(kTr4Inv[0]));
    d.puzzle0 = 175; d.numPuzzles = 12; d.key0 = 203; d.numKeys = 12;
    return d;
}
static GameDef MakeTr5() {
    GameDef d{};
    d.dll = "tomb5.dll"; d.ext = ".tr5save"; d.shortName = "TR5";
    d.control = 0xDB00; { const uint8_t c[15] = {0x40,0x53,0x55,0x56,0x41,0x54,0x41,0x55,0x48,0x81,0xEC,0xF0,0x01,0x00,0x00}; memcpy(d.controlBytes, c, 15); }
    d.hostPtr = 0x66D0E0;
    d.laraItem = 0x4EE840; d.laraNum = 0x4EE680; d.laraInfo = 0x4EE680;
    d.level = 0x65EB80; d.levelIsByte = 1;
    d.stats = 0x65EDCC; d.levelTimer = 0x65EDE4; d.gameTimer = 0x65AB18;
    d.items = 0x66D0E8; d.objects = 0x697100; d.roomCount = 0x65B230; d.roomsPtr = 0x65EB68;
    d.itemNewRoom = 0x46560;
    d.floorData = 0x65EAA0; d.testTriggers = 0x10CF0; d.camera = 0x66D020; d.itemCount = 0x65B234;
    d.createSaveInfo = 0x7FB40; d.saveToSlot = 0x9EF90; d.saveGame = 0x65EBA0; d.blobTime = 0x22C; d.blobLevel = 0x26B;
    d.levels = kTr5Levels; d.numLevels = (int)(sizeof(kTr5Levels) / sizeof(kTr5Levels[0]));
    d.objNamePtrs = 0x127490; d.numObj = 460;
    d.meshes = 0x65EB70; d.laraMeshPtrs = 0x4EE6D8;
    d.weapons[0] = {"Pistols", 334, 0}; d.weapons[1] = {"Uzis", 336, 337}; d.weapons[2] = {"Shotgun", 338, 339};
    d.weapons[3] = {"Grappling gun", 341, 342}; d.weapons[4] = {"HK gun", 345, 346}; d.weapons[5] = {"Revolver", 347, 348};
    d.numWeapons = 6;
    d.smallMedi = 350; d.largeMedi = 349; d.flares = 355;
    d.inv = kTr5Inv; d.numInv = (int)(sizeof(kTr5Inv) / sizeof(kTr5Inv[0]));
    d.puzzle0 = 172; d.numPuzzles = 8; d.key0 = 196; d.numKeys = 8;
    return d;
}
// Tomb Raider VI (Angel of Darkness) is another engine: C++ actors with float positions and
// Pawn (AMX) scripts. Found through the script natives table (name, function) in tomb6.dll:
//   per-frame game update (void)      tomb6+0xBCDD0   (14 bytes stolen)
//   player actor (ptr)                tomb6+0xCB3238  +0x40 x, +0x44 y, +0x48 z (floats)
//                                     +0x1F0 -> character data, +0xD64 life points (float)
//   GetCurrentLevel (u8)              tomb6+0x561C5BC, current map struct (ptr) +0x4CC6198 (+0x80 map name)
//   GetTime frame counter (60/s)      tomb6+0x561D2F4
static GameDef MakeTr6() {
    GameDef d{};
    d.dll = "tomb6.dll"; d.ext = ".tr6save"; d.shortName = "TR6";
    d.control = 0xBCDD0; d.controlSteal = 14;
    { const uint8_t c[14] = {0x48,0x83,0xEC,0x28,0x48,0x89,0x5C,0x24,0x30,0x48,0x89,0x7C,0x24,0x20}; memcpy(d.controlBytes, c, 14); }
    d.level = 0x561C5BC; d.levelIsByte = 1;
    d.hostPtr = 0x3A6620; d.tr6Player = 0xCB3238; d.tr6Map = 0x4CC6198; d.tr6Timer = 0x561D2F4;
    d.levels = kTr6Levels; d.numLevels = (int)(sizeof(kTr6Levels) / sizeof(kTr6Levels[0]));
    d.blobLevel = 0x10; d.blobTime = 8;
    return d;
}
// Map file -> level name (the menu shows both, so a wrong guess is easy to spot)
static int Tr6MapIndex(const char* m) {
    for (int i = 0; i < (int)(sizeof(kTr6Files) / sizeof(kTr6Files[0])); ++i) if (_stricmp(kTr6Files[i], m) == 0) return i;
    return -1;
}
static const char* Tr6MapTitle(const char* m) { int i = Tr6MapIndex(m); return i >= 0 ? kTr6Levels[i] : nullptr; }
static const GameDef kGames[3] = {MakeTr4(), MakeTr5(), MakeTr6()};
