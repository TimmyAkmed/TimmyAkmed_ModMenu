// ======================================================================
// Spawn enemy (v0.6). Done on the game thread, inside Control(), the same
// way the game's own triggers wake an enemy up:
//   take a free item (free list head tomb2+0x3F6BA0, next at +0x1E),
//   set object/room/position, InitialiseItem(n) [0x3C080],
//   status = active, AddActiveItem(n) [0x3C430], EnableBaddieAI(n,1) [0x55CB0].
// Only object types loaded in this level (obj+0x56 bit0) and marked as
// intelligent/AI (bit1) are offered. Objects table: tomb2+0x427380, 0x8F8 each.
// Position: a spot Lara stood on a moment ago (valid room + floor), at least
// the chosen distance away from her, facing her.
// ======================================================================
#include <cmath>
namespace Sp {
    const size_t ObjSize = 0x8F8;
    const int ObjFlags = 0x56, ObjHp = 0x4A, ObjControl = 0x18;
}
typedef void(*InitItem_t)(int16_t);
typedef void(*AddActive_t)(int16_t);
typedef int(*EnableAI_t)(int16_t, int);

struct LaraSpot { int x, y, z; int16_t room; };
static LaraSpot g_spots[512]; static int g_spotHead = 0, g_spotCount = 0, g_spotLevel = -1;
static volatile int g_spawnObj = -1;
static int g_spawnDist = 2;          // blocks (1 block = 1024 units)
static int g_spawnCount = 1;
static std::vector<int> g_spawned;   // item numbers we created (this level)

static const char* EnemyName(int o) {
    if (g_gameIdx != 1) { static std::string n; n = PrettyObjName(o); return n.c_str(); }
    switch (o) {
    case 15: return "Doberman"; case 16: return "Masked goon (white)"; case 17: return "Masked goon (blue)";
    case 18: return "Masked goon (black)"; case 19: return "Knife thrower"; case 20: return "Shotgun goon";
    case 21: return "Rat"; case 25: return "Shark"; case 26: return "Yellow moray eel"; case 27: return "Black moray eel";
    case 28: return "Barracuda"; case 29: return "Scuba diver"; case 30: return "Gunman"; case 31: return "Gunman 2";
    case 32: return "Stick goon"; case 33: return "Flamethrower goon"; case 34: return "Stick goon 2";
    case 36: return "Spider / Wolf"; case 37: return "Giant spider / Bear"; case 38: return "Crow"; case 39: return "Tiger";
    case 40: return "Bartoli"; case 41: return "Xian spearman"; case 42: return "Xian spearman 2"; case 43: return "Xian knight";
    case 45: return "Yeti"; case 46: return "Bird monster"; case 47: return "Eagle";
    case 48: return "Mercenary"; case 49: return "Mercenary 2"; case 50: return "Mercenary 3";
    case 51: return "Armed snowmobile"; case 52: return "Snowmobile driver"; case 53: return "Monk"; case 54: return "Monk 2";
    }
    return nullptr;
}
static std::vector<int> ListSpawnable() {
    std::vector<int> v; uintptr_t b = GB();
    if (!b) return v;
    for (int o = 1; o < G().numObj; ++o) {
        if (g_gameIdx == 1 && (o == 22 || o == 23)) continue;   // TR2 dragon halves: not standalone
        uint8_t fl = 0; int16_t hp = 0; uintptr_t ctl = 0;
        uintptr_t ob = b + G().objects + o * Sp::ObjSize;
        if (!SafeRead(ob + Sp::ObjFlags, fl)) break;
        SafeRead(ob + Sp::ObjHp, hp); SafeRead(ob + Sp::ObjControl, ctl);
        if ((fl & 1) && (fl & 2) && hp > 0 && ctl) v.push_back(o);
    }
    return v;
}

// Called every Control() frame: remember where Lara has been standing.
static void RecordLaraSpot() {
    uintptr_t b = GB(), lara = 0; int level = ReadLevel() + g_gameIdx * 1000;
    if (level != g_spotLevel) { g_spotLevel = level; g_spotCount = 0; g_spawned.clear(); }
    if (!SafeRead(b + G().laraItem, lara) || !lara) return;
    LaraSpot s; uint16_t fl = 0;
    if (!SafeRead(lara + Off::X, s.x) || !SafeRead(lara + Off::Y, s.y) || !SafeRead(lara + Off::Z, s.z) ||
        !SafeRead(lara + 0x1C, s.room) || !SafeRead(lara + Off::Flags, fl)) return;
    if (fl & 8) return;                                  // in the air: not a floor spot
    if (g_spotCount) {
        const LaraSpot& p = g_spots[(g_spotHead + 511) & 511];
        long long dx = s.x - p.x, dz = s.z - p.z, dy = s.y - p.y;
        if (dx * dx + dz * dz + dy * dy > 8192LL * 8192LL) g_spotCount = 0;   // teleport / load: forget old path
        else if (dx * dx + dz * dz + dy * dy < 128LL * 128LL) return;          // hasn't moved much
    }
    g_spots[g_spotHead] = s; g_spotHead = (g_spotHead + 1) & 511;
    if (g_spotCount < 512) ++g_spotCount;
}

