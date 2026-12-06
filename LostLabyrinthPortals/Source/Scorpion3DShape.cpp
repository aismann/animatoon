// Lost Labyrinth: Portals - Axmol port
// 3D scorpion, see Scorpion3DShape.h; drawn with the software 3D renderer in Soft3D.h.
// The tail is a chain of segments in the y-z plane of the body: each joint adds a bend, so `curl` lifts it
// from lying straight behind the body up into the arch over the back, and the strike bends it further.
#include "Scorpion3DShape.h"
#include "Soft3D.h"

#include <algorithm>
#include <cmath>

using namespace ax;

namespace
{
using namespace soft3d;

struct Look
{
    Color body, plate, leg, claw, sting;
    float shine;
};
const Look kLooks[scorpion3dshape::VARIANT_COUNT] = {
    {Color(0.10f, 0.09f, 0.09f, 1), Color(0.16f, 0.14f, 0.13f, 1), Color(0.12f, 0.11f, 0.10f, 1),
     Color(0.14f, 0.12f, 0.11f, 1), Color(0.55f, 0.12f, 0.08f, 1), 0.7f},
    {Color(0.78f, 0.64f, 0.36f, 1), Color(0.70f, 0.55f, 0.30f, 1), Color(0.82f, 0.70f, 0.42f, 1),
     Color(0.74f, 0.58f, 0.30f, 1), Color(0.35f, 0.20f, 0.10f, 1), 0.35f},
};

const Mesh3D& carapaceMesh()
{
    static const Mesh3D m = ellipsoid(2.5f, 2.6f, 1.2f, 8, 4);
    return m;
}
const Mesh3D& segMesh()
{
    static const Mesh3D m = ellipsoid(1.f, 1.f, 1.f, 8, 4);
    return m;
}
const Mesh3D& handMesh()
{
    static const Mesh3D m = ellipsoid(1.25f, 1.9f, 0.95f, 8, 4);
    return m;
}
const Mesh3D& bulbMesh()
{
    static const Mesh3D m = ellipsoid(0.95f, 1.2f, 0.9f, 8, 4);
    return m;
}
const Mesh3D& jointMesh()
{
    static const Mesh3D m = ellipsoid(0.5f, 0.5f, 0.5f, 6, 3);
    return m;
}

constexpr float kLegAngle[4] = {0.55f, 0.1f, -0.35f, -0.8f};
}  // namespace

