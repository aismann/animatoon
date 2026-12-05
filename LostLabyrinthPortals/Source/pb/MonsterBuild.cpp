// Lost Labyrinth: Portals - image -> monster model, see MonsterBuild.h
#include "pb/MonsterBuild.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <numeric>
#include <queue>

namespace pb::mon
{
namespace
{
// ================================================================ raster helpers
struct Raster
{
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    uint8_t* px(int x, int y) { return &rgba[((size_t)y * w + x) * 4]; }
    const uint8_t* px(int x, int y) const { return &rgba[((size_t)y * w + x) * 4]; }
};

Raster orient(const Image& img, int rotate, bool flipX)
{
    Raster r;
    const bool swap = (rotate & 1) != 0;
    r.w             = swap ? img.h : img.w;
    r.h             = swap ? img.w : img.h;
    r.rgba.resize((size_t)r.w * r.h * 4);
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x)
        {
            int dx = flipX ? r.w - 1 - x : x, dy = y;
            int sx = 0, sy = 0;
            switch (rotate & 3)  // clockwise quarter turns: destination (dx,dy) <- source
            {
            case 0: sx = dx, sy = dy; break;
            case 1: sx = dy, sy = img.h - 1 - dx; break;
            case 2: sx = img.w - 1 - dx, sy = img.h - 1 - dy; break;
            default: sx = img.w - 1 - dy, sy = dx; break;
            }
            std::memcpy(r.px(x, y), &img.rgba[((size_t)sy * img.w + sx) * 4], 4);
        }
    return r;
}

// box filter down to `maxEdge` (colours averaged weighted by alpha)
Raster downscale(const Raster& s, int maxEdge)
{
    const int edge = std::max(s.w, s.h);
    if (edge <= maxEdge)
        return s;
    const float f = (float)edge / (float)maxEdge;
    Raster r;
    r.w = std::max(1, (int)std::lround(s.w / f));
    r.h = std::max(1, (int)std::lround(s.h / f));
    r.rgba.assign((size_t)r.w * r.h * 4, 0);
    for (int y = 0; y < r.h; ++y)
    {
        const int y0 = std::min(s.h - 1, (int)(y * (float)s.h / r.h));
        const int y1 = std::max(y0 + 1, std::min(s.h, (int)((y + 1) * (float)s.h / r.h)));
        for (int x = 0; x < r.w; ++x)
        {
            const int x0 = std::min(s.w - 1, (int)(x * (float)s.w / r.w));
            const int x1 = std::max(x0 + 1, std::min(s.w, (int)((x + 1) * (float)s.w / r.w)));
            double cr = 0, cg = 0, cb = 0, ca = 0;
            int n     = 0;
            for (int yy = y0; yy < y1; ++yy)
                for (int xx = x0; xx < x1; ++xx)
                {
                    const uint8_t* p = s.px(xx, yy);
                    const double a   = p[3];
                    cr += p[0] * a, cg += p[1] * a, cb += p[2] * a, ca += a;
                    ++n;
                }
            uint8_t* d = r.px(x, y);
            if (ca > 0)
            {
                d[0] = (uint8_t)std::lround(cr / ca);
                d[1] = (uint8_t)std::lround(cg / ca);
                d[2] = (uint8_t)std::lround(cb / ca);
            }
            d[3] = (uint8_t)std::lround(ca / std::max(n, 1));
        }
    }
    return r;
}

int colorDist(const uint8_t* a, const uint8_t* b)
{
    return std::max({std::abs(a[0] - b[0]), std::abs(a[1] - b[1]), std::abs(a[2] - b[2])});
}

// opaque pixels; images without (much) transparency get their corner colour keyed out from the border
std::vector<uint8_t> makeMask(const Raster& r, const TraceParams& tp)
{
    const size_t n = (size_t)r.w * r.h;
    std::vector<uint8_t> m(n);
    size_t transparent = 0;
    for (size_t i = 0; i < n; ++i)
    {
        m[i] = r.rgba[i * 4 + 3] >= tp.alphaCut ? 1 : 0;
        transparent += m[i] ? 0 : 1;
    }
    if (!tp.keyBackground || transparent > n / 50)
        return m;
    // background colour: the corner colour most corners agree on
    const uint8_t* corners[4] = {r.px(0, 0), r.px(r.w - 1, 0), r.px(0, r.h - 1), r.px(r.w - 1, r.h - 1)};
    int best = 0, bestVotes = -1;
    for (int i = 0; i < 4; ++i)
    {
        int votes = 0;
        for (int j = 0; j < 4; ++j)
            votes += colorDist(corners[i], corners[j]) <= tp.bgTolerance ? 1 : 0;
        if (votes > bestVotes)
            best = i, bestVotes = votes;
    }
    uint8_t bg[4];
    std::memcpy(bg, corners[best], 4);
    std::vector<int> stack;
    auto push = [&](int x, int y) {
        const size_t i = (size_t)y * r.w + x;
        if (m[i] && colorDist(r.px(x, y), bg) <= tp.bgTolerance)
        {
            m[i] = 0;
            stack.push_back((int)i);
        }
    };
    for (int x = 0; x < r.w; ++x)
        push(x, 0), push(x, r.h - 1);
    for (int y = 0; y < r.h; ++y)
        push(0, y), push(r.w - 1, y);
    while (!stack.empty())
    {
        const int i = stack.back();
        stack.pop_back();
        const int x = i % r.w, y = i / r.w;
        if (x > 0)
            push(x - 1, y);
        if (x + 1 < r.w)
            push(x + 1, y);
        if (y > 0)
            push(x, y - 1);
        if (y + 1 < r.h)
            push(x, y + 1);
    }
    // anti-aliased fringe: edge pixels still close to the background colour go too
    for (int pass = 0; pass < 2; ++pass)
    {
        std::vector<uint8_t> copy = m;
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < r.w; ++x)
            {
                const size_t i = (size_t)y * r.w + x;
                if (!copy[i])
                    continue;
                const bool edge = (x > 0 && !copy[i - 1]) || (x + 1 < r.w && !copy[i + 1]) ||
                                  (y > 0 && !copy[i - (size_t)r.w]) || (y + 1 < r.h && !copy[i + (size_t)r.w]);
                if (edge && colorDist(r.px(x, y), bg) <= tp.bgTolerance * 2)
                    m[i] = 0;
            }
    }
    return m;
}

// connected components (4-neighbours) of pixels where same(i, j) holds; returns component id per pixel (-1 = none)
template <typename In, typename Same>
int components(int w, int h, In in, Same same, std::vector<int>& comp, std::vector<int>* sizes = nullptr)
{
    comp.assign((size_t)w * h, -1);
    if (sizes)
        sizes->clear();
    int next = 0;
    std::vector<int> stack;
    for (int s = 0; s < w * h; ++s)
    {
        if (comp[(size_t)s] >= 0 || !in(s))
            continue;
        int count            = 0;
        comp[(size_t)s]      = next;
        stack.push_back(s);
        while (!stack.empty())
        {
            const int i = stack.back();
            stack.pop_back();
            ++count;
            const int x = i % w, y = i / w;
            const int nb[4] = {x > 0 ? i - 1 : -1, x + 1 < w ? i + 1 : -1, y > 0 ? i - w : -1, y + 1 < h ? i + w : -1};
            for (int j : nb)
                if (j >= 0 && comp[(size_t)j] < 0 && in(j) && same(i, j))
                {
                    comp[(size_t)j] = next;
                    stack.push_back(j);
                }
        }
        if (sizes)
            sizes->push_back(count);
        ++next;
    }
    return next;
}

// ================================================================ colours
struct Rng
{
    uint32_t s = 0x9e3779b9u;
    uint32_t next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
};

