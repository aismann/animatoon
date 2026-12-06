// Lost Labyrinth: Portals - Axmol port
// 3D spider, see Spider3DShape.h; drawn with the software 3D renderer in Soft3D.h.
// The body is placed by a body matrix (lean / flip) and height; the legs are two tubes each (femur from the
// hip up to a high knee, tibia down to the foot) between points computed per frame: hips follow the body,
// feet stand on the floor and step in an alternating four-leg gait.
#include "Spider3DShape.h"
#include "Soft3D.h"

#include <algorithm>
#include <array>
#include <cmath>

using namespace ax;

namespace
{
using namespace soft3d;

struct Look
{
    Color body, abdomen, mark, leg, legTip, fang, eye;
    V3 abd{4.2f, 5.2f, 3.3f};  // abdomen radii
    float legW   = 1.f;        // leg thickness
    float reach  = 1.f;        // leg length
    float shine  = 0.3f;
    int markKind = 0;  // 0 pale chevron, 1 red hourglass, 2 none, 3 golden crown on the head
    int hair     = 0;  // short hairs on the legs (count per segment)
    Color band   = Color(0, 0, 0, 0);  // ring at the knee (alpha 0 = none)
};
Look makeLooks(int i)
{
    Look l;
    switch (i)
    {
    case spider3dshape::VARIANT_HUNTER:  // brown, pale chevron on the abdomen, banded legs, red eyes
    default:
        l = {Color(0.38f, 0.25f, 0.15f, 1), Color(0.30f, 0.19f, 0.11f, 1), Color(0.80f, 0.66f, 0.45f, 1),
             Color(0.33f, 0.21f, 0.13f, 1), Color(0.55f, 0.40f, 0.26f, 1), Color(0.10f, 0.05f, 0.04f, 1),
             Color(1.00f, 0.15f, 0.10f, 1)};
        break;
    case spider3dshape::VARIANT_PALE:  // bone white body, grey legs, dark eyes
        l = {Color(0.80f, 0.77f, 0.70f, 1), Color(0.86f, 0.83f, 0.76f, 1), Color(0.62f, 0.58f, 0.52f, 1),
             Color(0.58f, 0.56f, 0.52f, 1), Color(0.75f, 0.72f, 0.66f, 1), Color(0.25f, 0.18f, 0.16f, 1),
             Color(0.15f, 0.05f, 0.05f, 1)};
        break;
    case spider3dshape::VARIANT_GIANT:
        l = {Color(0.27f, 0.25f, 0.22f, 1), Color(0.22f, 0.20f, 0.18f, 1), Color(0.50f, 0.46f, 0.40f, 1),
             Color(0.24f, 0.22f, 0.20f, 1), Color(0.30f, 0.28f, 0.25f, 1), Color(0.08f, 0.06f, 0.05f, 1),
             Color(0.95f, 0.75f, 0.20f, 1)};
        l.abd   = {5.0f, 6.0f, 3.8f};
        l.legW  = 1.2f;
        l.reach = 1.12f;
        l.hair  = 3;
        l.band  = Color(0.62f, 0.58f, 0.50f, 1);
        break;
    case spider3dshape::VARIANT_TARANTULA:
        l = {Color(0.24f, 0.16f, 0.10f, 1), Color(0.20f, 0.13f, 0.08f, 1), Color(0.20f, 0.13f, 0.08f, 1),
             Color(0.22f, 0.15f, 0.09f, 1), Color(0.18f, 0.12f, 0.08f, 1), Color(0.05f, 0.03f, 0.02f, 1),
             Color(0.10f, 0.08f, 0.06f, 1)};
        l.abd   = {4.0f, 4.6f, 3.4f};
        l.legW  = 1.45f;
        l.reach = 0.95f;
        l.shine = 0.12f;
        l.markKind = 2;
        l.hair  = 4;
        l.band  = Color(0.92f, 0.50f, 0.15f, 1);
        break;
    case spider3dshape::VARIANT_WIDOW:
        l = {Color(0.07f, 0.07f, 0.08f, 1), Color(0.06f, 0.06f, 0.07f, 1), Color(0.90f, 0.08f, 0.06f, 1),
             Color(0.08f, 0.08f, 0.09f, 1), Color(0.10f, 0.10f, 0.11f, 1), Color(0.02f, 0.02f, 0.02f, 1),
             Color(0.70f, 0.10f, 0.10f, 1)};
        l.abd   = {4.4f, 4.8f, 4.0f};
        l.legW  = 0.7f;
        l.reach = 1.18f;
        l.shine = 0.85f;
        l.markKind = 1;
        break;
    case spider3dshape::VARIANT_QUEEN:
        l = {Color(0.32f, 0.16f, 0.38f, 1), Color(0.28f, 0.12f, 0.34f, 1), Color(0.85f, 0.70f, 0.25f, 1),
             Color(0.26f, 0.13f, 0.30f, 1), Color(0.45f, 0.25f, 0.50f, 1), Color(0.10f, 0.04f, 0.08f, 1),
             Color(0.30f, 1.00f, 0.40f, 1)};
        l.abd   = {5.4f, 6.8f, 4.0f};
        l.legW  = 1.1f;
        l.reach = 1.08f;
        l.shine = 0.5f;
        l.markKind = 3;
        l.band  = Color(0.85f, 0.70f, 0.25f, 1);
        break;
    }
    return l;
}
const Look& look(int i)
{
    static const auto all = [] {
        std::array<Look, spider3dshape::VARIANT_COUNT> a;
        for (int k = 0; k < spider3dshape::VARIANT_COUNT; ++k)
            a[(size_t)k] = makeLooks(k);
        return a;
    }();
    return all[(size_t)std::clamp(i, 0, spider3dshape::VARIANT_COUNT - 1)];
}

const Mesh3D& abdomenMesh(int v)
{
    static const auto all = [] {
        std::array<Mesh3D, spider3dshape::VARIANT_COUNT> a;
        for (int k = 0; k < spider3dshape::VARIANT_COUNT; ++k)
        {
            const V3 r = look(k).abd;
            a[(size_t)k] = ellipsoid(r.x, r.y, r.z, 10, 6);
        }
        return a;
    }();
    return all[(size_t)v];
}
const Mesh3D& thoraxMesh()
{
    static const Mesh3D m = ellipsoid(3.0f, 3.3f, 2.1f, 8, 5);
    return m;
}
const Mesh3D& markMesh()
{
    static const Mesh3D m = ellipsoid(1.3f, 3.0f, 0.7f, 6, 3);
    return m;
}
const Mesh3D& hourglassMesh()  // one half of the hourglass: a flat triangle
{
    static const Mesh3D m = bipyramid(3, 1.15f, 0.3f, -0.15f);
    return m;
}
const Mesh3D& spikeMesh()
{
    static const Mesh3D m = bipyramid(4, 0.45f, 1.6f, -0.2f);
    return m;
}
const Mesh3D& jointMesh()
{
    static const Mesh3D m = ellipsoid(0.85f, 0.85f, 0.85f, 6, 3);
    return m;
}

// leg k = 0 (front) .. 3 (back)
constexpr float kLegAngle[4] = {0.95f, 0.35f, -0.25f, -0.85f};  // foot direction, radians from the side axis to +y
constexpr float kLegReach[4] = {11.0f, 10.0f, 10.0f, 11.0f};
}  // namespace

