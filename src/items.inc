// ======================================================================
// Give items (v0.5, all games since v1.0). Calls the game's own
// Inv_AddItem(object id) between two frames, exactly like picking an item up,
// after showing the spinning pickup display (obj, item* or null).
// Items in the level: array at [G().items], 0xE50 bytes each, count at
// G().itemCount, object id at +0x10, status bits at +0x1E4.
// TR2 also runs its level pickup reactions and the 3-secrets reward.
// ======================================================================
namespace It {
    const uintptr_t T2Secrets = 0x4FA600;        // u16 bitmask in the TR2 live stats
    const size_t ItemSize = Off::ItemSize;
    const int OffObj = 0x10, OffFlags = Off::Flags;
}
typedef int(*AddItem_t)(int);
typedef void(*DisplayPickup_t)(int, void*);
typedef void(*PickupEvents_t)(int);
typedef void(*SecretsReward_t)(int, int);
static volatile int g_giveRequest = 0;  // 1 weapons, 2 medis, 3 flares, 4 level pickups, 5 one object
static int g_giveObj = 0, g_giveTimes = 1;

static bool IsSecretObj(int o) { return IsTR2() && o >= 190 && o <= 192; }
// Objects that can be picked up (and so given). Per game.
static bool IsPickup(int o) {
#ifdef TR456
    for (int i = 0; i < G().numInv; ++i) if (G().inv[i].obj == o) return true;
    return o >= G().puzzle0 && o < G().puzzle0 + G().numPuzzles;
#endif
    switch (g_gameIdx) {
    case 0: return (o >= 84 && o <= 94 && o != 88 && o != 92) || (o >= 110 && o <= 113) || o == 126 ||
                   (o >= 129 && o <= 132) || o == 141 || o == 142 || o == 143 || o == 144;
    case 1: return (o >= 135 && o <= 151) || (o >= 174 && o <= 177) || (o >= 193 && o <= 196) || o == 205 || o == 206
                   || (o >= 190 && o <= 192);
    default: return (o >= 160 && o <= 178) || (o >= 205 && o <= 208) || (o >= 224 && o <= 227) ||
                    o == 236 || o == 237 || (o >= 240 && o <= 243);
    }
}
#ifdef TR456
// "SHOTGUN_AMMO1_ITEM" -> "Shotgun ammo1", read from the dll's own object name table.
static const char* ObjNameTR456(int o) {
    static char buf[16][64]; static int k = 0;
    uintptr_t p = 0; char raw[48] = {};
    if (!G().objNamePtrs || o < 0 || o >= G().numObj || !SafeRead(GB() + G().objNamePtrs + (uintptr_t)o * 8, p) || !p ||
        !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)p, raw, sizeof raw - 1, nullptr)) return "Item";
    char* b = buf[k = (k + 1) & 15]; std::string s = raw;
    if (s.size() > 5 && s.compare(s.size() - 5, 5, "_ITEM") == 0) s.resize(s.size() - 5);
    for (size_t i = 0; i < s.size(); ++i) s[i] = s[i] == '_' ? ' ' : (char)(i ? tolower((unsigned char)s[i]) : s[i]);
    snprintf(b, 64, "%s", s.c_str()); return b;
}
#endif
static const char* PickupName(int o) {
    for (int i = 0; i < G().numWeapons; ++i) if (G().weapons[i].weapon == o) return G().weapons[i].name;
    if (o == G().smallMedi) return "Small medipack";
    if (o == G().largeMedi) return "Large medipack";
    if (G().flares && o == G().flares) return "Flares";
#ifdef TR456
    for (int i = 0; i < G().numWeapons; ++i) if (G().weapons[i].ammo == o) {
        static char b[4][64]; static int k = 0; k = (k + 1) & 3;
        snprintf(b[k], 64, "%s ammo", G().weapons[i].name); return b[k]; }
    if (o >= G().puzzle0 && o < G().puzzle0 + G().numPuzzles) { static char b[4][32]; static int k = 0; k = (k + 1) & 3;
        snprintf(b[k], 32, "Puzzle item %d", o - G().puzzle0 + 1); return b[k]; }
    if (o >= G().key0 && o < G().key0 + G().numKeys) { static char b[4][32]; static int k = 0; k = (k + 1) & 3;
        snprintf(b[k], 32, "Key %d", o - G().key0 + 1); return b[k]; }
    return ObjNameTR456(o);
#endif
    switch (g_gameIdx) {
    case 0:
        if (o == 89) return "Shotgun shells"; if (o == 90) return "Magnum clips"; if (o == 91) return "Uzi clips";
        if (o >= 110 && o <= 113) return "Puzzle item"; if (o == 126) return "Lead bar";
        if (o >= 129 && o <= 132) return "Key"; if (o == 143 || o == 144) return "Scion piece";
        return "Quest item";
    case 1: {
        static const char* a[] = {"Pistol ammo","Shotgun shells","Auto pistol clips","Uzi clips","Harpoons","M16 clips","Grenades"};
        if (o >= 142 && o <= 148) return a[o - 142];
        if (o >= 174 && o <= 177) return "Puzzle item";
        if (o >= 193 && o <= 196) return "Key";
        if (o == 190) return "Secret (gold dragon)";
        if (o == 191) return "Secret (jade dragon)";
        if (o == 192) return "Secret (stone dragon)";
        return "Quest item"; }
    default: {
        static const char* a[] = {"Pistol ammo","Shotgun shells","Desert Eagle clips","Uzi clips","Harpoons","MP5 clips",
                                  "Rockets","Grenades"};
        if (o >= 168 && o <= 175) return a[o - 168];
        if (o >= 205 && o <= 208) return "Puzzle item";
        if (o >= 224 && o <= 227) return "Key";
        if (o >= 240 && o <= 243) return "Artifact";
        return "Quest item"; }
    }
}
// Puzzle items (TR1 lead bar included).
static bool IsPuzzleObj(int o) {
#ifdef TR456
    return o >= G().puzzle0 && o < G().puzzle0 + G().numPuzzles;
#endif
    switch (g_gameIdx) {
    case 0: return (o >= 110 && o <= 113) || o == 126;
    case 1: return o >= 174 && o <= 177;
    default: return o >= 205 && o <= 208;
    }
}
// Puzzle items, keys and quest pickups (scions, artefacts, the lead bar...)
static bool IsQuestObj(int o) {
    if (IsPuzzleObj(o)) return true;
#ifndef TR456
    switch (g_gameIdx) {
    case 0: return (o >= 129 && o <= 132) || (o >= 141 && o <= 146);
    case 1: return (o >= 193 && o <= 196) || o == 205 || o == 206;
    default: return (o >= 224 && o <= 227) || o == 236 || o == 237 || (o >= 240 && o <= 243);
    }
#else
    return false;
#endif
}
#ifdef TR456
// Objects Lara can pick up (TR4 / TR5 object numbers): puzzle items, keys, pickups and their
// combo halves, quest items, crowbar etc., weapons, ammo, medipacks, flares, lasersight, binoculars.
static bool IsPickup456(int o) {
    if (g_gameIdx == 0)
        return (o >= 175 && o <= 242) || o == 246 || (o >= 248 && o <= 257) || (o >= 349 && o <= 359) ||
               (o >= 361 && o <= 364) || (o >= 366 && o <= 372);
    return (o >= 172 && o <= 231) || (o >= 235 && o <= 240) || (o >= 334 && o <= 343) || (o >= 345 && o <= 354);
}
#endif
static std::vector<LevelPickup> ListLevelPickups() {
    std::vector<LevelPickup> v;
#ifdef TR456
    {   // TR4/5: a level pickup is gone once picked up: status invisible, or flags (+0x2C)
        // IFL_CLEARBODY 0x8000 (KillItem on a level item)
        uintptr_t b = GB(), items = 0; int count = 0;
        if (!b || !SafeRead(b + G().items, items) || !items || !SafeRead(b + G().itemCount, count)) return v;
        if (count < 0 || count > 1024) return v;
        for (int i = 0; i < count; ++i) {
            uintptr_t it = items + (uintptr_t)i * It::ItemSize; int16_t obj = 0; uint8_t fl = 0; uint16_t f2 = 0;
            if (!SafeRead(it + 0x10, obj)) break;
            SafeRead(it + It::OffFlags, fl); SafeRead(it + 0x2C, f2);
            int status = (fl >> 1) & 3;
            if (IsPickup456(obj) && status != 3 && !(f2 & 0x8000)) v.push_back({obj, status, i});
        }
        return v;
    }
#endif
    uintptr_t b = GB(), items = 0; int count = 0;
    if (!b || !SafeRead(b + G().items, items) || !items || !SafeRead(b + G().itemCount, count)) return v;
    if (count < 0 || count > 1024) return v;
    for (int i = 0; i < count; ++i) {
        int16_t obj = 0; uint8_t fl = 0;
        if (!SafeRead(items + i * It::ItemSize + It::OffObj, obj)) break;
        SafeRead(items + i * It::ItemSize + It::OffFlags, fl);
        int status = (fl >> 1) & 3;          // 3 = invisible (already picked up)
        if (IsPickup(obj) && status != 3) v.push_back({obj, status, i});
    }
    return v;
}

