// Lost Labyrinth: Portals - Axmol port
// Animated spider monster as DrawNode, see SpiderShape.h.
// Everything is computed per frame from the pose time, so the animation runs at display rate even while
// the game thread waits for input.
#include "SpiderShape.h"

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
    Color body, thorax, pattern, leg, legBand, eye;
    float scale;   // body size
    float legLen;  // leg length factor
    float legW;    // drawSegment thickness of the legs (drawn width = thickness * 0.5)
    bool hairy;
};

// clang-format off
constexpr Style kStyles[spidershape::VARIANT_COUNT] = {
    // giant spider: amber body with pale chevrons
    {Color(0.70f, 0.42f, 0.10f, 1), Color(0.55f, 0.32f, 0.09f, 1), Color(0.98f, 0.80f, 0.38f, 1),
     Color(0.30f, 0.19f, 0.07f, 1), Color(0.55f, 0.36f, 0.12f, 1), Color(1.0f, 0.25f, 0.15f, 1), 1.00f, 1.00f, 3.0f, false},
    // spider queen: black, golden bands, bigger
    {Color(0.13f, 0.11f, 0.13f, 1), Color(0.18f, 0.15f, 0.18f, 1), Color(0.90f, 0.68f, 0.10f, 1),
     Color(0.12f, 0.10f, 0.12f, 1), Color(0.90f, 0.68f, 0.10f, 1), Color(1.0f, 0.10f, 0.35f, 1), 1.22f, 1.05f, 3.8f, false},
    // tarantula: brown, hairy, orange striped legs
    {Color(0.42f, 0.19f, 0.07f, 1), Color(0.50f, 0.24f, 0.08f, 1), Color(0.92f, 0.48f, 0.12f, 1),
     Color(0.35f, 0.15f, 0.05f, 1), Color(0.92f, 0.48f, 0.12f, 1), Color(0.95f, 0.85f, 0.30f, 1), 1.05f, 0.90f, 4.2f, true},
    // black widow: glossy black, red hourglass, long thin legs
    {Color(0.10f, 0.10f, 0.12f, 1), Color(0.14f, 0.14f, 0.16f, 1), Color(0.88f, 0.08f, 0.08f, 1),
     Color(0.09f, 0.09f, 0.11f, 1), Color(0.22f, 0.22f, 0.25f, 1), Color(0.95f, 0.10f, 0.10f, 1), 0.92f, 1.30f, 2.2f, false},
};
// clang-format on

float clamp01(float x)
{
    return std::clamp(x, 0.f, 1.f);
}
float ease(float x)  // smoothstep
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

// everything that changes over time, derived from pose + time
struct Anim
{
    float gaitPhase = 0, gaitAmp = 0;  // leg swing
    float breathe   = 0;               // abdomen scale offset
    float lunge     = 0;               // body forward offset (+y)
    float raise     = 0;               // front legs raised 0..1
    float fang      = 0;               // fangs open 0..1
    float palp      = 0;               // palp wiggle
    float curl      = 0;               // legs curled (dead) 0..1
    float shakeX    = 0;               // hit jolt
    float flash     = 0;               // white/red hit flash 0..1
    float dark      = 1;               // colour multiplier
    float splat     = 0;               // ichor puddle 0..1
    float eyeGlow   = 1;
    float alpha     = 1;
};

void idleAnim(Anim& a, float t)
{
    a.gaitPhase = t * 2.f * kPi / 2.4f;
    a.gaitAmp   = 0.06f;
    a.breathe   = 0.035f * std::sin(t * 2.f * kPi / 1.8f);
    a.palp      = std::sin(t * 2.f * kPi / 0.9f) * (std::sin(t * 2.f * kPi / 3.6f) > 0.4f ? 1.f : 0.25f);
    // every few seconds a short leg twitch
    const float c = std::fmod(t, 3.6f);
    if (c < 0.25f)
        a.gaitAmp += 0.12f * std::sin(c / 0.25f * kPi);
}

