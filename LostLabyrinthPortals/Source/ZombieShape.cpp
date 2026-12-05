// Lost Labyrinth: Portals - Axmol port
// Animated zombie as DrawNode, see ZombieShape.h.
// Seen from above: shoes, torn shirt over the shoulders, arms stretched forward, balding head with glowing
// eyes at the front. All idle timings divide kLoopIdle, the shamble repeats every kLoopRun.
#include "ZombieShape.h"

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
    Color skin, skinDark, shirt, shirtDark, pants, hair, eye;
};
constexpr std::array<Style, zombieshape::VARIANT_COUNT> kStyles{{
    // green: rotten skin, blue-grey shirt
    {Color(0.52f, 0.66f, 0.42f, 1), Color(0.36f, 0.48f, 0.28f, 1), Color(0.34f, 0.40f, 0.50f, 1),
     Color(0.22f, 0.26f, 0.33f, 1), Color(0.28f, 0.22f, 0.16f, 1), Color(0.16f, 0.13f, 0.10f, 1),
     Color(1.00f, 0.85f, 0.20f, 1)},
    // pale: grey skin, brown shirt
    {Color(0.78f, 0.78f, 0.72f, 1), Color(0.58f, 0.58f, 0.54f, 1), Color(0.46f, 0.32f, 0.20f, 1),
     Color(0.32f, 0.21f, 0.12f, 1), Color(0.22f, 0.22f, 0.26f, 1), Color(0.30f, 0.30f, 0.30f, 1),
     Color(0.90f, 0.15f, 0.10f, 1)},
}};

float clamp01(float x)
{
    return std::clamp(x, 0.f, 1.f);
}
float ease(float x)
{
    x = clamp01(x);
    return x * x * (3.f - 2.f * x);
}
Vec2 lerp(const Vec2& a, const Vec2& b, float k)
{
    return a + (b - a) * k;
}
float bump(float x, float a, float b)
{
    if (x <= a || x >= b)
        return 0.f;
    return std::sin((x - a) / (b - a) * kPi);
}

struct Anim
{
    float stepPhase = 0, stepAmp = 0;  // feet travel
    float sway      = 0;               // body sideways
    float lean      = 0;               // body forward
    float headLoll  = 0;               // head sideways
    float headFwd   = 0;               // head lunges forward (bite)
    float armBob    = 0;               // hands up/down (forward offset)
    float armSwingL = 0, armSwingR = 0;
    float grab      = 0;   // 0..1 hands close together in front
    float jaw       = 0;   // 0..1 mouth open
    float fall      = 0;   // dead: lying flat 0..1
    float flies     = 0;   // fly orbit angle (radians), < 0 = no flies
    bool showFlies  = false;
    float shakeX    = 0;
    float flash     = 0;
    float dark      = 1;
    float splat     = 0;
    float alpha     = 1;
};

void idleAnim(Anim& a, float t)
{
    a.sway      = 0.7f * std::sin(t * 2.f * kPi / 3.0f);
    a.headLoll  = 0.9f * std::sin(t * 2.f * kPi / 6.0f) + 0.6f * bump(std::fmod(t, 6.0f), 4.2f, 4.5f);
    a.armBob    = 0.6f * std::sin(t * 2.f * kPi / 2.0f);
    a.armSwingL = 0.4f * std::sin(t * 2.f * kPi / 3.0f);
    a.armSwingR = -a.armSwingL;
    a.jaw       = 0.5f * bump(std::fmod(t, 6.0f), 1.5f, 2.3f);  // a silent moan
    a.stepPhase = t * 2.f * kPi / 3.0f;
    a.stepAmp   = 0.4f;
    a.flies     = t * 2.f * kPi / 1.5f;
    a.showFlies = true;
}

