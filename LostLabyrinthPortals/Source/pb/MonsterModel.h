// Lost Labyrinth: Portals - monsters made in the monster editor (no Axmol in here, see CustomMonsterShape for drawing)
//
// A model is a set of filled polygons (traced from an image by MonsterBuild) that belong to movable parts
// (body, head, legs, tail ...). Every part turns / moves / scales around its pivot, children follow their
// parent. The four poses (pb::CreaturePose: idle, run, fight, dead) each have tracks per part and channel:
// a sine wave with a whole number of cycles per pose (so idle / run loop exactly, see ShapeSpriteCache) plus
// keyframes. The model also carries the game data of the monster type (stats, behaviour AI).
//
// Coordinates: model units, a 32 x 32 box centred on (0,0), y up. Top view monsters look towards +y (MainScene
// turns them for the facing), side view monsters look towards +x (MainScene mirrors them when they walk left).
//
// Saved as XML in Content/monsters/<name>.xml (see toXml / fromXml).
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace pb::mon
{

constexpr float kBox  = 32.f;   // edge of the model box (units)
constexpr int kPoses  = 4;      // pb::CreaturePose
constexpr float kFightLength = 0.6f;  // fixed: the game times the attack with 600 ms
constexpr float kDeadLength  = 2.4f;  // fixed: corpses stay 3 s on the map

struct Pt
{
    float x = 0, y = 0;
};

enum class Role : uint8_t
{
    Root = 0,  // the whole monster (part 0, no polygons)
    Body,
    Head,
    Tail,
    Leg,
    Arm,
    Wing,
    Antenna,
    Segment,  // worm / snake body segment
    Other,
    COUNT
};
std::string_view roleName(Role r);
Role roleFromName(std::string_view s);

enum class View : uint8_t
{
    Top = 0,  // seen from above, looks up (+y), turned for the facing
    Side      // seen from the side, looks right (+x), mirrored when facing left
};

enum class Channel : uint8_t
{
    Rot = 0,  // degrees, counter-clockwise
    X,        // units
    Y,
    ScaleX,   // added to 1
    ScaleY,
    Bright,   // -1 black .. 0 .. 1 white (inherited by children)
    Alpha,    // added to 1, multiplied down to the children
    COUNT
};
std::string_view channelName(Channel c);
Channel channelFromName(std::string_view s);

enum class Behavior : uint8_t
{
    Chase = 0,     // walks straight at the character once alerted (the old monsters)
    Coward,        // like Chase, but runs away below fleeHp % hit points
    HitAndRun,     // attacks, then steps back one field and comes again
    KeepDistance,  // stays `radius` fields away until the character comes close, then fights
    Wander,        // strolls around while not alerted, then chases
    Guard,         // never leaves `radius` fields around its start field
    Ambush,        // does not move until the character is within `aggro` fields, then chases fast
    Pack,          // waits until packMin monsters of its kind are near the character, then all attack
    COUNT
};
std::string_view behaviorName(Behavior b);
Behavior behaviorFromName(std::string_view s);

struct Poly
{
    std::vector<Pt> outer;               // counter-clockwise
    std::vector<std::vector<Pt>> holes;  // clockwise
    uint32_t color = 0xffffffffu;        // 0xAARRGGBB
    int part       = 1;
    // filled by triangulate(): all points (outer, then holes) and triangles as index triples
    std::vector<Pt> pts;
    std::vector<uint16_t> tris;
};

struct Part
{
    std::string name;
    Role role  = Role::Other;
    int parent = 0;  // index into Model::parts (always smaller than the own index), -1 only for the root
    Pt pivot;
    int side  = 0;  // -1 left, 1 right (legs, arms, wings)
    int index = 0;  // legs: 0 = front pair; segments: 0 = next to the head
};

struct Key
{
    float t = 0;  // 0..1 of the pose length
    float v = 0;
};

struct Track
{
    int part   = 0;
    Channel ch = Channel::Rot;
    float amp  = 0;   // amp * sin(2 pi (cycles * u + phase)), u = 0..1 over the pose
    int cycles = 1;   // whole number, so the looping poses repeat exactly
    float phase = 0;  // 0..1
    std::vector<Key> keys;  // added to the wave; smooth interpolation, wraps around in looping poses
};

struct PoseAnim
{
    float length = 1.f;  // seconds (fight / dead are fixed, see kFightLength / kDeadLength)
    std::vector<Track> tracks;
};

struct BehaviorCfg
{
    Behavior type = Behavior::Chase;
    int aggro     = 0;   // alerted when the character comes this close (fields, 0 = only the usual ways)
    int fleeHp    = 30;  // Coward: below this % of its hit points it runs away
    int wander    = 30;  // % chance per turn of a random step while not alerted
    int radius    = 3;   // Guard: fields around the start field; KeepDistance: wanted distance
    int packMin   = 2;   // Pack: monsters of the kind near the character before they attack
};

// monster type the model registers in the game (monster_type_db)
struct GameStats
{
    int id = 0;  // monster type id, 0 = first free id from 200 on
    std::string nameEn, nameDe;
    int level = 1, hitpoints = 10, attack = 40, defense = 20, strength = 3, armor = 0, speed = 1, regeneration = 0;
    bool flying      = false;
    bool randomSpawn = false;  // may appear as random monster (by level)
    int tile         = 34;     // icon in graphics/monster.png for messages
};

// how the image was turned into polygons (kept, so the editor can trace again)
struct TraceParams
{
    int colors     = 6;     // colour clusters 2..16
    int detail     = 96;    // working resolution (longer image edge in pixels) 32..256
    float simplify = 0.8f;  // Douglas-Peucker tolerance in working pixels
    int minArea    = 6;     // smaller specks are merged into their neighbours (working pixels)
    int smooth     = 1;     // Chaikin rounds 0..3
    int alphaCut   = 128;   // alpha below this = transparent
    bool keyBackground = true;  // images without alpha: the corner colour becomes transparent
    int bgTolerance    = 40;
    bool flipX = false;     // mirror the image (side view monsters must look right)
    int rotate = 0;         // 0..3 quarter turns clockwise (top view monsters must look up)
    float fill = 0.9f;      // part of the 32 x 32 box the monster fills
    bool autoRig = true;    // cut the image into parts (AutoRig) or keep one body
};

struct Model
{
    std::string name;   // file name without .xml
    std::string image;  // source image (path as the editor found it)
    View view = View::Top;
    float outline         = 0.7f;           // dark line around every polygon (units, 0 = none)
    uint32_t outlineColor = 0xff1a1410u;
    float seam            = 0.35f;          // polygons are stroked in their own colour too (closes hairline gaps)
    std::vector<Part> parts;                // [0] = root
    std::vector<Poly> polys;                // drawing order
    std::array<PoseAnim, kPoses> poses;
    BehaviorCfg behavior;
    GameStats game;
    TraceParams trace;
    std::string bodyType;  // what AutoRig recognised ("insect", "quadruped", "worm", "blob", "biped", "flyer")

    Model();
    void triangulate();       // fills Poly::pts / tris (call after changing polygons)
    void ensureRoot();        // parts[0] is the root, parent indices valid
    void fixPoseLengths();    // fight / dead lengths, sane idle / run
    int partIndex(std::string_view name) const;
};

// ------------------------------------------------------------------ animation
// world transform of one part: x' = a x + c y + tx, y' = b x + d y + ty
struct PartXf
{
    float a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0;
    float bright = 0, alpha = 1;
};
inline Pt apply(const PartXf& m, Pt p)
{
    return {m.a * p.x + m.c * p.y + m.tx, m.b * p.x + m.d * p.y + m.ty};
}

bool poseLoops(int pose);
float trackValue(const Track& tr, float u, bool loop);
// transforms of all parts `t` seconds into `pose` (fight continues as idle after kFightLength)
void evaluate(const Model& m, int pose, float t, std::vector<PartXf>& out);

// ------------------------------------------------------------------ geometry helpers
float signedArea(const std::vector<Pt>& ring);
bool pointInPoly(const Poly& p, Pt q);  // inside the outer ring and outside every hole (untransformed)
// polygon index under the point at `t` seconds into `pose` (topmost first), -1 = none
int hitTest(const Model& m, int pose, float t, Pt q);
// ear clipping with holes; appends index triples into tris (indices into the concatenation outer + holes)
void triangulate(const std::vector<Pt>& outer, const std::vector<std::vector<Pt>>& holes, std::vector<Pt>& pts,
                 std::vector<uint16_t>& tris);

// ------------------------------------------------------------------ files
std::string toXml(const Model& m);
bool fromXml(const std::string& xml, Model& m, std::string* error = nullptr);

// ------------------------------------------------------------------ shared library (game thread writes, render thread reads)
// Cmd::Creature with id CREATURE_CUSTOM carries the slot in `variant`; MainScene reads the model from here.
class Library
{
public:
    static constexpr int kSlots      = 256;
    static constexpr int kEditorSlot = 255;  // the model being edited (preview)

    static Library& get();
    // slot of a model name (new slot on first use, kEditorSlot is never handed out)
    int slotFor(const std::string& name);
    int find(const std::string& name) const;  // -1 = unknown
    void publish(int slot, std::shared_ptr<const Model> m);  // replaces the model, bumps the revision
    std::shared_ptr<const Model> model(int slot) const;
    uint32_t revision(int slot) const;
    void clear();

private:
    mutable std::mutex _mtx;
    std::array<std::shared_ptr<const Model>, kSlots> _models{};
    std::array<uint32_t, kSlots> _rev{};
    std::array<std::string, kSlots> _names{};
};

}  // namespace pb::mon
