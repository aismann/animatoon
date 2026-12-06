// Lost Labyrinth: Portals - Axmol port
// Crystal sentinel, see CrystalShape.h. A tiny software 3D renderer for DrawNode:
// meshes (vertices + triangles) -> rotate / move -> perspective from above -> back-face culling ->
// flat lighting per face -> sort far to near -> drawColoredTriangle.
#include "CrystalShape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

using namespace ax;

namespace
{
constexpr float kPi  = std::numbers::pi_v<float>;
constexpr float kTau = 2.f * kPi;

// ---------------------------------------------------------------- 3D math
struct V3
{
    float x = 0, y = 0, z = 0;
};
constexpr V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr V3 operator*(V3 a, float f) { return {a.x * f, a.y * f, a.z * f}; }
constexpr float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 normalized(V3 a)
{
    const float l = std::sqrt(dot(a, a));
    return l > 1e-6f ? a * (1.f / l) : V3{0, 0, 1};
}

// rotation matrix (rows)
struct M3
{
    V3 r0{1, 0, 0}, r1{0, 1, 0}, r2{0, 0, 1};
    V3 operator*(V3 v) const { return {dot(r0, v), dot(r1, v), dot(r2, v)}; }
};
M3 mul(const M3& a, const M3& b)
{
    const V3 c0{b.r0.x, b.r1.x, b.r2.x}, c1{b.r0.y, b.r1.y, b.r2.y}, c2{b.r0.z, b.r1.z, b.r2.z};
    return {{dot(a.r0, c0), dot(a.r0, c1), dot(a.r0, c2)},
            {dot(a.r1, c0), dot(a.r1, c1), dot(a.r1, c2)},
            {dot(a.r2, c0), dot(a.r2, c1), dot(a.r2, c2)}};
}
M3 rotZ(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{c, -s, 0}, {s, c, 0}, {0, 0, 1}};
}
M3 rotX(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{1, 0, 0}, {0, c, -s}, {0, s, c}};
}
M3 rotY(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{c, 0, s}, {0, 1, 0}, {-s, 0, c}};
}

// ---------------------------------------------------------------- meshes
struct Mesh3D
{
    std::vector<V3> v;
    std::vector<std::array<int, 3>> tri;  // counter-clockwise seen from outside
};

// double pyramid with n sides: radius r, tip heights top / bottom (bottom < 0)
Mesh3D bipyramid(int n, float r, float top, float bottom)
{
    Mesh3D m;
    for (int i = 0; i < n; ++i)
    {
        const float a = kTau * i / n;
        m.v.push_back({std::cos(a) * r, std::sin(a) * r, 0});
    }
    m.v.push_back({0, 0, top});
    m.v.push_back({0, 0, bottom});
    for (int i = 0; i < n; ++i)
    {
        const int j = (i + 1) % n;
        m.tri.push_back({i, j, n});      // upper half
        m.tri.push_back({j, i, n + 1});  // lower half
    }
    return m;
}

const Mesh3D& coreMesh()
{
    static const Mesh3D m = bipyramid(6, 5.2f, 8.5f, -6.5f);
    return m;
}
const Mesh3D& shardMesh()
{
    static const Mesh3D m = bipyramid(3, 1.6f, 3.4f, -2.2f);
    return m;
}

// ---------------------------------------------------------------- renderer
constexpr float kCamera = 70.f;  // camera distance (perspective strength)
// the camera looks down at the floor tilted by this angle (0 = straight from above), so the height of the
// crystal is visible; it stays the same for every facing because the model is turned, not the node
constexpr float kPitch = 0.62f;
const V3 kLight = normalized({-0.45f, 0.35f, 0.82f});  // from the upper left, above

struct Face
{
    std::array<Vec2, 3> p;
    float depth;  // mean z: higher = nearer to the camera
    Color c;
};

struct Scene3D
{
    std::vector<Face> faces;
    Vec2 center;  // floor point (x 0, y 0, z 0) on the node
    M3 yaw;       // facing: the whole model is turned, the light stays fixed

    Vec2 project(V3 w) const { return projectTurned(yaw * w); }
    static float depthOf(V3 w) { return w.z * std::cos(kPitch) - w.y * std::sin(kPitch); }
    Vec2 projectTurned(V3 w) const
    {
        const float sy = w.y * std::cos(kPitch) + w.z * std::sin(kPitch);
        const float s  = kCamera / (kCamera - std::min(depthOf(w), kCamera - 5.f));
        return center + Vec2(w.x * s, sy * s);
    }

    // adds the mesh rotated by rot, moved to pos; face colour = base * light
    void add(const Mesh3D& m, const M3& rot, V3 pos, Color base, float glow, float scale = 1.f)
    {
        std::vector<V3> w(m.v.size());
        for (size_t i = 0; i < m.v.size(); ++i)
            w[i] = rot * (m.v[i] * scale) + pos;
        for (const auto& t : m.tri)
            addTri(w[t[0]], w[t[1]], w[t[2]], base, glow);
    }

