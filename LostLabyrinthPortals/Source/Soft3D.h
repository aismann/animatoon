// Lost Labyrinth: Portals - Axmol port
// Soft3D: a tiny software 3D renderer for ax::DrawNode, used by the 3D monsters (CrystalShape, Spider3DShape).
// Meshes (vertices + triangles) -> rotate / move -> turn for the facing (yaw) -> tilted camera with
// perspective -> back-face culling -> flat lighting per face -> sorted far to near -> drawColoredTriangle.
// Everything is plain DrawNode geometry, so MainScene can bake the frames like the other creatures.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

#include "axmol/axmol.h"

namespace soft3d
{
using ax::Color;
using ax::DrawNode;
using ax::Vec2;

constexpr float kPi  = std::numbers::pi_v<float>;
constexpr float kTau = 2.f * kPi;

// ---------------------------------------------------------------- 3D math
struct V3
{
    float x = 0, y = 0, z = 0;
};
constexpr V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr V3 operator*(V3 a, float f) { return {a.x * f, a.y * f, a.z * f}; }
constexpr float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 normalized(V3 a)
{
    const float l = std::sqrt(dot(a, a));
    return l > 1e-6f ? a * (1.f / l) : V3{0, 0, 1};
}

// rotation matrix (rows)
struct M3
{
    V3 r0{1, 0, 0}, r1{0, 1, 0}, r2{0, 0, 1};
    V3 operator*(V3 v) const { return {dot(r0, v), dot(r1, v), dot(r2, v)}; }
};
inline M3 mul(const M3& a, const M3& b)
{
    const V3 c0{b.r0.x, b.r1.x, b.r2.x}, c1{b.r0.y, b.r1.y, b.r2.y}, c2{b.r0.z, b.r1.z, b.r2.z};
    return {{dot(a.r0, c0), dot(a.r0, c1), dot(a.r0, c2)},
            {dot(a.r1, c0), dot(a.r1, c1), dot(a.r1, c2)},
            {dot(a.r2, c0), dot(a.r2, c1), dot(a.r2, c2)}};
}
inline M3 rotZ(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{c, -s, 0}, {s, c, 0}, {0, 0, 1}};
}
inline M3 rotX(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{1, 0, 0}, {0, c, -s}, {0, s, c}};
}
inline M3 rotY(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{c, 0, s}, {0, 1, 0}, {-s, 0, c}};
}

// ---------------------------------------------------------------- meshes
struct Mesh3D
{
    std::vector<V3> v;
    std::vector<std::array<int, 3>> tri;  // counter-clockwise seen from outside
};

// double pyramid with n sides: radius r, tip heights top / bottom (bottom < 0)
inline Mesh3D bipyramid(int n, float r, float top, float bottom)
{
    Mesh3D m;
    for (int i = 0; i < n; ++i)
    {
        const float a = kTau * i / n;
        m.v.push_back({std::cos(a) * r, std::sin(a) * r, 0});
    }
    m.v.push_back({0, 0, top});
    m.v.push_back({0, 0, bottom});
    for (int i = 0; i < n; ++i)
    {
        const int j = (i + 1) % n;
        m.tri.push_back({i, j, n});      // upper half
        m.tri.push_back({j, i, n + 1});  // lower half
    }
    return m;
}


