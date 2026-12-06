// Lost Labyrinth: Portals - monster editor models, see MonsterModel.h
#include "pb/MonsterModel.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <format>
#include <numbers>

#include "pb/Xml.h"

namespace pb::mon
{
namespace
{
constexpr float kPi = std::numbers::pi_v<float>;

constexpr std::array<std::string_view, (size_t)Role::COUNT> kRoleNames = {
    "root", "body", "head", "tail", "leg", "arm", "wing", "antenna", "segment", "other"};
constexpr std::array<std::string_view, (size_t)Channel::COUNT> kChannelNames = {
    "rot", "x", "y", "scale_x", "scale_y", "bright", "alpha", "rot_x", "rot_y", "z"};
constexpr std::array<std::string_view, (size_t)Prim::COUNT> kPrimNames = {"box", "sphere", "cylinder", "pyramid"};
constexpr std::array<std::string_view, (size_t)Behavior::COUNT> kBehaviorNames = {
    "chase", "coward", "hit_and_run", "keep_distance", "wander", "guard", "ambush", "pack"};
constexpr std::array<std::string_view, kPoses> kPoseNames = {"idle", "run", "fight", "dead"};

std::string num(float v)
{
    std::string s = std::format("{:.3f}", v);
    while (!s.empty() && s.back() == '0')
        s.pop_back();
    if (!s.empty() && s.back() == '.')
        s.pop_back();
    if (s == "-0" || s.empty())
        s = "0";
    return s;
}
float toF(const std::string& s, float def = 0)
{
    if (s.empty())
        return def;
    char* end     = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    return end == s.c_str() ? def : v;
}
int toI(const std::string& s, int def = 0)
{
    if (s.empty())
        return def;
    return (int)std::lround(toF(s, (float)def));
}
std::string hex(uint32_t c)
{
    return std::format("{:08x}", c);
}
uint32_t fromHex(const std::string& s, uint32_t def)
{
    if (s.empty())
        return def;
    char* end            = nullptr;
    const unsigned long v = std::strtoul(s.c_str(), &end, 16);
    if (end == s.c_str())
        return def;
    return s.size() <= 6 ? (uint32_t)v | 0xff000000u : (uint32_t)v;
}
bool yes(const std::string& s)
{
    return s == "yes" || s == "1" || s == "true";
}

std::string ringText(const std::vector<Pt>& r)
{
    std::string s;
    for (auto& p : r)
    {
        if (!s.empty())
            s += ' ';
        s += num(p.x) + "," + num(p.y);
    }
    return s;
}
std::vector<Pt> parseRing(const std::string& s)
{
    std::vector<Pt> r;
    size_t i = 0;
    while (i < s.size())
    {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t'))
            ++i;
        if (i >= s.size())
            break;
        size_t e = s.find_first_of(" \n\r\t", i);
        if (e == std::string::npos)
            e = s.size();
        const std::string tok = s.substr(i, e - i);
        const size_t comma    = tok.find(',');
        if (comma != std::string::npos)
            r.push_back({toF(tok.substr(0, comma)), toF(tok.substr(comma + 1))});
        i = e;
    }
    return r;
}

// ------------------------------------------------------------------ ear clipping (port of mapbox/earcut, ISC licence)
struct ENode
{
    int i   = 0;
    float x = 0, y = 0;
    ENode* prev  = nullptr;
    ENode* next  = nullptr;
    bool steiner = false;
};

class Earcut
{
public:
    std::deque<ENode> nodes;  // stable addresses
    std::vector<uint16_t>* out = nullptr;