    void addTri(V3 a, V3 b, V3 c, Color base, float glow)
    {
        a = yaw * a;
        b = yaw * b;
        c = yaw * c;
        const Vec2 pa = projectTurned(a), pb = projectTurned(b), pc = projectTurned(c);
        // back-face culling on the projected winding (camera looks down -z)
        if ((pb.x - pa.x) * (pc.y - pa.y) - (pb.y - pa.y) * (pc.x - pa.x) <= 0.f)
            return;
        const V3 n      = normalized(cross(b - a, c - a));
        const float dif = std::max(0.f, dot(n, kLight));
        // crystal: some ambient, strong diffuse, a sharp highlight on faces turned to the light
        const float spec = std::pow(std::max(0.f, dot(n, normalized(kLight + V3{0, 0, 1}))), 12.f);
        const float l    = 0.38f + 0.75f * dif + glow;
        Color col(std::min(1.f, base.r * l + spec * 0.8f), std::min(1.f, base.g * l + spec * 0.8f),
                  std::min(1.f, base.b * l + spec * 0.8f), base.a);
        faces.push_back({{pa, pb, pc}, (depthOf(a) + depthOf(b) + depthOf(c)) / 3.f, col});
    }

    void flush(DrawNode* d)
    {
        std::stable_sort(faces.begin(), faces.end(), [](const Face& x, const Face& y) { return x.depth < y.depth; });
        for (const auto& f : faces)
        {
            const Color c3[3] = {f.c, f.c, f.c};
            d->drawColoredTriangle(f.p.data(), c3);
        }
        faces.clear();
    }
};

struct Look
{
    Color core, shard, glow;
};
const Look kLooks[crystalshape::VARIANT_COUNT] = {
    {Color(0.62f, 0.30f, 0.92f, 1.f), Color(0.86f, 0.72f, 1.00f, 1.f), Color(0.80f, 0.45f, 1.00f, 1.f)},  // amethyst
    {Color(0.30f, 0.70f, 0.95f, 1.f), Color(0.85f, 0.95f, 1.00f, 1.f), Color(0.55f, 0.90f, 1.00f, 1.f)},  // ice
};

float smooth01(float x)
{
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
}
}  // namespace