Anim animate(pb::CreaturePose pose, float t, float alpha)
{
    Anim a;
    a.alpha = alpha;
    switch (pose)
    {
    case pb::CREATURE_RUN:
        a.gaitPhase = t * 2.f * kPi / spidershape::kLoopRun;
        a.gaitAmp   = 0.32f;
        a.breathe   = 0.05f * std::sin(2.f * a.gaitPhase);
        a.lunge     = 0.5f * std::sin(2.f * a.gaitPhase);
        a.palp      = std::sin(a.gaitPhase);
        break;
    case pb::CREATURE_FIGHT:
    {
        const float u = t / spidershape::kPoseFight;
        if (u >= 1.f)
        {
            idleAnim(a, t - spidershape::kPoseFight);
            break;
        }
        // 0..0.3 rear up and pull back, 0.3..0.42 lunge + bite, 0.42..0.55 hold, then settle
        a.raise = u < 0.3f ? ease(u / 0.3f) : (u < 0.55f ? 1.f : 1.f - ease((u - 0.55f) / 0.45f));
        if (u < 0.3f)
            a.lunge = -1.5f * ease(u / 0.3f);
        else if (u < 0.42f)
            a.lunge = -1.5f + 5.f * ease((u - 0.3f) / 0.12f);
        else if (u < 0.55f)
            a.lunge = 3.5f;
        else
            a.lunge = 3.5f * (1.f - ease((u - 0.55f) / 0.45f));
        a.fang      = u < 0.3f ? ease(u / 0.3f) : (u < 0.42f ? 1.f - ease((u - 0.3f) / 0.12f) : 0.f);
        a.eyeGlow   = 1.f + 0.9f * a.raise;
        a.gaitPhase = t * 2.f * kPi / 0.18f;  // hind legs scrabble
        a.gaitAmp   = 0.10f;
        a.palp      = std::sin(t * 40.f) * a.raise;
        a.breathe   = 0.06f * a.raise;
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
        a.gaitPhase = t * 2.f * kPi / 0.11f;  // death throes
        a.gaitAmp   = 0.28f * (1.f - a.curl);
        a.breathe   = -0.08f * a.curl;  // abdomen shrivels a bit
        a.eyeGlow   = 1.f - 0.8f * a.curl;
        if (t > 1.6f)
            a.alpha *= 1.f - clamp01((t - 1.6f) / (spidershape::kPoseDead - 1.6f));
        break;
    }
    default:
        idleAnim(a, t);
        break;
    }
    return a;
}

class Painter
{
public:
    Painter(DrawNode* d, const Anim& a) : _d(d), _a(a) {}

    Color col(const Color& c, float k = 1.f) const
    {
        float r = c.r * _a.dark * k, g = c.g * _a.dark * k, b = c.b * _a.dark * k;
        if (_a.flash > 0)  // hit flash towards light red
        {
            r += (1.f - r) * _a.flash;
            g += (0.55f - g) * _a.flash;
            b += (0.50f - b) * _a.flash;
        }
        return Color(std::min(r, 1.f), std::min(g, 1.f), std::min(b, 1.f), c.a * _a.alpha);
    }
    Color raw(float r, float g, float b, float a) const { return Color(r, g, b, a * _a.alpha); }

    void ellipse(const Vec2& c, float rx, float ry, const Color& color) const
    {
        _d->drawSolidCircle(c, 1.f, 0.f, 24, rx, ry, color);
    }
    void seg(const Vec2& a, const Vec2& b, float thickness, const Color& color) const
    {
        _d->drawSegment(a, b, thickness == 1.f ? 1.01f : thickness, color);
    }
    void dot(const Vec2& p, float r, const Color& color) const { _d->drawDot(p, r, color); }

private:
    DrawNode* _d;
    const Anim& _a;
};
}  // namespace