Anim animate(pb::CreaturePose pose, float t, float alpha)
{
    Anim a;
    a.alpha = alpha;
    switch (pose)
    {
    case pb::CREATURE_RUN:
        a.stepPhase = t * 2.f * kPi / zombieshape::kLoopRun;
        a.stepAmp   = 3.4f;
        a.sway      = 1.1f * std::sin(a.stepPhase);
        a.headLoll  = 0.8f * std::sin(a.stepPhase + 0.6f);
        a.armBob    = 0.5f * std::sin(2.f * a.stepPhase);
        a.armSwingL = 0.9f * std::sin(a.stepPhase);
        a.armSwingR = 0.9f * std::sin(a.stepPhase + 0.8f);
        a.lean      = 0.8f;
        a.flies     = t * 2.f * kPi / zombieshape::kLoopRun;
        a.showFlies = true;
        break;
    case pb::CREATURE_FIGHT:
    {
        const float u = t / zombieshape::kPoseFight;
        if (u >= 1.f)
        {
            idleAnim(a, t - zombieshape::kPoseFight);
            break;
        }
        // 0..0.3 rear back with arms wide, 0.3..0.5 lurch, grab and bite, then let go
        if (u < 0.3f)
        {
            const float k = ease(u / 0.3f);
            a.lean        = -1.5f * k;
            a.armSwingL   = -1.5f * k;
            a.armSwingR   = -1.5f * k;
            a.jaw         = 0.6f * k;
        }
        else if (u < 0.5f)
        {
            const float k = ease((u - 0.3f) / 0.2f);
            a.lean        = -1.5f + 5.5f * k;
            a.grab        = k;
            a.headFwd     = 1.6f * k;
            a.jaw         = 0.6f + 0.4f * k;
            a.armSwingL = a.armSwingR = -1.5f + 3.0f * k;
        }
        else
        {
            const float k = ease((u - 0.5f) / 0.5f);
            a.lean        = 4.f * (1.f - k);
            a.grab        = 1.f - k;
            a.headFwd     = 1.6f * (1.f - k);
            a.jaw         = 1.f - k;
            a.armSwingL = a.armSwingR = 1.5f * (1.f - k);
        }
        a.sway = 0.3f * std::sin(t * 30.f) * (u < 0.3f ? 1.f : 0.f);
        break;
    }
    case pb::CREATURE_DEAD:
    {
        if (t < 0.3f)
            a.shakeX = std::sin(t * 70.f) * 1.4f * (1.f - t / 0.3f);
        a.flash    = t < 0.18f ? 1.f - t / 0.18f : 0.f;
        a.fall     = ease((t - 0.15f) / 0.6f);
        a.dark     = 1.f - 0.35f * a.fall;
        a.splat    = ease((t - 0.35f) / 0.9f);
        a.headLoll = 1.6f * a.fall;
        a.jaw      = 0.5f * a.fall;
        a.sway     = 0.8f * std::sin(t * 9.f) * (1.f - a.fall);  // staggers before it drops
        if (t > 1.6f)
            a.alpha *= 1.f - clamp01((t - 1.6f) / (zombieshape::kPoseDead - 1.6f));
        break;
    }
    default:
        idleAnim(a, t);
        break;
    }
    return a;
}
}  // namespace

