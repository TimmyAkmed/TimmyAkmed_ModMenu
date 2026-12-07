// Interface between the menu UI (ui.inc) and the game-side code.
// Keeping it narrow lets the UI be rendered off-line for screenshots.
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include <array>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include "levelfile.inc"

struct Snap {
    int  activeGame = -1;      // 0 TR1, 1 TR2, 2 TR3
    bool versionOk = false, title = false, lara = false, hasTotal = true;
    int  level = 0;
    uint32_t igt = 0, total = 0;
    int  hp = 0, x = 0, y = 0, z = 0, room = 0, state = 0, speed = 0, fall = 0;
    float facing = 0;
    uint32_t kills = 0, ammo = 0, hits = 0, dist = 0;
    int  secrets = 0, pickups = 0, medis = 0;
    int  enemiesLeft = 0, itemsLeft = 0;
    bool camOk = false; float camYaw = 0, camPitch = 0;
    bool tr6 = false; float fx = 0, fy = 0, fz = 0;   // Tomb Raider VI: float world position
};
// Top-down map of Lara's room for the trigger overlay.
struct TrigMapView {
    int nx = 0, nz = 0, room = 0;               // sectors along x / z; index = x * nz + z
    std::vector<uint8_t> kinds;                 // low 5 bits kind (see trigmap.inc), 0x80 death, 0x40 climbable
    std::vector<uint8_t> qwop;                  // QWOP spots: bit0 low ceiling, bit1 next to a 1-2 click step
    float laraX = 0, laraZ = 0, laraYaw = 0;    // in sectors from the room corner, degrees
    bool camOk = false; float camYaw = 0, camPitch = 0;
    int hereKind = 0; std::vector<std::string> here;   // sector under Lara
};
// Learn Setup (v5.5): one game tick of a recorded setup. ret = what the launcher's input
// function returned (the game's input bits), pad = the input block it filled in (sticks, camera),
// shown = the player's own buttons, for the input overlay.
struct SetupFrame { uint32_t ret = 0, shown = 0; uint8_t pad[0x30] = {}; };
// mode: 0 idle, 1 loading to record, 2 recording, 3 loading to play, 4 playing, 5 played to the end
struct SetupRun { int mode = 0, tick = 0, total = 0, scheme = -1; uint32_t shown = 0; };
struct PracticeSave { std::string name, path; int level = -1; uint32_t time = 0; uint64_t written = 0; };
struct GameSlotInfo { int slot, level, num; uint32_t time; };
struct LevelPickup { int obj; int status; int idx = -1; };   // idx: slot in the level's item array
struct Bookmark { std::string name; int game = 1, level = 0, x = 0, y = 0, z = 0, room = 0, roty = 0; int anim[5] = {}; int speed = 0, fall = 0, gravity = 0; };
struct WeaponInfo { const char* name; int weapon, ammo; };
// Chaos mode settings (saved in trr_modmenu.ini)
struct ChaosCfg {
    bool armed = false;                                   // start chaos with the next New Game
    bool spawnOn = true;  int spawnEvery = 30, spawnMax = 6;
    bool enemySpeedOn = false; int enemySpeed = 150;      // percent
    bool tpOn = false;    int tpEvery = 45;
    bool laraSpeedOn = false; int laraEvery = 20;
    bool moonOn = false;  int moonPct = 50;               // gravity percent while airborne
    bool giftsOn = false; int giftEvery = 40;
    bool toughOn = false; int toughPct = 200;             // enemy health percent
};
struct ChaosInfo { bool active = false, supported = false; int laraPct = 100, nextSpawn = -1, nextTp = -1, nextLara = -1, nextGift = -1, alive = 0; };
// Compare timing mode
static const int kNoY = -0x7FFFFFFF;   // CompareCfg::sy unset: "Reach a spot" also needs the same room
struct CompareCfg { bool on = false; std::string saveName, savePath; /* savePath: a trick's own copy of its start save */ int goal = 0, route = 0; bool captured = false; int room = 0, sx = 0, sz = 0, anim = 0; int sy = kNoY; };
// One recorded tick of Lara. pose = her 15 body-part matrices (3x4, rotation scaled by 16384,
// offset in world units) relative to her position; mesh = index of each part's model.
struct GhostPose { std::array<int16_t, 15 * 12> m; std::array<int16_t, 15> mesh; };
struct GhostFrame { int x, y, z; int16_t roty, anim; std::shared_ptr<const GhostPose> pose; };
struct GhostMesh { std::vector<std::array<float, 3>> v; std::vector<std::array<uint16_t, 3>> tri; float c[3] = {0, 0, 0}; };
struct CompareRun { int route = 0; uint32_t ticks = 0; std::shared_ptr<std::vector<GhostFrame>> path; };
struct CompareInfo { bool running = false, pending = false; int mode = 0; uint32_t elapsed = 0; int runRoute = 0; float restartIn = -1; };
struct TrainResult { bool ok; uint32_t ticks; };
struct TrainerCfg { bool failOnDamage = false, autoRestart = true; int timeLimit = 0, delayMs = 500; };
struct AutoReloadCfg { bool on = false, onDamage = false; int delayMs = 500; };
struct GhostCfg { bool on = true; int source = 2; float fov = 80; bool calibrate = false; };   // source 0 best A, 1 best B, 2 best, 3 last
struct GhostView { float x = 0, y = 0, z = 0, yaw = 0; bool done = false; std::shared_ptr<const GhostPose> pose; std::vector<std::array<float, 3>> trail; };
// One trigger sector of the level (Triggers page).
struct TriggerEntry { int room = 0, sx = 0, sz = 0, kind = 0, timer = 0; bool oneshot = false, death = false; std::vector<std::string> actions; std::vector<int> actTypes; };
struct ActivityLine { std::string when, text; };
// Tomb Raider VI: one entry of Lara's inventory (type 2 item, 3 weapon, 4 health, 7 ammo)
// Tomb Raider VI trigger map: trigger boxes near Lara, top-down (x east, y north; z is up)
struct Tr6TrigBox { float x0 = 0, y0 = 0, x1 = 0, y1 = 0, z0 = 0, z1 = 0; bool active = false, inside = false, oriented = false; int idx = 0; };
struct Tr6TrigView { float lx = 0, ly = 0, lz = 0, range = 0, yaw = 0, camYaw = 0; bool yawOk = false, camOk = false; int total = 0; std::vector<Tr6TrigBox> boxes; };
struct Tr6Item { int slot = 0, id = 0, type = 0, count = 0; std::string name; };
// Tomb Raider VI: a character placed in the level (NL_CHARLOC node)
struct Tr6Enemy { int idx = 0, kind = 0; std::string name; float hp = 0, maxHp = 0, dist = 0; bool hasChar = false, active = false; };