namespace scorpion3dshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    const int v      = std::clamp(variant, 0, 4 * VARIANT_COUNT - 1);
    const int facing = v / VARIANT_COUNT;
    const Look& lk   = kLooks[v % VARIANT_COUNT];

    Scene3D sc;
    sc.center = Vec2(kSize * 0.5f, kSize * 0.5f - 2.f);
    sc.yaw    = rotZ(-kPi * 0.5f * facing);
    sc.shine  = lk.shine;

    float hz = 2.0f, bodyY = 0.f, roll = 0.f, sway = 0.f, vis = 1.f;
    float curl = 1.f, tailSway = 0.f, strike = 0.f, pinch = 0.4f, armFwd = 0.f;
    float gait = 0.f, stride = 0.f, lift = 0.f, legCurl = 0.f;
    if (pose == pb::CREATURE_IDLE)
    {
        const float u = std::fmod(t, kLoopIdle);
        tailSway = 0.12f * std::sin(kTau * u / 3.f);
        curl     = 1.f + 0.06f * std::sin(kTau * u / 2.f);
        pinch    = 0.4f + 0.35f * std::sin(kTau * u / 1.5f);
        sway     = 0.04f * std::sin(kTau * u / 6.f);
    }
    else if (pose == pb::CREATURE_RUN)
    {
        const float u = std::fmod(t, kLoopRun);
        gait   = kTau * u / (kLoopRun * 0.5f);
        stride = 1.9f;
        lift   = 1.8f;
        hz += 0.15f * std::abs(std::sin(gait));
        curl   = 0.95f + 0.05f * std::sin(gait);
        armFwd = 0.6f;
        pinch  = 0.2f;
    }
    else if (pose == pb::CREATURE_FIGHT)
    {
        const float f = std::clamp(t / kPoseFight, 0.f, 1.f);
        armFwd = std::sin(kPi * f);
        pinch  = f < 0.35f ? 1.f : 0.f;  // open wide, then snap
        strike = std::sin(kPi * std::clamp((f - 0.2f) / 0.6f, 0.f, 1.f));
        bodyY  = 1.2f * strike;
    }
    else  // dead
    {
        const float f = std::clamp(t / kPoseDead, 0.f, 1.f);
        roll    = kPi * smooth01(t / 0.5f);
        hz      = 2.0f + 1.4f * std::sin(kPi * std::clamp(t / 0.5f, 0.f, 1.f)) + 0.3f * smooth01(t / 0.5f);
        curl    = 1.f - smooth01(t / 0.6f);
        legCurl = smooth01((t - 0.2f) / 0.9f);
        pinch   = 0.6f;
        vis     = 1.f - smooth01((f - 0.6f) / 0.4f);
    }
    auto col = [&](Color c, float a = 1.f) { return Color(c.r, c.g, c.b, c.a * a * vis * alpha); };

    const M3 bodyRot = mul(rotZ(sway), rotY(roll));
    const V3 bodyPos{0, bodyY, hz};
    auto body = [&](V3 p) { return bodyRot * p + bodyPos; };

    d->drawSolidCircle(sc.project({0, bodyY - 1.f, 0}), 1.f, 0.f, 24, 9.f, 9.f * std::cos(kPitch) * 1.25f,
                       Color(0, 0, 0, 0.28f * vis * alpha));

    // ---- eight legs
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 4; ++k)
        {
            const V3 hipL{side * 1.5f, 1.8f - 1.1f * k, -0.4f};
            const V3 hip = body(hipL);
            const V3 dir{side * std::cos(kLegAngle[k]), std::sin(kLegAngle[k]), 0};
            V3 foot{side * 1.5f + dir.x * 6.8f, 1.4f - 1.1f * k + dir.y * 6.8f + bodyY * 0.6f, 0};
            if (stride > 0.f)
            {
                const bool groupA = ((side < 0) == (k % 2 == 0));
                const float ph    = gait + (groupA ? 0.f : kPi);
                foot.y += std::sin(ph) * stride;
                foot.z = std::max(0.f, std::cos(ph)) * lift;
            }
            if (legCurl > 0.f)
                foot = foot * (1.f - legCurl) + body(hipL + V3{side * 1.6f, 0.f, -2.6f}) * legCurl;
            V3 knee = hip * 0.5f + foot * 0.5f + V3{dir.x * 0.6f, dir.y * 0.6f, 0};
            knee.z  = std::max(hip.z, foot.z) + 2.0f * (1.f - legCurl * 0.5f);
            sc.add(tube(hip, knee, 0.42f, 0.35f), M3{}, {}, col(lk.leg), 0.f);
            sc.add(tube(knee, foot, 0.35f, 0.12f), M3{}, {}, col(lk.leg), 0.f);
            sc.add(jointMesh(), M3{}, knee, col(lk.leg), 0.f);
        }

    // ---- body: carapace and seven plates getting narrower towards the tail
    sc.add(carapaceMesh(), bodyRot, body({0, 2.6f, 0.3f}), col(lk.plate), 0.f);
    for (int i = 0; i < 5; ++i)
    {
        const float w = 2.7f - 0.15f * i;
        const M3 s{{w, 0, 0}, {0, 0.95f, 0}, {0, 0, 1.15f}};
        sc.add(segMesh(), mul(bodyRot, s), body({0, 0.6f - 1.25f * i, 0.4f}), col(i % 2 ? lk.body : lk.plate), 0.f);
    }

    // ---- tail: five segments and the sting, bending in the y-z plane (turned sideways by tailSway)
    {
        const M3 tailRot = mul(bodyRot, rotZ(tailSway));
        V3 p             = body({0, -5.4f, 0.6f});
        float ang        = 0.25f * curl;  // 0 = straight back, pi/2 = straight up
        float r          = 0.95f;
        for (int i = 0; i < 6; ++i)
        {
            const float len  = i < 5 ? 1.75f + 0.08f * i : 1.4f;
            const V3 dirL    = {0.f, -std::cos(ang), std::sin(ang)};
            const V3 next    = p + tailRot * (dirL * len);
            if (i < 5)
            {
                sc.add(tube(p, next, r, r * 0.92f), M3{}, {}, col(i % 2 ? lk.plate : lk.body), 0.f);
                sc.add(jointMesh(), M3{}, next, col(lk.body), 0.f, r * 1.6f);
            }
            else
            {
                // telson: bulb and the curved sting
                const V3 c = p + tailRot * (dirL * 0.9f);
                sc.add(bulbMesh(), mul(tailRot, rotX(ang)), c, col(lk.sting), 0.1f);
                const V3 tipDir = {0.f, -std::cos(ang + 0.9f), std::sin(ang + 0.9f)};
                sc.add(tube(c, c + tailRot * (tipDir * 1.8f), 0.35f, 0.02f), M3{}, {}, col(lk.sting), 0.f);
            }
            p = next;
            r *= 0.9f;
            ang += (0.55f + 0.35f * strike) * curl;
        }
    }

    // ---- pincers: upper arm, forearm, hand with a fixed and a moving finger
    for (int side = -1; side <= 1; side += 2)
    {
        const V3 sh   = body({side * 1.7f, 4.0f, 0.2f});
        const V3 elb  = body({side * (4.2f - 1.0f * armFwd), 5.2f + 1.2f * armFwd, 0.6f});
        const V3 wr   = body({side * (3.2f - 1.2f * armFwd), 7.6f + 2.4f * armFwd, 0.7f});
        sc.add(tube(sh, elb, 0.55f, 0.5f), M3{}, {}, col(lk.claw), 0.f);
        sc.add(tube(elb, wr, 0.5f, 0.6f), M3{}, {}, col(lk.claw), 0.f);
        const V3 fwd  = normalized(wr - elb);
        const V3 hand = wr + fwd * 1.4f;
        const float yawH = std::atan2(-fwd.x, fwd.y);
        sc.add(handMesh(), rotZ(yawH), hand, col(lk.claw), 0.f);
        const V3 base = hand + fwd * 1.5f;
        const V3 sideV{fwd.y * side, -fwd.x * side, 0.f};  // outwards
        const float open = 0.15f + 0.55f * pinch;
        const V3 fixedTip  = base + fwd * 2.0f - sideV * 0.3f;
        const V3 movingTip = base + (fwd * std::cos(open) + sideV * std::sin(open)) * 2.0f;
        sc.add(tube(base - sideV * 0.4f, fixedTip, 0.42f, 0.08f), M3{}, {}, col(lk.claw), 0.f);
        sc.add(tube(base + sideV * 0.4f, movingTip, 0.38f, 0.08f), M3{}, {}, col(lk.plate), 0.f);
    }
    sc.flush(d);

    // eyes: two shining dots on the carapace
    if (roll < kPi * 0.5f)
        for (int side = -1; side <= 1; side += 2)
        {
            const Vec2 e = sc.project(body({side * 0.45f, 3.4f, 1.45f}));
            d->drawDot(e, 0.35f, col(Color(0.02f, 0.02f, 0.02f, 1)));
            d->drawDot(e + Vec2(0.1f, 0.1f), 0.12f, col(Color(1, 1, 1, 0.7f)));
        }
}
}  // namespace scorpion3dshape
