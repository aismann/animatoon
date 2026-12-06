// Lost Labyrinth: Portals - Axmol port
// Crystal sentinel, see CrystalShape.h; drawn with the software 3D renderer in Soft3D.h.
#include "CrystalShape.h"
#include "Soft3D.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

using namespace ax;

namespace
{
using namespace soft3d;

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

struct Look
{
    Color core, shard, glow;
};
const Look kLooks[crystalshape::VARIANT_COUNT] = {
    {Color(0.62f, 0.30f, 0.92f, 1.f), Color(0.86f, 0.72f, 1.00f, 1.f), Color(0.80f, 0.45f, 1.00f, 1.f)},  // amethyst
    {Color(0.30f, 0.70f, 0.95f, 1.f), Color(0.85f, 0.95f, 1.00f, 1.f), Color(0.55f, 0.90f, 1.00f, 1.f)},  // ice
};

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