// box with edges w (x), l (y), h (z), centred on the origin
inline Mesh3D box(float w, float l, float h)
{
    Mesh3D m;
    for (int i = 0; i < 8; ++i)
        m.v.push_back({(i & 1 ? 0.5f : -0.5f) * w, (i & 2 ? 0.5f : -0.5f) * l, (i & 4 ? 0.5f : -0.5f) * h});
    // faces counter-clockwise seen from outside
    const int q[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    for (const auto& f : q)
    {
        m.tri.push_back({f[0], f[1], f[2]});
        m.tri.push_back({f[0], f[2], f[3]});
    }
    return m;
}

// cylinder / cone along z with n sides: radius rb at z = -h/2, rt at z = +h/2 (rt 0 = cone)
inline Mesh3D cylinder(int n, float rb, float rt, float h)
{
    Mesh3D m;
    for (int i = 0; i < n; ++i)
    {
        const float a = kTau * i / n;
        m.v.push_back({std::cos(a) * rb, std::sin(a) * rb, -h * 0.5f});
        m.v.push_back({std::cos(a) * rt, std::sin(a) * rt, h * 0.5f});
    }
    m.v.push_back({0, 0, -h * 0.5f});
    m.v.push_back({0, 0, h * 0.5f});
    const int cb = 2 * n, ct = 2 * n + 1;
    for (int i = 0; i < n; ++i)
    {
        const int j = (i + 1) % n;
        m.tri.push_back({2 * i, 2 * j, 2 * j + 1});
        m.tri.push_back({2 * i, 2 * j + 1, 2 * i + 1});
        m.tri.push_back({cb, 2 * j, 2 * i});
        m.tri.push_back({ct, 2 * i + 1, 2 * j + 1});
    }
    return m;
}

// tube with four sides from a (radius ra) to b (radius rb), e.g. a leg segment
inline Mesh3D tube(V3 a, V3 b, float ra, float rb)
{
    Mesh3D m;
    const V3 axis = normalized(b - a);
    V3 side       = cross(axis, V3{0, 0, 1});
    if (dot(side, side) < 1e-4f)
        side = V3{1, 0, 0};
    side          = normalized(side);
    const V3 up   = cross(side, axis);
    for (int i = 0; i < 4; ++i)
    {
        const float an = kPi * 0.5f * i + kPi * 0.25f;
        const V3 off   = side * std::cos(an) + up * std::sin(an);
        m.v.push_back(a + off * ra);
        m.v.push_back(b + off * rb);
    }
    for (int i = 0; i < 4; ++i)
    {
        const int j = (i + 1) % 4;
        const int a0 = 2 * i, b0 = 2 * i + 1, a1 = 2 * j, b1 = 2 * j + 1;
        m.tri.push_back({a0, a1, b1});
        m.tri.push_back({a0, b1, b0});
    }
    // end caps
    m.tri.push_back({0, 6, 4});
    m.tri.push_back({0, 4, 2});
    m.tri.push_back({1, 3, 5});
    m.tri.push_back({1, 5, 7});
    return m;
}

// ellipsoid with radii rx, ry, rz from `seg` slices and `rings` rings (low poly, faceted)
inline Mesh3D ellipsoid(float rx, float ry, float rz, int seg = 8, int rings = 5)
{
    Mesh3D m;
    m.v.push_back({0, 0, rz});
    for (int r = 1; r < rings; ++r)
    {
        const float th = kPi * r / rings;
        for (int s = 0; s < seg; ++s)
        {
            const float ph = kTau * s / seg;
            m.v.push_back({std::sin(th) * std::cos(ph) * rx, std::sin(th) * std::sin(ph) * ry, std::cos(th) * rz});
        }
    }
    m.v.push_back({0, 0, -rz});
    const int bottom = (int)m.v.size() - 1;
    for (int s = 0; s < seg; ++s)
        m.tri.push_back({0, 1 + s, 1 + (s + 1) % seg});
    for (int r = 0; r + 2 < rings; ++r)
        for (int s = 0; s < seg; ++s)
        {
            const int a = 1 + r * seg + s, b = 1 + r * seg + (s + 1) % seg;
            const int c = a + seg, d = b + seg;
            m.tri.push_back({a, c, d});
            m.tri.push_back({a, d, b});
        }
    const int last = 1 + (rings - 2) * seg;
    for (int s = 0; s < seg; ++s)
        m.tri.push_back({last + s, bottom, last + (s + 1) % seg});
    return m;
}

constexpr float kCamera = 70.f;  // camera distance (perspective strength)
// the camera looks down at the floor tilted by this angle (0 = straight from above), so the height of the
// crystal is visible; it stays the same for every facing because the model is turned, not the node
constexpr float kPitch = 0.62f;
inline const V3 kLight = normalized({-0.45f, 0.35f, 0.82f});  // from the upper left, above

struct Face
{
    std::array<Vec2, 3> p;
    float depth;  // mean z: higher = nearer to the camera
    Color c;
};

struct Scene3D
{
    std::vector<Face> faces;
    Vec2 center;  // floor point (x 0, y 0, z 0) on the node
    M3 yaw;              // facing: the whole model is turned, the light stays fixed
    float shine = 0.8f;  // strength of the highlight (crystal 0.8, chitin less)
    float zoom  = 1.f;   // size on the node (the model units stay the same)
    float pitch = kPitch;  // camera tilt (the mesh editor lets the user change it)

    Vec2 project(V3 w) const { return projectTurned(yaw * w); }
    float depthOf(V3 w) const { return w.z * std::cos(pitch) - w.y * std::sin(pitch); }
    Vec2 projectTurned(V3 w) const
    {
        const float sy = w.y * std::cos(pitch) + w.z * std::sin(pitch);
        const float s  = kCamera / (kCamera - std::min(depthOf(w), kCamera - 5.f));
        return center + Vec2(w.x * s * zoom, sy * s * zoom);
    }

    // adds the mesh rotated by rot, moved to pos; face colour = base * light
    void add(const Mesh3D& m, const M3& rot, V3 pos, Color base, float glow, float scale = 1.f)
    {
        std::vector<V3> w(m.v.size());
        for (size_t i = 0; i < m.v.size(); ++i)
            w[i] = rot * (m.v[i] * scale) + pos;
        for (const auto& t : m.tri)
            addTri(w[t[0]], w[t[1]], w[t[2]], base, glow);
    }

    void addTri(V3 a, V3 b, V3 c, Color base, float glow)
    {
        a = yaw * a;
        b = yaw * b;
        c = yaw * c;
        const Vec2 pa = projectTurned(a), pb = projectTurned(b), pc = projectTurned(c);
        // back-face culling on the projected winding (camera looks down -z)
        if ((pb.x - pa.x) * (pc.y - pa.y) - (pb.y - pa.y) * (pc.x - pa.x) <= 0.f)
            return;
        const V3 n      = normalized(cross(b - a, c - a));
        const float dif = std::max(0.f, dot(n, kLight));
        // crystal: some ambient, strong diffuse, a sharp highlight on faces turned to the light
        const float spec = std::pow(std::max(0.f, dot(n, normalized(kLight + V3{0, 0, 1}))), 12.f);
        const float l    = 0.38f + 0.75f * dif + glow;
        Color col(std::min(1.f, base.r * l + spec * shine), std::min(1.f, base.g * l + spec * shine),
                  std::min(1.f, base.b * l + spec * shine), base.a);
        faces.push_back({{pa, pb, pc}, (depthOf(a) + depthOf(b) + depthOf(c)) / 3.f, col});
    }

    void flush(DrawNode* d)
    {
        std::stable_sort(faces.begin(), faces.end(), [](const Face& x, const Face& y) { return x.depth < y.depth; });
        for (const auto& f : faces)
        {
            const Color c3[3] = {f.c, f.c, f.c};
            d->drawColoredTriangle(f.p.data(), c3);
        }
        faces.clear();
    }
};

inline float smooth01(float x)
{
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
}
}  // namespace soft3d
