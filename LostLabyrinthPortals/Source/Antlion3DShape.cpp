// Lost Labyrinth: Portals - Axmol port
// 3D ant lion, see Antlion3DShape.h; drawn with the software 3D renderer in Soft3D.h.
#include "Antlion3DShape.h"
#include "Soft3D.h"

#include <algorithm>
#include <cmath>

using namespace ax;

namespace
{
using namespace soft3d;

const Color kBody(0.62f, 0.50f, 0.32f, 1), kBelly(0.55f, 0.43f, 0.27f, 1), kSpot(0.30f, 0.22f, 0.13f, 1),
    kLeg(0.48f, 0.37f, 0.22f, 1), kJaw(0.42f, 0.14f, 0.08f, 1), kJawTip(0.15f, 0.06f, 0.04f, 1),
    kEye(0.08f, 0.06f, 0.05f, 1);

const Mesh3D& abdomenMesh()
{
    static const Mesh3D m = ellipsoid(5.4f, 6.0f, 2.9f, 12, 6);
    return m;
}
const Mesh3D& thoraxMesh()
{
    static const Mesh3D m = ellipsoid(2.7f, 2.3f, 1.9f, 8, 5);
    return m;
}
const Mesh3D& headMesh()
{
    static const Mesh3D m = ellipsoid(2.4f, 2.0f, 1.3f, 8, 4);
    return m;
}
const Mesh3D& spotMesh()
{
    static const Mesh3D m = ellipsoid(0.9f, 1.2f, 0.35f, 6, 3);
    return m;
}
const Mesh3D& jointMesh()
{
    static const Mesh3D m = ellipsoid(0.6f, 0.6f, 0.6f, 6, 3);
    return m;
}
}  // namespace