namespace spidershape
{
void draw(DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha)
{
    if (!d)
        return;
    d->clear();
    const Style& s = kStyles[std::clamp(variant, 0, static_cast<int>(VARIANT_COUNT) - 1)];
    const Anim a   = animate(pose, std::max(t, 0.f), std::clamp(alpha, 0.f, 1.f));
    if (a.alpha <= 0.01f)
        return;
    const Painter p(d, a);
    const float sc = s.scale;
    const Vec2 C(kSize * 0.5f + a.shakeX, kSize * 0.5f);

    const Vec2 thorax  = C + Vec2(0, 3.5f * sc + a.lunge);
    const Vec2 abdomen = C + Vec2(0, -4.8f * sc + a.lunge * 0.6f);
    const float arx = 5.3f * sc * (1.f + a.breathe), ary = 6.9f * sc * (1.f + a.breathe * 0.6f);

    // ---- shadow and (dead) ichor puddle
    p.ellipse(C + Vec2(1.2f, -1.5f), 9.5f * sc, 11.5f * sc, p.raw(0, 0, 0, 0.30f * (1.f - a.curl * 0.5f)));
    if (a.splat > 0)
    {
        const Color ichor = p.raw(0.30f, 0.42f, 0.08f, 0.70f);
        p.ellipse(C + Vec2(0, -1.f), 9.f * sc * a.splat, 7.f * sc * a.splat, ichor);
        p.dot(C + Vec2(8.f, 5.f) * sc * a.splat, 1.4f * a.splat, ichor);
        p.dot(C + Vec2(-9.f, -3.f) * sc * a.splat, 1.1f * a.splat, ichor);
        p.dot(C + Vec2(4.f, -10.f) * sc * a.splat, 1.2f * a.splat, ichor);
    }

    // ---- legs (below the body)
    static constexpr std::array kBase{1.05f, 0.42f, -0.22f, -0.85f};  // right side, radians from +x
    const float L1 = 6.8f * s.legLen * sc, L2 = 8.4f * s.legLen * sc;
    const Color legC = p.col(s.leg), bandC = p.col(s.legBand), legDark = p.col(s.leg, 0.6f);
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < std::ssize(kBase); ++i)
        {
            const int group  = (i + (side > 0 ? 1 : 0)) % 2;  // alternating tetrapod gait
            const float ph   = a.gaitPhase + group * kPi + i * 0.15f;
            float ang        = kBase[i] + a.gaitAmp * std::sin(ph);
            float reach      = 1.f;
            if (i == 0)
            {
                ang += 0.55f * a.raise;
                reach += 0.25f * a.raise;
            }
            else if (i == 1)
                ang += 0.25f * a.raise;
            // swing phase: the foot is lifted, so the leg looks a little shorter from above
            const float lift = a.gaitAmp > 0.15f ? 0.12f * std::max(0.f, std::cos(ph)) : 0.f;

            const Vec2 hip(2.6f * sc, (1.7f - i * 1.15f) * sc);
            Vec2 knee = Vec2(hip) + dirOf(ang) * L1 * reach;
            Vec2 foot = knee + dirOf(ang + (i < 2 ? 0.65f : -0.65f)) * L2 * reach * (1.f - lift);
            if (a.curl > 0)  // dead: legs fold in over the body
            {
                const Vec2 kc = hip + dirOf(ang * 0.4f + 0.5f) * 3.0f * sc;
                const Vec2 fc = hip + Vec2(0.8f, 0.6f + 0.3f * i) * sc;
                knee          = lerp(knee, kc, a.curl);
                foot          = lerp(foot, fc, a.curl);
            }
            auto toWorld = [&](const Vec2& v) { return thorax + Vec2(v.x * side, v.y); };
            const Vec2 H = toWorld(hip), K = toWorld(knee), F = toWorld(foot);
            p.seg(H, K, s.legW * 1.2f, legC);
            p.seg(K, F, s.legW, legC);
            p.dot(K, s.legW * 0.28f, bandC);  // knee joint
            if (s.legBand.r != s.leg.r)
                p.seg(lerp(K, F, 0.45f), lerp(K, F, 0.6f), s.legW, bandC);  // band on the tibia
            if (s.hairy)
            {
                const Vec2 n = (K - H).getPerp().getNormalized() * 1.2f;
                for (float k : {0.3f, 0.65f})
                {
                    const Vec2 m = lerp(H, K, k);
                    p.seg(m - n, m + n, 1.2f, legDark);
                }
                const Vec2 n2 = (F - K).getPerp().getNormalized() * 1.0f;
                const Vec2 m2 = lerp(K, F, 0.3f);
                p.seg(m2 - n2, m2 + n2, 1.2f, legDark);
            }
        }

