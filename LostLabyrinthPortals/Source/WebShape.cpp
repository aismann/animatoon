// Lost Labyrinth: Portals - Axmol port
// Spider web as DrawNode, see WebShape.h.
// The whole web is rebuilt from the seed every frame (a few hundred segments), then bent by a light breeze;
// nothing is cached, so the node can be reused for any web (MainScene pools them).
#include "WebShape.h"

#include <algorithm>
#include <cmath>
#include <bit>
#include <numbers>
#include <unordered_map>
#include <vector>

using namespace ax;

namespace
{
constexpr float kPi = std::numbers::pi_v<float>;

// small deterministic generator (xorshift32), the same seed always builds the same web
struct Rng
{
    uint32_t s;
    explicit constexpr Rng(uint32_t seed) : s(seed * 2654435761u + 0x9e3779b9u)
    {
        if (s == 0)
            s = 0x1234567u;
        for (int i = 0; i < 4; ++i)
            next();
    }
    constexpr uint32_t next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    constexpr float f() { return (next() >> 8) * (1.f / 16777216.f); }  // 0..1
    constexpr float range(float a, float b) { return a + (b - a) * f(); }
    constexpr int i(int n) { return n > 0 ? static_cast<int>(next() % static_cast<uint32_t>(n)) : 0; }
    constexpr bool chance(float p) { return f() < p; }
};

struct Seg
{
    Vec2 a, b;
    float thick;
    int col;  // 0 capture thread, 1 spoke / frame, 2 anchor
};

Vec2 lerp(const Vec2& a, const Vec2& b, float k)
{
    return a + (b - a) * k;
}
Vec2 dirOf(float a)
{
    return Vec2(std::cos(a), std::sin(a));
}

// distance from p along dir to the box [m, W-m] x [m, H-m]
float rayToBox(const Vec2& p, const Vec2& dir, float W, float H, float m)
{
    float t = 1e9f;
    if (dir.x > 1e-4f)
        t = std::min(t, (W - m - p.x) / dir.x);
    else if (dir.x < -1e-4f)
        t = std::min(t, (m - p.x) / dir.x);
    if (dir.y > 1e-4f)
        t = std::min(t, (H - m - p.y) / dir.y);
    else if (dir.y < -1e-4f)
        t = std::min(t, (m - p.y) / dir.y);
    return std::max(0.f, t);
}

struct Builder
{
    std::vector<Seg> segs;
    std::vector<Vec2> dew;      // dew drop positions
    std::vector<float> dewPhase;
    struct Hang
    {
        Vec2 at;
        float len, phase;
    };
    std::vector<Hang> hangs;    // broken threads hanging down (tattered)
    bool cocoon = false;
    Vec2 cocoonAt, cocoonTop;

