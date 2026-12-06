// Lost Labyrinth: Portals - example models of the mesh editor, see MeshExamples.h.
// Coordinates: model units, one map field = 32, (0,0,0) = middle of the field on the floor, z up, looking
// towards +y. Solids are placed in the rest pose (world coordinates), parts turn around their pivots.
// The built-in shapes (Spider3DShape.cpp, Antlion3DShape.cpp ...) were the templates: same proportions and
// colours, the animations are rebuilt with waves and keys on the part channels.
#include "game/MeshExamples.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ll::meshex
{
using namespace pb::mon;

uint32_t argb(int r, int g, int b)
{
    return 0xff000000u | ((uint32_t)std::clamp(r, 0, 255) << 16) | ((uint32_t)std::clamp(g, 0, 255) << 8) |
           (uint32_t)std::clamp(b, 0, 255);
}

int addPart(Model& m, const std::string& name, Role role, int parent, float px, float py, float pz, int side)
{
    Part p;
    p.name   = name;
    p.role   = role;
    p.parent = parent;
    p.pivot  = {px, py};
    p.pivotZ = pz;
    p.side   = side;
    m.parts.push_back(p);
    return (int)m.parts.size() - 1;
}
void addSolid(Model& m, Prim prim, int part, float x, float y, float z, float sx, float sy, float sz, uint32_t color,
              float taper, int detail)
{
    Solid s;
    s.prim   = prim;
    s.part   = part;
    s.x      = x, s.y = y, s.z = z;
    s.sx     = sx, s.sy = sy, s.sz = sz;
    s.color  = color;
    s.taper  = taper;
    s.detail = detail;
    m.solids.push_back(s);
}
void wave(Model& m, int pose, int part, Channel ch, float amp, int cycles, float phase)
{
    Track t;
    t.part   = part;
    t.ch     = ch;
    t.amp    = amp;
    t.cycles = cycles;
    t.phase  = phase;
    m.poses[(size_t)pose].tracks.push_back(t);
}
void keys(Model& m, int pose, int part, Channel ch, std::initializer_list<Key> ks)
{
    Track t;
    t.part = part;
    t.ch   = ch;
    t.keys = ks;
    m.poses[(size_t)pose].tracks.push_back(t);
}

// scales the whole model (solids, pivots and the moving tracks) by f
void grow(Model& m, float f)
{
    for (auto& s : m.solids)
    {
        s.x *= f, s.y *= f, s.z *= f;
        s.sx *= f, s.sy *= f, s.sz *= f;
    }
    for (auto& p : m.parts)
    {
        p.pivot.x *= f, p.pivot.y *= f;
        p.pivotZ *= f;
    }
    for (auto& pa : m.poses)
        for (auto& t : pa.tracks)
            if (t.ch == Channel::X || t.ch == Channel::Y || t.ch == Channel::Z)
            {
                t.amp *= f;
                for (auto& k : t.keys)
                    k.v *= f;
            }
}

// example: a stone golem with walking legs, swinging arms, a smashing fist and a fall backwards
Model makeGolem()
{
    Model m;
    m.name = "mesh_golem";
    m.view = View::Mesh;
    m.ensureRoot();  // part 0 = root
    const uint32_t stone = argb(138, 132, 120), dark = argb(104, 100, 92), light = argb(160, 154, 142);
    const int body = addPart(m, "body", Role::Body, 0, 0, 0, 7);
    const int head = addPart(m, "head", Role::Head, body, 0, 0, 12);
    const int armL = addPart(m, "arm_L", Role::Arm, body, -5.2f, 0, 11.f, -1);
    const int armR = addPart(m, "arm_R", Role::Arm, body, 5.2f, 0, 11.f, 1);
    const int legL = addPart(m, "leg_L", Role::Leg, 0, -2.2f, 0, 6.f, -1);
    const int legR = addPart(m, "leg_R", Role::Leg, 0, 2.2f, 0, 6.f, 1);
    addSolid(m, Prim::Box, body, 0, 0, 9, 8, 5, 6, stone);
    addSolid(m, Prim::Box, body, 0, 2.5f, 9, 5, 0.6f, 4, dark);
    addSolid(m, Prim::Sphere, body, -3.f, -0.3f, 12.1f, 2.6f, 2.6f, 1.2f, argb(79, 122, 58), 1.f, 6);  // moss
    addSolid(m, Prim::Box, head, 0, 0.4f, 13.6f, 4, 4, 3, light);
    addSolid(m, Prim::Box, head, -0.9f, 2.45f, 13.9f, 0.8f, 0.2f, 0.6f, argb(64, 224, 255));
    addSolid(m, Prim::Box, head, 0.9f, 2.45f, 13.9f, 0.8f, 0.2f, 0.6f, argb(64, 224, 255));
    for (int side = -1; side <= 1; side += 2)
    {
        const int arm = side < 0 ? armL : armR, leg = side < 0 ? legL : legR;
        addSolid(m, Prim::Box, arm, side * 5.3f, 0, 8.6f, 2.4f, 2.4f, 6, stone);
        addSolid(m, Prim::Sphere, arm, side * 5.4f, 0.3f, 5.2f, 3.2f, 3.2f, 3.0f, dark, 1.f, 8);
        addSolid(m, Prim::Box, leg, side * 2.2f, 0, 3.4f, 2.6f, 3, 6, stone);
        addSolid(m, Prim::Box, leg, side * 2.2f, 0.6f, 0.5f, 3, 4, 1, dark);
    }
    // idle: breathes, looks around
    m.poses[0].length = 4.f;
    wave(m, 0, body, Channel::Z, 0.25f, 2);
    wave(m, 0, head, Channel::Rot, 8.f, 1);
    wave(m, 0, armL, Channel::RotX, 4.f, 2, 0.25f);
    wave(m, 0, armR, Channel::RotX, 4.f, 2, 0.75f);
    // run: legs and arms swing against each other, heavy steps
    m.poses[1].length = 0.6f;
    wave(m, 1, legL, Channel::RotX, 30.f, 1);
    wave(m, 1, legR, Channel::RotX, 30.f, 1, 0.5f);
    wave(m, 1, armL, Channel::RotX, 22.f, 1, 0.5f);
    wave(m, 1, armR, Channel::RotX, 22.f, 1);
    wave(m, 1, body, Channel::Z, 0.4f, 2, 0.25f);
    wave(m, 1, body, Channel::Rot, 4.f, 1);
    // fight: right fist up, smash down
    keys(m, 2, armR, Channel::RotX, {{0.f, 0.f}, {0.35f, 120.f}, {0.6f, -15.f}, {1.f, 0.f}});
    keys(m, 2, body, Channel::RotX, {{0.f, 0.f}, {0.4f, -8.f}, {0.65f, 12.f}, {1.f, 0.f}});
    keys(m, 2, body, Channel::Y, {{0.f, 0.f}, {0.6f, 1.2f}, {1.f, 0.f}});
    // dead: falls backwards, the head rolls, fades out
    keys(m, 3, 0, Channel::RotX, {{0.f, 0.f}, {0.3f, -88.f}, {1.f, -88.f}});
    keys(m, 3, head, Channel::RotY, {{0.f, 0.f}, {0.4f, 0.f}, {0.6f, 25.f}, {1.f, 25.f}});
    keys(m, 3, 0, Channel::Alpha, {{0.f, 0.f}, {0.6f, 0.f}, {1.f, -1.f}});
    m.behavior.type = Behavior::Chase;
    m.game.nameEn   = "Mesh Golem";
    m.game.nameDe   = "Steingolem";
    m.game.level     = 4;
    m.game.hitpoints = 30;
    m.game.attack    = 60;
    m.game.defense   = 10;
    m.game.strength  = 6;
    m.game.armor     = 4;
    m.game.speed     = 1;
    m.game.tile      = 47;
    grow(m, 1.6f);
    m.ensureRoot();
    m.fixPoseLengths();
    return m;
}

// example: a floating eye with an iris that looks around and four circling stones
Model makeEye()
{
    Model m;
    m.name = "mesh_eye";
    m.view = View::Mesh;
    m.ensureRoot();  // part 0 = root
    m.shine        = 0.7f;
    const int body = addPart(m, "eye", Role::Body, 0, 0, 0, 11);
    const int iris = addPart(m, "iris", Role::Head, body, 0, 0, 11);
    const int ring = addPart(m, "ring", Role::Other, body, 0, 0, 11);
    addSolid(m, Prim::Sphere, body, 0, 0, 11, 9, 9, 9, argb(226, 220, 206), 1.f, 12);
    addSolid(m, Prim::Cylinder, iris, 0, 4.25f, 11, 4, 4, 0.8f, argb(60, 170, 90), 1.f, 12);
    m.solids.back().rx = 90;
    addSolid(m, Prim::Cylinder, iris, 0, 4.6f, 11, 2, 2, 0.4f, argb(10, 10, 12), 1.f, 10);
    m.solids.back().rx = 90;
    for (int k = 0; k < 4; ++k)  // four stones circle around the eye
    {
        const float a = (float)k * 1.5707963f + 0.785f;
        addSolid(m, Prim::Sphere, ring, 7.f * std::cos(a), 7.f * std::sin(a), 11, 2.2f, 2.2f, 2.2f,
                 argb(190, 150, 90), 1.f, 6);
    }
    m.poses[0].length = 4.f;
    wave(m, 0, body, Channel::Z, 0.8f, 2);
    wave(m, 0, iris, Channel::Rot, 25.f, 1);
    wave(m, 0, iris, Channel::RotX, 10.f, 2, 0.25f);
    wave(m, 0, ring, Channel::Rot, 180.f, 1);
    m.poses[1].length = 0.5f;
    wave(m, 1, body, Channel::RotX, 12.f, 0, 0.25f);  // leans forward
    wave(m, 1, body, Channel::Z, 0.5f, 2);
    wave(m, 1, ring, Channel::Rot, 360.f, 1);
    keys(m, 2, body, Channel::Y, {{0.f, 0.f}, {0.4f, 3.f}, {1.f, 0.f}});
    keys(m, 2, body, Channel::Bright, {{0.f, 0.f}, {0.4f, 0.5f}, {1.f, 0.f}});
    keys(m, 3, 0, Channel::Z, {{0.f, 0.f}, {0.35f, -6.f}, {1.f, -6.f}});
    keys(m, 3, body, Channel::Bright, {{0.f, 0.f}, {0.4f, -0.6f}, {1.f, -0.6f}});
    keys(m, 3, 0, Channel::Alpha, {{0.f, 0.f}, {0.6f, 0.f}, {1.f, -1.f}});
    m.behavior.type = Behavior::KeepDistance;
    m.game.nameEn   = "Floating Eye";
    m.game.nameDe   = "Schwebendes Auge";
    m.game.level     = 3;
    m.game.hitpoints = 14;
    m.game.attack    = 55;
    m.game.defense   = 25;
    m.game.strength  = 3;
    m.game.speed     = 2;
    m.game.flying    = true;
    m.game.tile      = 4;
    grow(m, 1.3f);
    m.ensureRoot();
    m.fixPoseLengths();
    return m;
}


namespace
{
constexpr float kPi  = std::numbers::pi_v<float>;
constexpr float kDeg = 180.f / kPi;

struct V
{
    float x = 0, y = 0, z = 0;
};
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, float f) { return {a.x * f, a.y * f, a.z * f}; }
float length(V a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

uint32_t rgbf(float r, float g, float b)
{
    return argb((int)std::lround(r * 255.f), (int)std::lround(g * 255.f), (int)std::lround(b * 255.f));
}

// cylinder from a (radius ra) to b (radius rb): the unit cylinder (along z) turned by rx, then ry
void rod(Model& m, int part, V a, V b, float ra, float rb, uint32_t color, int detail = 6)
{
    const V d     = b - a;
    const float l = std::max(length(d), 0.01f);
    const V n     = d * (1.f / l);
    const V c     = (a + b) * 0.5f;
    addSolid(m, Prim::Cylinder, part, c.x, c.y, c.z, 2.f * ra, 2.f * ra, l, color, rb / std::max(ra, 0.01f), detail);
    Solid& s = m.solids.back();
    s.rx     = -std::asin(std::clamp(n.y, -1.f, 1.f)) * kDeg;
    s.ry     = std::atan2(n.x, n.z) * kDeg;
}
void ell(Model& m, int part, V c, float rx, float ry, float rz, uint32_t color, int detail = 8)
{
    addSolid(m, Prim::Sphere, part, c.x, c.y, c.z, 2.f * rx, 2.f * ry, 2.f * rz, color, 1.f, detail);
}

// dead pose of the crawlers: flips over (turned around the y axis at the floor), lifted by 2 * height, fades
void flipDead(Model& m, float hz)
{
    keys(m, 3, 0, Channel::RotY, {{0.f, 0.f}, {0.21f, 180.f}, {1.f, 180.f}});
    keys(m, 3, 0, Channel::Z, {{0.f, 0.f}, {0.1f, hz * 1.4f}, {0.21f, hz * 2.f}, {1.f, hz * 2.f}});
    keys(m, 3, 0, Channel::Alpha, {{0.f, 0.f}, {0.6f, 0.f}, {1.f, -1.f}});
}

// leg of a crawler: femur part (hip -> knee) and shin part (knee -> foot), walk animation in a tetrapod /
// tripod gait (group A against group B), legs fold in when dead
struct LegSpec
{
    V hip, knee, foot;
    float rHip, rKnee, rFoot;
    uint32_t femur, shin, joint;
};
void addLeg(Model& m, int body, const LegSpec& s, int side, int index, bool groupA, float swing, float lift)
{
    const char* sn  = side < 0 ? "L" : "R";
    const int femur = addPart(m, std::string("leg_") + sn + std::to_string(index), Role::Leg, body, s.hip.x, s.hip.y,
                              s.hip.z, side);
    m.parts.back().index = index;
    const int shin = addPart(m, std::string("shin_") + sn + std::to_string(index), Role::Leg, femur, s.knee.x,
                             s.knee.y, s.knee.z, side);
    m.parts.back().index = index;
    rod(m, femur, s.hip, s.knee, s.rHip, s.rKnee, s.femur);
    ell(m, femur, s.knee, s.rKnee * 1.25f, s.rKnee * 1.25f, s.rKnee * 1.25f, s.joint, 6);
    rod(m, shin, s.knee, s.foot, s.rKnee, s.rFoot, s.shin);
    const float ph = groupA ? 0.f : 0.5f;
    // run: swing forward / back around z (the same way on both sides), lift around the leg's own long axis
    wave(m, 1, femur, Channel::Rot, swing * (float)-side, 2, ph);
    wave(m, 1, femur, Channel::RotY, lift * (float)-side, 2, ph + 0.25f);
    // dead: the legs fold in
    keys(m, 3, femur, Channel::RotY, {{0.f, 0.f}, {0.15f, 0.f}, {0.5f, 35.f * (float)side}, {1.f, 35.f * (float)side}});
    keys(m, 3, shin, Channel::RotY, {{0.f, 0.f}, {0.15f, 0.f}, {0.5f, 50.f * (float)side}, {1.f, 50.f * (float)side}});
}

// ------------------------------------------------------------------ spider (looks like Spider3DShape)
Model makeSpider(int look)
{
    struct Look
    {
        const char* file;
        const char* en;
        const char* de;
        float body[3], abdomen[3], mark[3], leg[3], tip[3], fang[3], eye[3];
        float ar[3] = {4.2f, 5.2f, 3.3f};
        float legW = 1.f, reach = 1.f, shine = 0.3f;
        int markKind = 0;  // 0 chevron, 1 hourglass, 2 none, 3 crown
        float band[3] = {-1, 0, 0};
        int tile = 32;
    };
    static const Look looks[6] = {
        {"spinne3d_jagd", "Hunting Spider", "Jagdspinne", {0.38f, 0.25f, 0.15f}, {0.30f, 0.19f, 0.11f},
         {0.80f, 0.66f, 0.45f}, {0.33f, 0.21f, 0.13f}, {0.55f, 0.40f, 0.26f}, {0.10f, 0.05f, 0.04f},
         {1.00f, 0.15f, 0.10f}},
        {"spinne3d_bleich", "Pale Cave Spider", "Bleiche Höhlenspinne", {0.80f, 0.77f, 0.70f},
         {0.86f, 0.83f, 0.76f}, {0.62f, 0.58f, 0.52f}, {0.58f, 0.56f, 0.52f}, {0.75f, 0.72f, 0.66f},
         {0.25f, 0.18f, 0.16f}, {0.15f, 0.05f, 0.05f}},
        {"spinne3d_riese", "Giant Spider", "Riesenspinne", {0.27f, 0.25f, 0.22f}, {0.22f, 0.20f, 0.18f},
         {0.50f, 0.46f, 0.40f}, {0.24f, 0.22f, 0.20f}, {0.30f, 0.28f, 0.25f}, {0.08f, 0.06f, 0.05f},
         {0.95f, 0.75f, 0.20f}, {5.0f, 6.0f, 3.8f}, 1.2f, 1.12f, 0.3f, 0, {0.62f, 0.58f, 0.50f}, 2},
        {"spinne3d_tarantel", "Tarantula", "Tarantel", {0.24f, 0.16f, 0.10f}, {0.20f, 0.13f, 0.08f},
         {0.20f, 0.13f, 0.08f}, {0.22f, 0.15f, 0.09f}, {0.18f, 0.12f, 0.08f}, {0.05f, 0.03f, 0.02f},
         {0.10f, 0.08f, 0.06f}, {4.0f, 4.6f, 3.4f}, 1.45f, 0.95f, 0.12f, 2, {0.92f, 0.50f, 0.15f}, 31},
        {"spinne3d_witwe", "Black Widow", "Schwarze Witwe", {0.07f, 0.07f, 0.08f}, {0.06f, 0.06f, 0.07f},
         {0.90f, 0.08f, 0.06f}, {0.08f, 0.08f, 0.09f}, {0.10f, 0.10f, 0.11f}, {0.02f, 0.02f, 0.02f},
         {0.70f, 0.10f, 0.10f}, {4.4f, 4.8f, 4.0f}, 0.7f, 1.18f, 0.85f, 1, {-1, 0, 0}, 32},
        {"spinne3d_koenigin", "Spider Queen", "Spinnenkönigin", {0.32f, 0.16f, 0.38f}, {0.28f, 0.12f, 0.34f},
         {0.85f, 0.70f, 0.25f}, {0.26f, 0.13f, 0.30f}, {0.45f, 0.25f, 0.50f}, {0.10f, 0.04f, 0.08f},
         {0.30f, 1.00f, 0.40f}, {5.4f, 6.8f, 4.0f}, 1.1f, 1.08f, 0.5f, 3, {0.85f, 0.70f, 0.25f}, 10},
    };
    const Look& L = looks[std::clamp(look, 0, 5)];
    auto C        = [](const float* c) { return rgbf(c[0], c[1], c[2]); };
    Model m;
    m.name  = L.file;
    m.view  = View::Mesh;
    m.shine = L.shine;
    m.ensureRoot();
    const float hz = 3.6f;
    const int body = addPart(m, "body", Role::Body, 0, 0, 0, hz);
    const int head = addPart(m, "head", Role::Head, body, 0, 3.4f, hz);
    // legs (k = 0 front .. 3 back)
    constexpr float angle[4] = {0.95f, 0.35f, -0.25f, -0.85f};
    constexpr float reach[4] = {11.f, 10.f, 10.f, 11.f};
    const uint32_t knee      = L.band[0] >= 0.f ? C(L.band) : C(L.leg);
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 4; ++k)
        {
            const V hip{side * 1.7f, 2.9f - 1.25f * k, hz - 0.2f};
            const V dir{side * std::cos(angle[k]), std::sin(angle[k]), 0};
            const float r = reach[k] * L.reach;
            const V foot{side * 1.7f + dir.x * r, 1.8f - 1.25f * k + dir.y * r, 0};
            V kn  = hip * 0.55f + foot * 0.45f + V{dir.x * 1.2f, dir.y * 1.2f, 0};
            kn.z  = hip.z + 4.2f;
            const float w = L.legW;
            addLeg(m, body, {hip, kn, foot, 0.75f * w, 0.6f * w, 0.22f * w, C(L.leg), C(L.tip), knee}, side, k,
                   (side < 0) == (k % 2 == 0), 16.f, 12.f);
        }
    // body
    const float abdY = -4.3f - (L.ar[1] - 5.2f);
    ell(m, body, {0, abdY, hz + 0.7f}, L.ar[0], L.ar[1], L.ar[2], C(L.abdomen), 10);
    const float top = hz + 0.7f + L.ar[2];
    if (L.markKind == 0)
        ell(m, body, {0, abdY - 0.1f, top - 0.35f}, 1.3f, 3.0f, 0.7f, C(L.mark), 6);
    else if (L.markKind == 1)  // red hourglass: two flat triangles tip to tip
    {
        addSolid(m, Prim::Pyramid, body, 0, abdY + 0.95f, top - 0.12f, 2.3f, 2.3f, 0.6f, C(L.mark), 0.5f, 3);
        m.solids.back().rz = -90.f;
        addSolid(m, Prim::Pyramid, body, 0, abdY - 0.95f, top - 0.12f, 2.3f, 2.3f, 0.6f, C(L.mark), 0.5f, 3);
        m.solids.back().rz = 90.f;
    }
    else if (L.markKind == 3)
        ell(m, body, {0, abdY - 0.5f, top - 0.4f}, 1.7f, 3.9f, 0.9f, C(L.mark), 6);
    ell(m, body, {0, 1.9f, hz + 0.2f}, 3.0f, 3.3f, 2.1f, C(L.body), 8);
    if (L.markKind == 3)  // crown of five golden spikes
        for (int i = 0; i < 5; ++i)
        {
            const float a = kPi * (0.15f + 0.175f * (float)i);
            addSolid(m, Prim::Pyramid, head, 2.0f * std::cos(a), 2.4f + 1.2f * std::sin(a), hz + 1.9f, 0.9f, 0.9f,
                     3.2f, C(L.mark), 0.125f, 4);
        }
    // eyes, pedipalps and fangs on the head
    for (int side = -1; side <= 1; side += 2)
    {
        ell(m, head, {side * 0.7f, 4.6f, hz + 1.2f}, 0.5f, 0.5f, 0.5f, C(L.eye), 6);
        ell(m, head, {side * 1.4f, 4.1f, hz + 1.4f}, 0.38f, 0.38f, 0.38f, C(L.eye), 6);
        rod(m, head, {side * 1.1f, 4.4f, hz + 0.1f}, {side * 1.6f, 6.3f, hz - 1.0f}, 0.45f * L.legW, 0.3f * L.legW,
            C(L.leg));
        const int fang = addPart(m, side < 0 ? "fang_L" : "fang_R", Role::Other, head, side * 0.7f, 4.8f, hz - 0.3f,
                                 side);
        rod(m, fang, {side * 0.7f, 4.8f, hz - 0.3f}, {side * 0.5f, 5.6f, hz - 1.6f}, 0.45f, 0.12f, C(L.fang));
        keys(m, 2, fang, Channel::RotX, {{0.f, 0.f}, {0.3f, 0.f}, {0.55f, 45.f}, {0.8f, 0.f}, {1.f, 0.f}});
        wave(m, 0, fang, Channel::RotX, 8.f, 4);
    }
    // idle: breathes and sways; run: bobs; fight: rears up, front legs up, lunges, bites; dead: flips over
    m.poses[0].length = 6.f;
    wave(m, 0, body, Channel::Z, 0.15f, 3);
    wave(m, 0, body, Channel::Rot, 3.5f, 2);
    m.poses[1].length = 0.6f;
    wave(m, 1, body, Channel::Z, 0.3f, 4);
    keys(m, 2, body, Channel::RotX, {{0.f, 0.f}, {0.5f, 25.f}, {1.f, 0.f}});
    keys(m, 2, body, Channel::Y, {{0.f, 0.f}, {0.25f, 0.f}, {0.55f, 2.5f}, {1.f, 0.f}});
    for (size_t i = 0; i < m.parts.size(); ++i)
    {
        const Part& p = m.parts[i];
        if (p.role == Role::Leg && p.name.starts_with("leg_") && p.index <= 1)
            keys(m, 2, (int)i, Channel::RotY,
                 {{0.f, 0.f}, {0.5f, (p.index == 0 ? 45.f : 20.f) * (float)-p.side}, {1.f, 0.f}});
    }
    flipDead(m, hz);
    m.behavior.type  = Behavior::Ambush;
    m.game.nameEn    = L.en;
    m.game.nameDe    = L.de;
    m.game.level     = 3;
    m.game.hitpoints = 14;
    m.game.attack    = 50;
    m.game.defense   = 20;
    m.game.strength  = 4;
    m.game.tile      = L.tile;
    return m;
}

// ------------------------------------------------------------------ ant lion (like Antlion3DShape)
Model makeAntlion()
{
    const uint32_t body = rgbf(0.62f, 0.50f, 0.32f), belly = rgbf(0.55f, 0.43f, 0.27f), spot = rgbf(0.30f, 0.22f, 0.13f),
                   leg = rgbf(0.48f, 0.37f, 0.22f), jaw = rgbf(0.42f, 0.14f, 0.08f), tip = rgbf(0.15f, 0.06f, 0.04f),
                   eye = rgbf(0.08f, 0.06f, 0.05f);
    Model m;
    m.name  = "ameisenloewe3d";
    m.view  = View::Mesh;
    m.shine = 0.15f;
    m.ensureRoot();
    const float hz = 2.6f;
    const int b    = addPart(m, "body", Role::Body, 0, 0, 0, hz);
    const int head = addPart(m, "head", Role::Head, b, 0, 3.6f, hz + 0.2f);
    constexpr float angle[3] = {0.8f, 0.05f, -0.75f};
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 3; ++k)
        {
            const V hip{side * 1.6f, 2.8f - 1.f * k, hz - 0.6f};
            const V dir{side * std::cos(angle[k]), std::sin(angle[k]), 0};
            const V foot{side * 1.6f + dir.x * 7.5f, 2.2f - 1.f * k + dir.y * 7.5f, 0};
            V kn = hip * 0.5f + foot * 0.5f + V{dir.x * 0.8f, dir.y * 0.8f, 0};
            kn.z = hip.z + 1.6f;
            addLeg(m, b, {hip, kn, foot, 0.55f, 0.45f, 0.18f, leg, leg, leg}, side, k, (side < 0) == (k % 2 == 0), 14.f,
                   10.f);
        }
    const V abd{0, -3.6f, hz + 0.4f};
    ell(m, b, abd, 5.4f, 6.0f, 2.9f, body, 12);
    const V spots[5] = {{0, -1.2f, 0}, {-2.4f, -3.0f, 0}, {2.4f, -3.0f, 0}, {-1.3f, -5.6f, 0}, {1.3f, -5.6f, 0}};
    for (const V& s : spots)
    {
        const float ex = s.x / 5.4f, ey = (s.y - abd.y) / 6.0f;
        const float z  = abd.z + 2.9f * std::sqrt(std::max(0.05f, 1.f - ex * ex - ey * ey)) - 0.15f;
        ell(m, b, {s.x, s.y, z}, 0.9f, 1.2f, 0.35f, spot, 6);
    }
    for (int i = 0; i < 14; ++i)  // bristles around the rim
    {
        const float a = 2.f * kPi * (float)i / 14.f;
        const V r0    = abd + V{5.1f * std::cos(a), 5.7f * std::sin(a), -0.1f};
        rod(m, b, r0, r0 + V{1.3f * std::cos(a), 1.3f * std::sin(a), 0.5f}, 0.2f, 0.15f, belly, 4);
    }
    ell(m, b, {0, 1.9f, hz + 0.1f}, 2.7f, 2.3f, 1.9f, belly, 8);
    ell(m, head, {0, 4.8f, hz + 0.2f}, 2.4f, 2.0f, 1.3f, body, 8);
    for (int side = -1; side <= 1; side += 2)
    {
        ell(m, head, {side * 1.3f, 5.5f, hz + 1.1f}, 0.45f, 0.45f, 0.45f, eye, 6);
        // sickle jaw: four segments, bending inwards
        const V base{side * 1.2f, 6.2f, hz + 0.3f};
        const int j = addPart(m, side < 0 ? "jaw_L" : "jaw_R", Role::Other, head, base.x, base.y, base.z, side);
        const float open = 0.25f + 0.85f * 0.35f;
        float dx = side * std::sin(open), dy = std::cos(open), r = 0.8f;
        V p      = base;
        for (int k = 0; k < 4; ++k)
        {
            const float bend = (float)k * 0.42f;
            const float nx   = dx * std::cos(bend) - side * dy * std::sin(bend);
            const float ny   = dy * std::cos(bend) + side * dx * std::sin(bend);
            const float nl   = std::sqrt(nx * nx + ny * ny);
            const V next     = p + V{nx / nl * 2.4f, ny / nl * 2.4f, 0};
            rod(m, j, p, next, r, r * 0.72f, k < 3 ? jaw : tip);
            p = next;
            r *= 0.72f;
        }
        wave(m, 0, j, Channel::Rot, 10.f * (float)-side, 2);
        keys(m, 2, j, Channel::Rot,
             {{0.f, 0.f}, {0.3f, 30.f * (float)-side}, {0.45f, 30.f * (float)-side}, {0.55f, 12.f * (float)side},
              {1.f, 0.f}});
        keys(m, 3, j, Channel::Rot, {{0.f, 0.f}, {0.4f, 18.f * (float)side}, {1.f, 18.f * (float)side}});
    }
    m.poses[0].length = 6.f;
    wave(m, 0, b, Channel::Z, 0.1f, 3);
    keys(m, 0, head, Channel::RotX, {{0.f, 0.f}, {0.6f, 0.f}, {0.65f, 20.f}, {0.7f, 0.f}, {1.f, 0.f}});
    m.poses[1].length = 0.6f;
    wave(m, 1, b, Channel::Rot, 4.f, 2);
    wave(m, 1, b, Channel::Z, 0.25f, 4);
    keys(m, 2, b, Channel::Y, {{0.f, 0.f}, {0.2f, 0.f}, {0.5f, 2.8f}, {1.f, 0.f}});
    keys(m, 2, b, Channel::RotX, {{0.f, 0.f}, {0.5f, -8.f}, {1.f, 0.f}});
    flipDead(m, hz);
    m.behavior.type  = Behavior::Ambush;
    m.game.nameEn    = "Ant Lion";
    m.game.nameDe    = "Ameisenlöwe";
    m.game.level     = 3;
    m.game.hitpoints = 12;
    m.game.attack    = 55;
    m.game.defense   = 15;
    m.game.strength  = 4;
    m.game.tile      = 67;
    return m;
}