namespace zombieshape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    d->clear();
    const Style& s = kStyles[std::clamp(variant, 0, (int)VARIANT_COUNT - 1)];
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

    const float f  = a.fall;
    const Vec2 C(kSize * 0.5f + a.shakeX, kSize * 0.5f - 1.5f);
    // standing: shoulders over the feet; lying: body stretched along y (feet back, head forward)
    const Vec2 torso = C + Vec2(a.sway, a.lean + f * 0.5f);
    const Vec2 hipsP = torso + Vec2(0, -2.f - 3.5f * f);

    // ---- shadow and pool
    ellipse(C + Vec2(1.f, -0.5f), 7.0f + 1.f * f, 6.5f + 5.f * f, raw(0, 0, 0, 0.28f));
    if (a.splat > 0)
    {
        const Color pool = raw(0.20f, 0.26f, 0.08f, 0.75f);
        ellipse(C + Vec2(0.5f, 1.f), 8.5f * a.splat, 7.f * a.splat, pool);
        d->drawDot(C + Vec2(8.f, -5.f) * a.splat, 1.2f * a.splat, pool);
        d->drawDot(C + Vec2(-7.f, 6.f) * a.splat, 1.0f * a.splat, pool);
    }

    // ---- legs and shoes: shamble, the left foot drags (shorter, later step)
    for (int side = -1; side <= 1; side += 2)
    {
        const float ph   = a.stepPhase + (side < 0 ? 0.f : kPi);
        const float amp  = a.stepAmp * (side < 0 ? 0.6f : 1.f);
        Vec2 foot        = C + Vec2(side * 2.2f + a.sway * 0.3f, -0.5f + amp * std::sin(ph));
        if (f > 0)  // lying: legs stretched back
            foot = lerp(foot, hipsP + Vec2(side * 2.0f, -6.f), f);
        seg(hipsP + Vec2(side * 1.6f, 0), foot, 4.0f, col(s.pants));
        ellipse(foot + Vec2(0, f > 0.5f ? -0.6f : 0.8f), 1.5f, 2.0f, col(s.pants, 0.5f));
    }

    // ---- arms: shoulders -> hands stretched forward (sleeve, then bare forearm)
    const Vec2 handRest(3.4f, 8.6f);
    for (int side = -1; side <= 1; side += 2)
    {
        const float swing = side < 0 ? a.armSwingL : a.armSwingR;
        const Vec2 sh     = torso + Vec2(side * 4.4f, 0.4f);
        // negative swing (rearing back) spreads the arms wide
        Vec2 hand = torso + Vec2(side * (handRest.x + 1.6f * std::max(-swing, 0.f)), handRest.y + a.armBob + swing * 0.8f);
        if (a.grab > 0)  // both hands close in front
            hand = lerp(hand, torso + Vec2(side * 1.3f, 10.5f), a.grab);
        if (f > 0)  // lying: arms splay out
            hand = lerp(hand, torso + Vec2(side * 9.5f, 3.f + side * 1.5f), f);
        const Vec2 elbow = lerp(sh, hand, 0.45f) + Vec2(side * 0.8f, 0);
        seg(sh, elbow, 4.2f, col(s.shirt));
        seg(elbow, hand, 3.4f, col(s.skin));
        seg(lerp(elbow, hand, 0.4f), lerp(elbow, hand, 0.55f), 3.6f, col(s.skinDark));  // rot patch
        ellipse(hand, 1.5f, 1.6f, col(s.skin));
        for (int k = -1; k <= 1; ++k)  // clawing fingers
        {
            const Vec2 dir = (hand - elbow).getNormalized();
            const Vec2 perp(dir.y, -dir.x);
            seg(hand + dir * 1.0f + perp * (k * 0.7f), hand + dir * 2.2f + perp * (k * 0.9f), 1.1f, col(s.skinDark));
        }
    }

    // ---- torso: torn shirt over the shoulders
    ellipse(torso, 5.4f + 0.6f, 3.0f + 0.6f, col(s.shirtDark, 0.8f));
    ellipse(torso, 5.4f, 3.0f, col(s.shirt));
    ellipse(torso + Vec2(-2.6f, -0.8f), 1.3f, 1.0f, col(s.skinDark));  // holes in the shirt
    ellipse(torso + Vec2(2.8f, 0.6f), 1.0f, 0.8f, col(s.skinDark));
    seg(torso + Vec2(1.0f, -2.6f), torso + Vec2(2.2f, -1.2f), 1.2f, col(s.shirtDark));  // tear
    seg(torso + Vec2(-4.5f, 1.4f), torso + Vec2(-3.4f, 2.4f), 1.2f, col(s.shirtDark));
    ellipse(torso + Vec2(1.6f, 1.2f), 1.4f, 0.9f, raw(0.30f, 0.08f, 0.06f, 0.55f));  // old blood stain

    // ---- head: lolls sideways, lunges forward for the bite
    const Vec2 head = torso + Vec2(a.headLoll, 1.2f + a.headFwd + f * 3.5f);
    if (a.jaw > 0.05f)  // gaping mouth at the front edge of the head
        ellipse(head + Vec2(0, 2.7f + 0.5f * a.jaw), 1.2f, 0.5f + 0.9f * a.jaw, raw(0.18f, 0.04f, 0.04f, 1));
    ellipse(head, 3.0f + 0.5f, 3.2f + 0.5f, col(s.skinDark, 0.8f));
    ellipse(head, 3.0f, 3.2f, col(s.skin));
    // patchy hair, scalp wound
    ellipse(head + Vec2(-0.8f, -1.6f), 1.8f, 1.2f, col(s.hair));  // back of the head
    ellipse(head + Vec2(1.5f, -1.4f), 1.0f, 0.8f, col(s.hair));
    seg(head + Vec2(-2.4f, -0.2f), head + Vec2(-1.6f, 0.8f), 1.1f, col(s.hair));  // stray strands
    d->drawDot(head + Vec2(1.1f, 0.4f), 0.6f, raw(0.45f, 0.08f, 0.06f, 0.9f));
    // glowing eyes at the front
    for (int side = -1; side <= 1; side += 2)
    {
        const Vec2 e = head + Vec2(side * 1.15f, 2.2f);
        if (f > 0.6f)
            seg(e - Vec2(0.5f, 0), e + Vec2(0.5f, 0), 1.1f, col(s.skinDark, 0.6f));
        else
        {
            d->drawDot(e, 0.75f, raw(s.eye.r * 0.5f, s.eye.g * 0.5f, s.eye.b * 0.5f, 0.5f));  // glow
            d->drawDot(e, 0.45f, raw(s.eye.r, s.eye.g, s.eye.b, 1));
        }
    }

    // ---- flies buzzing around the head
    if (a.showFlies && f <= 0)
        for (int k = 0; k < 2; ++k)
        {
            const float an = a.flies * (k == 0 ? 1.f : -2.f) + k * 2.1f;
            const Vec2 p   = head + Vec2(std::cos(an) * (5.0f + k), std::sin(an) * (4.0f + k * 0.5f) + 1.f);
            d->drawDot(p, 0.45f, raw(0.05f, 0.05f, 0.05f, 0.9f));
            d->drawDot(p + Vec2(0.3f, 0.3f), 0.3f, raw(0.8f, 0.85f, 0.9f, 0.5f));  // wing
        }
}
}  // namespace zombieshape