    void seg(const Vec2& a, const Vec2& b, float th, int col) { segs.push_back({a, b, th, col}); }
    // slightly sagging thread (midpoint pulled towards `toward`)
    void sag(const Vec2& a, const Vec2& b, const Vec2& toward, float k, float th, int col)
    {
        Vec2 m = lerp(a, b, 0.5f);
        m      = lerp(m, toward, k);
        seg(a, m, th, col);
        seg(m, b, th, col);
    }
};

constexpr float kSpokeW  = 1.15f;
constexpr float kFrameW  = 1.3f;
constexpr float kAnchorW = 1.45f;
constexpr float kSpiralW = 0.85f;

// ---------------------------------------------------------------- orb web (also the base of the tattered one)
void buildOrb(Builder& b, Rng& r, float W, float H, const Vec2& hub, bool tattered)
{
    const float m  = 1.5f;
    const float sz = std::min(W, H);
    int n          = std::clamp(static_cast<int>(7 + (W + H) / 32.f * 1.5f) + r.i(4), 9, 22);
    const float a0 = r.range(0.f, 2.f * kPi);
    std::vector<Vec2> end(n), edge(n);
    std::vector<float> brokenAt(n, 1.f);
    for (int i = 0; i < n; ++i)
    {
        float a       = a0 + (i + r.range(-0.25f, 0.25f)) * 2.f * kPi / n;
        Vec2 d        = dirOf(a);
        float L       = rayToBox(hub, d, W, H, m);
        edge[i]       = hub + d * L;
        end[i]        = hub + d * (L * r.range(0.80f, 0.96f));
        if (tattered && r.chance(0.22f))
            brokenAt[i] = r.range(0.35f, 0.75f);
    }
    // frame threads between the spoke ends, anchor threads out to the tile edges (tree, wall, stone ...)
    for (int i = 0; i < n; ++i)
    {
        int j = (i + 1) % n;
        if (tattered && r.chance(0.25f))
            continue;
        b.seg(end[i], end[j], kFrameW, 1);
    }
    int anchors = 3 + r.i(3);
    for (int k = 0; k < anchors; ++k)
    {
        int i = (k * n) / anchors + r.i(2);
        i %= n;
        if (tattered && r.chance(0.3f))
            continue;
        b.seg(end[i], edge[i], kAnchorW, 2);
        if (r.chance(0.5f))  // forked anchor
        {
            int j       = (i + 1) % n;
            Vec2 split  = lerp(end[i], edge[i], 0.5f);
            Vec2 target = lerp(edge[i], edge[j], 0.35f);
            b.seg(split, target, kSpokeW, 2);
        }
    }
    // spokes
    for (int i = 0; i < n; ++i)
    {
        if (brokenAt[i] < 1.f)
        {
            Vec2 tip = lerp(hub, end[i], brokenAt[i]);
            b.seg(hub, tip, kSpokeW, 1);
            b.hangs.push_back({tip, r.range(4.f, 10.f), r.range(0.f, 6.f)});
            Vec2 stub = lerp(end[i], hub, r.range(0.05f, 0.2f));  // the outer rest still hangs on the frame
            b.seg(end[i], stub, kSpokeW, 1);
            b.hangs.push_back({stub, r.range(3.f, 7.f), r.range(0.f, 6.f)});
        }
        else
            b.seg(hub, end[i], kSpokeW, 1);
    }
    // hub: a dense little spiral
    {
        const int steps = n * 2;
        Vec2 prev;
        for (int k = 0; k <= steps; ++k)
        {
            int i   = k % n;
            float f = 0.04f + 0.10f * k / steps;
            Vec2 p  = lerp(hub, end[i], f);
            if (k > 0)
                b.seg(prev, p, kSpiralW, 0);
            prev = p;
        }
    }
    // capture spiral from the free zone outwards
    const float fs = 0.22f, fe = 0.93f;
    float avgLen   = 0;
    for (int i = 0; i < n; ++i)
        avgLen += end[i].distance(hub);
    avgLen /= n;
    const float spacing = r.range(2.9f, 3.8f) + sz / 160.f;
    const int turns     = std::max(2, static_cast<int>((fe - fs) * avgLen / spacing));
    const int steps     = turns * n;
    const float sagK    = r.range(0.03f, 0.07f);
    bool gap            = false;
    Vec2 prev;
    for (int k = 0; k <= steps; ++k)
    {
        int i   = k % n;
        float f = fs + (fe - fs) * k / steps;
        Vec2 p  = lerp(hub, end[i], f);
        if (k > 0)
        {
            if (tattered)  // holes come in runs
                gap = gap ? !r.chance(0.35f) : r.chance(0.12f);
            int pi        = (k - 1) % n;
            bool onBroken = f > brokenAt[i] || f > brokenAt[pi];
            if (!gap && !onBroken)
                b.sag(prev, p, hub, sagK, kSpiralW, 0);
            else if (tattered && !onBroken && r.chance(0.15f))
                b.hangs.push_back({prev, r.range(2.f, 5.f), r.range(0.f, 6.f)});
        }
        prev = p;
    }
    // dew drops on the spiral, maybe a wrapped prey
    int drops = 3 + static_cast<int>(W * H / (32.f * 32.f)) * 2 + r.i(3);
    for (int k = 0; k < drops; ++k)
    {
        int i   = r.i(n);
        float f = r.range(fs, std::min(fe, brokenAt[i]));
        b.dew.push_back(lerp(hub, end[i], f));
        b.dewPhase.push_back(r.range(0.f, 2.f * kPi));
    }
    if (r.chance(tattered ? 0.5f : 0.3f))
    {
        int i       = r.i(n);
        float f     = r.range(0.35f, 0.7f) * std::min(1.f, brokenAt[i] + 0.1f);
        b.cocoon    = true;
        b.cocoonTop = lerp(hub, end[i], f);
        b.cocoonAt  = b.cocoonTop + Vec2(0, -3.5f);
    }
}

// ---------------------------------------------------------------- web in a corner
void buildCorner(Builder& b, Rng& r, float W, float H, const Vec2& hub)
{
    const float m = 1.5f;
    // quarter with the most room (ties: from the seed); 0 up right, 1 up left, 2 down left, 3 down right (y up)
    const float room[4] = {(W - hub.x) * (H - hub.y), hub.x * (H - hub.y), hub.x * hub.y, (W - hub.x) * hub.y};
    float most          = 0;
    for (float q : room)
        most = std::max(most, q);
    int c = r.i(4);
    for (int k = 0; k < 4 && room[c] < most * 0.99f; ++k)
        c = (c + 1) % 4;
    const float base = c * 0.5f * kPi;  // fan from base to base + 90 degrees
    int n            = std::clamp(static_cast<int>(4 + (W + H) / 32.f) + r.i(3), 5, 14);
    std::vector<Vec2> end(n), edge(n);
    for (int i = 0; i < n; ++i)
    {
        float k = (i + (i > 0 && i < n - 1 ? r.range(-0.3f, 0.3f) : 0.f)) / (n - 1);
        float a = base + 0.05f + k * (0.5f * kPi - 0.10f);
        Vec2 d  = dirOf(a);
        float L = rayToBox(hub, d, W, H, m);
        edge[i] = hub + d * L;
        end[i]  = hub + d * (L * r.range(0.82f, 0.97f));
    }
    for (int i = 0; i + 1 < n; ++i)
        b.seg(end[i], end[i + 1], kFrameW, 1);
    for (int i = 0; i < n; ++i)
    {
        b.seg(hub, end[i], kSpokeW, 1);
        if (i == 0 || i == n - 1 || r.chance(0.3f))
            b.seg(end[i], edge[i], kAnchorW, 2);
    }
    float avgLen = 0;
    for (int i = 0; i < n; ++i)
        avgLen += end[i].distance(hub);
    avgLen /= n;
    const float fs = 0.10f, fe = 0.95f;
    const float spacing = r.range(2.8f, 3.6f);
    const int rows      = std::max(2, static_cast<int>((fe - fs) * avgLen / spacing));
    const float sagK    = r.range(0.015f, 0.035f);
    for (int k = 0; k <= rows; ++k)
    {
        float f = fs + (fe - fs) * k / rows;
        for (int i = 0; i + 1 < n; ++i)
        {
            float f0 = f, f1 = f;  // arcs: the same fraction on both spokes
            b.sag(lerp(hub, end[i], f0), lerp(hub, end[i + 1], f1), hub, sagK, kSpiralW, 0);
        }
    }
    int drops = 2 + static_cast<int>(W * H / (32.f * 32.f)) + r.i(3);
    for (int k = 0; k < drops; ++k)
    {
        int i = r.i(n);
        b.dew.push_back(lerp(hub, end[i], r.range(fs, fe)));
        b.dewPhase.push_back(r.range(0.f, 2.f * kPi));
    }
    if (r.chance(0.25f))
    {
        int i       = 1 + r.i(std::max(1, n - 2));
        b.cocoon    = true;
        b.cocoonTop = lerp(hub, end[i], r.range(0.4f, 0.75f));
        b.cocoonAt  = b.cocoonTop + Vec2(0, -3.5f);
    }
}
// ---------------------------------------------------------------- geometry cache
// The shape of a web only depends on (seed, style, size, hub); breeze and dew are applied per frame on top.
// Building it (random generator, spokes, spiral) every frame was the expensive part, so each shape is built once.
// Only used from the Axmol thread (MainScene), so no locking.
struct WebKey
{
    uint32_t seed;
    int style, tilesW, tilesH;
    float hubX, hubY;
    bool operator==(const WebKey&) const = default;
};

struct WebKeyHash
{
    size_t operator()(const WebKey& k) const noexcept
    {
        size_t h = k.seed;
        for (uint32_t v : {static_cast<uint32_t>(k.style), static_cast<uint32_t>(k.tilesW),
                           static_cast<uint32_t>(k.tilesH), std::bit_cast<uint32_t>(k.hubX),
                           std::bit_cast<uint32_t>(k.hubY)})
            h = h * 0x9E3779B97F4A7C15ull + v;
        return h;
    }
};

const Builder& cachedWeb(const WebKey& k, float W, float H, const Vec2& hub)
{
    static std::unordered_map<WebKey, Builder, WebKeyHash> cache;
    if (auto it = cache.find(k); it != cache.end())
        return it->second;
    if (cache.size() >= 128)  // editor tweaks create many variants; a map has far fewer webs
        cache.clear();
    Builder& b = cache[k];
    Rng r(k.seed);
    if (k.style == webshape::STYLE_CORNER)
        buildCorner(b, r, W, H, hub);
    else
        buildOrb(b, r, W, H, hub, k.style == webshape::STYLE_TATTERED);
    return b;
}
}  // namespace