// ------------------------------------------------------------------ scorpion (like Scorpion3DShape)
Model makeScorpion(bool sand)
{
    const uint32_t body  = sand ? rgbf(0.78f, 0.64f, 0.36f) : rgbf(0.10f, 0.09f, 0.09f),
                   plate = sand ? rgbf(0.70f, 0.55f, 0.30f) : rgbf(0.16f, 0.14f, 0.13f),
                   leg   = sand ? rgbf(0.82f, 0.70f, 0.42f) : rgbf(0.12f, 0.11f, 0.10f),
                   claw  = sand ? rgbf(0.74f, 0.58f, 0.30f) : rgbf(0.14f, 0.12f, 0.11f),
                   sting = sand ? rgbf(0.35f, 0.20f, 0.10f) : rgbf(0.55f, 0.12f, 0.08f);
    Model m;
    m.name  = sand ? "skorpion3d_sand" : "skorpion3d_schwarz";
    m.view  = View::Mesh;
    m.shine = sand ? 0.35f : 0.7f;
    m.ensureRoot();
    const float hz = 2.f;
    const int b    = addPart(m, "body", Role::Body, 0, 0, 0, hz);
    constexpr float angle[4] = {0.55f, 0.1f, -0.35f, -0.8f};
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 4; ++k)
        {
            const V hip{side * 1.5f, 1.8f - 1.1f * k, hz - 0.4f};
            const V dir{side * std::cos(angle[k]), std::sin(angle[k]), 0};
            const V foot{side * 1.5f + dir.x * 6.8f, 1.4f - 1.1f * k + dir.y * 6.8f, 0};
            V kn = hip * 0.5f + foot * 0.5f + V{dir.x * 0.6f, dir.y * 0.6f, 0};
            kn.z = hip.z + 2.f;
            addLeg(m, b, {hip, kn, foot, 0.42f, 0.35f, 0.12f, leg, leg, leg}, side, k, (side < 0) == (k % 2 == 0), 14.f,
                   10.f);
        }
    ell(m, b, {0, 2.6f, hz + 0.3f}, 2.5f, 2.6f, 1.2f, plate, 8);
    for (int i = 0; i < 5; ++i)
        ell(m, b, {0, 0.6f - 1.25f * i, hz + 0.4f}, 2.7f - 0.15f * i, 0.95f, 1.15f, i % 2 ? body : plate, 8);
    for (int side = -1; side <= 1; side += 2)
        ell(m, b, {side * 0.45f, 3.4f, hz + 1.45f}, 0.35f, 0.35f, 0.35f, rgbf(0.02f, 0.02f, 0.02f), 6);
    // tail: five segments in a chain and the sting, arching over the back
    V p        = {0, -5.4f, hz + 0.6f};
    float ang  = 0.25f, r = 0.95f;
    int parent = b;
    for (int i = 0; i < 6; ++i)
    {
        const int seg = addPart(m, i < 5 ? "tail" + std::to_string(i + 1) : std::string("sting"), Role::Tail, parent,
                                p.x, p.y, p.z);
        const float len = i < 5 ? 1.75f + 0.08f * i : 1.4f;
        const V dir{0, -std::cos(ang), std::sin(ang)};
        const V next = p + dir * len;
        if (i < 5)
        {
            rod(m, seg, p, next, r, r * 0.92f, i % 2 ? plate : body);
            ell(m, seg, next, r * 0.8f, r * 0.8f, r * 0.8f, body, 6);
            // fight: the tail curls further forward and strikes; dead: it goes limp and straight
            keys(m, 2, seg, Channel::RotX, {{0.f, 0.f}, {0.2f, 0.f}, {0.5f, -20.f}, {0.8f, 0.f}, {1.f, 0.f}});
            keys(m, 3, seg, Channel::RotX, {{0.f, 0.f}, {0.25f, 28.f}, {1.f, 28.f}});
            if (i == 0)
                wave(m, 0, seg, Channel::Rot, 7.f, 2);
        }
        else
        {
            const V c = p + dir * 0.9f;
            ell(m, seg, c, 0.95f, 1.2f, 0.9f, sting, 8);
            m.solids.back().rx = ang * kDeg;
            const V tipDir{0, -std::cos(ang + 0.9f), std::sin(ang + 0.9f)};
            rod(m, seg, c, c + tipDir * 1.8f, 0.35f, 0.02f, sting);
        }
        p      = next;
        parent = seg;
        r *= 0.9f;
        ang += 0.55f;
    }
    // pincers: upper arm, forearm, hand, fixed finger and a moving finger
    for (int side = -1; side <= 1; side += 2)
    {
        const V sh{side * 1.7f, 4.0f, hz + 0.2f}, elb{side * 4.2f, 5.2f, hz + 0.6f}, wr{side * 3.2f, 7.6f, hz + 0.7f};
        const int arm = addPart(m, side < 0 ? "arm_L" : "arm_R", Role::Arm, b, sh.x, sh.y, sh.z, side);
        rod(m, arm, sh, elb, 0.55f, 0.5f, claw);
        rod(m, arm, elb, wr, 0.5f, 0.6f, claw);
        V f           = wr - elb;
        const float l = length(f);
        f             = f * (1.f / l);
        const V hand  = wr + f * 1.4f;
        ell(m, arm, hand, 1.25f, 1.9f, 0.95f, claw, 8);
        m.solids.back().rz = std::atan2(-f.x, f.y) * kDeg;
        const V base = hand + f * 1.5f;
        const V out{f.y * side, -f.x * side, 0};
        rod(m, arm, base - out * 0.4f, base + f * 2.0f - out * 0.3f, 0.42f, 0.08f, claw);
        const int finger = addPart(m, side < 0 ? "finger_L" : "finger_R", Role::Other, arm, base.x + out.x * 0.4f,
                                   base.y + out.y * 0.4f, base.z, side);
        const float open = 0.15f + 0.55f * 0.4f;
        rod(m, finger, base + out * 0.4f, base + (f * std::cos(open) + out * std::sin(open)) * 2.0f, 0.38f, 0.08f, plate);
        wave(m, 0, finger, Channel::Rot, 12.f * (float)-side, 4);
        keys(m, 2, finger, Channel::Rot, {{0.f, 0.f}, {0.3f, 20.f * (float)side}, {0.4f, -15.f * (float)side}, {1.f, 0.f}});
        keys(m, 2, arm, Channel::Rot, {{0.f, 0.f}, {0.5f, 18.f * (float)-side}, {1.f, 0.f}});
        keys(m, 2, arm, Channel::Y, {{0.f, 0.f}, {0.5f, 2.0f}, {1.f, 0.f}});
        m.poses[1].tracks.push_back({arm, Channel::Rot, 0.f, 1, 0.f, {{0.f, 10.f * (float)-side}, {1.f, 10.f * (float)-side}}});
    }
    m.poses[0].length = 6.f;
    wave(m, 0, b, Channel::Rot, 2.5f, 1);
    m.poses[1].length = 0.6f;
    wave(m, 1, b, Channel::Z, 0.15f, 4);
    keys(m, 2, b, Channel::Y, {{0.f, 0.f}, {0.3f, 0.f}, {0.55f, 1.2f}, {1.f, 0.f}});
    flipDead(m, hz);
    m.behavior.type  = Behavior::Chase;
    m.game.nameEn    = sand ? "Sand Scorpion" : "Black Scorpion";
    m.game.nameDe    = sand ? "Sandskorpion" : "Schwarzer Skorpion";
    m.game.level     = 4;
    m.game.hitpoints = 16;
    m.game.attack    = 55;
    m.game.defense   = 25;
    m.game.strength  = 5;
    m.game.armor     = 2;
    m.game.tile      = 23;
    return m;
}