std::vector<std::array<float, 3>> kmeans(const Raster& r, const std::vector<uint8_t>& mask, int k)
{
    std::vector<std::array<float, 3>> pts;
    const size_t n = mask.size();
    size_t opaque  = 0;
    for (size_t i = 0; i < n; ++i)
        opaque += mask[i];
    const size_t step = std::max<size_t>(1, opaque / 20000);
    size_t c          = 0;
    for (size_t i = 0; i < n; ++i)
        if (mask[i] && (c++ % step) == 0)
            pts.push_back({(float)r.rgba[i * 4], (float)r.rgba[i * 4 + 1], (float)r.rgba[i * 4 + 2]});
    if (pts.empty())
        return {};
    auto d2 = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
        const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
        return x * x + y * y + z * z;
    };
    Rng rng;
    std::vector<std::array<float, 3>> cent;
    cent.push_back(pts[rng.next() % pts.size()]);
    std::vector<float> best(pts.size(), 1e30f);
    while ((int)cent.size() < k)  // k-means++ seeding (deterministic)
    {
        double sum = 0;
        for (size_t i = 0; i < pts.size(); ++i)
        {
            best[i] = std::min(best[i], d2(pts[i], cent.back()));
            sum += best[i];
        }
        if (sum <= 0)
            break;
        double pick = (rng.next() / 4294967296.0) * sum;
        size_t idx  = 0;
        for (; idx + 1 < pts.size(); ++idx)
        {
            pick -= best[idx];
            if (pick <= 0)
                break;
        }
        cent.push_back(pts[idx]);
    }
    std::vector<int> assign(pts.size(), 0);
    for (int it = 0; it < 12; ++it)
    {
        std::vector<std::array<double, 4>> acc(cent.size(), {0, 0, 0, 0});
        for (size_t i = 0; i < pts.size(); ++i)
        {
            int bi   = 0;
            float bd = 1e30f;
            for (size_t j = 0; j < cent.size(); ++j)
                if (float d = d2(pts[i], cent[j]); d < bd)
                    bd = d, bi = (int)j;
            assign[i] = bi;
            acc[(size_t)bi][0] += pts[i][0], acc[(size_t)bi][1] += pts[i][1], acc[(size_t)bi][2] += pts[i][2];
            acc[(size_t)bi][3] += 1;
        }
        for (size_t j = 0; j < cent.size(); ++j)
            if (acc[j][3] > 0)
                cent[j] = {(float)(acc[j][0] / acc[j][3]), (float)(acc[j][1] / acc[j][3]), (float)(acc[j][2] / acc[j][3])};
    }
    // merge near-identical clusters (flat images ask for more colours than they have)
    for (size_t i = 0; i < cent.size(); ++i)
        for (size_t j = i + 1; j < cent.size();)
            if (d2(cent[i], cent[j]) < 14.f * 14.f)
                cent.erase(cent.begin() + (long)j);
            else
                ++j;
    return cent;
}

// ================================================================ contours
// boundary loops of the pixels in(i), crack following, interior on the right (y down). For every edge the pixel
// on the outside is checked: holes survive only where mostly the background (transparent) is outside.
struct Loop
{
    std::vector<Pt> pts;  // pixel corner coordinates (y down)
    double area = 0;      // signed, y down: > 0 clockwise on screen = outer
    int outsideTransparent = 0, outsideOpaque = 0;
};

template <typename In>
std::vector<Loop> traceLoops(int w, int h, In in, const std::vector<uint8_t>& mask, int x0, int y0, int x1, int y1)
{
    // directions: 0 E, 1 S, 2 W, 3 N (y down)
    static constexpr int DX[4] = {1, 0, -1, 0};
    static constexpr int DY[4] = {0, 1, 0, -1};
    const int vw = w + 1;
    std::vector<uint8_t> out((size_t)(w + 1) * (h + 1), 0);
    auto inside = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && in(y * w + x); };
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
        {
            if (!inside(x, y))
                continue;
            if (!inside(x, y - 1))
                out[(size_t)y * vw + x] |= 1 << 0;  // top edge (x,y)->(x+1,y) east
            if (!inside(x + 1, y))
                out[(size_t)y * vw + x + 1] |= 1 << 1;  // right edge (x+1,y)->(x+1,y+1) south
            if (!inside(x, y + 1))
                out[(size_t)(y + 1) * vw + x + 1] |= 1 << 2;  // bottom edge west
            if (!inside(x - 1, y))
                out[(size_t)(y + 1) * vw + x] |= 1 << 3;  // left edge north
        }
    auto bits = [](uint8_t b) { return (b & 1) + ((b >> 1) & 1) + ((b >> 2) & 1) + ((b >> 3) & 1); };
    auto outsidePixel = [&](int vx, int vy, int d, int& px, int& py) {
        switch (d)
        {
        case 0: px = vx, py = vy - 1; break;
        case 1: px = vx, py = vy; break;
        case 2: px = vx - 1, py = vy; break;
        default: px = vx - 1, py = vy - 1; break;
        }
    };
    std::vector<Loop> loops;
    for (int vy = y0; vy <= y1; ++vy)
        for (int vx = x0; vx <= x1; ++vx)
        {
            const size_t sv = (size_t)vy * vw + vx;
            if (bits(out[sv]) != 1)
                continue;  // start only where exactly one edge leaves (never a saddle)
            Loop L;
            int cx = vx, cy = vy, dir = -1;
            for (int d = 0; d < 4; ++d)
                if (out[sv] & (1 << d))
                    dir = d;
            int guard = 0;
            while (guard++ < 4 * (w + 1) * (h + 1))
            {
                const size_t v = (size_t)cy * vw + cx;
                if (!out[v])
                    break;
                // prefer the right turn (keeps 4-connected pixels apart at saddles), then straight, then left
                int nd = -1;
                if (dir < 0)
                    nd = std::countr_zero((unsigned)out[v]);
                else
                    for (int t : {(dir + 1) & 3, dir, (dir + 3) & 3})
                        if (out[v] & (1 << t))
                        {
                            nd = t;
                            break;
                        }
                if (nd < 0)
                    break;
                out[v] &= (uint8_t)~(1 << nd);
                if (nd != dir)
                    L.pts.push_back({(float)cx, (float)cy});
                int px, py;
                outsidePixel(cx, cy, nd, px, py);
                if (px >= 0 && py >= 0 && px < w && py < h && mask[(size_t)py * w + px])
                    ++L.outsideOpaque;
                else
                    ++L.outsideTransparent;
                dir = nd;
                cx += DX[nd];
                cy += DY[nd];
                if (cx == vx && cy == vy)
                    break;
            }
            if (L.pts.size() >= 3)
            {
                // the start corner was pushed first; drop it again if the closing edge runs straight through
                double a = 0;
                for (size_t i = 0, j = L.pts.size() - 1; i < L.pts.size(); j = i++)
                    a += (double)L.pts[j].x * L.pts[i].y - (double)L.pts[i].x * L.pts[j].y;
                L.area = a * 0.5;
                loops.push_back(std::move(L));
            }
        }
    return loops;
}

float segDist(Pt p, Pt a, Pt b)
{
    const float vx = b.x - a.x, vy = b.y - a.y, wx = p.x - a.x, wy = p.y - a.y;
    const float l2 = vx * vx + vy * vy;
    float t        = l2 > 0 ? std::clamp((wx * vx + wy * vy) / l2, 0.f, 1.f) : 0.f;
    const float dx = a.x + t * vx - p.x, dy = a.y + t * vy - p.y;
    return std::sqrt(dx * dx + dy * dy);
}

void dp(const std::vector<Pt>& r, size_t a, size_t b, float tol, std::vector<uint8_t>& keep)
{
    if (b <= a + 1)
        return;
    float best = -1;
    size_t bi  = a;
    for (size_t i = a + 1; i < b; ++i)
        if (float d = segDist(r[i], r[a], r[b % r.size()]); d > best)
            best = d, bi = i;
    if (best > tol)
    {
        keep[bi] = 1;
        dp(r, a, bi, tol, keep);
        dp(r, bi, b, tol, keep);
    }
}

std::vector<Pt> simplifyRing(const std::vector<Pt>& r, float tol)
{
    if (r.size() <= 4 || tol <= 0)
        return r;
    // split at the point farthest from point 0
    size_t far = 0;
    float fd   = -1;
    for (size_t i = 1; i < r.size(); ++i)
    {
        const float dx = r[i].x - r[0].x, dy = r[i].y - r[0].y;
        if (dx * dx + dy * dy > fd)
            fd = dx * dx + dy * dy, far = i;
    }
    std::vector<uint8_t> keep(r.size(), 0);
    keep[0] = keep[far] = 1;
    dp(r, 0, far, tol, keep);
    dp(r, far, r.size(), tol, keep);
    std::vector<Pt> out;
    for (size_t i = 0; i < r.size(); ++i)
        if (keep[i])
            out.push_back(r[i]);
    return out.size() >= 3 ? out : r;
}

std::vector<Pt> chaikin(std::vector<Pt> r, int rounds)
{
    for (int k = 0; k < rounds && r.size() >= 3 && r.size() < 4000; ++k)
    {
        std::vector<Pt> o;
        o.reserve(r.size() * 2);
        for (size_t i = 0; i < r.size(); ++i)
        {
            const Pt a = r[i], b = r[(i + 1) % r.size()];
            o.push_back({a.x * 0.75f + b.x * 0.25f, a.y * 0.75f + b.y * 0.25f});
            o.push_back({a.x * 0.25f + b.x * 0.75f, a.y * 0.25f + b.y * 0.75f});
        }
        r = std::move(o);
    }
    return r;
}

// ================================================================ AutoRig
// chamfer (3,4) distance to the nearest pixel where src == 0 (image border counts as 0)
std::vector<int> chamfer(int w, int h, const std::vector<uint8_t>& src, bool borderIsZero = true)
{
    const int INF = 1 << 28;
    std::vector<int> d((size_t)w * h);
    for (size_t i = 0; i < d.size(); ++i)
        d[i] = src[i] ? INF : 0;
    auto at = [&](int x, int y) { return (x < 0 || y < 0 || x >= w || y >= h) ? (borderIsZero ? 0 : INF) : d[(size_t)y * w + x]; };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            int& v = d[(size_t)y * w + x];
            if (!v)
                continue;
            v = std::min({v, at(x - 1, y) + 3, at(x, y - 1) + 3, at(x - 1, y - 1) + 4, at(x + 1, y - 1) + 4});
        }
    for (int y = h - 1; y >= 0; --y)
        for (int x = w - 1; x >= 0; --x)
        {
            int& v = d[(size_t)y * w + x];
            if (!v)
                continue;
            v = std::min({v, at(x + 1, y) + 3, at(x, y + 1) + 3, at(x + 1, y + 1) + 4, at(x - 1, y + 1) + 4});
        }
    return d;
}