namespace webshape
{
int resolveStyle(int style, uint32_t seed)
{
    if (style >= 0 && style < STYLE_COUNT)
        return style;
    // random: orb or tattered web (both round around the centre); the corner fan only on request
    uint32_t h = seed * 2246822519u + 374761393u;
    h ^= h >> 15;
    return h % 10 < 7 ? STYLE_ORB : STYLE_TATTERED;
}

float thicknessScale(int thickness)
{
    constexpr float kScale[3] = {1.f, 1.8f, 2.7f};
    return kScale[std::clamp(thickness, 0, 2)];
}

void draw(DrawNode* d, uint32_t seed, int style, int tilesW, int tilesH, float t, float alpha, float hubDx, float hubDy,
          int thickness)
{
    d->clear();
    if (alpha <= 0.01f)
        return;
    tilesW        = std::clamp(tilesW, 1, 16);
    tilesH        = std::clamp(tilesH, 1, 16);
    const float W = tilesW * kTile, H = tilesH * kTile;
    style         = resolveStyle(style, seed);

    // spun from the centre of the box = centre of the selected field, moved by the hub offset (map y goes down)
    const Vec2 hub(std::clamp(W * 0.5f + hubDx, 3.f, W - 3.f), std::clamp(H * 0.5f - hubDy, 3.f, H - 3.f));

    const Builder& b = cachedWeb({seed, style, tilesW, tilesH, hub.x, hub.y}, W, H, hub);

    // breeze: the middle of the web moves, the anchors at the edges stay put
    const float sz    = std::min(W, H);
    const float amp   = 0.7f + 0.25f * std::min(tilesW, tilesH);
    const float ph    = (seed % 1000) * 0.0137f;
    const float w0    = 2.f * std::numbers::pi_v<float> / kLoop;  // every motion is a whole multiple of w0
    const float gust  = 0.75f + 0.25f * std::sin(t * w0 + ph);
    auto warp         = [&](const Vec2& p) {
        float e    = std::min(std::min(p.x, W - p.x), std::min(p.y, H - p.y));
        float flex = std::clamp(e / (0.5f * sz), 0.f, 1.f);
        flex       = flex * (2.f - flex);
        return Vec2(p.x + amp * gust * flex * std::sin(t * 3.f * w0 + ph + p.y * 0.045f),
                    p.y + 0.5f * amp * gust * flex * std::sin(t * 3.f * w0 + ph * 1.7f + p.x * 0.05f));
    };

    const bool old = style == STYLE_TATTERED;
    const Color thread = old ? Color(0.80f, 0.79f, 0.74f, 0.45f * alpha) : Color(0.91f, 0.94f, 0.98f, 0.48f * alpha);
    const Color spoke  = old ? Color(0.82f, 0.81f, 0.76f, 0.58f * alpha) : Color(0.94f, 0.96f, 1.00f, 0.62f * alpha);
    const Color anchor = old ? Color(0.84f, 0.83f, 0.78f, 0.66f * alpha) : Color(0.96f, 0.97f, 1.00f, 0.70f * alpha);
    const float k    = thicknessScale(thickness);  // thread width of the thickness level
    const float big  = 1.f + 0.2f * std::clamp(thickness, 0, 2);  // prey and dew grow a little with it
    for (const auto& s : b.segs)
        d->drawSegment(warp(s.a), warp(s.b), s.thick * k, s.col == 0 ? thread : s.col == 1 ? spoke : anchor);

    // broken threads hanging down, swinging
    for (const auto& h : b.hangs)
    {
        Vec2 top = warp(h.at);
        float sw = std::sin(t * 4.f * w0 + h.phase) * 0.35f;
        Vec2 mid = top + Vec2(sw * h.len * 0.3f, -h.len * 0.5f);
        Vec2 bot = top + Vec2(sw * h.len, -h.len);
        d->drawSegment(top, mid, kSpiralW * k, thread);
        d->drawSegment(mid, bot, kSpiralW * k, thread);
    }
    // wrapped prey
    if (b.cocoon)
    {
        Vec2 top = warp(b.cocoonTop);
        Vec2 at  = warp(b.cocoonAt) + Vec2(std::sin(t * 3.f * w0 + ph) * 0.5f, 0);
        d->drawSegment(top, at, kSpiralW * k, spoke);
        const Color silk(0.93f, 0.92f, 0.86f, 0.88f * alpha), shade(0.70f, 0.68f, 0.62f, 0.85f * alpha);
        d->drawDot(at + Vec2(0, -0.6f) * big, 2.3f * big, shade);
        d->drawDot(at + Vec2(0, -2.6f) * big, 1.8f * big, shade);
        d->drawDot(at, 2.0f * big, silk);
        d->drawDot(at + Vec2(0, -2.0f) * big, 1.6f * big, silk);
        d->drawSegment(at + Vec2(-1.6f, -0.8f) * big, at + Vec2(1.6f, -0.2f) * big, 0.8f * big, shade);
        d->drawSegment(at + Vec2(-1.4f, -2.4f) * big, at + Vec2(1.4f, -1.8f) * big, 0.8f * big, shade);
    }
    // dew drops: dim most of the time, now and then one glints
    for (size_t i = 0; i < b.dew.size(); ++i)
    {
        float g = std::max(0.f, std::sin(t * 2.f * w0 + b.dewPhase[i] * 3.f));
        g       = std::pow(g, 14.f);
        Vec2 p  = warp(b.dew[i]);
        d->drawDot(p, (0.65f + 0.35f * g) * big, Color(0.85f, 0.92f, 1.f, (0.40f + 0.25f * g) * alpha));
        if (g > 0.05f)
        {
            d->drawDot(p, (0.9f + 1.4f * g) * big, Color(1.f, 1.f, 1.f, 0.55f * g * alpha));
            float l = 2.5f * g;
            d->drawSegment(p + Vec2(-l, 0), p + Vec2(l, 0), 0.6f, Color(1.f, 1.f, 1.f, 0.5f * g * alpha));
            d->drawSegment(p + Vec2(0, -l), p + Vec2(0, l), 0.6f, Color(1.f, 1.f, 1.f, 0.5f * g * alpha));
        }
    }
}

DrawNode* create()
{
    auto* d = DrawNode::create();
    if (!d)
        return nullptr;
    d->setAnchorPoint(Vec2::zero);
    d->setContentSize(Vec2(kTile, kTile));
    return d;
}
}  // namespace webshape