// ------------------------------------------------------------------ player (like Player3DShape)
Model makePlayer()
{
    const uint32_t skin = rgbf(0.92f, 0.74f, 0.60f), hair = rgbf(0.36f, 0.22f, 0.12f), tunic = rgbf(0.20f, 0.45f, 0.22f),
                   tunicDark = rgbf(0.15f, 0.34f, 0.17f), leather = rgbf(0.45f, 0.28f, 0.14f),
                   boot = rgbf(0.28f, 0.17f, 0.09f), trousers = rgbf(0.35f, 0.30f, 0.24f), cape = rgbf(0.62f, 0.12f, 0.10f),
                   steel = rgbf(0.78f, 0.80f, 0.84f), gold = rgbf(0.85f, 0.68f, 0.25f), wood = rgbf(0.50f, 0.32f, 0.16f),
                   eye = rgbf(0.12f, 0.10f, 0.10f);
    Model m;
    m.name  = "spieler3d";
    m.view  = View::Mesh;
    m.shine = 0.25f;
    m.ensureRoot();
    const float waist = 7.6f;
    const int hips    = addPart(m, "hips", Role::Body, 0, 0, 0, waist);
    const int torso   = addPart(m, "torso", Role::Body, hips, 0, 0, waist);
    const int head    = addPart(m, "head", Role::Head, torso, 0, 0, 12.9f);
    // legs and boots
    int thigh[2], shin[2];
    for (int side = -1; side <= 1; side += 2)
    {
        const int i = side < 0 ? 0 : 1;
        const V hip{side * 0.95f, 0, waist - 0.6f}, knee{side * 1.05f, 0, waist - 4.2f}, ankle{side * 1.05f, 0, 0.6f};
        thigh[i] = addPart(m, side < 0 ? "thigh_L" : "thigh_R", Role::Leg, hips, hip.x, hip.y, hip.z, side);
        shin[i]  = addPart(m, side < 0 ? "shin_L" : "shin_R", Role::Leg, thigh[i], knee.x, knee.y, knee.z, side);
        rod(m, thigh[i], hip, knee, 0.75f, 0.62f, trousers);
        ell(m, thigh[i], knee, 0.65f, 0.65f, 0.65f, trousers, 6);
        rod(m, shin[i], knee, ankle, 0.62f, 0.55f, boot);
        addSolid(m, Prim::Box, shin[i], ankle.x, 0.45f, 0.55f, 1.3f, 2.2f, 1.1f, boot);
    }
    // body
    addSolid(m, Prim::Cylinder, torso, 0, 0, waist + 0.3f, 4.3f, 2.92f, 1.8f, tunicDark, 0.86f, 10);
    addSolid(m, Prim::Cylinder, torso, 0, 0, waist + 2.8f, 3.5f, 2.38f, 4.6f, tunic, 1.257f, 10);
    addSolid(m, Prim::Cylinder, torso, 0, 0, waist + 1.0f, 3.9f, 2.65f, 0.55f, leather, 1.f, 10);
    ell(m, torso, {0, 1.35f, waist + 1.0f}, 0.42f, 0.42f, 0.25f, gold, 6);
    rod(m, torso, {-1.6f, 1.0f, waist + 4.6f}, {1.4f, 1.15f, waist + 1.4f}, 0.25f, 0.25f, leather, 4);
    // cape behind the shoulders: a thin board hanging a little backwards
    const int cp = addPart(m, "cape", Role::Other, torso, 0, -1.65f, waist + 4.4f);
    addSolid(m, Prim::Box, cp, 0, -1.65f - 0.32f, waist + 4.4f - 3.1f, 4.2f, 0.25f, 6.2f, cape);
    m.solids.back().rx = -6.f;
    // head
    rod(m, head, {0, 0, 12.9f}, {0, 0, 13.8f}, 0.6f, 0.55f, skin);
    ell(m, head, {0, 0, 15.1f}, 1.45f, 1.5f, 1.7f, skin, 10);
    ell(m, head, {0, -0.3f, 15.65f}, 1.6f, 1.65f, 1.35f, hair, 10);
    rod(m, head, {0, -1.5f, 15.3f}, {0, -2.2f, 13.5f}, 0.55f, 0.2f, hair);
    for (int side = -1; side <= 1; side += 2)
        ell(m, head, {side * 0.55f, 1.4f, 15.3f}, 0.22f, 0.15f, 0.22f, eye, 4);
    // arms, sword and shield
    int upper[2], fore[2];
    for (int side = -1; side <= 1; side += 2)
    {
        const int i       = side < 0 ? 0 : 1;
        const float swing = side < 0 ? 0.f : 0.15f, bend = side < 0 ? 0.5f : 0.6f;
        const V sh{side * 2.35f, 0, waist + 4.5f};
        auto dirOf = [](float sw, float spread) {
            const V d{spread, std::sin(sw), -std::cos(sw)};
            return d * (1.f / length(d));
        };
        const V elb   = sh + dirOf(swing, 0.18f * side) * 2.8f;
        const V fdir  = dirOf(swing + bend, 0.05f * side);
        const V hand  = elb + fdir * 2.6f;
        upper[i] = addPart(m, side < 0 ? "arm_L" : "arm_R", Role::Arm, torso, sh.x, sh.y, sh.z, side);
        fore[i]  = addPart(m, side < 0 ? "forearm_L" : "forearm_R", Role::Arm, upper[i], elb.x, elb.y, elb.z, side);
        ell(m, upper[i], sh, 0.68f, 0.68f, 0.68f, tunic, 6);
        rod(m, upper[i], sh, elb, 0.6f, 0.5f, tunic);
        rod(m, fore[i], elb, hand, 0.5f, 0.42f, skin);
        ell(m, fore[i], hand, 0.5f, 0.5f, 0.55f, skin, 6);
        if (side > 0)
        {
            V bdir = fdir * std::cos(1.3f) + V{0, 1, 0} * std::sin(1.3f);
            bdir   = bdir * (1.f / length(bdir));
            const V guard = hand + bdir * 0.55f;
            rod(m, fore[i], hand - bdir * 0.8f, guard, 0.22f, 0.22f, leather, 4);
            rod(m, fore[i], guard - V{0.9f, 0, 0}, guard + V{0.9f, 0, 0}, 0.2f, 0.2f, gold, 4);
            rod(m, fore[i], guard, guard + bdir * 5.6f, 0.32f, 0.05f, steel, 4);
        }
        else
        {
            const V c = elb + fdir * 1.4f + V{-0.75f, 0.2f, 0};
            const V n{-0.8f, 0.6f, 0};
            rod(m, fore[i], c - n * 0.17f, c + n * 0.17f, 2.1f, 2.1f, wood, 12);
            ell(m, fore[i], c + n * 0.25f, 0.6f, 0.6f, 0.6f, steel, 6);
        }
    }
    // idle: breathes, arms sway a little, looks left and right now and then
    m.poses[0].length = 6.f;
    wave(m, 0, torso, Channel::Z, 0.1f, 2);
    wave(m, 0, upper[0], Channel::RotX, 3.f, 2);
    wave(m, 0, upper[1], Channel::RotX, -3.f, 2);
    keys(m, 0, head, Channel::Rot,
         {{0.f, 0.f}, {0.33f, 0.f}, {0.4f, 32.f}, {0.5f, 32.f}, {0.57f, 0.f}, {0.73f, 0.f}, {0.8f, -32.f},
          {0.87f, -32.f}, {0.93f, 0.f}, {1.f, 0.f}});
    wave(m, 0, cp, Channel::RotX, -2.f, 3);
    // run: one step cycle per loop
    m.poses[1].length = 0.6f;
    wave(m, 1, thigh[0], Channel::RotX, 30.f, 1);
    wave(m, 1, thigh[1], Channel::RotX, 30.f, 1, 0.5f);
    keys(m, 1, shin[0], Channel::RotX, {{0.f, -8.f}, {0.5f, -8.f}, {0.75f, -50.f}, {1.f, -8.f}});
    keys(m, 1, shin[1], Channel::RotX, {{0.f, -8.f}, {0.25f, -50.f}, {0.5f, -8.f}, {1.f, -8.f}});
    wave(m, 1, upper[0], Channel::RotX, 28.f, 1, 0.5f);
    wave(m, 1, upper[1], Channel::RotX, 22.f, 1);
    wave(m, 1, hips, Channel::Z, 0.25f, 2);
    m.poses[1].tracks.push_back({cp, Channel::RotX, -5.f, 2, 0.f, {{0.f, -22.f}, {1.f, -22.f}}});
    // fight: raises the sword and strikes down, the shield goes up, steps forward with the left foot
    keys(m, 2, upper[1], Channel::RotX, {{0.f, 0.f}, {0.35f, 165.f}, {0.55f, -20.f}, {0.75f, -20.f}, {1.f, 0.f}});
    keys(m, 2, torso, Channel::Rot, {{0.f, 0.f}, {0.35f, -14.f}, {0.55f, 22.f}, {1.f, 0.f}});
    keys(m, 2, upper[0], Channel::RotX, {{0.f, 0.f}, {0.4f, 30.f}, {1.f, 0.f}});
    keys(m, 2, thigh[0], Channel::RotX, {{0.f, 0.f}, {0.4f, 20.f}, {1.f, 0.f}});
    keys(m, 2, cp, Channel::RotX, {{0.f, 0.f}, {0.55f, -18.f}, {1.f, 0.f}});
    // dead: falls backwards and stays lying, half faded
    keys(m, 3, 0, Channel::RotX, {{0.f, 0.f}, {0.29f, 83.f}, {1.f, 83.f}});
    keys(m, 3, 0, Channel::Y, {{0.f, 0.f}, {0.29f, 8.f}, {1.f, 8.f}});
    keys(m, 3, 0, Channel::Z, {{0.f, 0.f}, {0.29f, 0.5f}, {1.f, 0.5f}});
    keys(m, 3, 0, Channel::Alpha, {{0.f, 0.f}, {0.6f, 0.f}, {1.f, -0.5f}});
    keys(m, 3, upper[0], Channel::RotY, {{0.f, 0.f}, {0.3f, -40.f}, {1.f, -40.f}});
    keys(m, 3, upper[1], Channel::RotY, {{0.f, 0.f}, {0.3f, 40.f}, {1.f, 40.f}});
    grow(m, 1.4f);  // a person is tall in the 32 x 32 box
    m.behavior.type  = Behavior::Chase;
    m.game.nameEn    = "Adventurer";
    m.game.nameDe    = "Abenteurer";
    m.game.level     = 2;
    m.game.hitpoints = 15;
    m.game.attack    = 50;
    m.game.defense   = 30;
    m.game.strength  = 4;
    m.game.tile      = 1;
    return m;
}