struct RigPart
{
    Part part;      // pivot in working pixels (y down) until converted
    int z = 0;      // drawing layer
};

struct Rig
{
    std::vector<RigPart> parts;  // [0] root, [1] body
    std::vector<int> owner;      // part per pixel (appendages reach a little into the body)
    std::vector<int> base;       // part per pixel without that overlap
    std::string bodyType;
    std::vector<std::string> notes;
};

struct Appendage
{
    std::vector<int> pix;
    std::vector<int> attachPix;
    float ax = 0, ay = 0;   // attach point
    float tx = 0, ty = 0;   // tip
    float cx = 0, cy = 0;   // centroid
    float length = 0;
    Role role    = Role::Other;
    int side = 0, index = 0;
    float along = 0;  // attach position along the body axis (sorting)
    int lobe    = 0;  // body lobe it hangs on
};

Rig autoRig(int w, int h, const std::vector<uint8_t>& mask, View view, int minArea, bool enabled)
{
    Rig rig;
    const size_t n = (size_t)w * h;
    rig.owner.assign(n, 1);
    rig.base.assign(n, 1);
    RigPart root;
    root.part.name   = "root";
    root.part.role   = Role::Root;
    root.part.parent = -1;
    RigPart body;
    body.part.name   = "body";
    body.part.role   = Role::Body;
    body.part.parent = 0;
    // centroid of everything
    double sx = 0, sy = 0, cnt = 0;
    for (size_t i = 0; i < n; ++i)
        if (mask[i])
            sx += (double)(i % w) + 0.5, sy += (double)(i / w) + 0.5, ++cnt;
    if (cnt <= 0)
        return rig;
    body.part.pivot = {(float)(sx / cnt), (float)(sy / cnt)};
    rig.parts.push_back(root);
    rig.parts.push_back(body);
    rig.bodyType = "blob";
    if (!enabled)
    {
        rig.bodyType = "single";
        return rig;
    }

    // thick core = body seed
    const std::vector<int> dist = chamfer(w, h, mask);
    int maxD                    = 0;
    for (size_t i = 0; i < n; ++i)
        maxD = std::max(maxD, mask[i] ? dist[i] : 0);
    const int thr = std::max(3, maxD * 42 / 100);
    std::vector<int> comp, sizes;
    const int nc = components(w, h, [&](int i) { return mask[(size_t)i] && dist[(size_t)i] >= thr; },
                              [](int, int) { return true; }, comp, &sizes);
    if (nc == 0)
        return rig;
    // thick cores: the biggest is the body, other big ones are lobes (head, abdomen ...)
    std::vector<int> lobeComps;
    {
        std::vector<int> order((size_t)nc);
        std::iota(order.begin(), order.end(), 0);
        std::ranges::sort(order, [&](int x, int y) { return sizes[(size_t)x] > sizes[(size_t)y]; });
        for (int c : order)
            if (lobeComps.size() < 4 && sizes[(size_t)c] >= std::max(4, sizes[(size_t)order[0]] * 12 / 100))
                lobeComps.push_back(c);
    }
    const int R = thr + 4;  // opening radius (chamfer units: 3 per pixel)
    std::vector<int> lobeOf(n, -1), lobeDist(n, 1 << 29);
    for (size_t L = 0; L < lobeComps.size(); ++L)
    {
        std::vector<uint8_t> notL(n, 1);
        for (size_t i = 0; i < n; ++i)
            if (comp[i] == lobeComps[L])
                notL[i] = 0;
        const std::vector<int> toL = chamfer(w, h, notL, false);
        for (size_t i = 0; i < n; ++i)
            if (mask[i] && toL[i] <= R && toL[i] < lobeDist[i])
                lobeDist[i] = toL[i], lobeOf[i] = (int)L;
    }
    std::vector<uint8_t> isBody(n, 0);
    double bx = 0, by = 0, bc = 0;
    for (size_t i = 0; i < n; ++i)
        if (lobeOf[i] >= 0)
        {
            isBody[i] = 1;
            bx += (double)(i % w) + 0.5, by += (double)(i / w) + 0.5, ++bc;
        }
    if (bc <= 0)
        return rig;
    const float Cx = (float)(bx / bc), Cy = (float)(by / bc);
    rig.parts[1].part.pivot = {Cx, Cy};
    // body frame (y down pixels): forward f, lateral s
    const float fx = view == View::Side ? 1.f : 0.f, fy = view == View::Side ? 0.f : -1.f;
    const float lx = view == View::Side ? 0.f : 1.f, ly = view == View::Side ? -1.f : 0.f;  // s: right (top) / up (side)
    float ef = 1, es = 1;
    for (size_t i = 0; i < n; ++i)
        if (isBody[i])
        {
            const float px = (float)(i % w) + 0.5f - Cx, py = (float)(i / w) + 0.5f - Cy;
            ef = std::max(ef, std::abs(px * fx + py * fy));
            es = std::max(es, std::abs(px * lx + py * ly));
        }

    // lobes become parts of their own (spider: abdomen = body, front lobe = head)
    std::vector<int> lobePart(lobeComps.size(), 1);
    bool lobeHead = false, lobeTail = false;
    for (size_t L = 1; L < lobeComps.size(); ++L)
    {
        double lx2 = 0, ly2 = 0, lc = 0, jx = 0, jy = 0, jc = 0;
        std::vector<int> junction;
        for (size_t i = 0; i < n; ++i)
        {
            if (lobeOf[i] != (int)L)
                continue;
            const int x = (int)(i % w), y = (int)(i / w);
            lx2 += x + 0.5, ly2 += y + 0.5, ++lc;
            bool touches = false;
            for (int dy = -1; dy <= 1 && !touches; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                {
                    const int xx = x + dx, yy = y + dy;
                    if (xx >= 0 && yy >= 0 && xx < w && yy < h && lobeOf[(size_t)yy * w + xx] == 0)
                    {
                        touches = true;
                        break;
                    }
                }
            if (touches)
                jx += x + 0.5, jy += y + 0.5, ++jc, junction.push_back((int)i);
        }
        if (lc <= 0)
            continue;
        const float mx = (float)(lx2 / lc), my = (float)(ly2 / lc);
        const float af = ((mx - Cx) * fx + (my - Cy) * fy) / ef;
        RigPart rp;
        rp.part.parent = 1;
        rp.part.pivot  = jc > 0 ? Pt{(float)(jx / jc), (float)(jy / jc)} : Pt{mx, my};
        if (af > 0.2f && !lobeHead)
        {
            rp.part.role = Role::Head, rp.part.name = "head", rp.z = 2, lobeHead = true;
        }
        else if (af < -0.2f && !lobeTail)
        {
            rp.part.role = Role::Tail, rp.part.name = "abdomen", rp.z = -1, lobeTail = true;
        }
        else
        {
            rp.part.role = Role::Other, rp.part.name = std::format("lobe{}", L), rp.z = -1;
        }
        lobePart[L] = (int)rig.parts.size();
        rig.parts.push_back(rp);
        for (size_t i = 0; i < n; ++i)
            if (lobeOf[i] == (int)L)
                rig.owner[i] = rig.base[i] = lobePart[L];
        // the lobe reaches 2 pixels into the body
        std::vector<int> front = junction, nextF;
        for (int step = 0; step < 2; ++step)
        {
            nextF.clear();
            for (int i : front)
            {
                const int x = i % w, y = i / w;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w || yy >= h)
                            continue;
                        const size_t j = (size_t)yy * w + xx;
                        if (lobeOf[j] == 0 && rig.owner[j] == 1)
                        {
                            rig.owner[j] = lobePart[L];
                            nextF.push_back((int)j);
                        }
                    }
            }
            front.swap(nextF);
        }
    }
    if (lobeComps.size() > 1)
        rig.notes.push_back(std::format("{} body lobes", lobeComps.size()));

    // appendages = mask without body
    double maskArea = cnt;
    const int minApp = std::max(minArea * 2, (int)(maskArea * 0.004));
    std::vector<int> acomp, asizes;
    const int na = components(w, h, [&](int i) { return mask[(size_t)i] && !isBody[(size_t)i]; },
                              [](int, int) { return true; }, acomp, &asizes);
    // pixel groups: big components, split where they fan out into several limbs (legs that touch near the body)
    std::vector<std::vector<int>> groups;
    for (int a = 0; a < na; ++a)
    {
        if (asizes[(size_t)a] < minApp)
            continue;
        std::vector<int> pix;
        for (size_t i = 0; i < n; ++i)
            if (acomp[i] == a)
                pix.push_back((int)i);
        // limbs fan out from where the group touches the body: angles around that point
        float ox = Cx, oy = Cy;
        {
            double sx2 = 0, sy2 = 0, c2 = 0;
            for (int i : pix)
            {
                const int x = i % w, y = i / w;
                if ((x > 0 && isBody[(size_t)i - 1]) || (x + 1 < w && isBody[(size_t)i + 1]) ||
                    (y > 0 && isBody[(size_t)(i - w)]) || (y + 1 < h && isBody[(size_t)(i + w)]))
                    sx2 += x + 0.5, sy2 += y + 0.5, ++c2;
            }
            if (c2 > 0)
            {
                // a bit inside the body, so pixels right at the root still get a sensible angle
                ox = (float)(sx2 / c2) * 0.7f + Cx * 0.3f;
                oy = (float)(sy2 / c2) * 0.7f + Cy * 0.3f;
            }
        }
        constexpr int B = 72;  // 5 degree bins
        std::array<float, B> hist{};
        std::vector<int> bin(pix.size());
        for (size_t k = 0; k < pix.size(); ++k)
        {
            const float ang = std::atan2((float)(pix[k] / w) + 0.5f - oy, (float)(pix[k] % w) + 0.5f - ox);
            bin[k]          = std::clamp((int)((ang + 3.14159265f) / (2 * 3.14159265f) * B), 0, B - 1);
            hist[(size_t)bin[k]] += 1;
        }
        std::array<float, B> sm{};
        for (int b = 0; b < B; ++b)
            sm[(size_t)b] = hist[(size_t)((b + B - 1) % B)] + 2 * hist[(size_t)b] + hist[(size_t)((b + 1) % B)];
        std::vector<int> peaks;
        const float minPeak = std::max(4.f, minApp * 0.5f);
        for (int b = 0; b < B; ++b)
        {
            const float v = sm[(size_t)b];
            if (v >= minPeak && v >= sm[(size_t)((b + B - 1) % B)] && v > sm[(size_t)((b + 1) % B)])
                peaks.push_back(b);
        }
        // keep two neighbouring peaks apart only if a clear valley lies between them
        bool merged = true;
        while (merged && peaks.size() > 1)
        {
            merged = false;
            for (size_t k = 0; k < peaks.size() && peaks.size() > 1; ++k)
            {
                const int p0 = peaks[k], p1 = peaks[(k + 1) % peaks.size()];
                const int span = (p1 - p0 + B) % B;
                float valley   = 1e30f;
                for (int d = 0; d <= span; ++d)
                    valley = std::min(valley, sm[(size_t)((p0 + d) % B)]);
                const float lower = std::min(sm[(size_t)p0], sm[(size_t)p1]);
                if (span < 3 || valley > 0.5f * lower)
                {
                    peaks.erase(peaks.begin() + (long)(sm[(size_t)p0] < sm[(size_t)p1] ? k : (k + 1) % peaks.size()));
                    merged = true;
                    break;
                }
            }
        }
        if (peaks.size() < 2)
        {
            groups.push_back(std::move(pix));
            continue;
        }
        std::vector<std::vector<int>> sub(peaks.size());
        for (size_t k = 0; k < pix.size(); ++k)
        {
            size_t best = 0;
            int bd      = B;
            for (size_t q = 0; q < peaks.size(); ++q)
            {
                const int d = std::min((bin[k] - peaks[q] + B) % B, (peaks[q] - bin[k] + B) % B);
                if (d < bd)
                    bd = d, best = q;
            }
            sub[best].push_back(pix[k]);
        }
        for (auto& g : sub)
            if ((int)g.size() >= std::max(3, minApp / 2))
                groups.push_back(std::move(g));
    }
    // leftover specks (thin limb ends cut off by the scaling) follow the nearest limb within 5 pixels
    std::vector<int> groupOf(n, -1);
    for (size_t g = 0; g < groups.size(); ++g)
        for (int i : groups[g])
            groupOf[(size_t)i] = (int)g;
    {
        std::vector<int> frontier, next;
        std::vector<int> depth(n, -1);
        for (size_t i = 0; i < n; ++i)
            if (groupOf[i] >= 0)
                frontier.push_back((int)i), depth[i] = 0;
        for (int d = 1; d <= 5 && !frontier.empty(); ++d)
        {
            next.clear();
            for (int i : frontier)
            {
                const int x = i % w, y = i / w;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w || yy >= h)
                            continue;
                        const size_t j = (size_t)yy * w + xx;
                        if (depth[j] >= 0 || isBody[j])
                            continue;
                        depth[j] = d;
                        if (mask[j] && groupOf[j] < 0)
                        {
                            groupOf[j] = groupOf[(size_t)i];
                            groups[(size_t)groupOf[j]].push_back((int)j);
                        }
                        if (groupOf[j] < 0)
                            groupOf[j] = groupOf[(size_t)i];  // walk through the gap (not part of the group)
                        next.push_back((int)j);
                    }
            }
            frontier.swap(next);
        }
    }

    std::vector<Appendage> apps;
    for (auto& g : groups)
    {
        Appendage ap;
        ap.pix = std::move(g);
        std::array<int, 4> lobeVotes{};
        double ax = 0, ay = 0, cx = 0, cy = 0;
        for (int i : ap.pix)
        {
            const int x = i % w, y = i / w;
            cx += x + 0.5, cy += y + 0.5;
            const bool touches = (x > 0 && isBody[(size_t)i - 1]) || (x + 1 < w && isBody[(size_t)i + 1]) ||
                                 (y > 0 && isBody[(size_t)(i - w)]) || (y + 1 < h && isBody[(size_t)(i + w)]);
            if (touches)
            {
                ap.attachPix.push_back(i);
                ax += x + 0.5, ay += y + 0.5;
                for (int j : {x > 0 ? i - 1 : -1, x + 1 < w ? i + 1 : -1, y > 0 ? i - w : -1, y + 1 < h ? i + w : -1})
                    if (j >= 0 && lobeOf[(size_t)j] >= 0 && lobeOf[(size_t)j] < 4)
                        ++lobeVotes[(size_t)lobeOf[(size_t)j]];
            }
        }
        ap.lobe = (int)(std::ranges::max_element(lobeVotes) - lobeVotes.begin());
        ap.cx = (float)(cx / ap.pix.size());
        ap.cy = (float)(cy / ap.pix.size());
        if (ap.attachPix.empty())
        {
            // split off a limb that only touches its neighbour: hangs on its pixel nearest the body centre
            float bd = 1e30f;
            for (int i : ap.pix)
            {
                const float dx = (float)(i % w) + 0.5f - Cx, dy = (float)(i / w) + 0.5f - Cy;
                if (dx * dx + dy * dy < bd)
                    bd = dx * dx + dy * dy, ap.ax = (float)(i % w) + 0.5f, ap.ay = (float)(i / w) + 0.5f;
            }
        }
        else
        {
            ap.ax = (float)(ax / ap.attachPix.size());
            ap.ay = (float)(ay / ap.attachPix.size());
        }
        // tip = farthest pixel from the attach point (straight line is good enough for limbs)
        float best = -1;
        for (int i : ap.pix)
        {
            const float dx = (float)(i % w) + 0.5f - ap.ax, dy = (float)(i / w) + 0.5f - ap.ay;
            if (dx * dx + dy * dy > best)
                best = dx * dx + dy * dy, ap.tx = (float)(i % w) + 0.5f, ap.ty = (float)(i / w) + 0.5f;
        }
        ap.length = std::sqrt(std::max(best, 0.f));
        apps.push_back(std::move(ap));
    }

    // classification
    const float bodyArea = (float)bc;
    const bool upright   = view == View::Side && es > ef * 1.3f;
    int headIdx = -1, tailIdx = -1;
    float headScore = lobeHead ? 1e30f : 0.f, tailScore = lobeTail ? 1e30f : 0.f;
    for (size_t k = 0; k < apps.size(); ++k)
    {
        auto& ap          = apps[k];
        const float rx    = ap.ax - Cx, ry = ap.ay - Cy;
        const float af    = (rx * fx + ry * fy) / ef, as = (rx * lx + ry * ly) / es;
        float dx          = ap.tx - ap.ax, dy = ap.ty - ap.ay;
        const float dl    = std::max(1e-3f, std::sqrt(dx * dx + dy * dy));
        dx /= dl, dy /= dl;
        const float df    = dx * fx + dy * fy, ds = dx * lx + dy * ly;
        const float area  = (float)ap.pix.size();
        const float elong = ap.length / std::max(1.f, std::sqrt(area));
        ap.along          = af;
        if (view == View::Top)
        {
            if (af > 0.3f && std::abs(as) < 0.6f && df > 0.2f && elong < 2.4f && std::abs(ds) < 0.7f)
            {
                ap.role = Role::Head;
                if (area > headScore)
                    headScore = area, headIdx = (int)k;
            }
            else if (af < -0.3f && std::abs(as) < 0.6f && df < -0.2f)
            {
                ap.role = Role::Tail;
                if (area > tailScore)
                    tailScore = area, tailIdx = (int)k;
            }
            else if (std::abs(ds) >= 0.3f || std::abs(as) > 0.5f)
            {
                ap.side = (rx * lx + ry * ly) >= 0 ? 1 : -1;
                ap.role = (area > 0.3f * bodyArea && elong < 2.2f) ? Role::Wing : Role::Leg;
            }
            else
                ap.role = af > 0 ? Role::Antenna : Role::Other;
        }
        else  // side view: forward +x, s = up
        {
            if (upright && as > -0.1f && ds > -0.6f && std::abs(df) < 0.9f && af > -0.9f && as < 0.9f && ds < 0.5f &&
                std::abs(af) > 0.15f)
                ap.role = Role::Arm;
            else if (ds < -0.4f || as < -0.55f)
                ap.role = Role::Leg;
            else if (af > 0.25f && df > 0.15f)
            {
                ap.role = Role::Head;
                if (area > headScore)
                    headScore = area, headIdx = (int)k;
            }
            else if (af < -0.25f && df < -0.15f)
            {
                ap.role = Role::Tail;
                if (area > tailScore)
                    tailScore = area, tailIdx = (int)k;
            }
            else if (ds > 0.3f && area > 0.12f * bodyArea)
                ap.role = Role::Wing;
            else
                ap.role = ds > 0 ? Role::Antenna : Role::Other;
        }
    }
    // only one head / one main tail; other forward bits become antennae / tail spikes
    for (size_t k = 0; k < apps.size(); ++k)
    {
        if (apps[k].role == Role::Head && (int)k != headIdx)
            apps[k].role = Role::Antenna;
        if (apps[k].role == Role::Tail && (int)k != tailIdx)
            apps[k].role = Role::Other;
    }
    // legs: order from front to back per side; side view: near / far alternate
    int legs = 0, wings = 0, arms = 0;
    {
        std::vector<int> order;
        for (size_t k = 0; k < apps.size(); ++k)
            if (apps[k].role == Role::Leg)
                order.push_back((int)k);
        std::ranges::sort(order, [&](int a, int b) { return apps[(size_t)a].along > apps[(size_t)b].along; });
        if (view == View::Top)
        {
            int li = 0, ri = 0;
            for (int k : order)
                apps[(size_t)k].index = apps[(size_t)k].side > 0 ? ri++ : li++;
        }
        else
            for (size_t i = 0; i < order.size(); ++i)
            {
                apps[(size_t)order[i]].index = (int)i / 2;
                apps[(size_t)order[i]].side  = (i % 2) ? -1 : 1;
            }
        legs = (int)order.size();
        for (auto& ap : apps)
        {
            wings += ap.role == Role::Wing ? 1 : 0;
            if (ap.role == Role::Arm)
            {
                ap.side = (ap.ax - Cx) * fx + (ap.ay - Cy) * fy >= 0 ? 1 : -1;
                ++arms;
            }
            if (ap.role == Role::Wing && ap.side == 0)
                ap.side = (ap.ax - Cx) * fx + (ap.ay - Cy) * fy >= 0 ? 1 : -1;
        }
    }
    const float elongBody = ef / std::max(1.f, es);
    if (wings > 0)
        rig.bodyType = "flyer";
    else if (legs >= 6)
        rig.bodyType = "insect";
    else if (upright || arms > 0)
        rig.bodyType = "biped";
    else if (legs >= 2)
        rig.bodyType = "quadruped";
    else if (elongBody > 2.0f || (view == View::Side && elongBody > 2.4f))
        rig.bodyType = "worm";
    else
        rig.bodyType = "blob";

    // worm: body cut into segments along the axis (front = segment 0 = "body")
    std::vector<int> segOf(n, 1);
    int segments = 1;
    if (rig.bodyType == "worm" && lobeComps.size() == 1)
    {
        segments = std::clamp((int)std::lround(elongBody * 1.6f), 3, 6);
        float tmin = 1e9f, tmax = -1e9f;
        for (size_t i = 0; i < n; ++i)
            if (isBody[i])
            {
                const float t = ((float)(i % w) + 0.5f - Cx) * fx + ((float)(i / w) + 0.5f - Cy) * fy;
                tmin          = std::min(tmin, t);
                tmax          = std::max(tmax, t);
            }
        const float span = std::max(1.f, tmax - tmin);
        std::vector<double> scx(segments, 0), scy(segments, 0), sc(segments, 0);
        std::vector<float> sfront(segments, -1e9f);
        for (size_t i = 0; i < n; ++i)
            if (isBody[i])
            {
                const float px = (float)(i % w) + 0.5f, py = (float)(i / w) + 0.5f;
                const float t  = (px - Cx) * fx + (py - Cy) * fy;
                const int s    = std::clamp((int)((tmax - t) / span * segments), 0, segments - 1);
                segOf[i]       = s;
                scx[(size_t)s] += px, scy[(size_t)s] += py, sc[(size_t)s] += 1;
            }
        // segment 0 keeps the "body" part (index 1); further segments chain behind it
        for (int s = 0; s < segments; ++s)
        {
            const float cx = sc[(size_t)s] > 0 ? (float)(scx[(size_t)s] / sc[(size_t)s]) : Cx;
            const float cy = sc[(size_t)s] > 0 ? (float)(scy[(size_t)s] / sc[(size_t)s]) : Cy;
            // pivot: front edge of the segment (where it hangs on the previous one)
            const float edge = tmax - span * (float)s / segments;
            const float off  = edge - ((cx - Cx) * fx + (cy - Cy) * fy);
            const Pt pivot{cx + fx * off, cy + fy * off};
            if (s == 0)
                rig.parts[1].part.pivot = {cx, cy};
            else
            {
                RigPart sp;
                sp.part.name   = std::format("seg{}", s);
                sp.part.role   = Role::Segment;
                sp.part.parent = s == 1 ? 1 : (int)rig.parts.size() - 1;
                sp.part.pivot  = pivot;
                sp.part.index  = s;
                sp.z           = -s;  // front segments on top
                rig.parts.push_back(sp);
            }
        }
        for (size_t i = 0; i < n; ++i)
            if (isBody[i])
            {
                const int p = segOf[i] == 0 ? 1 : 1 + segOf[i];
                rig.owner[i] = rig.base[i] = p;
            }
        rig.notes.push_back(std::format("{} body segments", segments));
    }

    // appendage parts
    int lastSeg = segments > 1 ? (int)rig.parts.size() - 1 : 1;
    int nLeg[2] = {0, 0}, nAnt = 0, nOther = 0;
    for (auto& ap : apps)
    {
        RigPart rp;
        rp.part.role  = ap.role;
        rp.part.pivot = {ap.ax, ap.ay};
        rp.part.side  = ap.side;
        rp.part.index = ap.index;
        rp.part.parent = ap.lobe > 0 && ap.lobe < (int)lobePart.size() ? lobePart[(size_t)ap.lobe] : 1;
        const char side = ap.side > 0 ? 'R' : 'L';
        switch (ap.role)
        {
        case Role::Head:
            rp.part.name = "head";
            rp.z         = 2;
            break;
        case Role::Tail:
            rp.part.name   = "tail";
            if (ap.lobe == 0)
                rp.part.parent = lastSeg;
            rp.z           = -3;
            break;
        case Role::Leg:
            rp.part.name = std::format("leg_{}{}", side, ++nLeg[ap.side > 0 ? 1 : 0]);
            rp.z         = view == View::Side && ap.side < 0 ? -5 : -4;
            break;
        case Role::Wing:
            rp.part.name = std::format("wing_{}", ap.side > 0 ? (view == View::Side ? "near" : "R") : (view == View::Side ? "far" : "L"));
            rp.z         = view == View::Side ? (ap.side > 0 ? 3 : -6) : 3;
            break;
        case Role::Arm:
            rp.part.name = std::format("arm_{}", ap.side > 0 ? "front" : "back");
            rp.z         = ap.side > 0 ? 3 : -5;
            break;
        case Role::Antenna:
            rp.part.name = std::format("antenna{}", ++nAnt);
            rp.z         = 2;
            break;
        default:
            rp.part.name = std::format("part{}", ++nOther);
            rp.z         = -2;
            break;
        }
        const int pi = (int)rig.parts.size();
        rig.parts.push_back(rp);
        for (int i : ap.pix)
            rig.owner[(size_t)i] = rig.base[(size_t)i] = pi;
        // overlap: the appendage reaches 2 pixels into the body (under / over it), the body keeps those pixels too
        std::vector<int> front = ap.attachPix, nextF;
        for (int step = 0; step < 2; ++step)
        {
            nextF.clear();
            for (int i : front)
            {
                const int x = i % w, y = i / w;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w || yy >= h)
                            continue;
                        const int j = yy * w + xx;
                        if (isBody[(size_t)j] && rig.owner[(size_t)j] == rig.base[(size_t)j])
                        {
                            rig.owner[(size_t)j] = pi;
                            nextF.push_back(j);
                        }
                    }
            }
            front.swap(nextF);
        }
    }
    // the head carries the antennae that start near it
    for (size_t p = 2; p < rig.parts.size(); ++p)
        if (rig.parts[p].part.role == Role::Antenna)
            for (size_t q = 2; q < rig.parts.size(); ++q)
                if (rig.parts[q].part.role == Role::Head)
                {
                    const float dx = rig.parts[p].part.pivot.x - rig.parts[q].part.pivot.x;
                    const float dy = rig.parts[p].part.pivot.y - rig.parts[q].part.pivot.y;
                    if (dx * dx + dy * dy < (float)(w * w + h * h) * 0.01f && q < p)
                        rig.parts[p].part.parent = (int)q;
                }
    rig.notes.push_back(std::format("{}: {} legs, {} wings, {} arms, head {}, tail {}", rig.bodyType, legs, wings, arms,
                                    (headIdx >= 0 || lobeHead) ? "yes" : "no", (tailIdx >= 0 || lobeTail) ? "yes" : "no"));
    return rig;
}

