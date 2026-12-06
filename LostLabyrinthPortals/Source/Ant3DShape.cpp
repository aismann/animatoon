// Lost Labyrinth: Portals - Axmol port
// 3D ant, see Ant3DShape.h; drawn with the software 3D renderer in Soft3D.h.
// The body hangs on a body matrix (rear up / flip); head and gaster have their own small turns; the legs
// are two tubes each between points computed per frame (tripod gait), like Spider3DShape.
#include "Ant3DShape.h"
#include "Soft3D.h"

#include <algorithm>
#include <cmath>

using namespace ax;

namespace
{
using namespace soft3d;

struct Look
{
    Color body, gaster, leg, jaw, eye, wing;
    float size, gasterSize, shine;
    bool wings;
};
const Look kLooks[ant3dshape::VARIANT_COUNT] = {
    // worker: red-brown, darker gaster
    {Color(0.55f, 0.20f, 0.10f, 1), Color(0.40f, 0.14f, 0.08f, 1), Color(0.45f, 0.17f, 0.09f, 1),
     Color(0.25f, 0.08f, 0.04f, 1), Color(0.05f, 0.03f, 0.03f, 1), Color(0, 0, 0, 0), 1.f, 1.f, 0.55f, false},
    // queen: dark brown-black, golden gaster bands, big gaster and wings
    {Color(0.22f, 0.13f, 0.08f, 1), Color(0.30f, 0.20f, 0.08f, 1), Color(0.20f, 0.12f, 0.07f, 1),
     Color(0.12f, 0.06f, 0.03f, 1), Color(0.60f, 0.45f, 0.10f, 1), Color(0.85f, 0.90f, 1.00f, 0.38f), 1.15f, 1.45f,
     0.65f, true},
};

const Mesh3D& headMesh()
{
    static const Mesh3D m = ellipsoid(1.9f, 1.8f, 1.5f, 8, 5);
    return m;
}
const Mesh3D& thoraxMesh()
{
    static const Mesh3D m = ellipsoid(1.4f, 2.4f, 1.3f, 8, 5);
    return m;
}
const Mesh3D& waistMesh()
{
    static const Mesh3D m = ellipsoid(0.7f, 0.8f, 0.9f, 6, 3);
    return m;
}
const Mesh3D& gasterMesh()
{
    static const Mesh3D m = ellipsoid(2.6f, 3.4f, 2.2f, 10, 6);
    return m;
}
const Mesh3D& bandMesh()
{
    static const Mesh3D m = ellipsoid(2.7f, 0.45f, 2.3f, 10, 4);
    return m;
}
const Mesh3D& wingMesh()
{
    static const Mesh3D m = ellipsoid(1.4f, 5.2f, 0.12f, 8, 3);
    return m;
}
const Mesh3D& jointMesh()
{
    static const Mesh3D m = ellipsoid(0.5f, 0.5f, 0.5f, 6, 3);
    return m;
}
}  // namespace

