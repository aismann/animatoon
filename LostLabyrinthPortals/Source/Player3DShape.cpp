// Lost Labyrinth: Portals - Axmol port
// 3D player character, see Player3DShape.h; drawn with the software 3D renderer in Soft3D.h.
// Limbs are tubes between joints computed per frame from a few angles (hip swing, knee bend, shoulder
// swing, elbow bend); everything above the feet hangs on a root matrix that tips the body over when it dies.
#include "Player3DShape.h"
#include "Soft3D.h"

#include <algorithm>
#include <cmath>

using namespace ax;

namespace
{
using namespace soft3d;

const Color kSkin(0.92f, 0.74f, 0.60f, 1), kHair(0.36f, 0.22f, 0.12f, 1), kTunic(0.20f, 0.45f, 0.22f, 1),
    kTunicDark(0.15f, 0.34f, 0.17f, 1), kLeather(0.45f, 0.28f, 0.14f, 1), kBoot(0.28f, 0.17f, 0.09f, 1),
    kTrousers(0.35f, 0.30f, 0.24f, 1), kCape(0.62f, 0.12f, 0.10f, 1), kSteel(0.78f, 0.80f, 0.84f, 1),
    kGold(0.85f, 0.68f, 0.25f, 1), kShield(0.50f, 0.32f, 0.16f, 1), kEye(0.12f, 0.10f, 0.10f, 1);

const Mesh3D& headMesh()
{
    static const Mesh3D m = ellipsoid(1.45f, 1.5f, 1.7f, 10, 6);
    return m;
}
const Mesh3D& hairMesh()
{
    static const Mesh3D m = ellipsoid(1.6f, 1.65f, 1.35f, 10, 5);
    return m;
}
const Mesh3D& torsoMesh()
{
    static const Mesh3D m = cylinder(10, 1.75f, 2.2f, 4.6f);
    return m;
}
const Mesh3D& skirtMesh()  // lower tunic
{
    static const Mesh3D m = cylinder(10, 2.15f, 1.85f, 1.8f);
    return m;
}
const Mesh3D& beltMesh()
{
    static const Mesh3D m = cylinder(10, 1.95f, 1.95f, 0.55f);
    return m;
}
const Mesh3D& bootMesh()
{
    static const Mesh3D m = box(1.3f, 2.2f, 1.1f);
    return m;
}
const Mesh3D& handMesh()
{
    static const Mesh3D m = ellipsoid(0.5f, 0.5f, 0.55f, 6, 3);
    return m;
}
const Mesh3D& jointMesh()
{
    static const Mesh3D m = ellipsoid(0.62f, 0.62f, 0.62f, 6, 3);
    return m;
}
const Mesh3D& shieldMesh()
{
    static const Mesh3D m = cylinder(12, 2.1f, 2.1f, 0.35f);
    return m;
}
const Mesh3D& bossMesh()
{
    static const Mesh3D m = ellipsoid(0.6f, 0.6f, 0.35f, 6, 3);
    return m;
}

// direction of a limb swung by `swing` around the x axis (0 = straight down, + = forwards) and spread sideways
V3 limbDir(float swing, float spread)
{
    return normalized(V3{spread, std::sin(swing), -std::cos(swing)});
}
}  // namespace