    // ---- abdomen
    p.ellipse(abdomen, arx + 0.9f, ary + 0.9f, p.col(s.body, 0.45f));
    p.ellipse(abdomen, arx, ary, p.col(s.body));
    switch (variant)
    {
    case VARIANT_GIANT:  // pale chevrons
        for (int k = 0; k < 3; ++k)
        {
            const float y = abdomen.y + (2.5f - k * 3.0f) * sc, w = (3.4f - k * 0.7f) * sc;
            p.seg(Vec2(abdomen.x - w, y - 1.2f * sc), Vec2(abdomen.x, y), 2.2f, p.col(s.pattern));
            p.seg(Vec2(abdomen.x + w, y - 1.2f * sc), Vec2(abdomen.x, y), 2.2f, p.col(s.pattern));
        }
        break;
    case VARIANT_QUEEN:  // golden bands
        for (int k = 0; k < 4; ++k)
        {
            const float dy = (3.6f - k * 2.6f) * sc;
            const float w  = arx * std::sqrt(std::max(0.f, 1.f - (dy * dy) / (ary * ary))) * 0.85f;
            p.seg(Vec2(abdomen.x - w, abdomen.y + dy), Vec2(abdomen.x + w, abdomen.y + dy), 2.0f, p.col(s.pattern));
        }
        break;
    case VARIANT_TARANTULA:  // dark centre stripe + fuzzy rim
        p.seg(abdomen + Vec2(0, 4.f * sc), abdomen + Vec2(0, -5.f * sc), 3.0f, p.col(s.body, 0.55f));
        for (int k = 0; k < 10; ++k)
        {
            const float an = k * 2.f * kPi / 10.f;
            const Vec2 r(std::cos(an) * arx, std::sin(an) * ary);
            p.seg(abdomen + r * 0.9f, abdomen + r * 1.12f, 1.2f, p.col(s.pattern, 0.8f));
        }
        break;
    case VARIANT_WIDOW:  // red hourglass
    {
        const Color red = p.col(s.pattern);
        const Vec2 m    = abdomen + Vec2(0, -0.5f * sc);
        p.ellipse(m + Vec2(0, 1.4f * sc), 1.6f * sc, 1.4f * sc, red);
        p.ellipse(m + Vec2(0, -1.6f * sc), 1.9f * sc, 1.6f * sc, red);
        p.seg(m + Vec2(0, 1.4f * sc), m + Vec2(0, -1.6f * sc), 1.6f, red);
        break;
    }
    default:
        break;
    }
    p.ellipse(abdomen + Vec2(-2.f, 2.6f) * sc, 2.2f * sc, 1.5f * sc, p.raw(1, 1, 1, 0.22f));  // gloss

    // ---- cephalothorax
    const float trx = 4.3f * sc, try_ = 4.1f * sc;
    p.ellipse(thorax, trx + 0.8f, try_ + 0.8f, p.col(s.thorax, 0.45f));
    p.ellipse(thorax, trx, try_, p.col(s.thorax));
    p.seg(thorax + Vec2(0, 2.f * sc), thorax + Vec2(0, -2.f * sc), 1.4f, p.col(s.thorax, 0.6f));  // fovea
    if (variant == VARIANT_QUEEN)  // tiny golden crown
        for (int k = -1; k <= 1; ++k)
            p.seg(thorax + Vec2(k * 1.3f, 0.6f) * sc, thorax + Vec2(k * 1.6f, 2.0f - std::abs(k) * 0.5f) * sc, 1.6f,
                  p.col(s.pattern));
    p.ellipse(thorax + Vec2(-1.4f, 1.6f) * sc, 1.4f * sc, 0.9f * sc, p.raw(1, 1, 1, 0.18f));

    // ---- pedipalps
    for (int side = -1; side <= 1; side += 2)
    {
        const Vec2 b = thorax + Vec2(side * 2.1f, 3.0f) * sc;
        const float w = 0.25f * a.palp * side;
        const Vec2 e = b + dirOf(kPi * 0.5f - side * (0.45f + 0.5f * a.raise) + w) * 3.2f * sc;
        p.seg(b, e, s.legW * 0.9f, legC);
        p.dot(e, s.legW * 0.3f, bandC);
    }

    // ---- chelicerae and fangs
    for (int side = -1; side <= 1; side += 2)
    {
        const Vec2 b = thorax + Vec2(side * 1.1f, 3.8f) * sc;
        p.ellipse(b, 1.1f * sc, 1.4f * sc, p.col(s.thorax, 0.7f));
        const Vec2 tip = b + Vec2(side * (0.2f + 1.7f * a.fang), 1.6f - 0.2f * a.fang) * sc;
        p.seg(b + Vec2(0, 0.8f * sc), tip, 1.6f, p.col(Color(0.55f, 0.45f, 0.35f, 1.f)));
    }

    // ---- eyes
    const float g  = a.eyeGlow;
    const Color ec = Color(std::min(1.f, s.eye.r * g), std::min(1.f, s.eye.g * g), std::min(1.f, s.eye.b * g), a.alpha);
    for (int side = -1; side <= 1; side += 2)
    {
        p.dot(thorax + Vec2(side * 0.8f, 2.7f) * sc, 0.65f * sc, ec);
        p.dot(thorax + Vec2(side * 2.0f, 2.2f) * sc, 0.5f * sc, ec);
        p.dot(thorax + Vec2(side * 0.75f, 2.95f) * sc, 0.22f * sc, p.raw(1, 1, 1, 0.8f));
    }
}

DrawNode* create()
{
    auto* d = DrawNode::create();
    if (!d)
        return nullptr;
    d->setContentSize(Vec2(kSize, kSize));
    d->setAnchorPoint(Vec2(0.5f, 0.5f));
    return d;
}
}  // namespace spidershape