namespace ant3dshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    const int v      = std::clamp(variant, 0, 4 * VARIANT_COUNT - 1);
    const int facing = v / VARIANT_COUNT;
    const Look& lk   = kLooks[v % VARIANT_COUNT];
    const float S    = lk.size;

    Scene3D sc;
    sc.center = Vec2(kSize * 0.5f, kSize * 0.5f - 3.f);
    sc.yaw    = rotZ(-kPi * 0.5f * facing);
    sc.shine  = lk.shine;
    sc.zoom   = S;

    float hz = 3.2f, bodyY = 0.f, pitch = 0.f, roll = 0.f, vis = 1.f;
    float headTurn = 0.f, antenna = 0.f, jaw = 0.25f, gasterUp = 0.f, breathe = 1.f, wing = 0.f;
    float gait = 0.f, stride = 0.f, lift = 0.f, curl = 0.f, frontUp = 0.f;
    if (pose == pb::CREATURE_IDLE)
    {
        const float u = std::fmod(t, kLoopIdle);
        antenna  = std::sin(kTau * u / 1.5f);
        headTurn = 0.25f * std::sin(kTau * u / 3.f);
        breathe  = 1.f + 0.04f * std::sin(kTau * u / 2.f);
        wing     = 0.05f * std::sin(kTau * u / 0.75f);
        jaw      = 0.25f + 0.1f * std::sin(kTau * u / 2.f);
    }
    else if (pose == pb::CREATURE_RUN)
    {
        const float u = std::fmod(t, kLoopRun);
        gait    = kTau * u / (kLoopRun * 0.5f);
        stride  = 2.4f;
        lift    = 2.2f;
        hz += 0.2f * std::abs(std::sin(gait));
        antenna = 0.5f * std::sin(2.f * gait);
        wing    = 0.08f * std::sin(gait);
    }
    else if (pose == pb::CREATURE_FIGHT)
    {
        const float f = std::clamp(t / kPoseFight, 0.f, 1.f);
        const float k = std::sin(kPi * f);
        pitch    = 0.35f * k;
        frontUp  = k;
        bodyY    = 2.2f * std::sin(kPi * std::clamp((f - 0.25f) / 0.6f, 0.f, 1.f));
        jaw      = f < 0.45f ? 0.25f + 0.75f * smooth01(f / 0.3f) : 1.f - smooth01((f - 0.45f) / 0.12f);
        gasterUp = 0.6f * k;  // curls the gaster forward under the body (sprays acid)
        antenna  = -0.6f * k;
        wing     = 0.25f * k;
    }
    else  // dead
    {
        const float f = std::clamp(t / kPoseDead, 0.f, 1.f);
        roll = kPi * smooth01(t / 0.5f);
        hz   = 3.2f - 0.6f * smooth01(t / 0.5f) + 1.5f * std::sin(kPi * std::clamp(t / 0.5f, 0.f, 1.f));
        curl = smooth01((t - 0.2f) / 0.9f);
        jaw  = 0.5f;
        vis  = 1.f - smooth01((f - 0.6f) / 0.4f);
    }
    auto col = [&](Color c) { return Color(c.r, c.g, c.b, c.a * vis * alpha); };

    const M3 bodyRot = mul(rotY(roll), rotX(pitch));
    const V3 bodyPos{0, bodyY, hz};
    auto body = [&](V3 p) { return bodyRot * p + bodyPos; };

    d->drawSolidCircle(sc.project({0, bodyY - 1.f, 0}), 1.f, 0.f, 24, 8.f, 8.f * std::cos(kPitch) * 1.5f,
                       Color(0, 0, 0, 0.28f * vis * alpha));

    // ---- six legs from the thorax
    constexpr float kAngle[3] = {0.75f, 0.0f, -0.7f};
    constexpr float kReach[3] = {8.0f, 7.5f, 9.0f};
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 3; ++k)
        {
            const V3 hipL{side * 0.9f, 2.4f - 1.0f * k, -0.6f};
            const V3 hip = body(hipL);
            const V3 dir{side * std::cos(kAngle[k]), std::sin(kAngle[k]), 0};
            V3 foot{side * 0.9f + dir.x * kReach[k], 2.0f - 1.0f * k + dir.y * kReach[k] + bodyY * 0.6f, 0};
            if (stride > 0.f)
            {
                const bool groupA = ((side < 0) == (k % 2 == 0));
                const float ph    = gait + (groupA ? 0.f : kPi);
                foot.y += std::sin(ph) * stride;
                foot.z = std::max(0.f, std::cos(ph)) * lift;
            }
            if (frontUp > 0.f && k == 0)
                foot = foot + V3{-side * 1.5f * frontUp, 2.0f * frontUp, 4.5f * frontUp};
            if (curl > 0.f)
                foot = foot * (1.f - curl) + body(hipL + V3{side * 1.6f, (1.f - k) * 0.6f, -3.0f}) * curl;
            V3 knee = hip * 0.45f + foot * 0.55f + V3{dir.x * 0.8f, dir.y * 0.8f, 0};
            knee.z  = std::max(hip.z, foot.z) + 2.8f * (1.f - curl * 0.5f);
            sc.add(tube(hip, knee, 0.42f, 0.32f), M3{}, {}, col(lk.leg), 0.f);
            sc.add(tube(knee, foot, 0.32f, 0.12f), M3{}, {}, col(lk.leg), 0.f);
            sc.add(jointMesh(), M3{}, knee, col(lk.leg), 0.f, 0.7f);
        }

    // ---- body: thorax, waist, gaster (curls forward when attacking)
    sc.add(thoraxMesh(), bodyRot, body({0, 1.6f, 0.2f}), col(lk.body), 0.f);
    sc.add(waistMesh(), bodyRot, body({0, -1.1f, 0.3f}), col(lk.body), 0.f);
    {
        const M3 gRot  = mul(bodyRot, rotX(-gasterUp));
        const V3 pivot = body({0, -1.6f, 0.3f});
        const float g  = lk.gasterSize;
        const V3 c     = pivot + gRot * V3{0, -3.2f * g, 0.4f * g};
        sc.add(gasterMesh(), gRot, c, col(lk.gaster), 0.f, g * breathe);
        for (int i = -1; i <= 1; ++i)  // three bands over the gaster
            sc.add(bandMesh(), gRot, c + gRot * V3{0, i * 1.3f * g, 0}, col(lk.body), 0.f, g * breathe * (1.f - 0.15f * std::abs(i)));
    }
    // ---- wings of the queen: two pairs lying back over the gaster, translucent
    if (lk.wings && curl < 0.5f)
        for (int side = -1; side <= 1; side += 2)
            for (int pair = 0; pair < 2; ++pair)
            {
                const float spread = (pair == 0 ? 0.28f : 0.5f) + wing;
                const M3 wr = mul(bodyRot, mul(rotZ(side * spread), rotY(-side * 0.15f)));
                const V3 root = body({side * 0.6f, 1.6f - pair * 0.8f, 1.5f + pair * 0.1f});
                sc.add(wingMesh(), wr, root + wr * V3{0, -5.0f, 0}, col(lk.wing), 0.2f);
            }

    // ---- head with mandibles and antennae
    const M3 headRot = mul(bodyRot, rotZ(headTurn));
    const V3 neck    = body({0, 3.8f, 0.4f});
    auto head        = [&](V3 p) { return headRot * p + neck; };
    sc.add(headMesh(), headRot, head({0, 1.6f, 0.3f}), col(lk.body), 0.f);
    for (int side = -1; side <= 1; side += 2)
    {
        // mandible: two segments, swinging outwards when open
        const float open = 0.2f + 0.9f * jaw;
        const V3 m0      = head({side * 0.9f, 3.1f, -0.3f});
        const V3 m1      = m0 + headRot * V3{side * std::sin(open) * 1.6f, std::cos(open) * 1.6f, -0.2f};
        const V3 m2      = m1 + headRot * V3{-side * 0.9f * std::cos(open), 0.9f * std::sin(open) + 0.3f, 0.f};
        sc.add(tube(m0, m1, 0.35f, 0.28f), M3{}, {}, col(lk.jaw), 0.f);
        sc.add(tube(m1, m2, 0.28f, 0.06f), M3{}, {}, col(lk.jaw), 0.f);
        // antenna: shaft up and out, elbow, whip forwards
        const float a  = antenna * (side < 0 ? 1.f : -1.f);
        const V3 a0    = head({side * 0.7f, 2.8f, 1.2f});
        V3 a1          = a0 + headRot * V3{side * 1.0f, 0.6f, 2.0f};
        V3 a2          = a1 + headRot * V3{side * (0.9f + 0.4f * a), 2.4f, -0.4f + 0.5f * a};
        if (curl > 0.f)
            a2 = a2 * (1.f - curl) + head({side * 1.0f, 2.4f, -1.5f}) * curl;
        sc.add(tube(a0, a1, 0.18f, 0.15f), M3{}, {}, col(lk.leg), 0.f);
        sc.add(tube(a1, a2, 0.15f, 0.08f), M3{}, {}, col(lk.leg), 0.f);
    }
    sc.flush(d);

    // eyes: dark (worker) or golden (queen) dots on the sides of the head
    if (curl < 0.5f)
        for (int side = -1; side <= 1; side += 2)
        {
            const Vec2 e = sc.project(head({side * 1.55f, 2.1f, 0.9f}));
            d->drawDot(e, 0.45f * S, col(lk.eye));
            d->drawDot(e + Vec2(0.12f, 0.12f), 0.13f, col(Color(1, 1, 1, 0.7f)));
        }
}
}  // namespace ant3dshape