namespace player3dshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    const int v      = std::clamp(variant, 0, 4 * VARIANT_COUNT - 1);
    const int facing = v / VARIANT_COUNT;

    Scene3D sc;
    sc.center = Vec2(kSize * 0.5f, kSize * 0.5f - 8.f);
    sc.zoom   = 1.45f;  // a person is tall: modelled in natural proportions, shown bigger
    sc.yaw    = rotZ(-kPi * 0.5f * facing);
    sc.shine  = 0.25f;

    // ---- pose parameters
    float legL = 0.f, legR = 0.f, kneeL = 0.1f, kneeR = 0.1f;          // hip swing, knee bend
    float armL = 0.f, armR = 0.15f, elbowL = 0.5f, elbowR = 0.6f;      // shoulder swing, elbow bend
    float bob = 0.f, breathe = 0.f, headTurn = 0.f, twist = 0.f, lean = 0.f, fall = 0.f, vis = 1.f;
    float cape = 0.1f, swordUp = 0.f;
    if (pose == pb::CREATURE_IDLE)
    {
        const float u = std::fmod(t, kLoopIdle);
        breathe  = 0.12f * std::sin(kTau * u / 3.f);
        armL     = 0.05f * std::sin(kTau * u / 3.f);
        armR     = 0.15f - 0.05f * std::sin(kTau * u / 3.f);
        headTurn = 0.6f * smooth01((u - 2.f) / 0.4f) * (1.f - smooth01((u - 3.f) / 0.4f)) -
                   0.6f * smooth01((u - 4.4f) / 0.4f) * (1.f - smooth01((u - 5.2f) / 0.4f));
        cape     = 0.1f + 0.03f * std::sin(kTau * u / 2.f);
    }
    else if (pose == pb::CREATURE_RUN)
    {
        const float u  = std::fmod(t, kLoopRun);
        const float ph = kTau * u / kLoopRun;  // one full step cycle per loop
        legL   = 0.55f * std::sin(ph);
        legR   = -legL;
        kneeL  = 0.15f + 0.8f * std::max(0.f, -std::cos(ph));
        kneeR  = 0.15f + 0.8f * std::max(0.f, std::cos(ph));
        armL   = -0.5f * std::sin(ph);
        armR   = 0.15f + 0.4f * std::sin(ph);
        bob    = 0.25f * std::abs(std::sin(ph));
        lean   = 0.08f;
        cape   = 0.45f + 0.1f * std::sin(2.f * ph);
    }
    else if (pose == pb::CREATURE_FIGHT)
    {
        const float f   = std::clamp(t / kPoseFight, 0.f, 1.f);
        const float up  = smooth01(f / 0.35f);           // raise the sword
        const float hit = smooth01((f - 0.35f) / 0.2f);  // strike down
        const float back = smooth01((f - 0.75f) / 0.25f);
        armR    = 0.15f + (2.9f * up - 3.2f * hit) * (1.f - back) + 0.f * back;
        armR    = std::max(armR, -0.2f);
        elbowR  = 0.6f - 0.4f * up + 0.2f * hit;
        swordUp = 0.6f * up * (1.f - hit);
        twist   = (-0.25f * up + 0.4f * hit) * (1.f - back);
        lean    = 0.15f * hit * (1.f - back);
        legL    = 0.35f * up * (1.f - back);  // step forward with the left foot
        kneeL   = 0.1f + 0.3f * up * (1.f - back);
        armL    = 0.5f * up * (1.f - back);    // shield up
        cape    = 0.15f + 0.3f * hit * (1.f - back);
    }
    else  // dead
    {
        const float f = std::clamp(t / kPoseDead, 0.f, 1.f);
        fall   = smooth01(t / 0.7f);
        kneeL  = 0.1f + 0.5f * std::sin(kPi * std::clamp(t / 0.7f, 0.f, 1.f));
        kneeR  = kneeL;
        armL   = 1.2f * fall;
        armR   = 1.3f * fall;
        elbowL = elbowR = 0.3f;
        cape   = 0.1f;
        vis    = 1.f - 0.5f * smooth01((f - 0.6f) / 0.4f);
    }
    auto col = [&](Color c) { return Color(c.r, c.g, c.b, c.a * vis * alpha); };

    // root: falls backwards around the heels when dead
    const M3 root    = rotX(1.45f * fall);
    const V3 rootPos{0, 8.f * fall, 0.5f * fall};  // keeps the lying body inside the box
    auto world       = [&](V3 p) { return root * p + rootPos; };
    const M3 upper   = mul(root, mul(rotZ(twist), rotX(lean)));
    const V3 waist{0, 0, 7.6f - bob * 0.5f};
    auto torso = [&](V3 p) { return world(waist + mul(rotZ(twist), rotX(lean)) * p); };

    d->drawSolidCircle(sc.project({0, 1.f * fall, 0}), 1.f, 0.f, 24, (3.8f + 0.8f * fall) * sc.zoom,
                       (3.8f + 3.5f * fall) * std::cos(kPitch) * sc.zoom, Color(0, 0, 0, 0.3f * vis * alpha));

    // ---- legs and boots
    for (int side = -1; side <= 1; side += 2)
    {
        const float swing = side < 0 ? legL : legR, knee = side < 0 ? kneeL : kneeR;
        const V3 hip   = world(waist + V3{side * 0.95f, 0, -0.6f});
        const V3 kneeP = hip + root * (limbDir(swing, 0.03f * side) * 3.6f);
        const V3 ankle = kneeP + root * (limbDir(swing - knee, 0.f) * 3.3f);
        sc.add(tube(hip, kneeP, 0.75f, 0.62f), M3{}, {}, col(kTrousers), 0.f);
        sc.add(tube(kneeP, ankle, 0.62f, 0.55f), M3{}, {}, col(kBoot), 0.f);
        sc.add(jointMesh(), M3{}, kneeP, col(kTrousers), 0.f, 1.05f);
        sc.add(bootMesh(), mul(root, rotX(swing - knee)), ankle + root * V3{0, 0.45f, -0.25f}, col(kBoot), 0.f);
    }

    // ---- cape behind the shoulders: a quad strip that swings back
    {
        // lying on the back the cape is under the body: then it gets its own layer drawn first, because the
        // depth sort of its big triangles against the thin body parts can go wrong
        Scene3D capeLayer = sc;
        Scene3D& cs       = fall > 0.3f ? capeLayer : sc;
        const V3 s0 = torso({-1.9f, -1.65f, 4.4f}), s1 = torso({1.9f, -1.65f, 4.4f});
        const V3 hang{0, -std::sin(cape) * 6.2f, -std::cos(cape) * 6.2f};
        const V3 b0 = s0 + upper * (hang + V3{-0.5f, 0, 0}), b1 = s1 + upper * (hang + V3{0.5f, 0, 0});
        const V3 m0 = (s0 + b0) * 0.5f + upper * V3{0, -0.35f, 0}, m1 = (s1 + b1) * 0.5f + upper * V3{0, -0.35f, 0};
        // both sides, so it shows from the front (inside, darker) and from behind
        cs.addTri(s0, m1, s1, col(kCape), 0.f);
        cs.addTri(s0, m0, m1, col(kCape), 0.f);
        cs.addTri(m0, b1, m1, col(kCape), 0.f);
        cs.addTri(m0, b0, b1, col(kCape), 0.f);
        const Color inner(kCape.r * 0.6f, kCape.g * 0.6f, kCape.b * 0.6f, 1);
        cs.addTri(s0, s1, m1, col(inner), 0.f);
        cs.addTri(s0, m1, m0, col(inner), 0.f);
        cs.addTri(m0, m1, b1, col(inner), 0.f);
        cs.addTri(m0, b1, b0, col(inner), 0.f);
        if (&cs == &capeLayer)
            capeLayer.flush(d);
    }

    // ---- body
    const M3 flat{{1, 0, 0}, {0, 0.68f, 0}, {0, 0, 1}};
    sc.add(skirtMesh(), mul(upper, flat), torso({0, 0, 0.3f}), col(kTunicDark), 0.f);
    sc.add(torsoMesh(), mul(upper, flat), torso({0, 0, 2.8f + breathe * 0.3f}), col(kTunic), 0.f,
           1.f + breathe * 0.03f);
    sc.add(beltMesh(), mul(upper, flat), torso({0, 0, 1.0f}), col(kLeather), 0.f);
    sc.add(bossMesh(), upper, torso({0, 1.35f, 1.0f}), col(kGold), 0.2f, 0.7f);  // buckle
    // strap over the chest for the cape
    sc.add(tube(torso({-1.6f, 1.0f, 4.6f}), torso({1.4f, 1.15f, 1.4f}), 0.25f, 0.25f), M3{}, {}, col(kLeather), 0.f);

    // ---- head
    const M3 headRot = mul(upper, rotZ(headTurn));
    const V3 neck    = torso({0, 0, 5.3f + breathe * 0.3f});
    sc.add(tube(neck, neck + upper * V3{0, 0, 0.9f}, 0.6f, 0.55f), M3{}, {}, col(kSkin), 0.f);
    const V3 headC = neck + upper * V3{0, 0, 2.2f};
    sc.add(headMesh(), headRot, headC, col(kSkin), 0.f);
    sc.add(hairMesh(), headRot, headC + headRot * V3{0, -0.3f, 0.55f}, col(kHair), 0.f);
    sc.add(tube(headC + headRot * V3{0, -1.2f, 0.2f}, headC + headRot * V3{0, -1.9f, -1.6f}, 0.55f, 0.2f), M3{}, {},
           col(kHair), 0.f);  // ponytail

    // ---- arms, sword and shield
    for (int side = -1; side <= 1; side += 2)
    {
        const float swing = side < 0 ? armL : armR, elbow = side < 0 ? elbowL : elbowR;
        const V3 sh   = torso({side * 2.35f, 0, 4.5f});
        const V3 elb  = sh + upper * (limbDir(swing, 0.18f * side) * 2.8f);
        const V3 fdir = upper * limbDir(swing + elbow, 0.05f * side);
        const V3 hand = elb + fdir * 2.6f;
        sc.add(jointMesh(), M3{}, sh, col(kTunic), 0.f, 1.1f);
        sc.add(tube(sh, elb, 0.6f, 0.5f), M3{}, {}, col(kTunic), 0.f);
        sc.add(tube(elb, hand, 0.5f, 0.42f), M3{}, {}, col(kSkin), 0.f);
        sc.add(handMesh(), M3{}, hand, col(kSkin), 0.f);
        if (side > 0)
        {
            // sword: grip in the fist, blade along the forearm turned forward / up
            const V3 bdir   = normalized(fdir * std::cos(1.3f - swordUp) + upper * V3{0, 1, 0} * std::sin(1.3f - swordUp));
            const V3 guard  = hand + bdir * 0.55f;
            const V3 across = normalized(cross(bdir, upper * V3{1, 0, 0}));
            sc.add(tube(hand - bdir * 0.8f, guard, 0.22f, 0.22f), M3{}, {}, col(kLeather), 0.f);
            sc.add(tube(guard - across * 0.9f, guard + across * 0.9f, 0.2f, 0.2f), M3{}, {}, col(kGold), 0.1f);
            sc.add(tube(guard, guard + bdir * 5.6f, 0.32f, 0.05f), M3{}, {}, col(kSteel), 0.15f);
        }
        else
        {
            // round shield on the forearm, facing outwards / forwards
            const V3 c      = elb + fdir * 1.4f + upper * V3{-0.75f, 0.2f, 0};
            const V3 normal = normalized(upper * V3{-0.8f, 0.6f, 0} + fdir * 0.0f);
            const float yawS = std::atan2(-normal.x, normal.y);
            const M3 rotS   = mul(rotZ(yawS), rotX(kPi * 0.5f));  // the disc stands upright
            sc.add(shieldMesh(), mul(root, rotS), c, col(kShield), 0.f);
            sc.add(bossMesh(), mul(root, rotS), c + normal * 0.25f, col(kSteel), 0.1f);
        }
    }
    sc.flush(d);

    // ---- eyes: only while the face looks at the camera
    const V3 toCamera{0, -std::sin(kPitch), std::cos(kPitch)};
    if (dot(sc.yaw * (headRot * V3{0, 1, 0}), toCamera) > 0.1f)
        for (int side = -1; side <= 1; side += 2)
            d->drawDot(sc.project(headC + headRot * V3{side * 0.55f, 1.35f, 0.2f}), 0.28f, col(kEye));
}
}  // namespace player3dshape
