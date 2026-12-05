// Lost Labyrinth: Portals - Axmol port
// Animated scorpion as DrawNode, see ScorpionShape.h.
// The tail is computed as a chain in the vertical plane (curled up over the back) and projected top-down:
// raised segments are drawn a bit bigger, so the curl reads from above.
#include "ScorpionShape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace ax;

namespace
{
constexpr float kPi = std::numbers::pi_v<float>;

struct Style
{
    Color body, plate, leg, claw, sting;
};
constexpr Style kStyles[2] = {
    // 0: black scorpion
    {Color(0.14f, 0.13f, 0.13f, 1), Color(0.24f, 0.22f, 0.22f, 1), Color(0.18f, 0.16f, 0.16f, 1),
     Color(0.20f, 0.18f, 0.18f, 1), Color(0.75f, 0.15f, 0.10f, 1)},
    // 1: sand scorpion (spare look)
    {Color(0.78f, 0.62f, 0.30f, 1), Color(0.88f, 0.74f, 0.42f, 1), Color(0.70f, 0.54f, 0.26f, 1),
     Color(0.74f, 0.56f, 0.26f, 1), Color(0.45f, 0.20f, 0.08f, 1)},
};

float clamp01(float x)
{
    return std::clamp(x, 0.f, 1.f);
}
float ease(float x)
{
    x = clamp01(x);
    return x * x * (3.f - 2.f * x);
}
Vec2 dirOf(float a)
{
    return Vec2(std::cos(a), std::sin(a));
}
Vec2 lerp(const Vec2& a, const Vec2& b, float k)
{
    return a + (b - a) * k;
}

struct Anim
{
    float gaitPhase = 0, gaitAmp = 0;
    float breathe   = 0;
    float lunge     = 0;
    float tailBend  = 0.55f;  // per segment curl (radians), 0 = flat straight back
    float tailSway  = 0;      // sideways
    float pinch     = 0.3f;   // claws open 0..1
    float reach     = 0;      // pincers stretched forward 0..1
    float curl      = 0;
    float shakeX    = 0;
    float flash     = 0;
    float dark      = 1;
    float splat     = 0;
    float alpha     = 1;
};

void idleAnim(Anim& a, float t)
{
    a.gaitPhase = t * 2.f * kPi / 2.7f;
    a.gaitAmp   = 0.05f;
    a.breathe   = 0.03f * std::sin(t * 2.f * kPi / 1.8f);
    a.tailBend  = 0.55f + 0.05f * std::sin(t * 2.f * kPi / 2.16f);
    a.tailSway  = 1.2f * std::sin(t * 2.f * kPi / 3.6f);
    const float c = std::fmod(t, 2.16f);  // claws: open slowly, snap shut
    a.pinch       = c < 1.6f ? 0.1f + 0.6f * ease(c / 1.6f) : 0.7f * (1.f - ease((c - 1.6f) / 0.1f));
}

Anim animate(pb::CreaturePose pose, float t, float alpha)
{
    Anim a;
    a.alpha = alpha;
    switch (pose)
    {
    case pb::CREATURE_RUN:
        a.gaitPhase = t * 2.f * kPi / scorpionshape::kLoopRun;
        a.gaitAmp   = 0.30f;
        a.breathe   = 0.03f * std::sin(2.f * a.gaitPhase);
        a.tailBend  = 0.52f + 0.04f * std::sin(2.f * a.gaitPhase);
        a.tailSway  = 0.8f * std::sin(a.gaitPhase);
        a.pinch     = 0.25f;
        a.reach     = 0.4f;
        break;
    case pb::CREATURE_FIGHT:
    {
        const float u = t / scorpionshape::kPoseFight;
        if (u >= 1.f)
        {
            idleAnim(a, t - scorpionshape::kPoseFight);
            break;
        }
        // 0..0.3 claws open wide and reach, tail cocks back; 0.3..0.45 claws snap, tail strikes over the head
        if (u < 0.3f)
        {
            const float k = ease(u / 0.3f);
            a.pinch       = 0.3f + 0.7f * k;
            a.reach       = k;
            a.tailBend    = 0.55f - 0.10f * k;
            a.lunge       = -1.0f * k;
        }
        else if (u < 0.45f)
        {
            const float k = ease((u - 0.3f) / 0.15f);
            a.pinch       = 1.f - k;
            a.reach       = 1.f;
            a.tailBend    = 0.45f + 0.38f * k;
            a.lunge       = -1.0f + 4.0f * k;
        }
        else
        {
            const float k = ease((u - 0.45f) / 0.55f);
            a.pinch       = 0.f + 0.3f * k;
            a.reach       = 1.f - k;
            a.tailBend    = 0.83f - 0.28f * k;
            a.lunge       = 3.0f * (1.f - k);
        }
        a.gaitPhase = t * 2.f * kPi / 0.16f;
        a.gaitAmp   = 0.10f;
        break;
    }
    case pb::CREATURE_DEAD:
    {
        if (t < 0.3f)
            a.shakeX = std::sin(t * 70.f) * 1.4f * (1.f - t / 0.3f);
        a.flash     = t < 0.18f ? 1.f - t / 0.18f : 0.f;
        a.curl      = ease((t - 0.15f) / 0.7f);
        a.dark      = 1.f - 0.40f * a.curl;
        a.splat     = ease((t - 0.2f) / 0.8f);
        a.gaitPhase = t * 2.f * kPi / 0.11f;
        a.gaitAmp   = 0.28f * (1.f - a.curl);
        a.tailBend  = 0.55f * (1.f - a.curl) + 0.22f * a.curl;  // tail sinks down, lies flat
        a.tailSway  = 2.5f * a.curl;
        a.pinch     = 0.3f + 0.4f * a.curl;
        if (t > 1.6f)
            a.alpha *= 1.f - clamp01((t - 1.6f) / (scorpionshape::kPoseDead - 1.6f));
        break;
    }
    default:
        idleAnim(a, t);
        break;
    }
    return a;
}
}  // namespace