static void ProcessSpawn() {
    int obj = g_spawnObj; if (obj < 0) return;
    g_spawnObj = -1;
    uintptr_t b = GB(), lara = 0, items = 0;
    const GameDef& d = G();
    if (!SafeRead(b + d.laraItem, lara) || !lara || !SafeRead(b + d.items, items) || !items) {
        Status("Spawn failed: Lara not loaded."); return; }
    int lx = *(int*)(lara + 0x58), ly = *(int*)(lara + 0x5C), lz = *(int*)(lara + 0x60);
    // Most recent remembered spot that is far enough away.
    LaraSpot spot{lx, ly, lz, *(int16_t*)(lara + 0x1C)}; bool found = false;
    long long want = (long long)g_spawnDist * 1024;
    for (int i = 1; i <= g_spotCount; ++i) {
        const LaraSpot& s = g_spots[(g_spotHead - i) & 511];
        long long dx = s.x - lx, dz = s.z - lz;
        if (dx * dx + dz * dz >= want * want) { spot = s; found = true; break; }
    }
    int made = 0;
    for (int k = 0; k < g_spawnCount; ++k) {
        int16_t n = *(int16_t*)(b + d.nextItemFree);
        if (n < 0) { Status("Spawn: no free item slots left in this level."); break; }
        uint8_t* it = (uint8_t*)(items + n * It::ItemSize);
        *(int16_t*)(b + d.nextItemFree) = *(int16_t*)(it + 0x1E);
        memset(it, 0, It::ItemSize);
        *(int16_t*)(it + 0x10) = (int16_t)obj;
        *(int16_t*)(it + 0x1C) = spot.room;
        // spread several enemies sideways a little
        *(int*)(it + 0x58) = spot.x + (k ? ((k & 1) ? 1 : -1) * 256 * ((k + 1) / 2) : 0);
        *(int*)(it + 0x5C) = spot.y;
        *(int*)(it + 0x60) = spot.z;
        double ang = atan2((double)(lx - spot.x), (double)(lz - spot.z));
        *(int16_t*)(it + 0x66) = (int16_t)(int)(ang * 32768.0 / 3.14159265358979);
        *(int16_t*)(it + 0x2E) = -1;                     // carries nothing
        ((InitItem_t)(b + d.initItem))(n);
        *(int16_t*)(it + 0x2C) |= 0x3E00;                // fully triggered, like an activated enemy
        *(uint32_t*)(it + 8) = 0;                        // touch bits
        uint16_t& st = *(uint16_t*)(it + 0x1E4);
        st = (uint16_t)((st & ~6) | 2);                  // status = active
        if (d.addActive) ((AddActive_t)(b + d.addActive))(n);
        else {   // TR1 has AddActiveItem inlined: do the same here
            uintptr_t ctl = *(uintptr_t*)(b + d.objects + obj * Sp::ObjSize + Sp::ObjControl);
            if (!ctl) st &= ~6;
            else if (!(st & 1)) { st |= 1; *(int16_t*)(it + 0x20) = *(int16_t*)(b + d.activeHead); *(int16_t*)(b + d.activeHead) = n; }
        }
        ((EnableAI_t)(b + d.enableAI))(n, 1);
        g_spawned.push_back(n); ++made;
        Log("Spawned obj %d as item %d at %d,%d,%d room %d (hp %d)", obj, n, *(int*)(it + 0x58), spot.y, spot.z, spot.room,
            *(int16_t*)(it + 0x26));
    }
    if (made) {
        const char* nm = EnemyName(obj);
        std::string s = std::string("Spawned ") + std::to_string(made) + "x " + (nm ? nm : ("enemy #" + std::to_string(obj)).c_str());
        if (!found) s += " (on Lara: walk around a bit first so it can appear further away)";
        Status(s);
    }
}

