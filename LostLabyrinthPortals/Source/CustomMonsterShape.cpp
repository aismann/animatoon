// Lost Labyrinth: Portals - Axmol port
// Monster editor models as DrawNode, see CustomMonsterShape.h.
#include "CustomMonsterShape.h"

#include <algorithm>
#include <vector>

using namespace ax;

namespace custommonster
{
namespace
{
Color toColor(uint32_t argb, float bright, float alpha)
{
    float r = ((argb >> 16) & 255) / 255.f, g = ((argb >> 8) & 255) / 255.f, b = (argb & 255) / 255.f;
    const float a = ((argb >> 24) & 255) / 255.f * std::clamp(alpha, 0.f, 1.f);
    bright        = std::clamp(bright, -1.f, 1.f);
    if (bright > 0)
    {
        r += (1.f - r) * bright;
        g += (1.f - g) * bright;
        b += (1.f - b) * bright;
    }
    else if (bright < 0)
    {
        r *= 1.f + bright;
        g *= 1.f + bright;
        b *= 1.f + bright;
    }
    return Color(r, g, b, a);
}

// drawSegment draws thickness * 0.5 wide; exactly 1.0 would become a hairline
float segThickness(float width)
{
    const float t = width * 2.f;
    return t == 1.f ? 1.01f : t;
}
}  // namespace

void draw(DrawNode* d, const pb::mon::Model& m, pb::CreaturePose pose, float t, float alpha, bool mirror)
{
    d->clear();
    if (m.polys.empty())
        return;
    thread_local std::vector<pb::mon::PartXf> xf;
    thread_local std::vector<Vec2> pts;
    pb::mon::evaluate(m, (int)pose, t, xf);
    const float half = kSize * 0.5f;
    auto toNode      = [&](const pb::mon::PartXf& w, pb::mon::Pt p) {
        const pb::mon::Pt q = pb::mon::apply(w, p);
        return Vec2(half + (mirror ? -q.x : q.x), half + q.y);
    };
    auto partOf = [&](const pb::mon::Poly& p) -> const pb::mon::PartXf& {
        static const pb::mon::PartXf identity;
        return p.part >= 0 && p.part < (int)xf.size() ? xf[(size_t)p.part] : identity;
    };

    // 1. ink outline around everything
    if (m.outline > 0.01f)
        for (const auto& p : m.polys)
        {
            const auto& w = partOf(p);
            const float a = alpha * w.alpha;
            if (a <= 0.01f)
                continue;
            const Color c = toColor(m.outlineColor, std::min(w.bright, 0.f), a);
            const size_t n = p.outer.size();
            for (size_t i = 0; i < n; ++i)
                d->drawSegment(toNode(w, p.outer[i]), toNode(w, p.outer[(i + 1) % n]), segThickness(m.outline), c);
        }
    // 2. fills (+ seam stroke in the same colour)
    for (const auto& p : m.polys)
    {
        const auto& w = partOf(p);
        const float a = alpha * w.alpha;
        if (a <= 0.01f || p.tris.size() < 3)
            continue;
        const Color c = toColor(p.color, w.bright, a);
        pts.resize(p.pts.size());
        for (size_t i = 0; i < p.pts.size(); ++i)
            pts[i] = toNode(w, p.pts[i]);
        const Color c3[3] = {c, c, c};
        for (size_t i = 0; i + 2 < p.tris.size(); i += 3)
        {
            const Vec2 tri[3] = {pts[p.tris[i]], pts[p.tris[i + 1]], pts[p.tris[i + 2]]};
            d->drawColoredTriangle(tri, c3);
        }
        if (m.seam > 0.01f)
        {
            const size_t n = p.outer.size();
            for (size_t i = 0; i < n; ++i)
                d->drawSegment(pts[i], pts[(i + 1) % n], segThickness(m.seam), c);
        }
    }
}
}  // namespace custommonster
