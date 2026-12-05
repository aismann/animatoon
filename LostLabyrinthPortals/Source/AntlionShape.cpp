// Lost Labyrinth: Portals - Axmol port
// Animated ant lion larva as DrawNode, see AntlionShape.h.
// Fat bristly abdomen, small thorax and flat head with two long sickle jaws, six short legs.
#include "AntlionShape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace ax;

namespace
{
constexpr float kPi = std::numbers::pi_v<float>;

constexpr Color kBody(0.66f, 0.52f, 0.32f, 1);     // sandy brown
constexpr Color kSpots(0.38f, 0.27f, 0.14f, 1);    // dark mottling
constexpr Color kHead(0.48f, 0.34f, 0.18f, 1);
constexpr Color kJaw(0.30f, 0.18f, 0.08f, 1);
constexpr Color kJawTip(0.80f, 0.42f, 0.16f, 1);
constexpr Color kLeg(0.42f, 0.30f, 0.16f, 1);
constexpr Color kBristle(0.30f, 0.21f, 0.10f, 1);
constexpr Color kEye(0.10f, 0.08f, 0.06f, 1);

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
    float jaw       = 0.25f;  // jaw opening 0 closed .. 1 wide
    float headTurn  = 0;      // radians
    float wiggle    = 0;      // body sideways
    float curl      = 0;
    float shakeX    = 0;
    float flash     = 0;
    float dark      = 1;
    float splat     = 0;
    float sand      = 0;      // sand puffs while running
    float alpha     = 1;
};

void idleAnim(Anim& a, float t)
{
    a.gaitPhase = t * 2.f * kPi / 2.8f;
    a.gaitAmp   = 0.05f;
    a.breathe   = 0.04f * std::sin(t * 2.f * kPi / (11.2f / 6.f));
    // jaws slowly open, then snap shut every 2.8 s
    const float c = std::fmod(t, 2.8f);
    a.jaw         = c < 2.2f ? 0.15f + 0.55f * ease(c / 2.2f) : 0.70f * (1.f - ease((c - 2.2f) / 0.08f));
    const float h = std::fmod(t + 0.9f, 11.2f / 3.f);
    if (h < 0.35f)
        a.headTurn = 0.25f * std::sin(h / 0.35f * 2.f * kPi);
}

Anim animate(pb::CreaturePose pose, float t, float alpha)
{
    Anim a;
    a.alpha = alpha;
    switch (pose)
    {
    case pb::CREATURE_RUN:
        a.gaitPhase = t * 2.f * kPi / antlionshape::kLoopRun;
        a.gaitAmp   = 0.38f;
        a.wiggle    = 0.7f * std::sin(a.gaitPhase);
        a.breathe   = 0.04f * std::sin(2.f * a.gaitPhase);
        a.jaw       = 0.35f;
        a.sand      = 1.f;
        break;
    case pb::CREATURE_FIGHT:
    {
        const float u = t / antlionshape::kPoseFight;
        if (u >= 1.f)
        {
            idleAnim(a, t - antlionshape::kPoseFight);
            break;
        }
        // 0..0.35 jaws open wide + pull back, 0.35..0.45 lunge and snap, then settle
        if (u < 0.35f)
        {
            a.jaw   = 0.3f + 0.9f * ease(u / 0.35f);
            a.lunge = -1.2f * ease(u / 0.35f);
        }
        else if (u < 0.45f)
        {
            const float k = ease((u - 0.35f) / 0.10f);
            a.jaw         = 1.2f * (1.f - k);
            a.lunge       = -1.2f + 5.2f * k;
        }
        else
        {
            a.jaw   = 0.05f;
            a.lunge = 4.f * (1.f - ease((u - 0.45f) / 0.55f));
        }
        a.gaitPhase = t * 2.f * kPi / 0.16f;
        a.gaitAmp   = 0.12f;
        a.headTurn  = 0.08f * std::sin(t * 50.f) * (u < 0.35f ? 1.f : 0.f);
        break;
    }
    case pb::CREATURE_DEAD:
    {
        if (t < 0.3f)
            a.shakeX = std::sin(t * 70.f) * 1.4f * (1.f - t / 0.3f);
        a.flash     = t < 0.18f ? 1.f - t / 0.18f : 0.f;
        a.curl      = ease((t - 0.15f) / 0.7f);
        a.dark      = 1.f - 0.45f * a.curl;
        a.splat     = ease((t - 0.2f) / 0.8f);
        a.gaitPhase = t * 2.f * kPi / 0.11f;
        a.gaitAmp   = 0.30f * (1.f - a.curl);
        a.breathe   = -0.08f * a.curl;
        a.jaw       = 0.3f + 0.6f * a.curl;  // jaws fall open
        a.headTurn  = 0.3f * a.curl;
        if (t > 1.6f)
            a.alpha *= 1.f - clamp01((t - 1.6f) / (antlionshape::kPoseDead - 1.6f));
        break;
    }
    default:
        idleAnim(a, t);
        break;
    }
    return a;
}
}  // namespace