namespace crystalshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    // variant = look + VARIANT_COUNT * facing (0 up, 1 right, 2 down, 3 left), see MainScene
    const int facing = std::clamp(variant, 0, 4 * VARIANT_COUNT - 1) / VARIANT_COUNT;
    const Look& look = kLooks[std::clamp(variant, 0, 4 * VARIANT_COUNT - 1) % VARIANT_COUNT];
    auto fade        = [&](Color c, float a = 1.f) { return Color(c.r, c.g, c.b, c.a * a * alpha); };

    Scene3D sc;
    sc.center = Vec2(kSize * 0.5f, kSize * 0.5f - 5.f);  // floor point a bit low: the crystal floats above it
    sc.yaw    = rotZ(-kPi * 0.5f * facing);  // clockwise like the node rotation of the other monsters

    // ---- pose parameters
    float hover = 10.f, bob = 0.f, spin = 0.f, lean = 0.f, orbit = 0.f, orbitR = 10.5f, orbitZ = 0.f, glow = 0.f;
    float shardOut = 0.f;  // fight: shards shoot forward (+y)
    if (pose == pb::CREATURE_IDLE)
    {
        const float u = std::fmod(t, kLoopIdle);
        bob   = std::sin(kTau * u / 2.f) * 1.4f;   // 3 bobs per loop
        spin  = kTau * u / kLoopIdle;              // 1 turn per loop
        orbit = -kTau * u / 3.f;                   // 2 orbits per loop
        glow  = 0.12f + 0.10f * std::sin(kTau * u / 1.5f);
    }
    else if (pose == pb::CREATURE_RUN)
    {
        const float u = std::fmod(t, kLoopRun);
        bob    = std::sin(kTau * u / (kLoopRun * 0.5f)) * 0.8f;
        spin   = kTau * u / kLoopRun;
        orbit  = -kTau * u / kLoopRun;
        lean   = 0.35f;
        hover  = 8.5f;
        orbitR = 9.5f;
        orbitZ = -1.5f;
        glow   = 0.15f;
    }
    else if (pose == pb::CREATURE_FIGHT)
    {
        const float f = std::clamp(t / kPoseFight, 0.f, 1.f);
        const float k = std::sin(kPi * f);
        lean     = 0.55f * k;
        shardOut = 11.f * k;
        spin     = kTau * f * 1.5f;
        orbit    = -kTau * f;
        glow     = 0.15f + 0.6f * k;
    }

    // ---- shadow on the floor (gets smaller and lighter the higher the crystal floats)
    if (pose != pb::CREATURE_DEAD)
    {
        const float h = hover + bob;
        d->drawSolidCircle(sc.project({0.5f, 0.f, 0.f}), 1.f, 0.f, 24, 9.f - h * 0.25f, (9.f - h * 0.25f) * std::cos(kPitch),
                           Color(0, 0, 0, 0.30f * alpha));
        // soft glow around the core
        const Vec2 c = sc.project({0, 0, h});
        d->drawSolidCircle(c, 1.f, 0.f, 24, 7.5f, 7.5f, fade(look.glow, 0.06f + glow * 0.2f));
    }

    if (pose == pb::CREATURE_DEAD)
    {
        // the core bursts: every face flies out along its normal, falls with gravity and bounces once
        const float f   = std::clamp(t / kPoseDead, 0.f, 1.f);
        const float tt  = std::min(t, 1.2f);
        const float out = 1.f - std::exp(-tt * 4.f);
        const float vis = 1.f - smooth01((f - 0.55f) / 0.45f);
        const Mesh3D& m   = coreMesh();
        const M3 rot    = rotX(0.2f);
        int idx         = 0;
        for (const auto& tr : m.tri)
        {
            V3 a = rot * m.v[tr[0]], b = rot * m.v[tr[1]], c = rot * m.v[tr[2]];
            const V3 mid = (a + b + c) * (1.f / 3.f);
            V3 dir       = normalized(V3{mid.x, mid.y, 0.3f});
            // fall: z(t) = 10 + 6 t - 30 t^2, stops on the floor (z of the piece >= 0.5)
            float z = 10.f + 6.f * tt - 30.f * tt * tt;
            if (z < 0.5f)
                z = 0.5f + std::abs(std::sin(tt * 9.f)) * std::max(0.f, 1.2f - tt) * 1.5f;  // small bounce
            const V3 move{dir.x * 9.f * out, dir.y * 9.f * out, z};
            // each piece shrinks around its middle and tumbles a little
            const float shrink = 0.75f - 0.25f * out;
            const M3 tumble    = rotZ(out * (idx % 2 ? 1.2f : -1.2f));
            a = tumble * ((a - mid) * shrink) + move;
            b = tumble * ((b - mid) * shrink) + move;
            c = tumble * ((c - mid) * shrink) + move;
            sc.addTri(a, b, c, fade(look.core, vis), 0.f);
            sc.addTri(a, c, b, fade(look.core, vis * 0.8f), 0.f);  // back side, pieces lie on the floor
            ++idx;
        }
        // shards drop to the floor around it
        for (int i = 0; i < 4; ++i)
        {
            const float a = kTau * i / 4.f + 0.4f;
            float z       = 10.f - 40.f * tt * tt;
            z             = std::max(z, 1.f);
            sc.add(shardMesh(), mul(rotZ(a * 3.f), rotX(kPi * 0.5f * out)),
                   {std::cos(a) * (10.5f + 3.f * out), std::sin(a) * (10.5f + 3.f * out), z}, fade(look.shard, vis), 0.f);
        }
        sc.flush(d);
        return;
    }

    // ---- core
    const float h    = hover + bob;
    const M3 coreRot = mul(rotX(lean), mul(rotZ(spin), rotY(0.12f)));
    sc.add(coreMesh(), coreRot, {0, lean * 3.f, h}, fade(look.core, 0.95f), glow * 0.6f);

    // ---- four shards orbiting at different heights, each spinning on its own
    for (int i = 0; i < 4; ++i)
    {
        const float a = orbit + kTau * i / 4.f;
        const float z = h + orbitZ + (i % 2 ? 3.5f : -3.5f) + std::sin(a * 2.f) * 1.2f;
        V3 pos{std::cos(a) * orbitR, std::sin(a) * orbitR, z};
        pos.y += shardOut * (0.6f + 0.4f * std::cos(a));  // fight: thrown towards the target in front
        const M3 r = mul(rotZ(-a * 2.f), rotX(0.5f + 0.3f * i));
        sc.add(shardMesh(), r, pos, fade(look.shard, 0.95f), glow * 0.4f);
    }
    sc.flush(d);

    // ---- bright spark in the middle of the core (shines through)
    const Vec2 c = sc.project({0, lean * 3.f, h + 2.f});
    d->drawDot(c, 1.6f + glow * 1.5f, fade(look.glow, 0.35f + glow * 0.4f));
    d->drawDot(c, 0.7f + glow, fade(Color(1, 1, 1, 1), 0.6f + glow * 0.4f));
}
}  // namespace crystalshape