uint32_t argb(const std::array<float, 3>& c)
{
    return 0xff000000u | (uint32_t)std::clamp((int)std::lround(c[0]), 0, 255) << 16 |
           (uint32_t)std::clamp((int)std::lround(c[1]), 0, 255) << 8 | (uint32_t)std::clamp((int)std::lround(c[2]), 0, 255);
}

// ================================================================ animation helpers
Track wave(int part, Channel ch, float amp, int cycles, float phase = 0)
{
    Track t;
    t.part   = part;
    t.ch     = ch;
    t.amp    = amp;
    t.cycles = cycles;
    t.phase  = phase;
    return t;
}
Track keys(int part, Channel ch, std::initializer_list<Key> k)
{
    Track t;
    t.part = part;
    t.ch   = ch;
    t.keys = k;
    return t;
}
}  // namespace

// ================================================================ public
bool buildFromImage(const Image& img, Model& m, BuildInfo* info)
{
    if (img.w <= 0 || img.h <= 0 || img.rgba.size() < (size_t)img.w * img.h * 4)
        return false;
    TraceParams& tp = m.trace;
    tp.colors       = std::clamp(tp.colors, 2, 16);
    tp.detail       = std::clamp(tp.detail, 32, 256);
    tp.smooth       = std::clamp(tp.smooth, 0, 3);
    // transparency is decided at full resolution (background key + fringe), then the image is scaled down
    Raster full = orient(img, tp.rotate, tp.flipX);
    {
        const std::vector<uint8_t> m0 = makeMask(full, tp);
        for (size_t i = 0; i < m0.size(); ++i)
            if (!m0[i])
                full.rgba[i * 4 + 3] = 0;
    }
    Raster r = downscale(full, tp.detail);
    full     = Raster{};
    const int w = r.w, h = r.h;
    const size_t n = (size_t)w * h;
    std::vector<uint8_t> mask(n);
    for (size_t i = 0; i < n; ++i)
        mask[i] = r.rgba[i * 4 + 3] >= tp.alphaCut ? 1 : 0;

    // remove specks of the silhouette
    {
        std::vector<int> comp, sizes;
        components(w, h, [&](int i) { return mask[(size_t)i] != 0; }, [](int, int) { return true; }, comp, &sizes);
        for (size_t i = 0; i < n; ++i)
            if (mask[i] && sizes[(size_t)comp[i]] < std::max(2, tp.minArea))
                mask[i] = 0;
    }
    size_t opaque = 0;
    for (auto v : mask)
        opaque += v;
    if (opaque == 0)
        return false;

    // colours
    const auto cent = kmeans(r, mask, tp.colors);
    std::vector<int> label(n, -1);
    for (size_t i = 0; i < n; ++i)
        if (mask[i])
        {
            const float pr = r.rgba[i * 4], pg = r.rgba[i * 4 + 1], pbv = r.rgba[i * 4 + 2];
            float bd       = 1e30f;
            for (size_t j = 0; j < cent.size(); ++j)
            {
                const float d = (pr - cent[j][0]) * (pr - cent[j][0]) + (pg - cent[j][1]) * (pg - cent[j][1]) +
                                (pbv - cent[j][2]) * (pbv - cent[j][2]);
                if (d < bd)
                    bd = d, label[i] = (int)j;
            }
        }
    // small transparent holes inside the silhouette are filled
    {
        std::vector<int> comp, sizes;
        const int nc = components(w, h, [&](int i) { return mask[(size_t)i] == 0; }, [](int, int) { return true; },
                                  comp, &sizes);
        std::vector<uint8_t> border((size_t)nc, 0);
        for (int x = 0; x < w; ++x)
        {
            if (comp[(size_t)x] >= 0)
                border[(size_t)comp[(size_t)x]] = 1;
            if (comp[(size_t)(h - 1) * w + x] >= 0)
                border[(size_t)comp[(size_t)(h - 1) * w + x]] = 1;
        }
        for (int y = 0; y < h; ++y)
        {
            if (comp[(size_t)y * w] >= 0)
                border[(size_t)comp[(size_t)y * w]] = 1;
            if (comp[(size_t)y * w + w - 1] >= 0)
                border[(size_t)comp[(size_t)y * w + w - 1]] = 1;
        }
        for (int pass = 0; pass < 4; ++pass)
            for (size_t i = 0; i < n; ++i)
                if (!mask[i] && comp[i] >= 0 && !border[(size_t)comp[i]] && sizes[(size_t)comp[i]] < tp.minArea)
                {
                    const int x = (int)(i % w), y = (int)(i / w);
                    for (int j : {x > 0 ? (int)i - 1 : -1, x + 1 < w ? (int)i + 1 : -1, y > 0 ? (int)i - w : -1,
                                  y + 1 < h ? (int)i + w : -1})
                        if (j >= 0 && mask[(size_t)j] && label[(size_t)j] >= 0)
                        {
                            mask[i]  = 1;
                            label[i] = label[(size_t)j];
                            break;
                        }
                }
    }
    // majority filter (removes anti-aliasing fringes)
    {
        std::vector<int> copy = label;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const size_t i = (size_t)y * w + x;
                if (!mask[i])
                    continue;
                int counts[16] = {};
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        if (!dx && !dy)
                            continue;
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w || yy >= h)
                            continue;
                        const int l = copy[(size_t)yy * w + xx];
                        if (l >= 0 && l < 16)
                            ++counts[l];
                    }
                const int best = (int)(std::max_element(counts, counts + 16) - counts);
                if (counts[best] >= 5 && best != copy[i])
                    label[i] = best;
            }
    }
    // merge small colour regions into the neighbour they share most border with
    for (int pass = 0; pass < 4; ++pass)
    {
        std::vector<int> comp, sizes;
        const int nc = components(w, h, [&](int i) { return mask[(size_t)i] != 0; },
                                  [&](int a, int b) { return label[(size_t)a] == label[(size_t)b]; }, comp, &sizes);
        bool changed = false;
        std::vector<std::array<int, 16>> nb((size_t)nc);
        for (auto& a : nb)
            a.fill(0);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const size_t i = (size_t)y * w + x;
                if (!mask[i] || sizes[(size_t)comp[i]] >= tp.minArea)
                    continue;
                for (int j : {x > 0 ? (int)i - 1 : -1, x + 1 < w ? (int)i + 1 : -1, y > 0 ? (int)i - w : -1,
                              y + 1 < h ? (int)i + w : -1})
                    if (j >= 0 && mask[(size_t)j] && comp[(size_t)j] != comp[i] && label[(size_t)j] >= 0 &&
                        label[(size_t)j] < 16)
                        ++nb[(size_t)comp[i]][(size_t)label[(size_t)j]];
            }
        for (size_t i = 0; i < n; ++i)
        {
            if (!mask[i] || sizes[(size_t)comp[i]] >= tp.minArea)
                continue;
            const auto& a  = nb[(size_t)comp[i]];
            const int best = (int)(std::max_element(a.begin(), a.end()) - a.begin());
            if (a[(size_t)best] > 0 && best != label[i])
            {
                label[i] = best;
                changed  = true;
            }
        }
        if (!changed)
            break;
    }

    // bounding box -> model coordinates
    int bx0 = w, by0 = h, bx1 = 0, by1 = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (mask[(size_t)y * w + x])
                bx0 = std::min(bx0, x), by0 = std::min(by0, y), bx1 = std::max(bx1, x + 1), by1 = std::max(by1, y + 1);
    const float cxp = (bx0 + bx1) * 0.5f, cyp = (by0 + by1) * 0.5f;
    const float s   = tp.fill * kBox / (float)std::max(1, std::max(bx1 - bx0, by1 - by0));
    auto toModel    = [&](Pt p) { return Pt{(p.x - cxp) * s, (cyp - p.y) * s}; };

    Rig rig = autoRig(w, h, mask, m.view, tp.minArea, tp.autoRig);
    if (rig.parts.size() < 2)
        return false;

    // polygons per part and colour
    struct Built
    {
        Poly poly;
        int z      = 0;
        float area = 0;
    };
    std::vector<Built> built;
    for (size_t p = 1; p < rig.parts.size(); ++p)
    {
        const int pi = (int)p;
        auto inPart  = [&](int i) {
            return mask[(size_t)i] && (rig.owner[(size_t)i] == pi || rig.base[(size_t)i] == pi);
        };
        std::vector<int> comp, sizes;
        const int nc = components(w, h, inPart, [&](int a, int b) { return label[(size_t)a] == label[(size_t)b]; },
                                  comp, &sizes);
        for (int c = 0; c < nc; ++c)
        {
            if (sizes[(size_t)c] < std::max(2, tp.minArea / 2))
                continue;
            int x0 = w, y0 = h, x1 = 0, y1 = 0, lab = -1;
            for (size_t i = 0; i < n; ++i)
                if (comp[i] == c)
                {
                    const int x = (int)(i % w), y = (int)(i / w);
                    x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x + 1), y1 = std::max(y1, y + 1);
                    lab = label[i];
                }
            auto loops = traceLoops(w, h, [&](int i) { return comp[(size_t)i] == c; }, mask, x0, y0, x1, y1);
            if (loops.empty() || lab < 0)
                continue;
            size_t outer = 0;
            for (size_t k = 1; k < loops.size(); ++k)
                if (std::abs(loops[k].area) > std::abs(loops[outer].area))
                    outer = k;
            auto convert = [&](const std::vector<Pt>& ring) {
                std::vector<Pt> rr = chaikin(simplifyRing(ring, tp.simplify), tp.smooth);
                for (auto& q : rr)
                    q = toModel(q);
                return rr;
            };
            Built b;
            b.poly.part  = pi;
            b.poly.color = argb(cent[(size_t)lab]);
            b.poly.outer = convert(loops[outer].pts);
            if (b.poly.outer.size() < 3)
                continue;
            if (signedArea(b.poly.outer) < 0)
                std::ranges::reverse(b.poly.outer);
            for (size_t k = 0; k < loops.size(); ++k)
            {
                if (k == outer || loops[k].outsideTransparent <= loops[k].outsideOpaque ||
                    std::abs(loops[k].area) < std::max(2.0, tp.minArea * 0.5))
                    continue;
                auto hole = convert(loops[k].pts);
                if (hole.size() < 3)
                    continue;
                if (signedArea(hole) > 0)
                    std::ranges::reverse(hole);
                b.poly.holes.push_back(std::move(hole));
            }
            b.area = signedArea(b.poly.outer);
            b.z    = rig.parts[p].z;
            built.push_back(std::move(b));
        }
    }
    std::ranges::stable_sort(built, [](const Built& a, const Built& b) {
        if (a.z != b.z)
            return a.z < b.z;
        if (a.poly.part != b.poly.part)
            return a.poly.part < b.poly.part;
        return a.area > b.area;
    });

    // parts in model coordinates
    m.parts.clear();
    for (auto& rp : rig.parts)
    {
        Part p = rp.part;
        if (p.role != Role::Root)
            p.pivot = toModel(p.pivot);
        m.parts.push_back(p);
    }
    // root turns around the middle (top view) or stands on the ground (side view: dying squashes downwards)
    m.parts[0].pivot = m.view == View::Side ? Pt{0.f, (cyp - (float)by1) * s} : Pt{0.f, 0.f};
    m.polys.clear();
    for (auto& b : built)
        m.polys.push_back(std::move(b.poly));
    m.bodyType = rig.bodyType;
    m.ensureRoot();
    m.triangulate();
    generateAnimations(m);

    // outline colour: the darkest cluster, darker still
    if (!cent.empty())
    {
        auto dark = *std::ranges::min_element(cent, {}, [](const std::array<float, 3>& c) { return c[0] + c[1] + c[2]; });
        for (auto& v : dark)
            v *= 0.45f;
        m.outlineColor = argb(dark);
    }
    if (info)
    {
        info->colors    = (int)cent.size();
        info->parts     = (int)m.parts.size() - 1;
        info->polys     = (int)m.polys.size();
        info->triangles = 0;
        for (auto& p : m.polys)
            info->triangles += (int)p.tris.size() / 3;
        info->workW    = w;
        info->workH    = h;
        info->bodyType = rig.bodyType;
        info->notes    = rig.notes;
    }
    return !m.polys.empty();
}