/* Functions the UI expects the game side to provide (static, defined before ui.inc):
// game side (main.cpp / *.inc)
Snap ReadSnap();
const char* LevelName(int l);
void FmtIgt(char* buf, size_t n, uint32_t ticks);
std::string FmtTime(uint32_t ticks);
extern std::vector<PracticeSave> g_practice;
extern bool g_fastLoad, g_lockHp;
extern int g_hpTarget;
bool PracticeAvailable();
bool PracticeBusy();
std::string PendingText();
void CancelPending();
void RefreshPractice();
void StartCapture(const std::string& name);
void LoadPractice(int i);
bool RenamePractice(int i, const std::string& name);
void DeletePractice(int i);
std::vector<GameSlotInfo> ListGameSlots();
void LoadGameSlot(int slot);
void CopyGameSlot(int slot);
void CopyAllGameSlots();
void OpenPath(int which);           // 0 mod folder, 1 practice saves, 2 log
void SetHpNow(int v);
void RequestGive(int req);          // 1 weapons+ammo, 2 medis, 3 flares, 4 level pickups
void RequestGiveObj(int obj, int times);
std::vector<LevelPickup> ListLevelPickups();
const char* PickupName(int o);
std::vector<int> ListSpawnable();
const char* EnemyName(int o);
void RequestSpawn(int obj, int dist, int count);
int SpawnedCount();
const std::vector<ActivityLine>& Activity();
std::string CurrentStatus();       // empty when nothing recent
void CloseMenu();
std::string ModDir();
*/
// Free camera for picking a finish tile (v4.4, TR1-3).
// fType / fData per square: floor slope from the level's floor data (fType & 0x1F: 2 = tilt, 7 / 8 / 11-14 = TR3 triangles; 0 = flat).
struct FcRoom { int rx = 0, rz = 0, nx = 0, nz = 0; std::vector<int8_t> floor, ceil; std::vector<uint8_t> pit; std::vector<uint16_t> fType, fData; };
// Floor height (world y, down is +) at a point inside square i of the room, lx / lz = 0..1023 inside the square.
inline float FcFloorY(const FcRoom& m, int i, float lx, float lz) {
    float h = m.floor[i] * 256.0f;
    if (i < 0 || i >= (int)m.fType.size() || !m.fType[i]) return h;
    int t = m.fType[i], d = m.fData[i], fn = t & 0x1F, xo = 0, yo = 0;
    if (fn == 2) { xo = (int8_t)(d >> 8); yo = (int8_t)(d & 0xFF); }
    else {
        int t0 = d & 0xF, t1 = (d >> 4) & 0xF, t2 = (d >> 8) & 0xF, t3 = (d >> 12) & 0xF, adj;
        bool split1 = fn == 7 || fn == 11 || fn == 12;
        bool first = split1 ? lx <= 1024 - lz : lx <= lz;
        if (first) { adj = (t >> 10) & 0x1F; xo = t2 - t1; yo = split1 ? t0 - t1 : t3 - t2; }
        else       { adj = (t >> 5) & 0x1F;  xo = t3 - t0; yo = split1 ? t3 - t2 : t0 - t1; }
        if (adj & 0x10) adj -= 32;
        h += adj * 256.0f;
    }
    h += xo < 0 ? -xo * lz / 4 : xo * (1023 - lz) / 4;
    h += yo < 0 ? -yo * lx / 4 : yo * (1023 - lx) / 4;
    return h;
}
// Something the free camera can pick as the finish: an enemy (kind 1, done when it dies) or an item (kind 2, done when picked up).
struct FcTarget { int idx = 0, obj = 0, kind = 0; float x = 0, y = 0, z = 0; };
struct FcView { bool on = false; float pos[3] = {0, 0, 0}; float yaw = 0, pitch = 0; bool aiming = false, click = false;
                float start[3] = {0, 0, 0}; bool sel = false; int selRoom = -1, selX = 0, selZ = 0; float selY = 0;
                const std::vector<FcRoom>* rooms = nullptr;
                int selKind = 0, selItem = -1; const std::vector<FcTarget>* targets = nullptr; };