namespace antlionshape
{
void draw(DrawNode* d, int /*variant*/, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    d->clear();
    const Anim a = animate(pose, std::max(t, 0.f), std::clamp(alpha, 0.f, 1.f));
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

    const Vec2 C(kSize * 0.5f + a.shakeX, kSize * 0.5f);
    const Vec2 abdomen = C + Vec2(a.wiggle * 0.6f, -5.0f + a.lunge * 0.5f);
    const Vec2 thorax  = C + Vec2(a.wiggle * 0.2f, 2.8f + a.lunge);
    const float arx = 7.0f * (1.f + a.breathe), ary = 8.2f * (1.f + a.breathe * 0.6f);

    // ---- shadow, sand puffs, ichor
    ellipse(C + Vec2(1.2f, -1.5f), 9.5f, 11.5f, raw(0, 0, 0, 0.28f * (1.f - a.curl * 0.5f)));
    if (a.sand > 0)
        for (int k = 0; k < 4; ++k)
        {
            const float ph = std::fmod(t * 4.f + k * 0.25f, 1.f);  // each puff rises and fades
            const Vec2 p   = C + Vec2((k % 2 ? 1.f : -1.f) * (4.f + 3.f * ph), -11.f - 4.f * ph);
            d->drawDot(p, 1.0f + 1.6f * ph, raw(0.85f, 0.75f, 0.52f, 0.5f * (1.f - ph)));
        }
    if (a.splat > 0)
    {
        const Color ichor = raw(0.32f, 0.40f, 0.10f, 0.70f);
        ellipse(C + Vec2(0, -1.f), 9.f * a.splat, 7.f * a.splat, ichor);
        d->drawDot(C + Vec2(7.f, 6.f) * a.splat, 1.3f * a.splat, ichor);
        d->drawDot(C + Vec2(-8.f, -4.f) * a.splat, 1.1f * a.splat, ichor);
    }

    // ---- six short legs on the thorax (tripod gait)
    static constexpr std::array kBase{0.75f, 0.05f, -0.65f};
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < std::ssize(kBase); ++i)
        {
            const int group = (i + (side > 0 ? 1 : 0)) % 2;
            const float ph  = a.gaitPhase + group * kPi;
            const float ang = kBase[i] + a.gaitAmp * std::sin(ph);
            const Vec2 hip(2.4f, 1.0f - i * 1.3f);
            Vec2 knee = hip + dirOf(ang) * 3.8f;
            Vec2 foot = knee + dirOf(ang + (i == 0 ? 0.7f : -0.7f)) * 4.2f;
            if (a.curl > 0)
            {
                knee = lerp(knee, hip + dirOf(ang * 0.4f + 0.6f) * 2.2f, a.curl);
                foot = lerp(foot, hip + Vec2(0.6f, 0.5f), a.curl);
            }
            auto w       = [&](const Vec2& v) { return thorax + Vec2(v.x * side, v.y); };
            const Vec2 H = w(hip), K = w(knee), F = w(foot);
            seg(H, K, 2.6f, col(kLeg));
            seg(K, F, 2.0f, col(kLeg));
            d->drawDot(F, 0.55f, col(kBristle));
        }