// ------------------------------------------------------------------ crystal sentinel (like CrystalShape)
Model makeCrystal(bool ice)
{
    const uint32_t core  = ice ? rgbf(0.30f, 0.70f, 0.95f) : rgbf(0.62f, 0.30f, 0.92f),
                   shard = ice ? rgbf(0.85f, 0.95f, 1.00f) : rgbf(0.86f, 0.72f, 1.00f);
    Model m;
    m.name  = ice ? "kristall3d_eis" : "kristall3d_amethyst";
    m.view  = View::Mesh;
    m.shine = 0.8f;
    m.ensureRoot();
    const float hover = 10.f;
    const int c       = addPart(m, "core", Role::Body, 0, 0, 0, hover);
    const int ring    = addPart(m, "shards", Role::Other, 0, 0, 0, hover);
    addSolid(m, Prim::Pyramid, c, 0, 0, hover, 10.4f, 10.4f, 17.f, core, 6.5f / 8.5f, 6);
    for (int i = 0; i < 4; ++i)
    {
        const float a = kPi * 0.5f * (float)i + 0.4f;
        addSolid(m, Prim::Pyramid, ring, 10.5f * std::cos(a), 10.5f * std::sin(a), hover + (i % 2 ? 1.5f : -1.5f),
                 3.2f, 3.2f, 6.8f, shard, 2.2f / 3.4f, 3);
        m.solids.back().rz = a * kDeg;
    }
    m.poses[0].length = 6.f;
    wave(m, 0, c, Channel::Z, 1.4f, 3);
    wave(m, 0, c, Channel::Rot, 40.f, 1);
    wave(m, 0, c, Channel::Bright, 0.12f, 4);
    wave(m, 0, ring, Channel::Rot, 180.f, 1);
    wave(m, 0, ring, Channel::Z, 1.4f, 3);
    m.poses[1].length = 0.6f;
    m.poses[1].tracks.push_back({c, Channel::RotX, 0.f, 1, 0.f, {{0.f, 20.f}, {1.f, 20.f}}});
    m.poses[1].tracks.push_back({ring, Channel::Z, 0.f, 1, 0.f, {{0.f, -1.5f}, {1.f, -1.5f}}});
    wave(m, 1, ring, Channel::Rot, 90.f, 1);
    wave(m, 1, c, Channel::Z, 0.8f, 2);
    keys(m, 2, c, Channel::RotX, {{0.f, 0.f}, {0.5f, 30.f}, {1.f, 0.f}});
    keys(m, 2, c, Channel::Bright, {{0.f, 0.f}, {0.5f, 0.6f}, {1.f, 0.f}});
    keys(m, 2, ring, Channel::Y, {{0.f, 0.f}, {0.5f, 9.f}, {1.f, 0.f}});
    keys(m, 3, c, Channel::Z, {{0.f, 0.f}, {0.3f, -9.f}, {1.f, -9.f}});
    keys(m, 3, c, Channel::RotY, {{0.f, 0.f}, {0.3f, 80.f}, {1.f, 80.f}});
    keys(m, 3, ring, Channel::Z, {{0.f, 0.f}, {0.25f, -9.f}, {1.f, -9.f}});
    keys(m, 3, c, Channel::Bright, {{0.f, 0.f}, {0.4f, -0.4f}, {1.f, -0.4f}});
    keys(m, 3, 0, Channel::Alpha, {{0.f, 0.f}, {0.55f, 0.f}, {1.f, -1.f}});
    m.behavior.type  = Behavior::Guard;
    m.game.nameEn    = ice ? "Ice Crystal" : "Crystal Sentinel";
    m.game.nameDe    = ice ? "Eiskristall" : "Kristallwächter";
    m.game.level     = 5;
    m.game.hitpoints = 22;
    m.game.attack    = 60;
    m.game.defense   = 30;
    m.game.strength  = 5;
    m.game.armor     = 3;
    m.game.flying    = true;
    m.game.tile      = 47;
    return m;
}