namespace scorpionshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    d->clear();
    const Style& s = kStyles[std::clamp(variant, 0, 1)];
    const Anim a   = animate(pose, std::max(t, 0.f), std::clamp(alpha, 0.f, 1.f));
    if (a.alpha <= 0.01f)
        return;

    auto col = [&](const Color& c, float k = 1.f) {
        float r = c.r * a.dark * k, g = c.g * a.dark * k, b = c.b * a.dark * k;
        if (a.flash > 0)
        {
            r += (1.f - r) * a.flash;
            g += (0.55f - g) * a.flash;
            b += (0.50f - b) * a.flash;
        }
        return Color(std::min(r, 1.f), std::min(g, 1.f), std::min(b, 1.f), c.a * a.alpha);
    };
    auto raw     = [&](float r, float g, float b, float al) { return Color(r, g, b, al * a.alpha); };
    auto ellipse = [&](const Vec2& c, float rx, float ry, const Color& color) {
        d->drawSolidCircle(c, 1.f, 0.f, 24, rx, ry, color);
    };
    auto seg = [&](const Vec2& p, const Vec2& q, float th, const Color& color) {
        d->drawSegment(p, q, th == 1.f ? 1.01f : th, color);
    };

    const Vec2 C(kSize * 0.5f + a.shakeX, kSize * 0.5f + 2.5f);
    const Vec2 head = C + Vec2(0, 4.6f + a.lunge);
    const Vec2 body = C + Vec2(0, -0.5f + a.lunge * 0.6f);
    const float brx = 4.2f * (1.f + a.breathe), bry = 5.6f;

    // ---- shadow, ichor
    ellipse(C + Vec2(1.2f, -1.f), 8.5f, 11.f, raw(0, 0, 0, 0.28f * (1.f - a.curl * 0.5f)));
    if (a.splat > 0)
    {
        const Color ichor = raw(0.32f, 0.40f, 0.10f, 0.70f);
        ellipse(C + Vec2(0, -1.f), 8.f * a.splat, 6.5f * a.splat, ichor);
        d->drawDot(C + Vec2(7.f, 4.f) * a.splat, 1.2f * a.splat, ichor);
        d->drawDot(C + Vec2(-7.f, -5.f) * a.splat, 1.0f * a.splat, ichor);
    }

    // ---- 8 legs
    static constexpr std::array kBase{0.55f, 0.05f, -0.45f, -0.85f};
    const Color legC = col(s.leg), legJ = col(s.plate);
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < std::ssize(kBase); ++i)
        {
            const int group = (i + (side > 0 ? 1 : 0)) % 2;
            const float ph  = a.gaitPhase + group * kPi + i * 0.2f;
            const float ang = kBase[i] + a.gaitAmp * std::sin(ph);
            const Vec2 hip(3.4f, 3.2f - i * 1.9f);
            Vec2 knee = hip + dirOf(ang) * 4.2f;
            Vec2 foot = knee + dirOf(ang - 0.75f) * 4.6f;
            if (a.curl > 0)
            {
                knee = lerp(knee, hip + dirOf(ang * 0.4f + 0.6f) * 2.4f, a.curl);
                foot = lerp(foot, hip + Vec2(0.5f, 0.4f), a.curl);
            }
            auto w       = [&](const Vec2& v) { return body + Vec2(v.x * side, v.y); };
            const Vec2 H = w(hip), K = w(knee), F = w(foot);
            seg(H, K, 2.2f, legC);
            seg(K, F, 1.7f, legC);
            d->drawDot(K, 0.6f, legJ);
        }

    // ---- pincers (pedipalps)
    for (int side = -1; side <= 1; side += 2)
    {
        auto w           = [&](const Vec2& v) { return head + Vec2(v.x * side, v.y); };
        const Vec2 sh    = Vec2(2.4f, 1.6f);
        const Vec2 elbow = lerp(Vec2(6.8f, 2.6f), Vec2(5.6f, 4.6f), a.reach);
        const Vec2 hand  = lerp(Vec2(6.0f, 6.6f), Vec2(4.2f, 9.0f), a.reach);
        const Vec2 axis  = (hand - elbow).getNormalized();
        const Vec2 tip   = hand + axis * 2.6f;
        seg(w(sh), w(elbow), 2.6f, col(s.claw));
        seg(w(elbow), w(hand), 2.4f, col(s.claw));
        // claw hand + two fingers that open by `pinch`
        ellipse(w(hand + axis * 0.6f), 2.3f, 2.7f, col(s.claw, 0.6f));
        ellipse(w(hand + axis * 0.6f), 1.9f, 2.3f, col(s.claw));
        const float open = 0.15f + 0.55f * a.pinch;
        const Vec2 outer = Vec2(axis.x * std::cos(-open) - axis.y * std::sin(-open),
                                axis.x * std::sin(-open) + axis.y * std::cos(-open));
        const Vec2 inner = Vec2(axis.x * std::cos(open) - axis.y * std::sin(open),
                                axis.x * std::sin(open) + axis.y * std::cos(open));
        const Vec2 base  = hand + axis * 1.8f;
        seg(w(base), w(base + outer * 3.4f), 2.2f, col(s.claw));
        seg(w(base), w(base + inner * 3.0f), 1.9f, col(s.claw));
        (void)tip;
    }

    // ---- body: segmented mesosoma + prosoma (head plate)
    ellipse(body, brx + 0.8f, bry + 0.8f, col(s.body, 0.5f));
    ellipse(body, brx, bry, col(s.body));
    for (int k = 0; k < 5; ++k)  // segment plates
    {
        const float y = body.y + 3.5f - k * 2.0f;
        const float wv = brx * std::sqrt(std::max(0.f, 1.f - ((y - body.y) * (y - body.y)) / (bry * bry)));
        seg(Vec2(body.x - wv * 0.85f, y), Vec2(body.x + wv * 0.85f, y), 1.3f, col(s.plate));
    }
    ellipse(head, 3.9f, 3.4f, col(s.body, 0.5f));
    ellipse(head, 3.4f, 3.0f, col(s.plate));
    d->drawDot(head + Vec2(-0.7f, 1.0f), 0.55f, raw(0.05f, 0.05f, 0.05f, 1));  // median eyes
    d->drawDot(head + Vec2(0.7f, 1.0f), 0.55f, raw(0.05f, 0.05f, 0.05f, 1));
    ellipse(body + Vec2(-1.6f, 2.0f), 1.6f, 2.4f, raw(1, 1, 1, 0.14f));

    // ---- tail: 5 segments + telson, curled up over the back. phi is the angle in the vertical plane:
    // 0 = straight back along -y, pi/2 = straight up, > pi/2 = bending forward over the body
    Vec2 p    = body + Vec2(0, -bry + 0.6f);
    float phi = 0, z = 0;
    for (int k = 0; k < 6; ++k)
    {
        const bool telson = k == 5;
        const float len   = telson ? 2.3f : 2.8f;
        phi += a.tailBend;
        // seen from above the raised tail arcs sideways and forward (to the scorpion's right)
        const Vec2 q      = p + dirOf(-kPi * 0.5f + phi) * len + Vec2(a.tailSway * 0.3f, 0);
        z += std::sin(std::min(phi, kPi * 0.5f)) * len * 0.5f;
        const float scale = 1.f + std::max(z, 0.f) * 0.03f;  // raised parts are closer to the camera
        const float th    = (3.4f - k * 0.25f) * scale;
        if (!telson)
        {
            seg(p, q, th + 0.8f, col(s.body, 0.5f));
            seg(p, q, th, col(s.body));
            d->drawDot(q, th * 0.22f, col(s.plate));
        }
        else
        {
            ellipse(q, 1.9f * scale, 1.9f * scale, col(s.body, 0.5f));
            ellipse(q, 1.5f * scale, 1.5f * scale, col(s.plate));
            // stinger continues the curl and hooks inwards
            seg(q, q + dirOf(-kPi * 0.5f + phi + a.tailBend * 1.6f) * 2.6f * scale, 1.6f, col(s.sting));
        }
        p = q;
    }
}
}  // namespace scorpionshape
