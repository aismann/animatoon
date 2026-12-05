// Lost Labyrinth: Portals - Axmol port
// Animated tiger as DrawNode, see TigerShape.h.
// Seen from above: striped body (shoulders, flank, hips), four legs with paws, head with ears, white cheeks
// and muzzle, and a long ringed tail. All idle timings divide kLoopIdle, the gallop repeats every kLoopRun.
#include "TigerShape.h"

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
    Color fur, furDark, stripe, white, eye, nose;
};
constexpr std::array<Style, tigershape::VARIANT_COUNT> kStyles{{
    // tiger
    {Color(0.93f, 0.55f, 0.15f, 1), Color(0.78f, 0.42f, 0.10f, 1), Color(0.10f, 0.07f, 0.05f, 1),
     Color(0.97f, 0.94f, 0.86f, 1), Color(0.75f, 0.85f, 0.20f, 1), Color(0.85f, 0.45f, 0.45f, 1)},
    // white tiger
    {Color(0.95f, 0.94f, 0.90f, 1), Color(0.82f, 0.80f, 0.76f, 1), Color(0.22f, 0.20f, 0.22f, 1),
     Color(1.00f, 1.00f, 1.00f, 1), Color(0.35f, 0.65f, 0.95f, 1), Color(0.90f, 0.55f, 0.58f, 1)},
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
Vec2 dirOf(float a)
{
    return Vec2(std::cos(a), std::sin(a));
}
Vec2 lerp(const Vec2& a, const Vec2& b, float k)
{
    return a + (b - a) * k;
}
// 0 -> 1 -> 0 over [a, b], smooth
float bump(float x, float a, float b)
{
    if (x <= a || x >= b)
        return 0.f;
    return std::sin((x - a) / (b - a) * kPi);
}

struct Anim
{
    float gaitPhase = 0, gaitAmp = 0;  // leg swing (paw travel in units)
    bool gallop     = false;
    float stretch   = 0;     // body stretch (+) / bunch (-) while galloping
    float breathe   = 0;
    float lunge     = 0;     // whole body forward
    float crouch    = 0;     // 0..1 body pressed down / shorter
    float reach     = 0;     // 0..1 front paws stretched forward with claws
    float jaw       = 0;     // 0..1 mouth open
    float headTurn  = 0;     // radians
    float earL = 0, earR = 0;  // ear flick 0..1
    bool blink      = false;
    float tailPhase = 0, tailAmp = 0.35f, tailBase = 0;  // tail wave
    float slump     = 0;     // dead: lying on its side 0..1
    float shakeX    = 0;
    float flash     = 0;
    float dark      = 1;
    float splat     = 0;
    float alpha     = 1;
};

void idleAnim(Anim& a, float t)
{
    a.gaitPhase = t * 2.f * kPi / tigershape::kLoopIdle;
    a.gaitAmp   = 0.3f;
    a.breathe   = 0.045f * std::sin(t * 2.f * kPi / 2.0f);
    a.tailPhase = t * 2.f * kPi / 4.0f;
    a.tailAmp   = 0.45f;
    const float c8 = std::fmod(t, 8.0f);
    a.headTurn     = 0.35f * bump(c8, 1.0f, 2.6f) - 0.25f * bump(c8, 5.0f, 6.0f);
    a.earR         = bump(c8, 3.0f, 3.25f);
    a.earL         = bump(c8, 6.1f, 6.3f);
    a.blink        = std::fmod(t, 4.0f) > 2.0f && std::fmod(t, 4.0f) < 2.12f;
    a.jaw          = 0.35f * bump(c8, 6.8f, 7.8f);  // a yawn-ish open mouth
}

Anim animate(pb::CreaturePose pose, float t, float alpha)
{
    Anim a;
    a.alpha = alpha;
    switch (pose)
    {
    case pb::CREATURE_RUN:
        a.gaitPhase = t * 2.f * kPi / tigershape::kLoopRun;
        a.gaitAmp   = 3.4f;
        a.gallop    = true;
        a.stretch   = std::sin(a.gaitPhase);
        a.breathe   = 0.03f * std::sin(2.f * a.gaitPhase);
        a.tailPhase = a.gaitPhase;
        a.tailAmp   = 0.18f;
        a.jaw       = 0.15f;
        break;
    case pb::CREATURE_FIGHT:
    {
        const float u = t / tigershape::kPoseFight;
        if (u >= 1.f)
        {
            idleAnim(a, t - tigershape::kPoseFight);
            break;
        }
        // 0..0.35 crouch and wind up, 0.35..0.5 pounce with claws and jaws, then settle back
        if (u < 0.35f)
        {
            const float k = ease(u / 0.35f);
            a.crouch      = k;
            a.lunge       = -1.6f * k;
            a.jaw         = 0.4f * k;
        }
        else if (u < 0.5f)
        {
            const float k = ease((u - 0.35f) / 0.15f);
            a.crouch      = 1.f - k;
            a.lunge       = -1.6f + 6.6f * k;
            a.reach       = k;
            a.jaw         = 0.4f + 0.6f * k;
        }
        else
        {
            const float k = ease((u - 0.5f) / 0.5f);
            a.lunge       = 5.f * (1.f - k);
            a.reach       = 1.f - k;
            a.jaw         = 1.f - k;
        }
        a.tailPhase = t * 2.f * kPi / 0.15f;  // lashing tail
        a.tailAmp   = 0.5f;
        a.earL = a.earR = 0.6f * a.crouch;   // ears pinned back
        break;
    }
    case pb::CREATURE_DEAD:
    {
        if (t < 0.3f)
            a.shakeX = std::sin(t * 70.f) * 1.4f * (1.f - t / 0.3f);
        a.flash     = t < 0.18f ? 1.f - t / 0.18f : 0.f;
        a.slump     = ease((t - 0.15f) / 0.75f);
        a.dark      = 1.f - 0.35f * a.slump;
        a.splat     = ease((t - 0.3f) / 0.9f);
        a.tailPhase = 0;
        a.tailAmp   = 0;
        a.tailBase  = 0.9f * a.slump;  // tail flops to the side
        a.headTurn  = -0.7f * a.slump;
        a.blink     = a.slump > 0.5f;
        a.jaw       = 0.3f * a.slump;
        if (t > 1.6f)
            a.alpha *= 1.f - clamp01((t - 1.6f) / (tigershape::kPoseDead - 1.6f));
        break;
    }
    default:
        idleAnim(a, t);
        break;
    }
    return a;
}
}  // namespace

namespace tigershape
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

    const Vec2 C(kSize * 0.5f + a.shakeX - 1.2f * a.slump, kSize * 0.5f - 2.2f);
    const float st   = a.stretch * 0.9f;
    const float shrt = 1.f - 0.12f * a.crouch;  // crouching body is shorter
    const Vec2 shoulders = C + Vec2(0, (4.2f + st) * shrt + a.lunge);
    const Vec2 flank     = C + Vec2(0, -0.6f * shrt + a.lunge * 0.8f);
    const Vec2 hips      = C + Vec2(0, (-5.6f - st) * shrt + a.lunge * 0.6f);
    const float br       = 1.f + a.breathe;
    const Color stripe   = col(s.stripe);

    // ---- shadow and blood pool
    ellipse(C + Vec2(1.2f, 0.f), 6.5f + 2.f * a.slump, 12.f, raw(0, 0, 0, 0.28f * (1.f - a.slump * 0.4f)));
    if (a.splat > 0)
    {
        const Color blood = raw(0.45f, 0.04f, 0.04f, 0.75f);
        ellipse(C + Vec2(2.f, 1.f), 9.f * a.splat, 6.5f * a.splat, blood);
        d->drawDot(C + Vec2(9.f, 6.f) * a.splat, 1.3f * a.splat, blood);
        d->drawDot(C + Vec2(-6.f, -7.f) * a.splat, 1.0f * a.splat, blood);
    }

    // ---- tail: ringed chain from the hips, waving
    {
        Vec2 p      = hips + Vec2(0, -3.4f);
        float ang   = -kPi * 0.5f + a.tailBase;
        const int n = 7;
        for (int k = 0; k < n; ++k)
        {
            ang += a.tailAmp * 0.35f * std::sin(a.tailPhase - k * 0.7f) + (a.gallop ? 0.f : 0.06f) + a.tailBase * 0.12f;
            const Vec2 q = p + dirOf(ang) * 1.7f;
            const float th = 3.4f - k * 0.2f;
            seg(p, q, th, (k % 2 == 1 || k == n - 1) ? stripe : col(s.fur));
            p = q;
        }
    }

    // ---- legs (under the body): hip -> paw, gallop swings front and hind pairs against each other
    struct Leg
    {
        Vec2 hip, paw;
        float phase;
        bool front;
    };
    const std::array<Leg, 4> legs{{
        {Vec2(-2.8f, 0.5f), Vec2(-5.0f, 3.8f), 0.0f, true},
        {Vec2(2.8f, 0.5f), Vec2(5.0f, 3.8f), a.gallop ? 0.35f : kPi, true},
        {Vec2(-2.6f, -0.5f), Vec2(-4.4f, -4.4f), kPi, false},
        {Vec2(2.6f, -0.5f), Vec2(4.4f, -4.4f), a.gallop ? kPi + 0.35f : 0.f, false},
    }};
    for (const auto& L : legs)
    {
        const Vec2 base = L.front ? shoulders : hips;
        const Vec2 hip  = base + L.hip;
        Vec2 paw        = base + L.paw + Vec2(0, a.gaitAmp * std::sin(a.gaitPhase + L.phase));
        if (L.front && a.reach > 0)  // pounce: paws far forward and spread
            paw = lerp(paw, base + Vec2(L.hip.x * 1.7f, 9.5f), a.reach);
        if (L.front && a.crouch > 0)
            paw = lerp(paw, base + Vec2(L.hip.x * 1.25f, 2.8f), a.crouch * (1.f - a.reach));
        if (a.slump > 0)  // lying on its side: all legs stick out to the right
            paw = lerp(paw, base + Vec2(8.5f, (L.front ? 1.5f : -1.5f) + (L.hip.x < 0 ? 1.2f : -1.2f)), a.slump);
        seg(hip, paw, 4.4f, col(s.furDark));
        seg(lerp(hip, paw, 0.55f), lerp(hip, paw, 0.65f), 3.8f, stripe);  // leg stripe
        ellipse(paw, 1.6f, 1.8f, col(s.fur));
        if (L.front && a.reach > 0.3f)  // claws
            for (int c = -1; c <= 1; ++c)
                seg(paw + Vec2(c * 0.8f, 1.2f), paw + Vec2(c * 1.0f, 2.4f), 1.1f, raw(1, 1, 1, a.reach));
    }

    // ---- body: hips, flank, shoulders with stripes across the back
    ellipse(hips, 3.8f * br + 0.6f, 4.0f + 0.6f, col(s.furDark, 0.7f));
    ellipse(shoulders, 4.0f * br + 0.6f, 3.8f + 0.6f, col(s.furDark, 0.7f));
    ellipse(flank, 3.3f * br + 0.6f, 5.2f + 0.6f, col(s.furDark, 0.7f));
    ellipse(hips, 3.8f * br, 4.0f, col(s.fur));
    ellipse(shoulders, 4.0f * br, 3.8f, col(s.fur));
    ellipse(flank, 3.3f * br, 5.2f, col(s.fur));
    seg(hips + Vec2(0, -2.f), shoulders + Vec2(0, 1.f), 2.0f, col(s.furDark, 0.95f));  // darker spine
    for (int k = 0; k < 5; ++k)
    {
        const float u  = k / 4.f;
        const Vec2 m   = lerp(hips + Vec2(0, -2.6f), shoulders + Vec2(0, 1.4f), u) + Vec2(0, (k % 2) * 0.4f);
        const float hw = 3.6f * br * (1.0f - 0.12f * std::sin(u * kPi));
        for (int side = -1; side <= 1; side += 2)
        {
            seg(m + Vec2(side * 0.5f, 0.3f), m + Vec2(side * hw * 0.6f, -0.6f), 1.6f, stripe);
            seg(m + Vec2(side * hw * 0.6f, -0.6f), m + Vec2(side * hw * 0.95f, -0.2f), 1.3f, stripe);
        }
    }

    // ---- head: turns around the neck
    const Vec2 neck   = shoulders + Vec2(0, 2.2f);
    const Vec2 fwd    = dirOf(kPi * 0.5f + a.headTurn);
    const Vec2 right  = Vec2(fwd.y, -fwd.x);
    const Vec2 head   = neck + fwd * (3.4f - 0.8f * a.crouch);
    auto at           = [&](float x, float y) { return head + right * x + fwd * y; };
    // ears (behind the head), flicked ears fold back
    for (int side = -1; side <= 1; side += 2)
    {
        const float flick = side < 0 ? a.earL : a.earR;
        const Vec2 e      = at(side * (2.7f + 0.5f * flick), 1.8f - 1.4f * flick);
        ellipse(e, 1.5f, 1.5f, stripe);
        ellipse(e, 1.0f, 1.0f, col(s.white));
    }
    ellipse(head, 4.0f, 3.6f, col(s.furDark, 0.7f));
    ellipse(head, 3.5f, 3.2f, col(s.fur));
    for (int side = -1; side <= 1; side += 2)  // white cheek ruff
        ellipse(at(side * 2.6f, -0.9f), 1.4f, 1.2f, col(s.white));
    // forehead stripes
    seg(at(0, 0.2f), at(0, -1.4f), 1.3f, stripe);
    for (int side = -1; side <= 1; side += 2)
    {
        seg(at(side * 1.0f, -0.4f), at(side * 1.6f, -1.8f), 1.1f, stripe);
        seg(at(side * 2.7f, 0.6f), at(side * 3.3f, -0.2f), 1.2f, stripe);
    }
    // open mouth with fangs (in front of the muzzle)
    if (a.jaw > 0.05f)
    {
        ellipse(at(0, 3.9f + 0.4f * a.jaw), 1.6f, 0.6f + 1.0f * a.jaw, raw(0.45f, 0.05f, 0.05f, 1));
        for (int side = -1; side <= 1; side += 2)
            seg(at(side * 0.9f, 3.6f), at(side * 0.8f, 3.6f + 1.0f * a.jaw + 0.2f), 1.1f, raw(1, 1, 0.95f, 1));
    }
    ellipse(at(0, 2.5f), 2.2f, 1.6f, col(s.white));  // muzzle
    d->drawDot(at(0, 3.4f), 0.65f, col(s.nose));
    // eyes
    for (int side = -1; side <= 1; side += 2)
    {
        const Vec2 e = at(side * 1.5f, 1.1f);
        if (a.blink)
            seg(e - right * 0.6f, e + right * 0.6f, 1.1f, stripe);
        else
        {
            d->drawDot(e, 0.7f, raw(s.eye.r, s.eye.g, s.eye.b, 1));
            d->drawDot(e + fwd * 0.1f, 0.3f, raw(0.05f, 0.05f, 0.05f, 1));
        }
    }
}
}  // namespace tigershape