    ENode* create(int i, float x, float y)
    {
        nodes.push_back(ENode{i, x, y});
        return &nodes.back();
    }
    ENode* insert(int i, float x, float y, ENode* last)
    {
        ENode* p = create(i, x, y);
        if (!last)
            p->prev = p->next = p;
        else
        {
            p->next          = last->next;
            p->prev          = last;
            last->next->prev = p;
            last->next       = p;
        }
        return p;
    }
    static void remove(ENode* p)
    {
        p->next->prev = p->prev;
        p->prev->next = p->next;
    }
    static float area(const ENode* p, const ENode* q, const ENode* r)
    {
        return (q->y - p->y) * (r->x - q->x) - (q->x - p->x) * (r->y - q->y);
    }
    static bool equals(const ENode* a, const ENode* b) { return a->x == b->x && a->y == b->y; }
    static bool pointInTriangle(float ax, float ay, float bx, float by, float cx, float cy, float px, float py)
    {
        return (cx - px) * (ay - py) >= (ax - px) * (cy - py) && (ax - px) * (by - py) >= (bx - px) * (ay - py) &&
               (bx - px) * (cy - py) >= (cx - px) * (by - py);
    }
    static int sign(float v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
    static bool onSegment(const ENode* p, const ENode* q, const ENode* r)
    {
        return q->x <= std::max(p->x, r->x) && q->x >= std::min(p->x, r->x) && q->y <= std::max(p->y, r->y) &&
               q->y >= std::min(p->y, r->y);
    }
    static bool intersects(const ENode* p1, const ENode* q1, const ENode* p2, const ENode* q2)
    {
        const int o1 = sign(area(p1, q1, p2)), o2 = sign(area(p1, q1, q2));
        const int o3 = sign(area(p2, q2, p1)), o4 = sign(area(p2, q2, q1));
        if (o1 != o2 && o3 != o4)
            return true;
        if (o1 == 0 && onSegment(p1, p2, q1))
            return true;
        if (o2 == 0 && onSegment(p1, q2, q1))
            return true;
        if (o3 == 0 && onSegment(p2, p1, q2))
            return true;
        if (o4 == 0 && onSegment(p2, q1, q2))
            return true;
        return false;
    }
    static bool intersectsPolygon(const ENode* a, const ENode* b)
    {
        const ENode* p = a;
        do
        {
            if (p->i != a->i && p->next->i != a->i && p->i != b->i && p->next->i != b->i &&
                intersects(p, p->next, a, b))
                return true;
            p = p->next;
        } while (p != a);
        return false;
    }
    static bool locallyInside(const ENode* a, const ENode* b)
    {
        return area(a->prev, a, a->next) < 0 ? area(a, b, a->next) >= 0 && area(a, a->prev, b) >= 0
                                             : area(a, b, a->prev) < 0 || area(a, a->next, b) < 0;
    }
    static bool middleInside(const ENode* a, const ENode* b)
    {
        const ENode* p = a;
        bool inside    = false;
        const float px = (a->x + b->x) / 2, py = (a->y + b->y) / 2;
        do
        {
            if (((p->y > py) != (p->next->y > py)) && p->next->y != p->y &&
                (px < (p->next->x - p->x) * (py - p->y) / (p->next->y - p->y) + p->x))
                inside = !inside;
            p = p->next;
        } while (p != a);
        return inside;
    }
    static bool isValidDiagonal(const ENode* a, const ENode* b)
    {
        return a->next->i != b->i && a->prev->i != b->i && !intersectsPolygon(a, b) &&
               ((locallyInside(a, b) && locallyInside(b, a) && middleInside(a, b) &&
                 (area(a->prev, a, b->prev) != 0 || area(a, b->prev, b) != 0)) ||
                (equals(a, b) && area(a->prev, a, a->next) > 0 && area(b->prev, b, b->next) > 0));
    }
    static bool sectorContainsSector(const ENode* m, const ENode* p)
    {
        return area(m->prev, m, p->prev) < 0 && area(p->next, m, m->next) < 0;
    }

    ENode* split(ENode* a, ENode* b)
    {
        ENode* a2 = create(a->i, a->x, a->y);
        ENode* b2 = create(b->i, b->x, b->y);
        ENode* an = a->next;
        ENode* bp = b->prev;
        a->next   = b;
        b->prev   = a;
        a2->next  = an;
        an->prev  = a2;
        b2->next  = a2;
        a2->prev  = b2;
        bp->next  = b2;
        b2->prev  = bp;
        return b2;
    }

    // outer ring counter-clockwise (y up), holes clockwise
    ENode* list(const std::vector<Pt>& pts, int start, int end, bool ccw)
    {
        double sum = 0;
        for (int i = start, j = end - 1; i < end; j = i++)
            sum += ((double)pts[j].x - pts[i].x) * ((double)pts[i].y + pts[j].y);
        ENode* last = nullptr;
        if (ccw == (sum > 0))
            for (int i = start; i < end; ++i)
                last = insert(i, pts[i].x, pts[i].y, last);
        else
            for (int i = end - 1; i >= start; --i)
                last = insert(i, pts[i].x, pts[i].y, last);
        if (last && equals(last, last->next))
        {
            remove(last);
            last = last->next;
        }
        return last;
    }

    static ENode* filter(ENode* start, ENode* end = nullptr)
    {
        if (!start)
            return start;
        if (!end)
            end = start;
        ENode* p = start;
        bool again;
        do
        {
            again = false;
            if (!p->steiner && (equals(p, p->next) || area(p->prev, p, p->next) == 0))
            {
                remove(p);
                p = end = p->prev;
                if (p == p->next)
                    break;
                again = true;
            }
            else
                p = p->next;
        } while (again || p != end);
        return end;
    }

    static bool isEar(const ENode* ear)
    {
        const ENode *a = ear->prev, *b = ear, *c = ear->next;
        if (area(a, b, c) >= 0)
            return false;  // reflex
        const float x0 = std::min({a->x, b->x, c->x}), x1 = std::max({a->x, b->x, c->x});
        const float y0 = std::min({a->y, b->y, c->y}), y1 = std::max({a->y, b->y, c->y});
        const ENode* p = c->next;
        while (p != a)
        {
            if (p->x >= x0 && p->x <= x1 && p->y >= y0 && p->y <= y1 &&
                !(p->x == a->x && p->y == a->y) &&
                pointInTriangle(a->x, a->y, b->x, b->y, c->x, c->y, p->x, p->y) && area(p->prev, p, p->next) >= 0)
                return false;
            p = p->next;
        }
        return true;
    }

    void emit(const ENode* a, const ENode* b, const ENode* c)
    {
        out->push_back((uint16_t)a->i);
        out->push_back((uint16_t)b->i);
        out->push_back((uint16_t)c->i);
    }

    ENode* cure(ENode* start)
    {
        ENode* p = start;
        do
        {
            ENode* a = p->prev;
            ENode* b = p->next->next;
            if (!equals(a, b) && intersects(a, p, p->next, b) && locallyInside(a, b) && locallyInside(b, a))
            {
                emit(a, p, b);
                remove(p);
                remove(p->next);
                p = start = b;
            }
            p = p->next;
        } while (p != start);
        return filter(p);
    }

    void splitEarcut(ENode* start, int depth)
    {
        ENode* a = start;
        do
        {
            ENode* b = a->next->next;
            while (b != a->prev)
            {
                if (a->i != b->i && isValidDiagonal(a, b))
                {
                    ENode* c = split(a, b);
                    a        = filter(a, a->next);
                    c        = filter(c, c->next);
                    linked(a, 0, depth + 1);
                    linked(c, 0, depth + 1);
                    return;
                }
                b = b->next;
            }
            a = a->next;
        } while (a != start);
    }

    void linked(ENode* ear, int pass, int depth)
    {
        if (!ear || depth > 64)
            return;
        ENode* stop = ear;
        while (ear->prev != ear->next)
        {
            ENode* prev = ear->prev;
            ENode* next = ear->next;
            if (isEar(ear))
            {
                emit(prev, ear, next);
                remove(ear);
                ear  = next->next;
                stop = next->next;
                continue;
            }
            ear = next;
            if (ear == stop)
            {
                if (pass == 0)
                    linked(filter(ear), 1, depth);
                else if (pass == 1)
                    linked(cure(filter(ear)), 2, depth);
                else
                    splitEarcut(ear, depth);
                break;
            }
        }
    }

    static ENode* leftmost(ENode* start)
    {
        ENode* p = start;
        ENode* l = start;
        do
        {
            if (p->x < l->x || (p->x == l->x && p->y < l->y))
                l = p;
            p = p->next;
        } while (p != start);
        return l;
    }

    static ENode* bridge(const ENode* hole, ENode* outer)
    {
        ENode* p       = outer;
        const float hx = hole->x, hy = hole->y;
        float qx       = -1e30f;
        ENode* m       = nullptr;
        do
        {
            if (hy <= p->y && hy >= p->next->y && p->next->y != p->y)
            {
                const float x = p->x + (hy - p->y) * (p->next->x - p->x) / (p->next->y - p->y);
                if (x <= hx && x > qx)
                {
                    qx = x;
                    m  = p->x < p->next->x ? p : p->next;
                    if (x == hx)
                        return m;
                }
            }
            p = p->next;
        } while (p != outer);
        if (!m)
            return nullptr;
        ENode* stop    = m;
        const float mx = m->x, my = m->y;
        float tanMin   = 1e30f;
        p              = m;
        do
        {
            if (hx >= p->x && p->x >= mx && hx != p->x &&
                pointInTriangle(hy < my ? hx : qx, hy, mx, my, hy < my ? qx : hx, hy, p->x, p->y))
            {
                const float tan = std::abs(hy - p->y) / (hx - p->x);
                if (locallyInside(p, hole) &&
                    (tan < tanMin || (tan == tanMin && (p->x > m->x || (p->x == m->x && sectorContainsSector(m, p))))))
                {
                    m      = p;
                    tanMin = tan;
                }
            }
            p = p->next;
        } while (p != stop);
        return m;
    }
};
}  // namespace

// ------------------------------------------------------------------ names
std::string_view roleName(Role r)
{
    return kRoleNames[std::min((size_t)r, kRoleNames.size() - 1)];
}
Role roleFromName(std::string_view s)
{
    for (size_t i = 0; i < kRoleNames.size(); ++i)
        if (kRoleNames[i] == s)
            return (Role)i;
    return Role::Other;
}
std::string_view channelName(Channel c)
{
    return kChannelNames[std::min((size_t)c, kChannelNames.size() - 1)];
}
Channel channelFromName(std::string_view s)
{
    for (size_t i = 0; i < kChannelNames.size(); ++i)
        if (kChannelNames[i] == s)
            return (Channel)i;
    return Channel::Rot;
}
std::string_view primName(Prim p)
{
    return kPrimNames[std::min((size_t)p, kPrimNames.size() - 1)];
}
Prim primFromName(std::string_view s)
{
    for (size_t i = 0; i < kPrimNames.size(); ++i)
        if (kPrimNames[i] == s)
            return (Prim)i;
    return Prim::Box;
}
std::string_view behaviorName(Behavior b)
{
    return kBehaviorNames[std::min((size_t)b, kBehaviorNames.size() - 1)];
}
Behavior behaviorFromName(std::string_view s)
{
    for (size_t i = 0; i < kBehaviorNames.size(); ++i)
        if (kBehaviorNames[i] == s)
            return (Behavior)i;
    return Behavior::Chase;
}

// ------------------------------------------------------------------ model
Model::Model()
{
    poses[0].length = 4.f;
    poses[1].length = 0.5f;
    poses[2].length = kFightLength;
    poses[3].length = kDeadLength;
    ensureRoot();
}

void Model::ensureRoot()
{
    if (parts.empty() || parts[0].role != Role::Root)
    {
        Part root;
        root.name   = "root";
        root.role   = Role::Root;
        root.parent = -1;
        parts.insert(parts.begin(), root);
        for (size_t i = 1; i < parts.size(); ++i)
            parts[i].parent = parts[i].parent < 0 ? 0 : parts[i].parent + 1;
        for (auto& p : polys)
            ++p.part;
        for (auto& so : solids)
            ++so.part;
        for (auto& pa : poses)
            for (auto& t : pa.tracks)
                ++t.part;
    }
    parts[0].parent = -1;
    for (size_t i = 1; i < parts.size(); ++i)
        if (parts[i].parent < 0 || parts[i].parent >= (int)i)
            parts[i].parent = 0;
    for (auto& p : polys)
        if (p.part < 0 || p.part >= (int)parts.size())
            p.part = 0;
    for (auto& so : solids)
    {
        if (so.part < 0 || so.part >= (int)parts.size())
            so.part = 0;
        so.detail = std::clamp(so.detail, 3, 16);
    }
}

void Model::fixPoseLengths()
{
    poses[0].length = std::clamp(poses[0].length, 0.5f, 20.f);
    poses[1].length = std::clamp(poses[1].length, 0.15f, 3.f);
    poses[2].length = kFightLength;
    poses[3].length = kDeadLength;
    for (auto& pa : poses)
    {
        std::erase_if(pa.tracks, [this](const Track& t) { return t.part < 0 || t.part >= (int)parts.size(); });
        for (auto& t : pa.tracks)
        {
            t.cycles = std::clamp(t.cycles, 0, 64);
            std::ranges::sort(t.keys, {}, &Key::t);
            for (auto& k : t.keys)
                k.t = std::clamp(k.t, 0.f, 1.f);
        }
    }
}

int Model::partIndex(std::string_view n) const
{
    for (size_t i = 0; i < parts.size(); ++i)
        if (parts[i].name == n)
            return (int)i;
    return -1;
}

void Model::triangulate()
{
    for (auto& p : polys)
        pb::mon::triangulate(p.outer, p.holes, p.pts, p.tris);
}

// ------------------------------------------------------------------ animation
bool poseLoops(int pose)
{
    return pose == 0 || pose == 1;
}

float trackValue(const Track& tr, float u, bool loop)
{
    float v = tr.amp != 0 ? tr.amp * std::sin(2.f * kPi * (tr.cycles * u + tr.phase)) : 0.f;
    const auto& k = tr.keys;
    if (k.empty())
        return v;
    if (k.size() == 1)
        return v + k[0].v;
    auto smooth = [](float a, float b, float f) {
        f = std::clamp(f, 0.f, 1.f);
        f = f * f * (3.f - 2.f * f);
        return a + (b - a) * f;
    };
    if (u <= k.front().t)
    {
        if (!loop)
            return v + k.front().v;
        const float span = k.front().t + 1.f - k.back().t;
        return v + smooth(k.back().v, k.front().v, span > 0 ? (u + 1.f - k.back().t) / span : 0.f);
    }
    if (u >= k.back().t)
    {
        if (!loop)
            return v + k.back().v;
        const float span = k.front().t + 1.f - k.back().t;
        return v + smooth(k.back().v, k.front().v, span > 0 ? (u - k.back().t) / span : 0.f);
    }
    for (size_t i = 0; i + 1 < k.size(); ++i)
        if (u >= k[i].t && u <= k[i + 1].t)
        {
            const float span = k[i + 1].t - k[i].t;
            return v + smooth(k[i].v, k[i + 1].v, span > 0 ? (u - k[i].t) / span : 0.f);
        }
    return v;
}

void evaluate(const Model& m, int pose, float t, std::vector<PartXf>& out)
{
    pose = std::clamp(pose, 0, kPoses - 1);
    t    = std::max(t, 0.f);
    if (pose == 2 && t >= kFightLength)
    {
        pose = 0;
        t -= kFightLength;
    }
    const PoseAnim& pa = m.poses[(size_t)pose];
    const float len    = std::max(pa.length, 0.01f);
    const bool loop    = poseLoops(pose);
    const float u      = loop ? std::fmod(t, len) / len : std::clamp(t / len, 0.f, 1.f);
    const size_t n     = m.parts.size();
    std::vector<std::array<float, (size_t)Channel::COUNT>> vals(n);
    for (auto& v : vals)
        v.fill(0.f);
    for (const auto& tr : pa.tracks)
        if (tr.part >= 0 && tr.part < (int)n)
            vals[(size_t)tr.part][(size_t)tr.ch] += trackValue(tr, u, loop);
    out.assign(n, PartXf{});
    for (size_t i = 0; i < n; ++i)
    {
        const auto& v   = vals[i];
        const Pt pv     = m.parts[i].pivot;
        const float r   = v[(size_t)Channel::Rot] * kPi / 180.f;
        const float sx  = 1.f + v[(size_t)Channel::ScaleX], sy = 1.f + v[(size_t)Channel::ScaleY];
        const float cs  = std::cos(r), sn = std::sin(r);
        PartXf l;
        l.a  = cs * sx;
        l.b  = sn * sx;
        l.c  = -sn * sy;
        l.d  = cs * sy;
        l.tx = pv.x + v[(size_t)Channel::X] - (l.a * pv.x + l.c * pv.y);
        l.ty = pv.y + v[(size_t)Channel::Y] - (l.b * pv.x + l.d * pv.y);
        const int parent = m.parts[i].parent;
        PartXf w;
        if (parent >= 0 && parent < (int)i)
        {
            const PartXf& P = out[(size_t)parent];
            w.a      = P.a * l.a + P.c * l.b;
            w.b      = P.b * l.a + P.d * l.b;
            w.c      = P.a * l.c + P.c * l.d;
            w.d      = P.b * l.c + P.d * l.d;
            w.tx     = P.a * l.tx + P.c * l.ty + P.tx;
            w.ty     = P.b * l.tx + P.d * l.ty + P.ty;
            w.bright = P.bright;
            w.alpha  = P.alpha;
        }
        else
            w = l, w.bright = 0, w.alpha = 1;
        w.bright += v[(size_t)Channel::Bright];
        w.alpha *= std::clamp(1.f + v[(size_t)Channel::Alpha], 0.f, 1.f);
        out[i] = w;
    }
}

// ------------------------------------------------------------------ geometry
float signedArea(const std::vector<Pt>& r)
{
    double s = 0;
    for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
        s += (double)r[j].x * r[i].y - (double)r[i].x * r[j].y;
    return (float)(s * 0.5);
}

namespace
{
bool inRing(const std::vector<Pt>& r, Pt q)
{
    bool in = false;
    for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
        if (((r[i].y > q.y) != (r[j].y > q.y)) &&
            (q.x < (r[j].x - r[i].x) * (q.y - r[i].y) / (r[j].y - r[i].y) + r[i].x))
            in = !in;
    return in;
}
}  // namespace

bool pointInPoly(const Poly& p, Pt q)
{
    if (p.outer.size() < 3 || !inRing(p.outer, q))
        return false;
    for (auto& h : p.holes)
        if (h.size() >= 3 && inRing(h, q))
            return false;
    return true;
}

int hitTest(const Model& m, int pose, float t, Pt q)
{
    std::vector<PartXf> xf;
    evaluate(m, pose, t, xf);
    for (int i = (int)m.polys.size() - 1; i >= 0; --i)
    {
        const Poly& p = m.polys[(size_t)i];
        if (p.part < 0 || p.part >= (int)xf.size())
            continue;
        const PartXf& w = xf[(size_t)p.part];
        const float det = w.a * w.d - w.b * w.c;
        if (std::abs(det) < 1e-6f)
            continue;
        const float x = q.x - w.tx, y = q.y - w.ty;
        const Pt local{(w.d * x - w.c * y) / det, (-w.b * x + w.a * y) / det};
        if (pointInPoly(p, local))
            return i;
    }
    return -1;
}

void triangulate(const std::vector<Pt>& outer, const std::vector<std::vector<Pt>>& holes, std::vector<Pt>& pts,
                 std::vector<uint16_t>& tris)
{
    pts.clear();
    tris.clear();
    if (outer.size() < 3)
        return;
    pts = outer;
    std::vector<int> holeStart;
    for (auto& h : holes)
        if (h.size() >= 3 && pts.size() + h.size() < 65000)
        {
            holeStart.push_back((int)pts.size());
            pts.insert(pts.end(), h.begin(), h.end());
        }
    if (pts.size() >= 65000)
    {
        pts.clear();
        return;
    }
    Earcut ec;
    ec.out          = &tris;
    const int outerEnd = holeStart.empty() ? (int)pts.size() : holeStart[0];
    ENode* node        = ec.list(pts, 0, outerEnd, true);
    if (!node || node->next == node->prev)
        return;
    if (!holeStart.empty())
    {
        std::vector<ENode*> queue;
        for (size_t i = 0; i < holeStart.size(); ++i)
        {
            const int s = holeStart[i], e = i + 1 < holeStart.size() ? holeStart[i + 1] : (int)pts.size();
            ENode* l    = ec.list(pts, s, e, false);
            if (!l)
                continue;
            if (l == l->next)
                l->steiner = true;
            queue.push_back(Earcut::leftmost(l));
        }
        std::ranges::sort(queue, [](const ENode* a, const ENode* b) { return a->x < b->x || (a->x == b->x && a->y < b->y); });
        for (ENode* h : queue)
        {
            ENode* b = Earcut::bridge(h, node);
            if (!b)
                continue;
            ENode* rev = ec.split(b, h);
            Earcut::filter(rev, rev->next);
            node = Earcut::filter(b, b->next);
        }
    }
    ec.linked(node, 0, 0);
}

// ------------------------------------------------------------------ XML
std::string toXml(const Model& m)
{
    pb::XmlDoc d;
    d.root       = std::make_unique<pb::XmlNode>();
    auto* r      = d.root.get();
    r->name      = "monster_model";
    r->set("version", "1");
    r->set("name", m.name);
    r->set("view", m.view == View::Side ? "side" : (m.view == View::Mesh ? "mesh" : "top"));
    if (m.view == View::Mesh)
        r->set("shine", num(m.shine));
    r->set("outline", num(m.outline));
    r->set("outline_color", hex(m.outlineColor));
    r->set("seam", num(m.seam));
    if (!m.bodyType.empty())
        r->set("body", m.bodyType);
    if (!m.image.empty())
        r->set("image", m.image);

    auto* tr = r->add("trace");
    tr->set("colors", std::to_string(m.trace.colors));
    tr->set("detail", std::to_string(m.trace.detail));
    tr->set("simplify", num(m.trace.simplify));
    tr->set("min_area", std::to_string(m.trace.minArea));
    tr->set("smooth", std::to_string(m.trace.smooth));
    tr->set("alpha_cut", std::to_string(m.trace.alphaCut));
    tr->set("key_background", m.trace.keyBackground ? "yes" : "no");
    tr->set("bg_tolerance", std::to_string(m.trace.bgTolerance));
    tr->set("flip_x", m.trace.flipX ? "yes" : "no");
    tr->set("rotate", std::to_string(m.trace.rotate));
    tr->set("fill", num(m.trace.fill));
    tr->set("auto_rig", m.trace.autoRig ? "yes" : "no");

    auto* g = r->add("game");
    g->set("id", std::to_string(m.game.id));
    g->set("name_en", m.game.nameEn);
    g->set("name_de", m.game.nameDe);
    g->set("level", std::to_string(m.game.level));
    g->set("hitpoints", std::to_string(m.game.hitpoints));
    g->set("attack", std::to_string(m.game.attack));
    g->set("defense", std::to_string(m.game.defense));
    g->set("strength", std::to_string(m.game.strength));
    g->set("armor", std::to_string(m.game.armor));
    g->set("speed", std::to_string(m.game.speed));
    g->set("regeneration", std::to_string(m.game.regeneration));
    g->set("flying", m.game.flying ? "yes" : "no");
    g->set("random", m.game.randomSpawn ? "yes" : "no");
    g->set("tile", std::to_string(m.game.tile));

    auto* b = r->add("behavior");
    b->set("type", std::string(behaviorName(m.behavior.type)));
    b->set("aggro", std::to_string(m.behavior.aggro));
    b->set("flee_hp", std::to_string(m.behavior.fleeHp));
    b->set("wander", std::to_string(m.behavior.wander));
    b->set("radius", std::to_string(m.behavior.radius));
    b->set("pack_min", std::to_string(m.behavior.packMin));

    for (size_t i = 0; i < m.parts.size(); ++i)
    {
        const Part& p = m.parts[i];
        auto* n       = r->add("part");
        n->set("name", p.name);
        n->set("role", std::string(roleName(p.role)));
        n->set("parent", std::to_string(p.parent));
        n->set("pivot", num(p.pivot.x) + "," + num(p.pivot.y));
        if (p.pivotZ != 0)
            n->set("pivot_z", num(p.pivotZ));
        if (p.side)
            n->set("side", std::to_string(p.side));
        if (p.index)
            n->set("index", std::to_string(p.index));
    }
    for (const Poly& p : m.polys)
    {
        auto* n = r->add("poly");
        n->set("part", std::to_string(p.part));
        n->set("color", hex(p.color));
        n->add("outer", ringText(p.outer));
        for (auto& h : p.holes)
            n->add("hole", ringText(h));
    }
    for (const Solid& so : m.solids)
    {
        auto* n = r->add("solid");
        n->set("prim", std::string(primName(so.prim)));
        n->set("part", std::to_string(so.part));
        n->set("pos", num(so.x) + "," + num(so.y) + "," + num(so.z));
        n->set("size", num(so.sx) + "," + num(so.sy) + "," + num(so.sz));
        if (so.rx != 0 || so.ry != 0 || so.rz != 0)
            n->set("rot", num(so.rx) + "," + num(so.ry) + "," + num(so.rz));
        if (so.taper != 1)
            n->set("taper", num(so.taper));
        n->set("detail", std::to_string(so.detail));
        n->set("color", hex(so.color));
    }
    for (int i = 0; i < kPoses; ++i)
    {
        const PoseAnim& pa = m.poses[(size_t)i];
        auto* n            = r->add("pose");
        n->set("name", std::string(kPoseNames[(size_t)i]));
        n->set("length", num(pa.length));
        for (const Track& t : pa.tracks)
        {
            auto* tn = n->add("track");
            tn->set("part", std::to_string(t.part));
            tn->set("channel", std::string(channelName(t.ch)));
            if (t.amp != 0)
            {
                tn->set("amp", num(t.amp));
                tn->set("cycles", std::to_string(t.cycles));
                if (t.phase != 0)
                    tn->set("phase", num(t.phase));
            }
            if (!t.keys.empty())
            {
                std::string ks;
                for (auto& k : t.keys)
                {
                    if (!ks.empty())
                        ks += ' ';
                    ks += num(k.t) + ":" + num(k.v);
                }
                tn->set("keys", ks);
            }
        }
    }
    return d.serialize();
}

bool fromXml(const std::string& xml, Model& m, std::string* error)
{
    pb::XmlDoc d;
    if (!d.parse(xml) || !d.root || d.root->name != "monster_model")
    {
        if (error)
            *error = d.error.empty() ? std::string("no <monster_model>") : d.error;
        return false;
    }
    m        = Model{};
    m.parts.clear();
    const auto* r = d.root.get();
    m.name     = r->attrOr("name");
    const std::string view = r->attrOr("view");
    m.view     = view == "side" ? View::Side : (view == "mesh" ? View::Mesh : View::Top);
    m.shine    = std::clamp(toF(r->attrOr("shine"), m.shine), 0.f, 1.f);
    m.outline  = toF(r->attrOr("outline"), m.outline);
    m.outlineColor = fromHex(r->attrOr("outline_color"), m.outlineColor);
    m.seam     = toF(r->attrOr("seam"), m.seam);
    m.bodyType = r->attrOr("body");
    m.image    = r->attrOr("image");
    for (const auto& c : r->children)
    {
        const auto& n = *c;
        if (n.name == "trace")
        {
            auto& t         = m.trace;
            t.colors        = std::clamp(toI(n.attrOr("colors"), t.colors), 2, 16);
            t.detail        = std::clamp(toI(n.attrOr("detail"), t.detail), 32, 256);
            t.simplify      = toF(n.attrOr("simplify"), t.simplify);
            t.minArea       = toI(n.attrOr("min_area"), t.minArea);
            t.smooth        = std::clamp(toI(n.attrOr("smooth"), t.smooth), 0, 3);
            t.alphaCut      = toI(n.attrOr("alpha_cut"), t.alphaCut);
            t.keyBackground = yes(n.attrOr("key_background", "yes"));
            t.bgTolerance   = toI(n.attrOr("bg_tolerance"), t.bgTolerance);
            t.flipX         = yes(n.attrOr("flip_x"));
            t.rotate        = toI(n.attrOr("rotate")) & 3;
            t.fill          = std::clamp(toF(n.attrOr("fill"), t.fill), 0.3f, 1.f);
            t.autoRig       = yes(n.attrOr("auto_rig", "yes"));
        }
        else if (n.name == "game")
        {
            auto& g        = m.game;
            g.id           = toI(n.attrOr("id"));
            g.nameEn       = n.attrOr("name_en");
            g.nameDe       = n.attrOr("name_de");
            g.level        = toI(n.attrOr("level"), g.level);
            g.hitpoints    = toI(n.attrOr("hitpoints"), g.hitpoints);
            g.attack       = toI(n.attrOr("attack"), g.attack);
            g.defense      = toI(n.attrOr("defense"), g.defense);
            g.strength     = toI(n.attrOr("strength"), g.strength);
            g.armor        = toI(n.attrOr("armor"), g.armor);
            g.speed        = toI(n.attrOr("speed"), g.speed);
            g.regeneration = toI(n.attrOr("regeneration"), g.regeneration);
            g.flying       = yes(n.attrOr("flying"));
            g.randomSpawn  = yes(n.attrOr("random"));
            g.tile         = toI(n.attrOr("tile"), g.tile);
        }
        else if (n.name == "behavior")
        {
            auto& b   = m.behavior;
            b.type    = behaviorFromName(n.attrOr("type"));
            b.aggro   = toI(n.attrOr("aggro"), b.aggro);
            b.fleeHp  = toI(n.attrOr("flee_hp"), b.fleeHp);
            b.wander  = toI(n.attrOr("wander"), b.wander);
            b.radius  = toI(n.attrOr("radius"), b.radius);
            b.packMin = toI(n.attrOr("pack_min"), b.packMin);
        }
        else if (n.name == "part")
        {
            Part p;
            p.name   = n.attrOr("name");
            p.role   = roleFromName(n.attrOr("role"));
            p.parent = toI(n.attrOr("parent"), 0);
            auto pv  = parseRing(n.attrOr("pivot"));
            if (!pv.empty())
                p.pivot = pv[0];
            p.pivotZ = toF(n.attrOr("pivot_z"));
            p.side  = toI(n.attrOr("side"));
            p.index = toI(n.attrOr("index"));
            m.parts.push_back(std::move(p));
        }
        else if (n.name == "solid")
        {
            Solid so;
            so.prim   = primFromName(n.attrOr("prim"));
            so.part   = toI(n.attrOr("part"), 1);
            auto three = [&](const char* a, float& x, float& y, float& z) {
                const std::string v = n.attrOr(a);
                if (v.empty())
                    return;
                float f[3] = {x, y, z};
                size_t i = 0, k = 0;
                while (k < 3 && i <= v.size())
                {
                    size_t e = v.find(',', i);
                    if (e == std::string::npos)
                        e = v.size();
                    f[k] = toF(v.substr(i, e - i), f[k]);
                    ++k;
                    i      = e + 1;
                }
                x = f[0], y = f[1], z = f[2];
            };
            three("pos", so.x, so.y, so.z);
            three("size", so.sx, so.sy, so.sz);
            three("rot", so.rx, so.ry, so.rz);
            so.taper  = toF(n.attrOr("taper"), 1.f);
            so.detail = std::clamp(toI(n.attrOr("detail"), so.detail), 3, 16);
            so.color  = fromHex(n.attrOr("color"), so.color);
            m.solids.push_back(so);
        }
        else if (n.name == "poly")
        {
            Poly p;
            p.part  = toI(n.attrOr("part"), 1);
            p.color = fromHex(n.attrOr("color"), 0xffffffffu);
            for (const auto& g : n.children)
            {
                if (g->name == "outer")
                    p.outer = parseRing(g->text);
                else if (g->name == "hole")
                    p.holes.push_back(parseRing(g->text));
            }
            if (p.outer.size() >= 3)
                m.polys.push_back(std::move(p));
        }
        else if (n.name == "pose")
        {
            int idx = -1;
            for (int i = 0; i < kPoses; ++i)
                if (n.attrOr("name") == kPoseNames[(size_t)i])
                    idx = i;
            if (idx < 0)
                continue;
            PoseAnim& pa = m.poses[(size_t)idx];
            pa.length    = toF(n.attrOr("length"), pa.length);
            pa.tracks.clear();
            for (const auto& g : n.children)
            {
                if (g->name != "track")
                    continue;
                Track t;
                t.part   = toI(g->attrOr("part"));
                t.ch     = channelFromName(g->attrOr("channel"));
                t.amp    = toF(g->attrOr("amp"));
                t.cycles = toI(g->attrOr("cycles"), 1);
                t.phase  = toF(g->attrOr("phase"));
                const std::string ks = g->attrOr("keys");
                size_t i             = 0;
                while (i < ks.size())
                {
                    size_t e = ks.find(' ', i);
                    if (e == std::string::npos)
                        e = ks.size();
                    const std::string tok = ks.substr(i, e - i);
                    const size_t colon    = tok.find(':');
                    if (colon != std::string::npos)
                        t.keys.push_back({toF(tok.substr(0, colon)), toF(tok.substr(colon + 1))});
                    i = e + 1;
                }
                pa.tracks.push_back(std::move(t));
            }
        }
    }
    if (m.parts.empty() || m.parts[0].role != Role::Root)
    {
        // a file without root: everything hangs on a new root
        m.ensureRoot();
    }
    m.ensureRoot();
    m.fixPoseLengths();
    m.triangulate();
    return true;
}

// ------------------------------------------------------------------ library
Library& Library::get()
{
    static Library l;
    return l;
}

int Library::slotFor(const std::string& name)
{
    std::scoped_lock lk(_mtx);
    for (int i = 0; i < kSlots; ++i)
        if (i != kEditorSlot && _names[(size_t)i] == name)
            return i;
    for (int i = 0; i < kSlots; ++i)
        if (i != kEditorSlot && _names[(size_t)i].empty())
        {
            _names[(size_t)i] = name;
            return i;
        }
    return kEditorSlot;
}

int Library::find(const std::string& name) const
{
    std::scoped_lock lk(_mtx);
    for (int i = 0; i < kSlots; ++i)
        if (i != kEditorSlot && _names[(size_t)i] == name)
            return i;
    return -1;
}

void Library::publish(int slot, std::shared_ptr<const Model> m)
{
    if (slot < 0 || slot >= kSlots)
        return;
    std::scoped_lock lk(_mtx);
    _models[(size_t)slot] = std::move(m);
    ++_rev[(size_t)slot];
}

std::shared_ptr<const Model> Library::model(int slot) const
{
    if (slot < 0 || slot >= kSlots)
        return nullptr;
    std::scoped_lock lk(_mtx);
    return _models[(size_t)slot];
}

uint32_t Library::revision(int slot) const
{
    if (slot < 0 || slot >= kSlots)
        return 0;
    std::scoped_lock lk(_mtx);
    return _rev[(size_t)slot];
}

void Library::clear()
{
    std::scoped_lock lk(_mtx);
    for (int i = 0; i < kSlots; ++i)
    {
        _models[(size_t)i].reset();
        _names[(size_t)i].clear();
        ++_rev[(size_t)i];
    }
}

}  // namespace pb::mon