// ------------------------------------------------------------------ ant / ant queen (like Ant3DShape)
Model makeAnt(bool queen)
{
    const uint32_t body = queen ? rgbf(0.22f, 0.13f, 0.08f) : rgbf(0.55f, 0.20f, 0.10f),
                   gaster = queen ? rgbf(0.30f, 0.20f, 0.08f) : rgbf(0.40f, 0.14f, 0.08f),
                   leg = queen ? rgbf(0.20f, 0.12f, 0.07f) : rgbf(0.45f, 0.17f, 0.09f),
                   jaw = queen ? rgbf(0.12f, 0.06f, 0.03f) : rgbf(0.25f, 0.08f, 0.04f),
                   eye = queen ? rgbf(0.60f, 0.45f, 0.10f) : rgbf(0.05f, 0.03f, 0.03f);
    const float g  = queen ? 1.45f : 1.f;  // gaster size
    Model m;
    m.name  = queen ? "ameisenkoenigin3d" : "ameise3d";
    m.view  = View::Mesh;
    m.shine = queen ? 0.65f : 0.55f;
    m.ensureRoot();
    const float hz = 3.2f;
    const int b    = addPart(m, "body", Role::Body, 0, 0, 0, hz);
    const int head = addPart(m, "head", Role::Head, b, 0, 3.8f, hz + 0.4f);
    const int gst  = addPart(m, "gaster", Role::Tail, b, 0, -1.6f, hz + 0.3f);
    constexpr float angle[3] = {0.75f, 0.0f, -0.7f};
    constexpr float reach[3] = {8.0f, 7.5f, 9.0f};
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 3; ++k)
        {
            const V hip{side * 0.9f, 2.4f - 1.f * k, hz - 0.6f};
            const V dir{side * std::cos(angle[k]), std::sin(angle[k]), 0};
            const V foot{side * 0.9f + dir.x * reach[k], 2.0f - 1.f * k + dir.y * reach[k], 0};
            V kn = hip * 0.45f + foot * 0.55f + V{dir.x * 0.8f, dir.y * 0.8f, 0};
            kn.z = hip.z + 2.8f;
            addLeg(m, b, {hip, kn, foot, 0.42f, 0.32f, 0.12f, leg, leg, leg}, side, k, (side < 0) == (k % 2 == 0), 16.f,
                   12.f);
        }
    ell(m, b, {0, 1.6f, hz + 0.2f}, 1.4f, 2.4f, 1.3f, body, 8);
    ell(m, b, {0, -1.1f, hz + 0.3f}, 0.7f, 0.8f, 0.9f, body, 6);
    const V gc{0, -1.6f - 3.2f * g, hz + 0.3f + 0.4f * g};
    ell(m, gst, gc, 2.6f * g, 3.4f * g, 2.2f * g, gaster, 10);
    for (int i = -1; i <= 1; ++i)
    {
        const float f = g * (1.f - 0.15f * (float)std::abs(i));
        ell(m, gst, gc + V{0, i * 1.3f * g, 0}, 2.7f * f, 0.45f * f, 2.3f * f, body, 10);
    }
    if (queen)  // two pairs of translucent wings lying back over the gaster
        for (int side = -1; side <= 1; side += 2)
            for (int pair = 0; pair < 2; ++pair)
            {
                const float spread = pair == 0 ? 0.28f : 0.5f;
                const V root{side * 0.6f, 1.6f - pair * 0.8f, hz + 1.5f + pair * 0.1f};
                const V c = root + V{side * std::sin(spread) * 5.f, -std::cos(spread) * 5.f, 0};
                ell(m, b, c, 1.4f, 5.2f, 0.12f, 0x60d9e6ffu, 8);
                m.solids.back().rz = side * spread * kDeg;
            }
    ell(m, head, {0, 5.4f, hz + 0.7f}, 1.9f, 1.8f, 1.5f, body, 8);
    for (int side = -1; side <= 1; side += 2)
    {
        ell(m, head, {side * 1.55f, 5.9f, hz + 1.3f}, 0.45f, 0.45f, 0.45f, eye, 6);
        // mandible
        const V m0{side * 0.9f, 6.9f, hz + 0.1f};
        const int j = addPart(m, side < 0 ? "jaw_L" : "jaw_R", Role::Other, head, m0.x, m0.y, m0.z, side);
        const float open = 0.2f + 0.9f * 0.25f;
        const V m1 = m0 + V{side * std::sin(open) * 1.6f, std::cos(open) * 1.6f, -0.2f};
        const V m2 = m1 + V{-side * 0.9f * std::cos(open), 0.9f * std::sin(open) + 0.3f, 0.f};
        rod(m, j, m0, m1, 0.35f, 0.28f, jaw);
        rod(m, j, m1, m2, 0.28f, 0.06f, jaw);
        wave(m, 0, j, Channel::Rot, 6.f * (float)-side, 3);
        keys(m, 2, j, Channel::Rot,
             {{0.f, 0.f}, {0.3f, 35.f * (float)-side}, {0.45f, 35.f * (float)-side}, {0.55f, 10.f * (float)side},
              {1.f, 0.f}});
        // antenna: shaft and whip, feeling around
        const V a0{side * 0.7f, 6.6f, hz + 1.6f};
        const V a1 = a0 + V{side * 1.0f, 0.6f, 2.0f};
        const V a2 = a1 + V{side * 0.9f, 2.4f, -0.4f};
        const int an = addPart(m, side < 0 ? "antenna_L" : "antenna_R", Role::Antenna, head, a0.x, a0.y, a0.z, side);
        rod(m, an, a0, a1, 0.18f, 0.15f, leg, 4);
        rod(m, an, a1, a2, 0.15f, 0.08f, leg, 4);
        wave(m, 0, an, Channel::Rot, 18.f * (float)side, 4);
        wave(m, 1, an, Channel::RotX, 12.f, 4);
        keys(m, 3, an, Channel::RotX, {{0.f, 0.f}, {0.4f, -60.f}, {1.f, -60.f}});
    }
    m.poses[0].length = 6.f;
    wave(m, 0, head, Channel::Rot, 14.f, 2);
    wave(m, 0, gst, Channel::RotX, 3.f, 3);
    m.poses[1].length = 0.6f;
    wave(m, 1, b, Channel::Z, 0.2f, 4);
    keys(m, 2, b, Channel::RotX, {{0.f, 0.f}, {0.5f, 20.f}, {1.f, 0.f}});
    keys(m, 2, b, Channel::Y, {{0.f, 0.f}, {0.25f, 0.f}, {0.55f, 2.2f}, {1.f, 0.f}});
    keys(m, 2, gst, Channel::RotX, {{0.f, 0.f}, {0.5f, -35.f}, {1.f, 0.f}});  // gaster forward (acid)
    flipDead(m, hz);
    if (queen)
        grow(m, 1.15f);
    m.behavior.type  = queen ? Behavior::Guard : Behavior::Pack;
    m.game.nameEn    = queen ? "Ant Queen" : "Giant Ant";
    m.game.nameDe    = queen ? "Ameisenkönigin" : "Riesenameise";
    m.game.level     = queen ? 5 : 3;
    m.game.hitpoints = queen ? 30 : 6;
    m.game.attack    = queen ? 75 : 50;
    m.game.defense   = queen ? 25 : 10;
    m.game.strength  = queen ? 6 : 3;
    m.game.armor     = queen ? 3 : 2;
    m.game.tile      = 67;
    return m;
}