// Runs inside the Control() hook (game thread, between frames).
#ifdef TR456
// Is this object type loaded in the current level (OBJECT+0x50 bit 0)?
static bool ObjLoaded(int o) {
    uint8_t f = 0; return o > 0 && o < G().numObj && SafeRead(GB() + G().objects + (uintptr_t)o * 0xED0 + 0x50, f) && (f & 1);
}
// Puzzle items and keys this level has loaded (other slots would show as untextured items).
static std::vector<int> LevelQuestObjs() {
    std::vector<int> v;
    for (int i = 0; i < G().numPuzzles; ++i) if (ObjLoaded(G().puzzle0 + i)) v.push_back(G().puzzle0 + i);
    for (int i = 0; i < G().numKeys; ++i) if (ObjLoaded(G().key0 + i)) v.push_back(G().key0 + i);
    return v;
}
#define HAVE_QUEST_OBJS
// TR4-6: inventory lives in LARA_INFO as plain counters, so giving = writing them.
static int GiveObjTR456(int obj, int times) {
    uintptr_t lara = GB() + G().laraInfo;
    if (obj >= G().key0 && obj < G().key0 + G().numKeys) {
        if (!ObjLoaded(obj)) return 0;
        *(uint16_t*)(lara + 0x180) |= (uint16_t)(1u << (obj - G().key0)); return 1;
    }
    if (obj >= G().puzzle0 && obj < G().puzzle0 + G().numPuzzles) {
        if (!ObjLoaded(obj)) return 0;
        int8_t* c = (int8_t*)(lara + 0x172 + (obj - G().puzzle0)); *c = (int8_t)std::min(99, *c + times); return 1;
    }
    for (int i = 0; i < G().numInv; ++i) {
        const InvField& f = G().inv[i]; if (f.obj != obj) continue;
        if (f.kind == 0) { *(uint8_t*)(lara + f.off) |= 9; return 1; }       // W_PRESENT | W_AMMO1
        int16_t* c = (int16_t*)(lara + f.off);
        if (*c != -1) *c = (int16_t)std::min(30000, *c + f.per * times);    // -1 = unlimited, leave it
        return 1;
    }
    return 0;
}
#endif
#ifndef HAVE_QUEST_OBJS
static std::vector<int> LevelQuestObjs() { return {}; }
#endif
// v8: take a level pickup out of the world once it's been given, like the game does when
// Lara picks it up: status IS_INVISIBLE (not drawn, can't be picked up again).
static void HideLevelItem(int idx) {
    uintptr_t b = GB(), items = 0;
    if (idx < 0 || !b || !SafeRead(b + G().items, items) || !items) return;
    uint8_t* fl = (uint8_t*)(items + (uintptr_t)idx * It::ItemSize + It::OffFlags);
    uint8_t v = 0; if (!SafeRead((uintptr_t)fl, v)) return;
    *fl = (uint8_t)((v & ~6) | 6);
}
static void ProcessGiveRequest() {
    int req = g_giveRequest; if (!req) return;
    g_giveRequest = 0;
#ifdef TR456
    {
        const GameDef& d = G(); int n = 0;
        if (req == 1) {
            for (int i = 0; i < d.numWeapons; ++i) { n += GiveObjTR456(d.weapons[i].weapon, 1); if (d.weapons[i].ammo) n += GiveObjTR456(d.weapons[i].ammo, 5); }
            for (int i = 0; i < d.numInv; ++i)       // the other ammo types too
                if (d.inv[i].kind == 1 && d.inv[i].obj != d.smallMedi && d.inv[i].obj != d.largeMedi && d.inv[i].obj != d.flares) {
                    bool main = false; for (int k = 0; k < d.numWeapons; ++k) main |= d.weapons[k].ammo == d.inv[i].obj;
                    if (!main) n += GiveObjTR456(d.inv[i].obj, 5);
                }
            Status("Gave all weapons + ammo.");
        } else if (req == 2) { n += GiveObjTR456(d.smallMedi, 5) + GiveObjTR456(d.largeMedi, 5); Status("Gave 5 small + 5 large medipacks."); }
        else if (req == 3) { n += GiveObjTR456(d.flares, 1); Status("Gave flares."); }
        else if (req == 5) {
            n += GiveObjTR456(g_giveObj, g_giveTimes);
            Status(std::string("Gave ") + (g_giveTimes > 1 ? std::to_string(g_giveTimes) + "x " : "") + PickupName(g_giveObj) + ".");
        } else if (req == 6) {
            for (int o : LevelQuestObjs()) n += GiveObjTR456(o, 1);
            for (auto& p : ListLevelPickups()) for (int o : LevelQuestObjs()) if (p.obj == o) HideLevelItem(p.idx);
            Status(n ? "Gave this level's puzzle items and keys." : std::string("This level has no puzzle items or keys."));
        }
        Log("Give request %d: %d fields changed", req, n);
        return;
    }
#endif
    uintptr_t b = GB();
    const GameDef& d = G();
    AddItem_t add = (AddItem_t)(b + d.addItem);
    DisplayPickup_t show = (DisplayPickup_t)(b + d.showPickup);
    PickupEvents_t events = d.pickupEvents ? (PickupEvents_t)(b + d.pickupEvents) : nullptr;
    int n = 0;
    // Same order as the game's own pickup code: show the spinning item, then add it.
    auto give = [&](int obj, int times) {
        show(obj, nullptr);
        if (events) events(obj);
        for (int i = 0; i < times; ++i) { add(obj); ++n; }
    };
    if (req == 1) {
        for (int i = 0; i < d.numWeapons; ++i) give(d.weapons[i].weapon, 1);
        for (int i = 0; i < d.numWeapons; ++i) if (d.weapons[i].ammo) give(d.weapons[i].ammo, 10);
        Status("Gave all weapons + ammo.");
    } else if (req == 2) {
        give(d.smallMedi, 5); give(d.largeMedi, 5); Status("Gave 5 small + 5 large medipacks.");
    } else if (req == 3) {
        if (d.flares) { give(d.flares, 2); Status("Gave flares."); }
    } else if (req == 5) {
        give(g_giveObj, g_giveTimes);
        Status(std::string("Gave ") + (g_giveTimes > 1 ? std::to_string(g_giveTimes) + "x " : "") + PickupName(g_giveObj) + ".");
    } else if (req == 4) {
        auto v = ListLevelPickups();
        uint16_t before = 0; if (g_gameIdx == 1) SafeRead(b + It::T2Secrets, before);
        for (auto& p : v) { give(p.obj, 1); HideLevelItem(p.idx); }
        if (g_gameIdx == 1 && d.secretsReward) {
            // Like the game: when the 3rd secret is found, grant the secrets reward.
            uint16_t after = 0; SafeRead(b + It::T2Secrets, after);
            auto cnt = [](uint16_t m) { return (m & 1) + ((m >> 1) & 1) + ((m >> 2) & 1); };
            if (cnt(before) < 3 && cnt(after) >= 3) ((SecretsReward_t)(b + d.secretsReward))(ReadLevel(), 1);
        }
        Status("Gave " + std::to_string(v.size()) + " pickups from this level.");
    } else if (req == 6) {
        int k = 0;
        for (auto& p : ListLevelPickups()) if (IsQuestObj(p.obj)) { give(p.obj, 1); HideLevelItem(p.idx); ++k; }
        Status(k ? "Gave " + std::to_string(k) + " puzzle item" + (k > 1 ? "s and keys" : " or key") + " from this level." : std::string("No puzzle items or keys left in this level."));
    }
    Log("Give request %d: %d items added", req, n);
}