namespace spider3dshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    const int v      = std::clamp(variant, 0, 4 * VARIANT_COUNT - 1);
    const int facing = v / VARIANT_COUNT;
    const int lookId = v % VARIANT_COUNT;
    const Look& lk   = look(lookId);

    Scene3D sc;
    sc.center = Vec2(kSize * 0.5f, kSize * 0.5f - 3.f);
    sc.yaw    = rotZ(-kPi * 0.5f * facing);
    sc.shine  = lk.shine;  // chitin: a soft sheen (widow: glossy)

    // ---- pose parameters
    float hz = 3.6f, bodyY = 0.f, pitch = 0.f, roll = 0.f, sway = 0.f, breathe = 1.f, vis = 1.f;
    float gait = 0.f, stride = 0.f, lift = 0.f;  // run: gait phase, foot travel, knee/foot lift
    float frontUp = 0.f, fang = 0.f, palp = 0.f, curl = 0.f;
    int twitchLeg = -1;
    float twitch  = 0.f;
    if (pose == pb::CREATURE_IDLE)
    {
        const float u = std::fmod(t, kLoopIdle);
        breathe = 1.f + 0.035f * std::sin(kTau * u / 2.f);
        sway    = 0.06f * std::sin(kTau * u / 3.f);
        palp    = std::sin(kTau * u / 1.5f);
        hz += 0.15f * std::sin(kTau * u / 2.f);
        if (u > 1.8f && u < 2.4f)
            twitchLeg = 0, twitch = std::sin(kPi * (u - 1.8f) / 0.6f);
        else if (u > 4.2f && u < 4.7f)
            twitchLeg = 5, twitch = std::sin(kPi * (u - 4.2f) / 0.5f);
    }
    else if (pose == pb::CREATURE_RUN)
    {
        const float u = std::fmod(t, kLoopRun);
        gait   = kTau * u / (kLoopRun * 0.5f);  // two strides per loop
        stride = 2.6f;
        lift   = 2.8f;
        hz += 0.35f * std::abs(std::sin(gait));
        palp = std::sin(gait);
    }
    else if (pose == pb::CREATURE_FIGHT)
    {
        const float f = std::clamp(t / kPoseFight, 0.f, 1.f);
        const float k = std::sin(kPi * f);
        pitch   = 0.5f * k;  // rears up: the front goes up
        frontUp = k;
        bodyY   = 2.5f * std::sin(kPi * std::clamp((f - 0.25f) / 0.6f, 0.f, 1.f));  // lunge
        fang    = std::sin(kPi * std::clamp((f - 0.3f) / 0.5f, 0.f, 1.f));
        palp    = k;
    }
    else  // dead
    {
        const float f = std::clamp(t / kPoseDead, 0.f, 1.f);
        roll = kPi * smooth01(t / 0.5f);  // flips over sideways
        hz   = 3.6f - 1.2f * smooth01(t / 0.5f) + 1.5f * std::sin(kPi * std::clamp(t / 0.5f, 0.f, 1.f));
        curl = smooth01((t - 0.2f) / 0.9f);
        vis  = 1.f - smooth01((f - 0.6f) / 0.4f);
    }
    auto col = [&](Color c, float a = 1.f) { return Color(c.r, c.g, c.b, c.a * a * vis * alpha); };

    const M3 bodyRot = mul(rotZ(sway), mul(rotY(roll), rotX(pitch)));
    const V3 bodyPos{0, bodyY, hz};
    auto body = [&](V3 p) { return bodyRot * p + bodyPos; };

    // ---- shadow
    d->drawSolidCircle(sc.project({0, bodyY - 1.f, 0}), 1.f, 0.f, 24, 9.f, 9.f * std::cos(kPitch) * 1.1f,
                       Color(0, 0, 0, 0.28f * vis * alpha));

    // ---- legs
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 4; ++k)
        {
            const int index  = (side < 0 ? 0 : 4) + k;
            const V3 hipL{side * 1.7f, 2.9f - 1.25f * k, -0.2f};
            const V3 hip     = body(hipL);
            const float ang  = kLegAngle[k];
            const V3 dir{side * std::cos(ang), std::sin(ang), 0};
            const float reach = kLegReach[k] * lk.reach;
            V3 foot{side * 1.7f + dir.x * reach, 1.8f - 1.25f * k + dir.y * reach, 0};
            foot.y += bodyY * 0.6f;
            float footLift = 0.f;
            if (stride > 0.f)
            {
                // alternating tetrapod gait: L0 R1 L2 R3 against R0 L1 R2 L3
                const bool groupA = ((side < 0) == (k % 2 == 0));
                const float ph    = gait + (groupA ? 0.f : kPi);
                foot.y += std::sin(ph) * stride;
                footLift = std::max(0.f, std::cos(ph)) * lift;
            }
            if (index == twitchLeg)
                footLift += 3.f * twitch, foot.y += 1.5f * twitch;
            if (frontUp > 0.f && k <= 1)
            {
                const float r = frontUp * (k == 0 ? 1.f : 0.45f);
                footLift += 7.f * r;
                foot.y += 3.5f * r;
                foot.x -= side * 2.5f * r;
            }
            foot.z = footLift;
            if (curl > 0.f)
            {
                // on its back: the legs fold up over the body
                const V3 curled = body(hipL + V3{side * 2.5f, (1.5f - k) * 0.8f, -3.5f});
                foot            = foot * (1.f - curl) + curled * curl;
            }
            // knee: high above the line hip -> foot, a bit outwards
            V3 knee = hip * 0.55f + foot * 0.45f + V3{dir.x * 1.2f, dir.y * 1.2f, 0};
            knee.z  = std::max(hip.z, foot.z) + 4.2f * (1.f - curl * 0.6f);
            if (curl > 0.f)
                knee = knee * (1.f - curl) + body(hipL + V3{side * 3.5f, (1.5f - k) * 0.8f, -1.5f}) * curl;
            const float w = lk.legW;
            sc.add(tube(hip, knee, 0.75f * w, 0.6f * w), M3{}, {}, col(lk.leg), 0.f);
            sc.add(tube(knee, foot, 0.6f * w, 0.22f * w), M3{}, {}, col(lk.legTip), 0.f);
            sc.add(jointMesh(), M3{}, knee, col(lk.band.a > 0.f ? lk.band : lk.leg), 0.f, 0.75f * w);
            for (int h = 1; h <= lk.hair; ++h)  // short bristles sticking out of both segments
            {
                const float u = (float)h / (float)(lk.hair + 1);
                const V3 a    = hip * (1.f - u) + knee * u;
                const V3 b    = knee * (1.f - u) + foot * u;
                const V3 out{dir.x * 0.9f, dir.y * 0.9f, 0.6f};
                sc.add(tube(a, a + out * w, 0.14f * w, 0.02f), M3{}, {}, col(lk.leg), 0.f);
                sc.add(tube(b, b + out * (0.8f * w), 0.12f * w, 0.02f), M3{}, {}, col(lk.legTip), 0.f);
            }
        }

    // ---- body
    const float abdY = -4.3f - (lk.abd.y - 5.2f);  // bigger abdomens reach further back
    sc.add(abdomenMesh(lookId), bodyRot, body({0, abdY, 0.7f}), col(lk.abdomen), 0.f, breathe);
    const float top = 0.7f + lk.abd.z * breathe;
    if (lk.markKind == 0)
        sc.add(markMesh(), bodyRot, body({0, abdY - 0.1f, top - 0.35f}), col(lk.mark), 0.f);
    else if (lk.markKind == 1)  // hourglass: two flat pyramids tip to tip, lying on the abdomen
    {
        sc.add(hourglassMesh(), mul(bodyRot, rotZ(-kPi * 0.5f)), body({0, abdY + 0.95f, top - 0.12f}), col(lk.mark),
               0.25f);
        sc.add(hourglassMesh(), mul(bodyRot, rotZ(kPi * 0.5f)), body({0, abdY - 0.95f, top - 0.12f}), col(lk.mark),
               0.25f);
    }
    else if (lk.markKind == 3)  // golden band over the abdomen
        sc.add(markMesh(), bodyRot, body({0, abdY - 0.5f, top - 0.3f}), col(lk.mark), 0.1f, 1.3f);
    sc.add(thoraxMesh(), bodyRot, body({0, 1.9f, 0.2f}), col(lk.body), 0.f);
    if (lk.markKind == 3)  // crown: five golden spikes around the head
        for (int i = 0; i < 5; ++i)
        {
            const float a = kPi * (0.15f + 0.175f * (float)i);
            sc.add(spikeMesh(), bodyRot, body({2.0f * std::cos(a), 2.4f + 1.2f * std::sin(a), 1.9f}), col(lk.mark),
                   0.15f);
        }

    // pedipalps and fangs in front of the head
    for (int side = -1; side <= 1; side += 2)
    {
        const V3 pb0 = body({side * 1.1f, 4.4f, 0.1f});
        const V3 pb1 = body({side * (1.6f + 0.4f * palp), 6.3f + 0.4f * palp, -1.0f + 0.6f * palp});
        sc.add(tube(pb0, pb1, 0.45f, 0.3f), M3{}, {}, col(lk.leg), 0.f);
        const V3 f0 = body({side * 0.7f, 4.8f, -0.3f});
        const V3 f1 = body({side * (0.5f + 0.6f * fang), 5.6f + 1.2f * fang, -1.6f + 0.8f * fang});
        sc.add(tube(f0, f1, 0.45f, 0.12f), M3{}, {}, col(lk.fang), 0.f);
    }
    sc.flush(d);

    // ---- eyes: only while the front of the head faces the camera
    const V3 eyeNormal = sc.yaw * (bodyRot * normalized(V3{0, 0.8f, 0.6f}));
    const V3 toCamera{0, -std::sin(kPitch), std::cos(kPitch)};
    if (dot(eyeNormal, toCamera) > 0.05f && curl < 0.5f)
    {
        const V3 eyes[4] = {{-0.7f, 4.6f, 1.2f}, {0.7f, 4.6f, 1.2f}, {-1.4f, 4.1f, 1.4f}, {1.4f, 4.1f, 1.4f}};
        for (int i = 0; i < 4; ++i)
        {
            const Vec2 e = sc.project(body(eyes[i]));
            d->drawDot(e, i < 2 ? 0.55f : 0.4f, col(lk.eye));
            d->drawDot(e + Vec2(0.15f, 0.15f), 0.15f, col(Color(1, 1, 1, 0.8f)));
        }
    }
}
}  // namespace spider3dshape