struct Example
{
    const char* en;
    const char* de;
    Model (*make)();
};
const Example kExamples[] = {
    {"Stone golem", "Steingolem", [] { return makeGolem(); }},
    {"Floating eye", "Schwebendes Auge", [] { return makeEye(); }},
    {"Player (adventurer)", "Spieler (Abenteurer)", [] { return makePlayer(); }},
    {"Black widow", "Schwarze Witwe", [] { return makeSpider(4); }},
    {"Tarantula", "Tarantel", [] { return makeSpider(3); }},
    {"Giant spider", "Riesenspinne", [] { return makeSpider(2); }},
    {"Spider queen", "Spinnenkönigin", [] { return makeSpider(5); }},
    {"Hunting spider", "Jagdspinne", [] { return makeSpider(0); }},
    {"Pale cave spider", "Bleiche Höhlenspinne", [] { return makeSpider(1); }},
    {"Ant lion", "Ameisenlöwe", [] { return makeAntlion(); }},
    {"Giant ant", "Riesenameise", [] { return makeAnt(false); }},
    {"Ant queen", "Ameisenkönigin", [] { return makeAnt(true); }},
    {"Black scorpion", "Schwarzer Skorpion", [] { return makeScorpion(false); }},
    {"Sand scorpion", "Sandskorpion", [] { return makeScorpion(true); }},
    {"Crystal sentinel", "Kristallwächter", [] { return makeCrystal(false); }},
    {"Ice crystal", "Eiskristall", [] { return makeCrystal(true); }},
};
}  // namespace

int count()
{
    return (int)std::size(kExamples);
}
std::string nameEn(int i)
{
    return i >= 0 && i < count() ? kExamples[i].en : "";
}
std::string nameDe(int i)
{
    return i >= 0 && i < count() ? kExamples[i].de : "";
}
Model make(int i)
{
    if (i < 0 || i >= count())
        return {};
    Model m = kExamples[i].make();
    m.ensureRoot();
    m.fixPoseLengths();
    return m;
}
}  // namespace ll::meshex
