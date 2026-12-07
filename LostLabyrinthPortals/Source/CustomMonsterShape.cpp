// Lost Labyrinth: Portals - Axmol port
// Monster editor models as DrawNode, see CustomMonsterShape.h.
#include "CustomMonsterShape.h"
#include "Soft3D.h"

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

// ---------------------------------------------------------------- mesh models (View::Mesh)
namespace
{
using soft3d::M3;
using soft3d::V3;

struct Xf3
{
    M3 m;
    V3 t;
    float bright = 0, alpha = 1;
};

M3 scaleM(float x, float y, float z)
{
    return {{x, 0, 0}, {0, y, 0}, {0, 0, z}};
}
M3 eulerDeg(float rx, float ry, float rz)
{
    constexpr float k = soft3d::kPi / 180.f;
    return soft3d::mul(soft3d::rotZ(rz * k), soft3d::mul(soft3d::rotY(ry * k), soft3d::rotX(rx * k)));
}

// world transforms of all parts, like pb::mon::evaluate but in 3D (Rot = around z, RotX / RotY, X / Y / Z)
void evaluate3D(const pb::mon::Model& m, int pose, float t, std::vector<Xf3>& out)
{
    using pb::mon::Channel;
    pose = std::clamp(pose, 0, pb::mon::kPoses - 1);
    t    = std::max(t, 0.f);
    if (pose == 2 && t >= pb::mon::kFightLength)
    {
        pose = 0;
        t -= pb::mon::kFightLength;
    }
    const auto& pa  = m.poses[(size_t)pose];
    const float len = std::max(pa.length, 0.01f);
    const bool loop = pb::mon::poseLoops(pose);
    const float u   = loop ? std::fmod(t, len) / len : std::clamp(t / len, 0.f, 1.f);
    const size_t n  = m.parts.size();
    std::vector<std::array<float, (size_t)Channel::COUNT>> vals(n);
    for (auto& v : vals)
        v.fill(0.f);
    for (const auto& tr : pa.tracks)
        if (tr.part >= 0 && tr.part < (int)n)
            vals[(size_t)tr.part][(size_t)tr.ch] += pb::mon::trackValue(tr, u, loop);
    out.assign(n, Xf3{});
    for (size_t i = 0; i < n; ++i)
    {
        const auto& v = vals[i];
        const auto& p = m.parts[i];
        const V3 pv{p.pivot.x, p.pivot.y, p.pivotZ};
        const M3 l = soft3d::mul(eulerDeg(v[(size_t)Channel::RotX], v[(size_t)Channel::RotY], v[(size_t)Channel::Rot]),
                                 scaleM(1.f + v[(size_t)Channel::ScaleX], 1.f + v[(size_t)Channel::ScaleY], 1.f));
        const V3 lt = pv + V3{v[(size_t)Channel::X], v[(size_t)Channel::Y], v[(size_t)Channel::Z]} - l * pv;
        Xf3 w;
        if (p.parent >= 0 && p.parent < (int)i)
        {
            const Xf3& par = out[(size_t)p.parent];
            w.m      = soft3d::mul(par.m, l);
            w.t      = par.m * lt + par.t;
            w.bright = par.bright;
            w.alpha  = par.alpha;
        }
        else
            w.m = l, w.t = lt;
        w.bright += v[(size_t)Channel::Bright];
        w.alpha *= std::clamp(1.f + v[(size_t)Channel::Alpha], 0.f, 1.f);
        out[i] = w;
    }
}

soft3d::Mesh3D unitMesh(const pb::mon::Solid& so)
{
    using pb::mon::Prim;
    const int n = std::clamp(so.detail, 3, 16);
    switch (so.prim)
    {
    case Prim::Sphere: return soft3d::ellipsoid(0.5f, 0.5f, 0.5f, n, std::max(3, n / 2 + 1));
    case Prim::Cylinder: return soft3d::cylinder(n, 0.5f, 0.5f * std::max(0.f, so.taper), 1.f);
    case Prim::Pyramid: return soft3d::bipyramid(n, 0.5f, 0.5f, -0.5f * std::clamp(so.taper, 0.f, 2.f));
    default: return soft3d::box(1.f, 1.f, 1.f);
    }
}

void drawMesh(DrawNode* d, const pb::mon::Model& m, pb::CreaturePose pose, float t, float alpha, int facing,
              const MeshView* view)
{
    thread_local std::vector<Xf3> xf;
    evaluate3D(m, (int)pose, t, xf);
    soft3d::Scene3D sc;
    sc.center = Vec2(kSize * 0.5f, kSize * 0.5f - 3.f);
    sc.yaw    = soft3d::rotZ(view ? -view->yaw : -soft3d::kPi * 0.5f * (facing & 3));
    if (view)
        sc.pitch = std::clamp(view->pitch, 0.f, 1.5f);
    sc.shine = std::clamp(m.shine, 0.f, 1.f);
    // shadow on the floor
    d->drawSolidCircle(sc.project({0, 0, 0}), 1.f, 0.f, 24, 9.f, 9.f * std::cos(sc.pitch),
                       Color(0, 0, 0, 0.25f * alpha));
    std::vector<V3> w;
    for (const auto& so : m.solids)
    {
        static const Xf3 identity;
        const Xf3& px = so.part >= 0 && so.part < (int)xf.size() ? xf[(size_t)so.part] : identity;
        const float a = alpha * px.alpha;
        if (a <= 0.01f)
            continue;
        const soft3d::Mesh3D mesh = unitMesh(so);
        const M3 sm = soft3d::mul(eulerDeg(so.rx, so.ry, so.rz), scaleM(so.sx, so.sy, so.sz));
        const V3 sp{so.x, so.y, so.z};
        w.resize(mesh.v.size());
        for (size_t i = 0; i < mesh.v.size(); ++i)
            w[i] = px.m * (sm * mesh.v[i] + sp) + px.t;
        const Color c = toColor(so.color, px.bright, a);
        for (const auto& tr : mesh.tri)
            sc.addTri(w[(size_t)tr[0]], w[(size_t)tr[1]], w[(size_t)tr[2]], c, 0.f);
    }
    sc.flush(d);
}
}  // namespace

void draw(DrawNode* d, const pb::mon::Model& m, pb::CreaturePose pose, float t, float alpha, bool mirror, int facing,
          const MeshView* view)
{
    d->clear();
    if (m.view == pb::mon::View::Mesh)
    {
        drawMesh(d, m, pose, t, alpha, facing, view);
        return;
    }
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