void generateAnimations(Model& m)
{
    for (auto& pa : m.poses)
        pa.tracks.clear();
    const bool side = m.view == View::Side;
    const std::string& bt = m.bodyType;
    PoseAnim& idle  = m.poses[0];
    PoseAnim& run   = m.poses[1];
    PoseAnim& fight = m.poses[2];
    PoseAnim& dead  = m.poses[3];
    idle.length     = 4.f;
    run.length      = bt == "insect" ? 0.3f : bt == "worm" ? 0.8f : bt == "biped" ? 0.6f : bt == "flyer" ? 0.4f : 0.5f;
    fight.length    = kFightLength;
    dead.length     = kDeadLength;
    const Channel fwd = side ? Channel::X : Channel::Y;

    // whole monster
    fight.tracks.push_back(keys(0, fwd, {{0, 0}, {0.3f, -1.5f}, {0.5f, 3.5f}, {0.75f, 1.f}, {1, 0}}));
    fight.tracks.push_back(keys(0, Channel::ScaleX, {{0, 0}, {0.3f, -0.05f}, {0.5f, 0.12f}, {1, 0}}));
    fight.tracks.push_back(keys(0, Channel::ScaleY, {{0, 0}, {0.3f, -0.05f}, {0.5f, 0.12f}, {1, 0}}));
    fight.tracks.push_back(keys(0, Channel::Bright, {{0, 0}, {0.42f, 0}, {0.5f, 0.35f}, {0.62f, 0}}));
    dead.tracks.push_back(keys(0, Channel::Bright, {{0, 0}, {0.03f, 0.8f}, {0.1f, 0}, {0.4f, -0.45f}, {1, -0.5f}}));
    dead.tracks.push_back(keys(0, Channel::Alpha, {{0, 0}, {0.55f, 0}, {1, -1}}));
    dead.tracks.push_back(keys(0, Channel::Rot, {{0, 0}, {0.06f, -12}, {0.2f, 5}, {0.32f, 0}}));
    if (side)
    {
        dead.tracks.push_back(keys(0, Channel::ScaleY, {{0, 0}, {0.1f, 0.08f}, {0.35f, -0.55f}, {1, -0.6f}}));
        dead.tracks.push_back(keys(0, Channel::ScaleX, {{0, 0}, {0.35f, 0.15f}, {1, 0.18f}}));
    }
    else
    {
        dead.tracks.push_back(keys(0, Channel::ScaleX, {{0, 0}, {0.1f, 0.08f}, {0.3f, -0.08f}, {1, -0.12f}}));
        dead.tracks.push_back(keys(0, Channel::ScaleY, {{0, 0}, {0.1f, 0.08f}, {0.3f, -0.08f}, {1, -0.12f}}));
    }
    if (bt == "flyer")
    {
        idle.tracks.push_back(wave(0, side ? Channel::Y : Channel::ScaleX, side ? 0.8f : 0.03f, 4));
        run.tracks.push_back(wave(0, side ? Channel::Y : Channel::ScaleY, side ? 0.8f : 0.03f, 2));
    }

    for (size_t i = 1; i < m.parts.size(); ++i)
    {
        const Part& p = m.parts[i];
        const int pi  = (int)i;
        const float sd = p.side == 0 ? 1.f : (float)p.side;
        switch (p.role)
        {
        case Role::Body:
            if (bt == "blob")
            {
                idle.tracks.push_back(wave(pi, Channel::ScaleX, 0.06f, 2));
                idle.tracks.push_back(wave(pi, Channel::ScaleY, 0.06f, 2, 0.5f));
                run.tracks.push_back(wave(pi, Channel::ScaleY, 0.15f, 1));
                run.tracks.push_back(wave(pi, Channel::ScaleX, 0.1f, 1, 0.5f));
                if (side)
                    run.tracks.push_back(keys(pi, Channel::Y, {{0, 0}, {0.25f, 1.6f}, {0.5f, 0}, {1, 0}}));
                fight.tracks.push_back(keys(pi, Channel::ScaleY, {{0, 0}, {0.3f, -0.25f}, {0.5f, 0.3f}, {1, 0}}));
                fight.tracks.push_back(keys(pi, Channel::ScaleX, {{0, 0}, {0.3f, 0.2f}, {0.5f, -0.15f}, {1, 0}}));
                dead.tracks.push_back(keys(pi, Channel::ScaleY, {{0, 0}, {0.4f, -0.6f}, {1, -0.65f}}));
                dead.tracks.push_back(keys(pi, Channel::ScaleX, {{0, 0}, {0.4f, 0.3f}, {1, 0.35f}}));
            }
            else
            {
                idle.tracks.push_back(wave(pi, Channel::ScaleX, 0.025f, 2));
                idle.tracks.push_back(wave(pi, Channel::ScaleY, 0.025f, 2, 0.5f));
                if (side)
                    run.tracks.push_back(wave(pi, Channel::Y, 0.5f, 2));
                else
                    run.tracks.push_back(wave(pi, Channel::Rot, bt == "worm" ? 10.f : 3.f, 1));
                if (bt == "worm")
                    idle.tracks.push_back(wave(pi, Channel::Rot, 4.f, 1));
            }
            break;
        case Role::Segment:
        {
            const float ph = 0.18f * p.index;
            idle.tracks.push_back(wave(pi, Channel::Rot, 5.f, 1, ph));
            run.tracks.push_back(wave(pi, Channel::Rot, 16.f, 1, ph));
            fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, (p.index % 2) ? 14.f : -14.f}, {0.55f, 0}}));
            dead.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, (p.index % 2) ? 22.f : -22.f}, {1, (p.index % 2) ? 25.f : -25.f}}));
            break;
        }
        case Role::Head:
            idle.tracks.push_back(wave(pi, Channel::Rot, 6.f, 1));
            idle.tracks.push_back(wave(pi, Channel::Rot, 3.f, 3, 0.2f));
            run.tracks.push_back(side ? wave(pi, Channel::Y, 0.4f, 2, 0.25f) : wave(pi, Channel::Rot, 4.f, 1, 0.25f));
            fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, side ? 12.f : -8.f}, {0.5f, side ? -14.f : 10.f}, {0.75f, 0}}));
            fight.tracks.push_back(keys(pi, fwd, {{0, 0}, {0.5f, 1.5f}, {1, 0}}));
            dead.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, side ? -25.f : 15.f}, {1, side ? -28.f : 18.f}}));
            break;
        case Role::Tail:
            idle.tracks.push_back(wave(pi, Channel::Rot, 10.f, 2));
            run.tracks.push_back(wave(pi, Channel::Rot, 18.f, 1, 0.5f));
            fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, side ? 30.f : 25.f}, {0.5f, side ? -20.f : -25.f}, {1, 0}}));
            dead.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, -30.f}, {1, -32.f}}));
            break;
        case Role::Leg:
        {
            float ph = 0;
            if (side)
                ph = (p.side < 0 ? 0.5f : 0.f) + (p.index % 2 ? 0.25f : 0.f);
            else
                ph = (float)((p.index + (p.side > 0 ? 1 : 0)) % 2) * 0.5f;
            idle.tracks.push_back(wave(pi, Channel::Rot, 2.5f, 2, ph));
            run.tracks.push_back(wave(pi, Channel::Rot, side ? 30.f : 24.f, 1, ph));
            if (!side && p.index == 0)
                fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, sd * 30.f}, {0.5f, -sd * 10.f}, {1, 0}}));
            else
                fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, side ? -10.f : -sd * 6.f}, {0.5f, side ? 15.f : sd * 6.f}, {1, 0}}));
            dead.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.28f, side ? sd * 40.f : -sd * 40.f}, {1, side ? sd * 44.f : -sd * 44.f}}));
            if (!side)
                dead.tracks.push_back(keys(pi, Channel::ScaleX, {{0, 0}, {0.3f, -0.3f}, {1, -0.32f}}));
            break;
        }
        case Role::Arm:
            idle.tracks.push_back(wave(pi, Channel::Rot, 4.f, 1, p.side > 0 ? 0.f : 0.5f));
            run.tracks.push_back(wave(pi, Channel::Rot, 25.f, 1, p.side > 0 ? 0.5f : 0.f));
            fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, -50.f}, {0.5f, 70.f}, {1, 0}}));
            dead.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, 40.f}, {1, 45.f}}));
            break;
        case Role::Wing:
            if (side)
            {
                idle.tracks.push_back(wave(pi, Channel::Rot, bt == "flyer" ? 25.f : 4.f, bt == "flyer" ? 8 : 2));
                run.tracks.push_back(wave(pi, Channel::Rot, 35.f, 2));
                fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, 40.f}, {0.5f, -30.f}, {1, 0}}));
                dead.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, -35.f}, {1, -40.f}}));
            }
            else
            {
                idle.tracks.push_back(wave(pi, Channel::ScaleX, bt == "flyer" ? 0.35f : 0.05f, bt == "flyer" ? 8 : 2));
                run.tracks.push_back(wave(pi, Channel::ScaleX, 0.45f, 2));
                fight.tracks.push_back(keys(pi, Channel::ScaleX, {{0, 0}, {0.3f, 0.3f}, {0.5f, -0.4f}, {1, 0}}));
                dead.tracks.push_back(keys(pi, Channel::ScaleX, {{0, 0}, {0.3f, -0.5f}, {1, -0.55f}}));
            }
            break;
        case Role::Antenna:
        case Role::Other:
        default:
            idle.tracks.push_back(wave(pi, Channel::Rot, 8.f, 4, 0.3f * p.index + 0.13f * (float)i));
            run.tracks.push_back(wave(pi, Channel::Rot, 10.f, 2, 0.13f * (float)i));
            fight.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, 12.f}, {0.5f, -12.f}, {1, 0}}));
            dead.tracks.push_back(keys(pi, Channel::Rot, {{0, 0}, {0.3f, -20.f}, {1, -22.f}}));
            break;
        }
    }
    m.fixPoseLengths();
}