// Community browser (v7.6): one entry of the shared repository's list
struct CommEntry { int kind = 0, game = 0, level = -1, scheme = -1, cat = 0; uint32_t ticks = 0, size = 0; std::string author, name, path; };
// 3D level map (v8.1, TR1-3): the level's floors around Lara, what's left in it and its triggers.
struct MapRoom { int rx = 0, rz = 0, nx = 0, nz = 0; bool water = false;
                 std::vector<int8_t> floor, ceil; std::vector<uint8_t> kind, door; std::vector<int16_t> trig; };   // trig: index in MapData::trigs, -1 none
struct MapTrig { int room = 0, sx = 0, sz = 0, kind = 0; bool oneshot = false; int state = 0;   // state 0 nothing to check, 1 not yet, 2 done
                 std::vector<int> targets; std::string text; };
struct MapThing { int kind = 0, obj = 0, idx = 0; float x = 0, y = 0, z = 0; std::string name; };   // kind 1 enemy, 2 item
struct MapData { int level = -1; std::vector<MapRoom> rooms; std::vector<MapTrig> trigs; std::vector<MapThing> things;
                 float lara[3] = {0, 0, 0}; float laraYaw = 0; int laraRoom = -1;
                 // the rooms' real geometry and textures (from the level file): meshOf[room] = the file room drawn there
                 std::shared_ptr<const LvLevel> lv; std::vector<int> meshOf; int lvState = 0;   // 0 loading, 1 ready, 2 not found
                 bool hasFlips = false; std::shared_ptr<const GhostPose> pose; };   // pose: Lara's model as she is now
// The map shows each flip-map room in its other version (the one the game isn't using).
static bool g_mapOtherFlip = false;
// Trigger kinds shown on the maps.
enum SecKind : uint8_t { SK_Floor, SK_Wall, SK_Door, SK_Death, SK_Trigger, SK_Pad, SK_Switch, SK_Key, SK_Pickup,
                         SK_Heavy, SK_Antipad, SK_Combat, SK_Dummy, SK_Anti, SK_Other };