    // ---- abdomen: pear shape with mottled rows and bristles all around
    ellipse(abdomen, arx + 0.9f, ary + 0.9f, col(kBody, 0.45f));
    ellipse(abdomen, arx, ary, col(kBody));
    ellipse(abdomen + Vec2(0, 4.f), arx * 0.8f, ary * 0.45f, col(kBody, 1.05f));
    for (int row = 0; row < 4; ++row)
    {
        const float y = abdomen.y + 4.5f - row * 3.0f;
        const float w = arx * std::sqrt(std::max(0.f, 1.f - ((y - abdomen.y) * (y - abdomen.y)) / (ary * ary)));
        for (int s = -1; s <= 1; s += 2)
            for (float f : {0.35f, 0.7f})
                d->drawDot(Vec2(abdomen.x + s * w * f, y), 0.9f - row * 0.1f, col(kSpots));
        seg(Vec2(abdomen.x - w * 0.15f, y + 0.6f), Vec2(abdomen.x + w * 0.15f, y + 0.6f), 1.4f, col(kSpots));
    }
    for (int k = 0; k < 18; ++k)
    {
        const float an = k * 2.f * kPi / 18.f + 0.1f;
        const Vec2 r(std::cos(an) * arx, std::sin(an) * ary);
        seg(abdomen + r * 0.95f, abdomen + r * 1.15f, 1.2f, col(kBristle));
    }
    ellipse(abdomen + Vec2(-2.2f, 2.8f), 2.4f, 1.6f, raw(1, 1, 1, 0.18f));

    // ---- thorax (neck) and head, the head can turn
    ellipse(thorax, 4.0f, 3.0f, col(kHead, 0.5f));
    ellipse(thorax, 3.4f, 2.5f, col(kHead));
    const Vec2 head    = thorax + dirOf(kPi * 0.5f + a.headTurn) * 3.2f;
    const Vec2 fwd     = dirOf(kPi * 0.5f + a.headTurn);
    const Vec2 rightV  = Vec2(fwd.y, -fwd.x);
    ellipse(head, 3.8f, 2.8f, col(kHead, 0.5f));
    ellipse(head, 3.3f, 2.4f, col(kHead));
    for (int s = -1; s <= 1; s += 2)
        d->drawDot(head + rightV * (2.2f * s) + fwd * 0.6f, 0.6f, raw(kEye.r, kEye.g, kEye.b, 1));

    // ---- sickle jaws: curve out, then hook back in; teeth on the inner edge
    for (int s = -1; s <= 1; s += 2)
    {
        const Vec2 base = head + rightV * (1.6f * s) + fwd * 1.8f;
        const float open = a.jaw;
        Vec2 pts[5];
        for (int k = 0; k < 5; ++k)
        {
            const float u   = k / 4.f;
            const float out = (2.2f + 2.6f * open) * std::sin(u * kPi * 0.8f) - (1.8f - 2.2f * open) * u * u;
            pts[k]          = base + fwd * (u * 7.0f) + rightV * (out * s);
        }
        for (int k = 0; k < 4; ++k)
            seg(pts[k], pts[k + 1], k < 3 ? 3.4f - k * 0.4f : 2.0f, col(k < 3 ? kJaw : kJawTip));
        for (int k = 1; k <= 3; ++k)  // teeth pointing inwards
            seg(pts[k], pts[k] - rightV * (1.2f * s) + fwd * 0.3f, 1.4f, col(kJawTip));
    }
}
}  // namespace antlionshape