float coverage(const Model& m)
{
    double a = 0;
    for (auto& p : m.polys)
    {
        if (p.part < 0 || p.part >= (int)m.parts.size())
            continue;
        double pa = signedArea(p.outer);
        for (auto& h : p.holes)
            pa += signedArea(h);
        a += std::max(0.0, pa);
    }
    // polygons of different colours sit side by side, the overlaps (appendage seams) are small
    return (float)std::clamp(a / (kBox * kBox), 0.0, 1.0);
}

BehaviorCfg suggestBehavior(const Model& m)
{
    BehaviorCfg b = m.behavior;
    int legs = 0, wings = 0;
    bool tail = false;
    for (auto& p : m.parts)
    {
        legs += p.role == Role::Leg ? 1 : 0;
        wings += p.role == Role::Wing ? 1 : 0;
        tail = tail || p.role == Role::Tail;
    }
    const float cov = coverage(m);
    const std::string& bt = m.bodyType;
    b.aggro = 0;
    if (bt == "flyer" || wings > 0)
    {
        b.type  = Behavior::HitAndRun;
        b.aggro = 6;
    }
    else if (bt == "insect" && legs >= 8)
    {
        b.type  = Behavior::Ambush;  // spiders lie in wait
        b.aggro = 3;
    }
    else if (bt == "insect")
    {
        b.type    = Behavior::Pack;
        b.packMin = 2;
        b.aggro   = 5;
    }
    else if (bt == "worm")
    {
        b.type  = Behavior::Ambush;
        b.aggro = 2;
    }
    else if (bt == "blob")
    {
        b.type   = Behavior::Wander;
        b.wander = 50;
    }
    else if (bt == "biped")
    {
        b.type   = Behavior::Guard;
        b.radius = 4;
        b.aggro  = 4;
    }
    else if (bt == "quadruped" && tail && cov > 0.25f)
    {
        b.type  = Behavior::Chase;  // big predators
        b.aggro = 6;
    }
    else if (bt == "quadruped")
    {
        b.type    = Behavior::Pack;
        b.packMin = 2;
        b.aggro   = 5;
    }
    else
        b.type = Behavior::Chase;
    if (cov < 0.12f && b.type != Behavior::Pack)  // tiny things run when hurt
    {
        b.type   = Behavior::Coward;
        b.fleeHp = 40;
        b.aggro  = std::max(b.aggro, 3);
    }
    return b;
}

void suggestStats(Model& m)
{
    const float cov = coverage(m);
    int legs = 0, wings = 0;
    for (auto& p : m.parts)
        legs += p.role == Role::Leg ? 1 : 0, wings += p.role == Role::Wing ? 1 : 0;
    auto& g     = m.game;
    const int l = std::clamp(g.level, 1, 20);
    const float size = 0.5f + cov * 2.f;  // ~0.6 small .. ~2 huge
    g.hitpoints = std::max(3, (int)std::lround((6 + 5 * l) * size));
    g.attack    = std::clamp((int)std::lround(30 + 4 * l + (legs >= 6 ? 8 : 0)), 10, 95);
    g.defense   = std::clamp((int)std::lround(15 + 3 * l + (wings ? 10 : 0) - cov * 10), 5, 90);
    g.strength  = std::max(1, (int)std::lround((2 + l) * (0.6f + cov)));
    g.armor     = m.bodyType == "insect" ? 1 + l / 4 : l / 5;
    g.speed     = wings || m.bodyType == "insect" ? 2 : 1;
    g.flying    = wings > 0;
}

}  // namespace pb::mon