namespace antlion3dshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    const int v      = std::clamp(variant, 0, 4 * VARIANT_COUNT - 1);
    const int facing = v / VARIANT_COUNT;

    Scene3D sc;
    sc.center = Vec2(kSize * 0.5f, kSize * 0.5f - 3.f);
    sc.yaw    = rotZ(-kPi * 0.5f * facing);
    sc.shine  = 0.15f;  // dusty, matt

    float hz = 2.6f, bodyY = 0.f, pitch = 0.f, roll = 0.f, sway = 0.f, breathe = 1.f, vis = 1.f;
    float jaw = 0.3f, gait = 0.f, stride = 0.f, lift = 0.f, curl = 0.f, flick = 0.f;
    if (pose == pb::CREATURE_IDLE)
    {
        const float u = std::fmod(t, kLoopIdle);
        breathe = 1.f + 0.04f * std::sin(kTau * u / 2.f);
        jaw     = 0.35f + 0.25f * std::sin(kTau * u / 3.f);
        sway    = 0.05f * std::sin(kTau * u / 6.f);
        if (u > 3.6f && u < 4.2f)
            flick = std::sin(kPi * (u - 3.6f) / 0.6f);  // flicks sand with the head
    }
    else if (pose == pb::CREATURE_RUN)
    {
        const float u = std::fmod(t, kLoopRun);
        gait   = kTau * u / (kLoopRun * 0.5f);
        stride = 1.8f;
        lift   = 1.8f;
        hz += 0.25f * std::abs(std::sin(gait));
        sway = 0.07f * std::sin(gait);
        jaw  = 0.25f;
    }
    else if (pose == pb::CREATURE_FIGHT)
    {
        const float f = std::clamp(t / kPoseFight, 0.f, 1.f);
        jaw   = f < 0.45f ? 0.3f + 0.7f * smooth01(f / 0.3f) : 1.f - smooth01((f - 0.45f) / 0.12f);
        bodyY = 2.8f * std::sin(kPi * std::clamp((f - 0.2f) / 0.6f, 0.f, 1.f));
        pitch = -0.15f * std::sin(kPi * f);  // head down into the lunge
    }
    else  // dead
    {
        const float f = std::clamp(t / kPoseDead, 0.f, 1.f);
        roll = kPi * smooth01(t / 0.5f);
        hz   = 2.6f + 1.4f * std::sin(kPi * std::clamp(t / 0.5f, 0.f, 1.f)) + 0.3f * smooth01(t / 0.5f);
        curl = smooth01((t - 0.2f) / 0.9f);
        jaw  = 0.3f + 0.3f * curl;
        vis  = 1.f - smooth01((f - 0.6f) / 0.4f);
    }
    auto col = [&](Color c, float a = 1.f) { return Color(c.r, c.g, c.b, c.a * a * vis * alpha); };

    const M3 bodyRot = mul(rotZ(sway), mul(rotY(roll), rotX(pitch)));
    const V3 bodyPos{0, bodyY, hz};
    auto body = [&](V3 p) { return bodyRot * p + bodyPos; };

    d->drawSolidCircle(sc.project({0, bodyY - 1.5f, 0}), 1.f, 0.f, 24, 8.5f, 8.5f * std::cos(kPitch) * 1.2f,
                       Color(0, 0, 0, 0.28f * vis * alpha));

    // ---- six legs on the thorax
    constexpr float kAngle[3] = {0.8f, 0.05f, -0.75f};
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 3; ++k)
        {
            const V3 hipL{side * 1.6f, 2.8f - 1.0f * k, -0.6f};
            const V3 hip = body(hipL);
            const V3 dir{side * std::cos(kAngle[k]), std::sin(kAngle[k]), 0};
            V3 foot{side * 1.6f + dir.x * 7.5f, 2.2f - 1.0f * k + dir.y * 7.5f + bodyY * 0.6f, 0};
            if (stride > 0.f)
            {
                const bool groupA = ((side < 0) == (k % 2 == 0));
                const float ph    = gait + (groupA ? 0.f : kPi);
                foot.y += std::sin(ph) * stride;
                foot.z = std::max(0.f, std::cos(ph)) * lift;
            }
            if (curl > 0.f)
                foot = foot * (1.f - curl) + body(hipL + V3{side * 1.8f, 0.f, -2.8f}) * curl;
            V3 knee = hip * 0.5f + foot * 0.5f + V3{dir.x * 0.8f, dir.y * 0.8f, 0};
            knee.z  = std::max(hip.z, foot.z) + 1.6f * (1.f - curl * 0.5f);
            sc.add(tube(hip, knee, 0.55f, 0.45f), M3{}, {}, col(kLeg), 0.f);
            sc.add(tube(knee, foot, 0.45f, 0.18f), M3{}, {}, col(kLeg), 0.f);
            sc.add(jointMesh(), M3{}, knee, col(kLeg), 0.f);
        }

    // ---- abdomen with spots and bristles
    const V3 abdC{0, -3.6f, 0.4f};
    sc.add(abdomenMesh(), bodyRot, body(abdC), col(kBody), 0.f, breathe);
    const V3 spots[5] = {{0, -1.2f, 0}, {-2.4f, -3.0f, 0}, {2.4f, -3.0f, 0}, {-1.3f, -5.6f, 0}, {1.3f, -5.6f, 0}};
    for (const V3& s : spots)
    {
        const float ex = s.x / 5.4f, ey = (s.y - abdC.y) / 6.0f;
        const float z  = 0.4f + 2.9f * breathe * std::sqrt(std::max(0.05f, 1.f - ex * ex - ey * ey)) - 0.15f;
        sc.add(spotMesh(), bodyRot, body({s.x, s.y, z}), col(kSpot), 0.f);
    }
    for (int i = 0; i < 14; ++i)  // bristles around the rim
    {
        const float a = kTau * (float)i / 14.f;
        const V3 r0   = abdC + V3{5.1f * std::cos(a) * breathe, 5.7f * std::sin(a) * breathe, 0.3f};
        const V3 r1   = r0 + V3{1.3f * std::cos(a), 1.3f * std::sin(a), 0.5f};
        sc.add(tube(body(r0), body(r1), 0.2f, 0.03f), M3{}, {}, col(kBelly), 0.f);
    }
    sc.add(thoraxMesh(), bodyRot, body({0, 1.9f, 0.1f}), col(kBelly), 0.f);

    // ---- head and sickle jaws
    const M3 headRot = mul(bodyRot, rotX(0.35f * flick));
    const V3 neck    = body({0, 3.6f, 0.2f});
    auto head        = [&](V3 p) { return headRot * p + neck; };
    sc.add(headMesh(), headRot, head({0, 1.2f, 0.f}), col(kBody), 0.f);
    for (int side = -1; side <= 1; side += 2)
    {
        // three segments: out to the side, forward, curved back in to the tip
        const float open = 0.25f + 0.85f * jaw;
        const float c    = std::cos(open), s = std::sin(open);
        V3 dirv{side * s, c, 0.f};
        V3 prev = head({side * 1.2f, 2.6f, 0.1f});
        float r = 0.8f;
        for (int k = 0; k < 4; ++k)
        {
            const float bend = (float)k * (0.42f + 0.3f * curl);
            const V3 dk{dirv.x * std::cos(bend) - side * dirv.y * std::sin(bend) * 1.f,
                        dirv.y * std::cos(bend) + side * dirv.x * std::sin(bend) * 1.f, 0.f};
            const V3 next = prev + headRot * (normalized(dk) * 2.4f);
            sc.add(tube(prev, next, r, r * 0.7f), M3{}, {}, col(k < 3 ? kJaw : kJawTip), 0.f);
            prev = next;
            r *= 0.72f;
        }
    }
    sc.flush(d);

    // eyes: two dark dots on the head while it faces the camera
    const V3 toCamera{0, -std::sin(kPitch), std::cos(kPitch)};
    if (dot(sc.yaw * (headRot * V3{0, 0.5f, 0.85f}), toCamera) > 0.05f && curl < 0.5f)
        for (int side = -1; side <= 1; side += 2)
            d->drawDot(sc.project(head({side * 1.3f, 1.9f, 1.0f})), 0.45f, col(kEye));
}
}  // namespace antlion3dshape
