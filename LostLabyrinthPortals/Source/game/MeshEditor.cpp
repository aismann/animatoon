// Lost Labyrinth: Portals - mesh editor (3D monsters)
//
// Opened from the main menu ("Mesh Editor"). Builds 3D monsters from solids (box, sphere, cylinder / cone,
// pyramid) that hang on movable parts, animates them and gives them stats and a behaviour. The result is a
// pb::mon::Model with view Mesh (the same file format, library and game registration as the monster editor),
// rendered in 3D by CustomMonsterShape / Soft3D.h:
//   Parts     : part tree (body, head, arms, legs ...), parent, role, pivot (x, y, z)
//   Solids    : solids of the selected part: shape, position, size, turn, taper, detail, colour; mirror copy
//   Animation : pose, time line, tracks per part (sine wave + keys) incl. the 3D channels turn X / Y and move Z
//   AI & stats: behaviour in the game, monster type data
// Coordinates: model units, one map field = 32 units, (0,0) = middle of the field on the floor, z up,
// the monster looks towards +y. Saved as Content/monsters/<name>.xml (Windows: into the project and
// manifest.txt; Android: <writable>/editor/monsters); saving registers the monster type at once.
#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <memory>

#include "game/Game.h"

#ifdef BUILD_MESHEDITOR  // BuildConfig.h
#include "pb/MonsterModel.h"

namespace ll
{
namespace
{
using namespace pb::mon;

bool german()
{
    return preferences.language == "Deutsch";
}
std::string T(const char* en, const char* de)
{
    return german() ? de : en;
}
bool hit(int mx, int my, int x, int y, int w, int h)
{
    return mx >= x && mx < x + w && my >= y && my < y + h;
}

const uint32_t kFrame = rgb(255, 150, 0);
const uint32_t kText  = rgb(255, 200, 125);
const uint32_t kGrey  = rgb(160, 160, 160);
const uint32_t kSel   = rgb(125, 75, 0);

// preview: one map field (32 units) drawn 8x
constexpr int PV_X = 8, PV_Y = 32, PV_W = 304, PV_H = 372;
constexpr float PV_CX = PV_X + PV_W * 0.5f, PV_CY = PV_Y + 16 + 128 + 24;
// right panel
constexpr int RX = 324, RW = 308, ROW_Y0 = 58, ROW_H = 19, ROW_Y1 = 440;

// ================================================================ state
Model g_m;
bool g_have = false, g_dirty = false;
std::vector<Model> g_undo;
int g_tab = 0;  // 0 parts, 1 solids, 2 animation, 3 AI & stats
std::array<int, 4> g_scroll{};
int g_pose = 0;
bool g_play = true;
float g_time = 0;
int g_facing = 2;  // looks at the viewer
int g_part = 1, g_solid = -1, g_track = -1;
std::string g_status;
uint32_t g_statusTime = 0;

void status(const std::string& s)
{
    g_status     = s;
    g_statusTime = P().elapsedMs();
}

std::string poseName(int pose)
{
    switch (pose)
    {
    case 0: return T("Idle", "Ruhe");
    case 1: return T("Run", "Lauf");
    case 2: return T("Fight", "Kampf");
    default: return T("Dead", "Tod");
    }
}
std::string roleText(Role r)
{
    switch (r)
    {
    case Role::Root: return T("whole", "Ganzes");
    case Role::Body: return T("body", "Rumpf");
    case Role::Head: return T("head", "Kopf");
    case Role::Tail: return T("tail", "Schwanz");
    case Role::Leg: return T("leg", "Bein");
    case Role::Arm: return T("arm", "Arm");
    case Role::Wing: return T("wing", "Flügel");
    case Role::Antenna: return T("antenna", "Fühler");
    case Role::Segment: return T("segment", "Segment");
    default: return T("other", "Sonstiges");
    }
}
std::string channelText(Channel c)
{
    switch (c)
    {
    case Channel::Rot: return T("Turn Z (around the height)", "Drehen Z (um die Höhe)");
    case Channel::RotX: return T("Turn X (forward / back)", "Drehen X (vor / zurück)");
    case Channel::RotY: return T("Turn Y (sideways)", "Drehen Y (seitlich)");
    case Channel::X: return T("Move X (right)", "Verschieben X (rechts)");
    case Channel::Y: return T("Move Y (forward)", "Verschieben Y (vorn)");
    case Channel::Z: return T("Move Z (up)", "Verschieben Z (hoch)");
    case Channel::ScaleX: return T("Scale X", "Skalieren X");
    case Channel::ScaleY: return T("Scale Y", "Skalieren Y");
    case Channel::Bright: return T("Brightness", "Helligkeit");
    default: return T("Opacity", "Deckkraft");
    }
}
float channelStep(Channel c)
{
    switch (c)
    {
    case Channel::Rot:
    case Channel::RotX:
    case Channel::RotY: return 2.f;
    case Channel::X:
    case Channel::Y:
    case Channel::Z: return 0.25f;
    default: return 0.05f;
    }
}
std::string primText(Prim p)
{
    switch (p)
    {
    case Prim::Box: return T("Box", "Quader");
    case Prim::Sphere: return T("Sphere", "Kugel");
    case Prim::Cylinder: return T("Cylinder / cone", "Zylinder / Kegel");
    default: return T("Pyramid", "Pyramide");
    }
}
std::string behaviorText(Behavior b)
{
    switch (b)
    {
    case Behavior::Chase: return T("Chase", "Verfolgen");
    case Behavior::Coward: return T("Coward", "Feigling");
    case Behavior::HitAndRun: return T("Hit and run", "Zuschlagen + weg");
    case Behavior::KeepDistance: return T("Keep distance", "Abstand halten");
    case Behavior::Wander: return T("Wander", "Umherstreifen");
    case Behavior::Guard: return T("Guard", "Wächter");
    case Behavior::Ambush: return T("Ambush", "Hinterhalt");
    default: return T("Pack", "Rudel");
    }
}

// ================================================================ model changes
void publish()
{
    Library::get().publish(Library::kEditorSlot, std::make_shared<const Model>(g_m));
}
void pushUndo()
{
    g_undo.push_back(g_m);
    if (g_undo.size() > 40)
        g_undo.erase(g_undo.begin());
}
void changed()
{
    g_m.view = View::Mesh;
    g_m.ensureRoot();
    g_m.fixPoseLengths();
    g_dirty = true;
    publish();
}
void clampSelection()
{
    g_part = std::clamp(g_part, 0, std::max(0, (int)g_m.parts.size() - 1));
    if (g_solid >= (int)g_m.solids.size())
        g_solid = -1;
}
bool undo()
{
    if (g_undo.empty())
        return false;
    g_m = std::move(g_undo.back());
    g_undo.pop_back();
    clampSelection();
    changed();
    return true;
}

uint32_t argb(int r, int g, int b)
{
    return 0xff000000u | ((uint32_t)std::clamp(r, 0, 255) << 16) | ((uint32_t)std::clamp(g, 0, 255) << 8) |
           (uint32_t)std::clamp(b, 0, 255);
}

int addPart(Model& m, const std::string& name, Role role, int parent, float px, float py, float pz, int side = 0)
{
    Part p;
    p.name   = name;
    p.role   = role;
    p.parent = parent;
    p.pivot  = {px, py};
    p.pivotZ = pz;
    p.side   = side;
    m.parts.push_back(p);
    return (int)m.parts.size() - 1;
}
void addSolid(Model& m, Prim prim, int part, float x, float y, float z, float sx, float sy, float sz, uint32_t color,
              float taper = 1.f, int detail = 8)
{
    Solid s;
    s.prim   = prim;
    s.part   = part;
    s.x      = x, s.y = y, s.z = z;
    s.sx     = sx, s.sy = sy, s.sz = sz;
    s.color  = color;
    s.taper  = taper;
    s.detail = detail;
    m.solids.push_back(s);
}
void wave(Model& m, int pose, int part, Channel ch, float amp, int cycles, float phase = 0.f)
{
    Track t;
    t.part   = part;
    t.ch     = ch;
    t.amp    = amp;
    t.cycles = cycles;
    t.phase  = phase;
    m.poses[(size_t)pose].tracks.push_back(t);
}
void keys(Model& m, int pose, int part, Channel ch, std::initializer_list<Key> ks)
{
    Track t;
    t.part = part;
    t.ch   = ch;
    t.keys = ks;
    m.poses[(size_t)pose].tracks.push_back(t);
}

// scales the whole model (solids, pivots and the moving tracks) by f
void grow(Model& m, float f)
{
    for (auto& s : m.solids)
    {
        s.x *= f, s.y *= f, s.z *= f;
        s.sx *= f, s.sy *= f, s.sz *= f;
    }
    for (auto& p : m.parts)
    {
        p.pivot.x *= f, p.pivot.y *= f;
        p.pivotZ *= f;
    }
    for (auto& pa : m.poses)
        for (auto& t : pa.tracks)
            if (t.ch == Channel::X || t.ch == Channel::Y || t.ch == Channel::Z)
            {
                t.amp *= f;
                for (auto& k : t.keys)
                    k.v *= f;
            }
}

// example: a stone golem with walking legs, swinging arms, a smashing fist and a fall backwards
Model makeGolem()
{
    Model m;
    m.name = "mesh_golem";
    m.view = View::Mesh;
    m.ensureRoot();  // part 0 = root
    const uint32_t stone = argb(138, 132, 120), dark = argb(104, 100, 92), light = argb(160, 154, 142);
    const int body = addPart(m, "body", Role::Body, 0, 0, 0, 7);
    const int head = addPart(m, "head", Role::Head, body, 0, 0, 12);
    const int armL = addPart(m, "arm_L", Role::Arm, body, -5.2f, 0, 11.f, -1);
    const int armR = addPart(m, "arm_R", Role::Arm, body, 5.2f, 0, 11.f, 1);
    const int legL = addPart(m, "leg_L", Role::Leg, 0, -2.2f, 0, 6.f, -1);
    const int legR = addPart(m, "leg_R", Role::Leg, 0, 2.2f, 0, 6.f, 1);
    addSolid(m, Prim::Box, body, 0, 0, 9, 8, 5, 6, stone);
    addSolid(m, Prim::Box, body, 0, 2.5f, 9, 5, 0.6f, 4, dark);
    addSolid(m, Prim::Sphere, body, -3.f, -0.3f, 12.1f, 2.6f, 2.6f, 1.2f, argb(79, 122, 58), 1.f, 6);  // moss
    addSolid(m, Prim::Box, head, 0, 0.4f, 13.6f, 4, 4, 3, light);
    addSolid(m, Prim::Box, head, -0.9f, 2.45f, 13.9f, 0.8f, 0.2f, 0.6f, argb(64, 224, 255));
    addSolid(m, Prim::Box, head, 0.9f, 2.45f, 13.9f, 0.8f, 0.2f, 0.6f, argb(64, 224, 255));
    for (int side = -1; side <= 1; side += 2)
    {
        const int arm = side < 0 ? armL : armR, leg = side < 0 ? legL : legR;
        addSolid(m, Prim::Box, arm, side * 5.3f, 0, 8.6f, 2.4f, 2.4f, 6, stone);
        addSolid(m, Prim::Sphere, arm, side * 5.4f, 0.3f, 5.2f, 3.2f, 3.2f, 3.0f, dark, 1.f, 8);
        addSolid(m, Prim::Box, leg, side * 2.2f, 0, 3.4f, 2.6f, 3, 6, stone);
        addSolid(m, Prim::Box, leg, side * 2.2f, 0.6f, 0.5f, 3, 4, 1, dark);
    }
    // idle: breathes, looks around
    m.poses[0].length = 4.f;
    wave(m, 0, body, Channel::Z, 0.25f, 2);
    wave(m, 0, head, Channel::Rot, 8.f, 1);
    wave(m, 0, armL, Channel::RotX, 4.f, 2, 0.25f);
    wave(m, 0, armR, Channel::RotX, 4.f, 2, 0.75f);
    // run: legs and arms swing against each other, heavy steps
    m.poses[1].length = 0.6f;
    wave(m, 1, legL, Channel::RotX, 30.f, 1);
    wave(m, 1, legR, Channel::RotX, 30.f, 1, 0.5f);
    wave(m, 1, armL, Channel::RotX, 22.f, 1, 0.5f);
    wave(m, 1, armR, Channel::RotX, 22.f, 1);
    wave(m, 1, body, Channel::Z, 0.4f, 2, 0.25f);
    wave(m, 1, body, Channel::Rot, 4.f, 1);
    // fight: right fist up, smash down
    keys(m, 2, armR, Channel::RotX, {{0.f, 0.f}, {0.35f, 120.f}, {0.6f, -15.f}, {1.f, 0.f}});
    keys(m, 2, body, Channel::RotX, {{0.f, 0.f}, {0.4f, -8.f}, {0.65f, 12.f}, {1.f, 0.f}});
    keys(m, 2, body, Channel::Y, {{0.f, 0.f}, {0.6f, 1.2f}, {1.f, 0.f}});
    // dead: falls backwards, the head rolls, fades out
    keys(m, 3, 0, Channel::RotX, {{0.f, 0.f}, {0.3f, -88.f}, {1.f, -88.f}});
    keys(m, 3, head, Channel::RotY, {{0.f, 0.f}, {0.4f, 0.f}, {0.6f, 25.f}, {1.f, 25.f}});
    keys(m, 3, 0, Channel::Alpha, {{0.f, 0.f}, {0.6f, 0.f}, {1.f, -1.f}});
    m.behavior.type = Behavior::Chase;
    m.game.nameEn   = "Mesh Golem";
    m.game.nameDe   = "Steingolem";
    m.game.level     = 4;
    m.game.hitpoints = 30;
    m.game.attack    = 60;
    m.game.defense   = 10;
    m.game.strength  = 6;
    m.game.armor     = 4;
    m.game.speed     = 1;
    m.game.tile      = 47;
    grow(m, 1.6f);
    m.ensureRoot();
    m.fixPoseLengths();
    return m;
}

// example: a floating eye with an iris that looks around and four circling stones
Model makeEye()
{
    Model m;
    m.name = "mesh_eye";
    m.view = View::Mesh;
    m.ensureRoot();  // part 0 = root
    m.shine        = 0.7f;
    const int body = addPart(m, "eye", Role::Body, 0, 0, 0, 11);
    const int iris = addPart(m, "iris", Role::Head, body, 0, 0, 11);
    const int ring = addPart(m, "ring", Role::Other, body, 0, 0, 11);
    addSolid(m, Prim::Sphere, body, 0, 0, 11, 9, 9, 9, argb(226, 220, 206), 1.f, 12);
    addSolid(m, Prim::Cylinder, iris, 0, 4.25f, 11, 4, 4, 0.8f, argb(60, 170, 90), 1.f, 12);
    m.solids.back().rx = 90;
    addSolid(m, Prim::Cylinder, iris, 0, 4.6f, 11, 2, 2, 0.4f, argb(10, 10, 12), 1.f, 10);
    m.solids.back().rx = 90;
    for (int k = 0; k < 4; ++k)  // four stones circle around the eye
    {
        const float a = (float)k * 1.5707963f + 0.785f;
        addSolid(m, Prim::Sphere, ring, 7.f * std::cos(a), 7.f * std::sin(a), 11, 2.2f, 2.2f, 2.2f,
                 argb(190, 150, 90), 1.f, 6);
    }
    m.poses[0].length = 4.f;
    wave(m, 0, body, Channel::Z, 0.8f, 2);
    wave(m, 0, iris, Channel::Rot, 25.f, 1);
    wave(m, 0, iris, Channel::RotX, 10.f, 2, 0.25f);
    wave(m, 0, ring, Channel::Rot, 180.f, 1);
    m.poses[1].length = 0.5f;
    wave(m, 1, body, Channel::RotX, 12.f, 0, 0.25f);  // leans forward
    wave(m, 1, body, Channel::Z, 0.5f, 2);
    wave(m, 1, ring, Channel::Rot, 360.f, 1);
    keys(m, 2, body, Channel::Y, {{0.f, 0.f}, {0.4f, 3.f}, {1.f, 0.f}});
    keys(m, 2, body, Channel::Bright, {{0.f, 0.f}, {0.4f, 0.5f}, {1.f, 0.f}});
    keys(m, 3, 0, Channel::Z, {{0.f, 0.f}, {0.35f, -6.f}, {1.f, -6.f}});
    keys(m, 3, body, Channel::Bright, {{0.f, 0.f}, {0.4f, -0.6f}, {1.f, -0.6f}});
    keys(m, 3, 0, Channel::Alpha, {{0.f, 0.f}, {0.6f, 0.f}, {1.f, -1.f}});
    m.behavior.type = Behavior::KeepDistance;
    m.game.nameEn   = "Floating Eye";
    m.game.nameDe   = "Schwebendes Auge";
    m.game.level     = 3;
    m.game.hitpoints = 14;
    m.game.attack    = 55;
    m.game.defense   = 25;
    m.game.strength  = 3;
    m.game.speed     = 2;
    m.game.flying    = true;
    m.game.tile      = 4;
    grow(m, 1.3f);
    m.ensureRoot();
    m.fixPoseLengths();
    return m;
}

void removePart(int i)
{
    if (i <= 0 || i >= (int)g_m.parts.size())
        return;
    const int up = g_m.parts[(size_t)i].parent;
    for (size_t j = 0; j < g_m.parts.size(); ++j)
    {
        int& par = g_m.parts[j].parent;
        if (par == i)
            par = up;
        else if (par > i)
            --par;
    }
    for (auto& s : g_m.solids)
        if (s.part == i)
            s.part = up;
        else if (s.part > i)
            --s.part;
    for (auto& pa : g_m.poses)
    {
        std::erase_if(pa.tracks, [i](const Track& t) { return t.part == i; });
        for (auto& t : pa.tracks)
            if (t.part > i)
                --t.part;
    }
    g_m.parts.erase(g_m.parts.begin() + i);
}

// ================================================================ files
std::string sanitize(std::string n)
{
    n = pb::trim(n);
    for (auto& c : n)
        if (!(std::isalnum((unsigned char)c) || c == '_' || c == '-'))
            c = '_';
    return n.empty() ? std::string("mesh") : n;
}

// saved models with view="mesh"
std::vector<std::string> meshFiles()
{
    std::vector<std::string> v;
    for (auto& n : P().resourceNames())
        if (n.starts_with("monsters/") && n.ends_with(".xml") && n.find('/', 9) == std::string::npos)
            if (auto data = pb::readFile("res:" + n); data && data->contains("view=\"mesh\""))
                v.push_back(n.substr(9));
    std::ranges::sort(v);
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

bool save()
{
    if (!g_have)
        return false;
    if (g_m.solids.empty())
    {
        status(T("Add at least one solid first", "Erst mindestens einen Körper hinzufügen"));
        return false;
    }
    if (g_m.name.empty())
    {
        std::string n = "mesh";
        if (!editor_text_input(T("Name of the monster (file name)", "Name des Monsters (Dateiname)"), n))
            return false;
        g_m.name = sanitize(n);
    }
    if (g_m.game.nameEn.empty() && g_m.game.nameDe.empty())
        g_m.game.nameEn = g_m.game.nameDe = g_m.name;
    const int id = register_custom_monster(g_m);  // the monster type id is fixed on the first save
    if (id <= 0)
    {
        status(T("No free monster type id!", "Keine freie Monster-Typ-ID!"));
        return false;
    }
    g_m.game.id           = id;
    const std::string xml = toXml(g_m);
    const std::string rel = "monsters/" + g_m.name + ".xml";
    const bool newFile    = !pb::fileExists("res:" + rel);
    P().setResource(rel, xml);
    std::string where;
    const std::string& root = P().resourceDiskRoot();
    if (!root.empty() && pb::writeFile(root + rel, xml))
    {
        where = root + rel;
        pb::removeFile(P().writeRoot() + "/editor/" + rel);
        if (newFile)  // new files must be listed in manifest.txt, or the game won't see them after a restart
            if (auto mf = pb::readFile(root + "manifest.txt"); mf && !mf->contains(rel))
            {
                const std::string nl = mf->find("\r\n") != std::string::npos ? "\r\n" : "\n";
                if (!mf->empty() && mf->back() != '\n')
                    *mf += nl;
                *mf += rel + nl;
                pb::writeFile(root + "manifest.txt", *mf);
            }
    }
    else
    {
        where = P().writeRoot() + "/editor/" + rel;
        pb::writeFile(where, xml);
    }
    g_dirty = false;
    status(std::format("{}{}  ({} {})", T("Saved: ", "Gespeichert: "), where, T("monster type", "Monster-Typ"), id));
    return true;
}

bool maybeSave()
{
    if (!g_dirty)
        return true;
    const int a = editor_ask(T("Save the monster first?", "Monster vorher speichern?"), true);
    if (a == 2)
        return false;
    if (a == 0)
        return save();
    return true;
}

void startModel(Model m)
{
    g_m      = std::move(m);
    g_m.view = View::Mesh;
    g_m.ensureRoot();
    g_have  = true;
    g_dirty = false;
    g_undo.clear();
    g_part  = std::min(1, (int)g_m.parts.size() - 1);
    g_solid = g_track = -1;
    g_time  = 0;
    g_pose  = 0;
    publish();
}

void newMesh()
{
    if (!maybeSave())
        return;
    const int c = editor_choose(T("New 3D monster", "Neues 3D-Monster"),
                                {T("Empty (one body part)", "Leer (ein Rumpf-Teil)"),
                                 T("Example: stone golem", "Beispiel: Steingolem"),
                                 T("Example: floating eye", "Beispiel: Schwebendes Auge")});
    if (c < 0)
        return;
    Model m;
    if (c == 1)
        m = makeGolem();
    else if (c == 2)
        m = makeEye();
    else
    {
        m.view = View::Mesh;
        m.ensureRoot();
        const int body = addPart(m, "body", Role::Body, 0, 0, 0, 6);
        addSolid(m, Prim::Box, body, 0, 0, 6, 8, 8, 8, argb(150, 130, 110));
        m.name.clear();
    }
    if (c != 0)
        m.name.clear();  // examples are saved under a new name
    startModel(m);
    g_dirty = true;
    g_tab   = 1;
    status(T("Tip: Solids tab, then shape, position, size; Animation tab for the poses",
             "Tipp: Reiter Körper, dort Form, Position, Größe; Reiter Animation für die Posen"));
}

void openMesh()
{
    if (!maybeSave())
        return;
    const auto files = meshFiles();
    if (files.empty())
    {
        status(T("No 3D monsters saved yet", "Noch keine 3D-Monster gespeichert"));
        return;
    }
    const int c = editor_choose(T("Open 3D monster", "3D-Monster öffnen"), files);
    if (c < 0)
        return;
    auto data = pb::readFile("res:monsters/" + files[(size_t)c]);
    Model m;
    std::string err;
    if (!data || !fromXml(*data, m, &err))
    {
        status(T("Can't load: ", "Kann nicht laden: ") + err);
        return;
    }
    if (m.name.empty())
    {
        std::string f = files[(size_t)c];
        m.name        = f.substr(0, f.size() - 4);
    }
    startModel(m);
    status(T("Loaded ", "Geladen: ") + files[(size_t)c]);
}

// ================================================================ preview projection (rest pose, like Soft3D.h)
constexpr float kPitch = 0.62f, kCamera = 70.f;
// model point -> screen point of the big preview (facing turns the model like the game does)
bool project(float x, float y, float z, float& sx, float& sy)
{
    const float a = -1.5707963f * (float)(g_facing & 3);
    const float c = std::cos(a), s = std::sin(a);
    const float tx = c * x - s * y, ty = s * x + c * y;
    const float py    = ty * std::cos(kPitch) + z * std::sin(kPitch);
    const float depth = z * std::cos(kPitch) - ty * std::sin(kPitch);
    const float k     = kCamera / (kCamera - std::min(depth, kCamera - 5.f));
    const float nx = 16.f + tx * k, ny = 13.f + py * k;  // node coordinates (32 x 32, y up)
    sx = PV_CX - 128 + nx * 8.f;
    sy = PV_CY - 128 + (32.f - ny) * 8.f;
    return true;
}

// ================================================================ immediate mode controls
struct Ctl
{
    int x, y, w, h;
    std::function<void()> act;
};
std::vector<Ctl> g_ctl, g_ctlNext;

void btn(int x, int y, int w, int h, const std::string& label, std::function<void()> act, bool active = false,
         bool enabled = true)
{
    editor_button(x, y, w, h, label, active, enabled);
    if (enabled)
        g_ctlNext.push_back({x, y, w, h, std::move(act)});
}

int g_rowY = 0;
bool rowVisible(int y)
{
    return y >= ROW_Y0 && y + ROW_H <= ROW_Y1;
}
void label(int y, const std::string& l, const std::string& v, uint32_t vc = 0xffffff)
{
    auto& p = P();
    p.setFont(pb::FONT_SMALL);
    p.text(RX + 4.f, y + 3.f, shorten_text(l, 128), kText);
    p.text(RX + 134.f, y + 3.f, shorten_text(v, 100), vc);
}
void numRow(const std::string& l, const std::string& v, std::function<void()> minus, std::function<void()> plus)
{
    const int y = g_rowY;
    g_rowY += ROW_H;
    if (!rowVisible(y))
        return;
    label(y, l, v);
    btn(RX + RW - 62, y, 28, ROW_H - 2, "-", std::move(minus));
    btn(RX + RW - 30, y, 28, ROW_H - 2, "+", std::move(plus));
}
void actRow(const std::string& l, const std::string& v, const std::string& b, std::function<void()> act)
{
    const int y = g_rowY;
    g_rowY += ROW_H;
    if (!rowVisible(y))
        return;
    label(y, l, v);
    btn(RX + RW - 90, y, 88, ROW_H - 2, b, std::move(act));
}
void buttonRow(std::initializer_list<std::pair<std::string, std::function<void()>>> bs)
{
    const int y = g_rowY;
    g_rowY += ROW_H + 2;
    if (!rowVisible(y))
        return;
    const int n = (int)bs.size(), w = (RW - 8 - (n - 1) * 4) / std::max(1, n);
    int i       = 0;
    for (auto& b : bs)
    {
        btn(RX + 4 + i * (w + 4), y, w, ROW_H, b.first, b.second);
        ++i;
    }
}
void headerRow(const std::string& h)
{
    const int y = g_rowY;
    g_rowY += ROW_H;
    if (!rowVisible(y))
        return;
    auto& p = P();
    p.setFont(pb::FONT_VERDANA_BOLD);
    p.text(RX + 4.f, y + 3.f, shorten_text(h, RW - 8), kFrame);
    p.line(RX + 4.f, y + ROW_H - 2.f, RX + RW - 4.f, y + ROW_H - 2.f, rgb(120, 60, 0));
}
void textRow(const std::string& t, int lines = 2)
{
    const int y = g_rowY;
    g_rowY += 14 * lines + 4;
    if (!rowVisible(y))
        return;
    P().setFont(pb::FONT_SMALL);
    wrap_text(RX + 8, y + 2, t, RW - 16, 14, kGrey);
}
std::string fmt2(float v)
{
    return std::format("{:.2f}", v);
}
std::string yesNo(bool b)
{
    return b ? T("yes", "ja") : T("no", "nein");
}
void intRow(const std::string& l, int& v, int lo, int hi, int step, const std::string& unit = "")
{
    int* pv = &v;
    numRow(l, std::to_string(v) + unit,
           [=] {
               if (*pv - step < lo)
                   return;
               pushUndo();
               *pv -= step;
               changed();
           },
           [=] {
               if (*pv + step > hi)
                   return;
               pushUndo();
               *pv += step;
               changed();
           });
}
void floatRow(const std::string& l, float& v, float lo, float hi, float step)
{
    float* pv = &v;
    numRow(l, fmt2(v),
           [=] {
               pushUndo();
               *pv = std::max(lo, *pv - step);
               changed();
           },
           [=] {
               pushUndo();
               *pv = std::min(hi, *pv + step);
               changed();
           });
}
void boolRow(const std::string& l, bool& v)
{
    bool* pv = &v;
    actRow(l, yesNo(v), T("Switch", "Umschalten"), [=] {
        pushUndo();
        *pv = !*pv;
        changed();
    });
}
// one colour channel (shift 16 red, 8 green, 0 blue) of a packed colour with - / +
void colorRow(const std::string& l, uint32_t& c, int shift)
{
    uint32_t* pc = &c;
    const int v  = (int)((c >> shift) & 255);
    numRow(l, std::to_string(v),
           [=] {
               pushUndo();
               const int n = std::max(0, (int)((*pc >> shift) & 255) - 16);
               *pc         = (*pc & ~(255u << shift)) | ((uint32_t)n << shift);
               changed();
           },
           [=] {
               pushUndo();
               const int n = std::min(255, (int)((*pc >> shift) & 255) + 16);
               *pc         = (*pc & ~(255u << shift)) | ((uint32_t)n << shift);
               changed();
           });
}

// ================================================================ tabs
int partDepth(int i)
{
    int d = 0;
    while (i > 0 && i < (int)g_m.parts.size() && d < 16)
        i = g_m.parts[(size_t)i].parent, ++d;
    return d;
}

void tabParts()
{
    auto& p = P();
    clampSelection();
    headerRow(T("Parts (they move together with their parent)", "Teile (bewegen sich mit ihrem Elternteil)"));
    for (int i = 0; i < (int)g_m.parts.size(); ++i)
    {
        const int y = g_rowY;
        g_rowY += ROW_H - 3;
        if (!rowVisible(y))
            continue;
        if (i == g_part)
            p.box((float)RX + 4, (float)y, (float)RW - 8, ROW_H - 3.f, kSel);
        int count = 0;
        for (auto& s : g_m.solids)
            count += s.part == i ? 1 : 0;
        p.setFont(pb::FONT_SMALL);
        const std::string& n = g_m.parts[(size_t)i].name;
        p.text(RX + 8.f + 10.f * partDepth(i), y + 1.f, shorten_text(n, 150), i == g_part ? 0xffffff : kText);
        p.text(RX + 200.f, y + 1.f, std::format("{} · {}", roleText(g_m.parts[(size_t)i].role), count), kGrey);
        g_ctlNext.push_back({RX + 4, y, RW - 8, ROW_H - 3, [i] {
                                 g_part  = i;
                                 g_solid = -1;
                                 g_track = -1;
                             }});
    }
    buttonRow({{T("Part +", "Teil +"),
                [] {
                    pushUndo();
                    const Part& par = g_m.parts[(size_t)g_part];
                    g_part = addPart(g_m, std::format("part{}", g_m.parts.size()), Role::Other, g_part, par.pivot.x,
                                     par.pivot.y, par.pivotZ);
                    g_solid = -1;
                    changed();
                }},
               {T("Part -", "Teil -"),
                [] {
                    if (g_part <= 0)
                        return;
                    pushUndo();
                    removePart(g_part);
                    g_part  = std::max(0, g_part - 1);
                    g_solid = g_track = -1;
                    changed();
                }},
               {T("Rename", "Umbenennen"), [] {
                    std::string v = g_m.parts[(size_t)g_part].name;
                    if (g_part > 0 && editor_text_input(T("Name of the part", "Name des Teils"), v))
                    {
                        pushUndo();
                        g_m.parts[(size_t)g_part].name = pb::trim(v);
                        changed();
                    }
                }}});
    if (g_part <= 0)
    {
        textRow(T("The whole monster: animate it to turn / move / fade everything (e.g. falling over when dead).",
                  "Das ganze Monster: animiere es, um alles zu drehen / verschieben / auszublenden (z. B. Umfallen im Tod)."),
                3);
        return;
    }
    Part& pt = g_m.parts[(size_t)g_part];
    headerRow(pt.name);
    numRow(T("Parent", "Elternteil"), g_m.parts[(size_t)std::max(0, pt.parent)].name, [] {
        pushUndo();
        int& par = g_m.parts[(size_t)g_part].parent;
        par      = (par + g_part - 1) % g_part;  // only parts before it
        changed();
    }, [] {
        pushUndo();
        int& par = g_m.parts[(size_t)g_part].parent;
        par      = (par + 1) % g_part;
        changed();
    });
    numRow(T("Role", "Rolle"), roleText(pt.role), [] {
        pushUndo();
        Role& r = g_m.parts[(size_t)g_part].role;
        r       = (Role)std::max(1, ((int)r + (int)Role::COUNT - 2) % (int)Role::COUNT);
        changed();
    }, [] {
        pushUndo();
        Role& r = g_m.parts[(size_t)g_part].role;
        r       = (Role)std::max(1, ((int)r + 1) % (int)Role::COUNT);
        changed();
    });
    textRow(T("Pivot: the point the part turns around (shoulder, hip, neck ...).",
              "Drehpunkt: der Punkt, um den sich das Teil dreht (Schulter, Hüfte, Hals ...)."));
    floatRow(T("Pivot X (right)", "Drehpunkt X (rechts)"), pt.pivot.x, -16.f, 16.f, 0.25f);
    floatRow(T("Pivot Y (forward)", "Drehpunkt Y (vorn)"), pt.pivot.y, -16.f, 16.f, 0.25f);
    floatRow(T("Pivot Z (up)", "Drehpunkt Z (hoch)"), pt.pivotZ, -4.f, 32.f, 0.25f);
    buttonRow({{T("Pivot = middle of its solids", "Drehpunkt = Mitte seiner Körper"), [] {
                    float x = 0, y = 0, z = 0;
                    int n   = 0;
                    for (auto& s : g_m.solids)
                        if (s.part == g_part)
                            x += s.x, y += s.y, z += s.z, ++n;
                    if (!n)
                        return;
                    pushUndo();
                    Part& q  = g_m.parts[(size_t)g_part];
                    q.pivot  = {x / n, y / n};
                    q.pivotZ = z / n;
                    changed();
                }}});
}

std::vector<int> solidsOfPart()
{
    std::vector<int> v;
    for (size_t i = 0; i < g_m.solids.size(); ++i)
        if (g_m.solids[i].part == g_part)
            v.push_back((int)i);
    return v;
}

void newSolid(Prim prim)
{
    pushUndo();
    const Part& pt = g_m.parts[(size_t)g_part];
    Solid s;
    s.prim  = prim;
    s.part  = g_part;
    s.x     = pt.pivot.x;
    s.y     = pt.pivot.y;
    s.z     = std::max(2.f, pt.pivotZ);
    s.sx = s.sy = s.sz = 4.f;
    if (prim == Prim::Pyramid)
        s.taper = 0.f, s.detail = 4;
    if (prim == Prim::Sphere)
        s.detail = 10;
    if (g_solid >= 0 && g_solid < (int)g_m.solids.size())
        s.color = g_m.solids[(size_t)g_solid].color;
    g_m.solids.push_back(s);
    g_solid = (int)g_m.solids.size() - 1;
    changed();
}

void tabSolids()
{
    auto& p = P();
    clampSelection();
    headerRow(T("Solids of the part: ", "Körper des Teils: ") + g_m.parts[(size_t)g_part].name);
    const auto list = solidsOfPart();
    if (list.empty())
        textRow(T("No solids yet: add one below (it starts at the pivot of the part).",
                  "Noch keine Körper: unten einen hinzufügen (er beginnt am Drehpunkt des Teils)."));
    for (int si : list)
    {
        const Solid& s = g_m.solids[(size_t)si];
        const int y    = g_rowY;
        g_rowY += ROW_H - 3;
        if (!rowVisible(y))
            continue;
        if (si == g_solid)
            p.box((float)RX + 4, (float)y, (float)RW - 8, ROW_H - 3.f, kSel);
        p.box(RX + 8.f, y + 3.f, 10, 10, rgb((s.color >> 16) & 255, (s.color >> 8) & 255, s.color & 255));
        p.setFont(pb::FONT_SMALL);
        p.text(RX + 24.f, y + 1.f, std::format("#{} {}", si, primText(s.prim)), si == g_solid ? 0xffffff : kText);
        p.text(RX + 170.f, y + 1.f, std::format("{:.1f} x {:.1f} x {:.1f}", s.sx, s.sy, s.sz), kGrey);
        g_ctlNext.push_back({RX + 4, y, RW - 8, ROW_H - 3, [si] { g_solid = si; }});
    }
    buttonRow({{T("+ Box", "+ Quader"), [] { newSolid(Prim::Box); }},
               {T("+ Sphere", "+ Kugel"), [] { newSolid(Prim::Sphere); }},
               {T("+ Cylinder", "+ Zylinder"), [] { newSolid(Prim::Cylinder); }},
               {T("+ Pyramid", "+ Pyramide"), [] { newSolid(Prim::Pyramid); }}});
    const bool sel = g_solid >= 0 && g_solid < (int)g_m.solids.size();
    if (sel)
        buttonRow({{T("Copy", "Kopie"),
                    [] {
                        pushUndo();
                        Solid s = g_m.solids[(size_t)g_solid];
                        s.x += 1.f;
                        g_m.solids.push_back(s);
                        g_solid = (int)g_m.solids.size() - 1;
                        changed();
                    }},
                   {T("Mirror copy (x)", "Spiegel-Kopie (x)"),
                    [] {
                        pushUndo();
                        Solid s = g_m.solids[(size_t)g_solid];
                        s.x     = -s.x;
                        s.ry    = -s.ry;
                        s.rz    = -s.rz;
                        // on the mirrored part, if there is one (arm_L <-> arm_R, side -1 <-> 1)
                        const Part& pt = g_m.parts[(size_t)s.part];
                        for (size_t i = 1; i < g_m.parts.size(); ++i)
                            if (pt.side != 0 && g_m.parts[i].side == -pt.side && g_m.parts[i].role == pt.role &&
                                g_m.parts[i].index == pt.index)
                                s.part = (int)i;
                        g_m.solids.push_back(s);
                        g_solid = (int)g_m.solids.size() - 1;
                        changed();
                    }},
                   {T("Delete", "Löschen"), [] {
                        pushUndo();
                        g_m.solids.erase(g_m.solids.begin() + g_solid);
                        g_solid = -1;
                        changed();
                    }}});
    if (!sel)
    {
        headerRow(T("Whole monster", "Ganzes Monster"));
        floatRow(T("Shine (0 matt .. 1 glass)", "Glanz (0 matt .. 1 Glas)"), g_m.shine, 0.f, 1.f, 0.05f);
        textRow(T("Arrow keys / Page up / down move the selected solid. Click a solid in the preview to select it.",
                  "Pfeiltasten / Bild hoch / runter verschieben den gewählten Körper. Klick in der Vorschau wählt einen Körper."),
                3);
        return;
    }
    Solid& s = g_m.solids[(size_t)g_solid];
    headerRow(std::format("#{} {}", g_solid, primText(s.prim)));
    numRow(T("Shape", "Form"), primText(s.prim), [] {
        pushUndo();
        Prim& q = g_m.solids[(size_t)g_solid].prim;
        q       = (Prim)(((int)q + (int)Prim::COUNT - 1) % (int)Prim::COUNT);
        changed();
    }, [] {
        pushUndo();
        Prim& q = g_m.solids[(size_t)g_solid].prim;
        q       = (Prim)(((int)q + 1) % (int)Prim::COUNT);
        changed();
    });
    numRow(T("Part", "Teil"), g_m.parts[(size_t)std::clamp(s.part, 0, (int)g_m.parts.size() - 1)].name, [] {
        pushUndo();
        int& q = g_m.solids[(size_t)g_solid].part;
        q      = (q + (int)g_m.parts.size() - 1) % (int)g_m.parts.size();
        g_part = q;
        changed();
    }, [] {
        pushUndo();
        int& q = g_m.solids[(size_t)g_solid].part;
        q      = (q + 1) % (int)g_m.parts.size();
        g_part = q;
        changed();
    });
    floatRow(T("Position X (right)", "Position X (rechts)"), s.x, -16.f, 16.f, 0.25f);
    floatRow(T("Position Y (forward)", "Position Y (vorn)"), s.y, -16.f, 16.f, 0.25f);
    floatRow(T("Position Z (up)", "Position Z (hoch)"), s.z, -4.f, 32.f, 0.25f);
    floatRow(T("Size X", "Größe X"), s.sx, 0.2f, 32.f, 0.25f);
    floatRow(T("Size Y", "Größe Y"), s.sy, 0.2f, 32.f, 0.25f);
    floatRow(T("Size Z (height)", "Größe Z (Höhe)"), s.sz, 0.2f, 32.f, 0.25f);
    floatRow(T("Turn X", "Drehung X"), s.rx, -180.f, 180.f, 5.f);
    floatRow(T("Turn Y", "Drehung Y"), s.ry, -180.f, 180.f, 5.f);
    floatRow(T("Turn Z", "Drehung Z"), s.rz, -180.f, 180.f, 5.f);
    if (s.prim == Prim::Cylinder)
        floatRow(T("Top radius (0 = cone)", "Radius oben (0 = Kegel)"), s.taper, 0.f, 2.f, 0.05f);
    else if (s.prim == Prim::Pyramid)
        floatRow(T("Lower tip (0 = flat base)", "Untere Spitze (0 = flacher Boden)"), s.taper, 0.f, 2.f, 0.05f);
    if (s.prim != Prim::Box)
        intRow(T("Sides (detail)", "Seiten (Detail)"), s.detail, 3, 16, 1);
    colorRow(T("Red", "Rot"), s.color, 16);
    colorRow(T("Green", "Grün"), s.color, 8);
    colorRow(T("Blue", "Blau"), s.color, 0);
    actRow(T("Colour (hex RRGGBB)", "Farbe (hex RRGGBB)"), std::format("{:06X}", s.color & 0xffffff), T("Type...", "Eingeben..."),
           [] {
               std::string v = std::format("{:06X}", g_m.solids[(size_t)g_solid].color & 0xffffff);
               if (!editor_text_input(T("Colour as RRGGBB (hex)", "Farbe als RRGGBB (hex)"), v))
                   return;
               v = pb::trim(v);
               if (!v.empty() && v[0] == '#')
                   v.erase(0, 1);
               char* end = nullptr;
               const unsigned long c = std::strtoul(v.c_str(), &end, 16);
               if (v.empty() || (end && *end))
                   return;
               pushUndo();
               g_m.solids[(size_t)g_solid].color = 0xff000000u | (uint32_t)(c & 0xffffff);
               changed();
           });
}

std::vector<int> tracksOfPart()
{
    std::vector<int> v;
    auto& tr = g_m.poses[(size_t)g_pose].tracks;
    for (size_t i = 0; i < tr.size(); ++i)
        if (tr[i].part == g_part)
            v.push_back((int)i);
    return v;
}

void tabAnimation()
{
    auto& p = P();
    clampSelection();
    PoseAnim& pa = g_m.poses[(size_t)g_pose];
    {
        const int y = g_rowY;
        g_rowY += ROW_H + 2;
        if (rowVisible(y))
        {
            for (int i = 0; i < kPoses; ++i)
                btn(RX + 4 + i * 64, y, 60, ROW_H, poseName(i), [i] {
                    g_pose  = i;
                    g_time  = 0;
                    g_track = -1;
                }, i == g_pose);
            btn(RX + 4 + 4 * 64, y, RW - 8 - 4 * 64, ROW_H, g_play ? T("Pause", "Pause") : T("Play", "Abspielen"),
                [] { g_play = !g_play; });
        }
    }
    {
        const int y = g_rowY, x0 = RX + 8, w = RW - 16;
        g_rowY += 24;
        if (rowVisible(y))
        {
            const float len = std::max(pa.length, 0.01f);
            p.box((float)x0, y + 8.f, (float)w, 6, rgb(60, 30, 0));
            const float u = std::clamp(g_time / len, 0.f, 1.f);
            p.box(x0 + u * w - 1, (float)y + 2, 3, 18, kFrame);
            if (g_track >= 0 && g_track < (int)pa.tracks.size())
                for (auto& k : pa.tracks[(size_t)g_track].keys)
                    p.box(x0 + k.t * w - 2, y + 7.f, 5, 8, rgb(255, 255, 0));
            g_ctlNext.push_back({x0, y, w, 22, [=] {
                                     g_play = false;
                                     g_time = std::clamp((P().mouseX() - x0) / (float)w, 0.f, 1.f) * len;
                                 }});
            p.setFont(pb::FONT_SMALL);
            p.text((float)x0, y + 13.f, std::format("{:.2f}s", g_time), kGrey);
        }
    }
    if (g_pose < 2)
        floatRow(T("Length (s)", "Länge (s)"), pa.length, g_pose == 0 ? 0.5f : 0.15f, g_pose == 0 ? 20.f : 3.f,
                 g_pose == 0 ? 0.25f : 0.05f);
    else
        label((g_rowY += ROW_H) - ROW_H, T("Length (s)", "Länge (s)"), fmt2(pa.length) + T("  (fixed)", "  (fest)"), kGrey);
    numRow(T("Part", "Teil"), g_m.parts[(size_t)g_part].name, [] {
        g_part  = (g_part + (int)g_m.parts.size() - 1) % (int)g_m.parts.size();
        g_track = -1;
    }, [] {
        g_part  = (g_part + 1) % (int)g_m.parts.size();
        g_track = -1;
    });
    headerRow(T("Tracks of the part", "Spuren des Teils"));
    for (int ti : tracksOfPart())
    {
        const Track& t = pa.tracks[(size_t)ti];
        const int y    = g_rowY;
        g_rowY += ROW_H - 2;
        if (!rowVisible(y))
            continue;
        if (ti == g_track)
            p.box((float)RX + 4, (float)y, (float)RW - 8, ROW_H - 2.f, kSel);
        p.setFont(pb::FONT_SMALL);
        p.text(RX + 8.f, y + 2.f, shorten_text(channelText(t.ch), 160), ti == g_track ? 0xffffff : kText);
        std::string d;
        if (t.amp != 0)
            d += std::format("~{:.2f} x{}", t.amp, t.cycles);
        if (!t.keys.empty())
            d += std::format("  {} {}", t.keys.size(), T("keys", "Keys"));
        p.text(RX + 175.f, y + 2.f, shorten_text(d, 125), 0xffffff);
        g_ctlNext.push_back({RX + 4, y, RW - 8, ROW_H - 2, [ti] { g_track = ti; }});
    }
    buttonRow({{T("Add track", "Spur +"),
                [] {
                    pushUndo();
                    Track t;
                    t.part = g_part;
                    t.ch   = Channel::RotX;
                    g_m.poses[(size_t)g_pose].tracks.push_back(t);
                    g_track = (int)g_m.poses[(size_t)g_pose].tracks.size() - 1;
                    changed();
                }},
               {T("Remove track", "Spur -"), [] {
                    auto& tr = g_m.poses[(size_t)g_pose].tracks;
                    if (g_track < 0 || g_track >= (int)tr.size())
                        return;
                    pushUndo();
                    tr.erase(tr.begin() + g_track);
                    g_track = -1;
                    changed();
                }}});
    if (g_track < 0 || g_track >= (int)pa.tracks.size())
    {
        textRow(T("A track moves one channel of the part: a wave (strength, waves per pose, offset) plus keys at "
                  "the time mark. Idle and run loop, so use whole waves.",
                  "Eine Spur bewegt einen Kanal des Teils: eine Welle (Stärke, Wellen pro Pose, Versatz) plus Keys an der "
                  "Zeitmarke. Ruhe und Lauf wiederholen sich, also ganze Wellen nehmen."),
                4);
        return;
    }
    Track& t = pa.tracks[(size_t)g_track];
    headerRow(channelText(t.ch));
    numRow(T("Channel", "Kanal"), channelText(t.ch), [] {
        pushUndo();
        Track& q = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
        q.ch     = (Channel)(((int)q.ch + (int)Channel::COUNT - 1) % (int)Channel::COUNT);
        changed();
    }, [] {
        pushUndo();
        Track& q = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
        q.ch     = (Channel)(((int)q.ch + 1) % (int)Channel::COUNT);
        changed();
    });
    floatRow(T("Wave strength", "Wellen-Stärke"), t.amp, -360.f, 360.f, channelStep(t.ch));
    intRow(T("Waves per pose", "Wellen pro Pose"), t.cycles, 0, 64, 1);
    floatRow(T("Wave offset", "Wellen-Versatz"), t.phase, 0.f, 1.f, 0.05f);
    const float len  = std::max(pa.length, 0.01f);
    const float uNow = std::clamp(g_time / len, 0.f, 1.f);
    actRow(T("Key at the time mark", "Key an der Zeitmarke"), std::format("{:.2f}", uNow), T("Set...", "Setzen..."),
           [uNow] {
               Track& q      = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
               std::string v = fmt2(trackValue(Track{q.part, q.ch, 0, 1, 0, q.keys}, uNow, poseLoops(g_pose)));
               if (!editor_text_input(T("Value at this time (degrees / units / factor)",
                                        "Wert zu dieser Zeit (Grad / Einheiten / Faktor)"),
                                      v))
                   return;
               pushUndo();
               std::erase_if(q.keys, [uNow](const Key& k) { return std::abs(k.t - uNow) < 0.01f; });
               q.keys.push_back({uNow, std::strtof(pb::trim(v).c_str(), nullptr)});
               changed();
           });
    actRow(T("Nearest key", "Nächster Key"), std::to_string(t.keys.size()) + T(" keys", " Keys"), T("Delete", "Löschen"),
           [uNow] {
               Track& q = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
               if (q.keys.empty())
                   return;
               pushUndo();
               auto it = std::ranges::min_element(q.keys, {}, [uNow](const Key& k) { return std::abs(k.t - uNow); });
               q.keys.erase(it);
               changed();
           });
}

void tabAI()
{
    auto& b = g_m.behavior;
    headerRow(T("Behaviour in the game", "Verhalten im Spiel"));
    numRow(T("Behaviour", "Verhalten"), behaviorText(b.type), [] {
        pushUndo();
        auto& t = g_m.behavior.type;
        t       = (Behavior)(((int)t + (int)Behavior::COUNT - 1) % (int)Behavior::COUNT);
        changed();
    }, [] {
        pushUndo();
        auto& t = g_m.behavior.type;
        t       = (Behavior)(((int)t + 1) % (int)Behavior::COUNT);
        changed();
    });
    intRow(T("Notices you at (fields)", "Bemerkt dich ab (Felder)"), b.aggro, 0, 12, 1);
    intRow(T("Flees below HP", "Flieht unter HP"), b.fleeHp, 0, 90, 5, " %");
    intRow(T("Wanders (per turn)", "Streift umher (pro Zug)"), b.wander, 0, 100, 5, " %");
    intRow(T("Radius (fields)", "Radius (Felder)"), b.radius, 1, 10, 1);
    intRow(T("Pack size", "Rudelgröße"), b.packMin, 1, 8, 1);
    auto& g = g_m.game;
    headerRow(T("Monster type", "Monster-Typ"));
    actRow(T("Name (English)", "Name (Englisch)"), g.nameEn, T("Change", "Ändern"), [] {
        std::string v = g_m.game.nameEn;
        if (editor_text_input(T("Name (English)", "Name (Englisch)"), v))
        {
            pushUndo();
            g_m.game.nameEn = pb::trim(v);
            changed();
        }
    });
    actRow(T("Name (German)", "Name (Deutsch)"), g.nameDe, T("Change", "Ändern"), [] {
        std::string v = g_m.game.nameDe;
        if (editor_text_input(T("Name (German)", "Name (Deutsch)"), v))
        {
            pushUndo();
            g_m.game.nameDe = pb::trim(v);
            changed();
        }
    });
    intRow(T("Level", "Stufe"), g.level, 1, 50, 1);
    intRow(T("Hit points", "Trefferpunkte"), g.hitpoints, 1, 999, 1);
    intRow(T("Attack", "Angriff"), g.attack, 0, 150, 2);
    intRow(T("Defence", "Verteidigung"), g.defense, 0, 150, 2);
    intRow(T("Strength", "Stärke"), g.strength, 0, 99, 1);
    intRow(T("Armour", "Rüstung"), g.armor, 0, 50, 1);
    intRow(T("Speed (fields / turn)", "Tempo (Felder / Zug)"), g.speed, 0, 4, 1);
    intRow(T("Regeneration", "Regeneration"), g.regeneration, 0, 50, 1);
    boolRow(T("Flies", "Fliegt"), g.flying);
    boolRow(T("Appears randomly", "Erscheint zufällig"), g.randomSpawn);
    intRow(T("Icon (monster.png tile)", "Icon (monster.png Kachel)"), g.tile, 0, 200, 1);
    label((g_rowY += ROW_H) - ROW_H, T("Type id", "Typ-ID"), g.id > 0 ? std::to_string(g.id) : T("on saving", "beim Speichern"),
          kGrey);
}

// ================================================================ drawing
void drawPreview()
{
    auto& p = P();
    p.box((float)PV_X, (float)PV_Y, (float)PV_W, (float)PV_H, rgb(28, 24, 20));
    const float fx = PV_CX - 128, fy = PV_CY - 128;
    // floor of the map field (a square on the floor, seen by the tilted camera)
    float ax, ay, bx, by, cx, cy, dx, dy;
    project(-16, -16, 0, ax, ay);
    project(16, -16, 0, bx, by);
    project(16, 16, 0, cx, cy);
    project(-16, 16, 0, dx, dy);
    const uint32_t gc = rgb(60, 50, 40);
    p.line(ax, ay, bx, by, gc);
    p.line(bx, by, cx, cy, gc);
    p.line(cx, cy, dx, dy, gc);
    p.line(dx, dy, ax, ay, gc);
    float fx0, fy0, fx1, fy1;  // "front" mark: where the monster looks
    project(0, 12, 0, fx0, fy0);
    project(0, 16, 0, fx1, fy1);
    p.line(fx0, fy0, fx1, fy1, rgb(120, 90, 50));
    if (!g_have)
    {
        p.setFont(pb::FONT_DEFAULT);
        wrap_text(PV_X + 20, (int)PV_CY - 40,
                  T("New: start empty or from an example. Build the monster from boxes, spheres, cylinders and pyramids.",
                    "Neu: leer oder mit einem Beispiel anfangen. Baue das Monster aus Quadern, Kugeln, Zylindern und Pyramiden."),
                  PV_W - 40, 16, kText);
        return;
    }
    const uint32_t now   = p.elapsedMs();
    const uint32_t start = now - (uint32_t)std::lround(g_time * 1000.f);
    p.creature(pb::CREATURE_CUSTOM, Library::kEditorSlot, (pb::CreaturePose)g_pose, g_facing, start, fx, fy, 256, 256,
               255, true);
    // the same at its real size, like in the game
    p.box(PV_X + 4.f, PV_Y + 4.f, 40, 40, rgb(45, 40, 32));
    p.creature(pb::CREATURE_CUSTOM, Library::kEditorSlot, (pb::CreaturePose)g_pose, g_facing, start, PV_X + 8.f,
               PV_Y + 8.f, 32, 32, 255, true);
    // markers in the rest pose: pivot of the selected part (red cross), centre of the selected solid (cyan)
    if (g_part > 0 && g_part < (int)g_m.parts.size())
    {
        const Part& pt = g_m.parts[(size_t)g_part];
        float sx, sy;
        project(pt.pivot.x, pt.pivot.y, pt.pivotZ, sx, sy);
        p.line(sx - 6, sy, sx + 6, sy, rgb(255, 60, 60));
        p.line(sx, sy - 6, sx, sy + 6, rgb(255, 60, 60));
    }
    for (size_t i = 0; i < g_m.solids.size(); ++i)
    {
        const Solid& s = g_m.solids[i];
        if (s.part != g_part && (int)i != g_solid)
            continue;
        float sx, sy;
        project(s.x, s.y, s.z, sx, sy);
        const bool sel = (int)i == g_solid;
        p.box(sx - (sel ? 3 : 1), sy - (sel ? 3 : 1), sel ? 6.f : 2.f, sel ? 6.f : 2.f, sel ? rgb(0, 255, 255) : rgb(255, 255, 0));
    }
}

void drawFrame()
{
    auto& p = P();
    g_ctlNext.clear();
    p.clearScreen(0);
    p.setFont(pb::FONT_VERDANA_BOLD);
    p.text(8, 8, shorten_text(T("Mesh Editor", "Mesh-Editor") + (g_have ? ": " + (g_m.name.empty() ? T("(new)", "(neu)") : g_m.name) + (g_dirty ? " *" : "") : ""), 300),
           kText);
    btn(324, 4, 60, 22, T("New", "Neu"), [] { newMesh(); });
    btn(388, 4, 60, 22, T("Open", "Öffnen"), [] { openMesh(); });
    btn(452, 4, 60, 22, T("Save", "Speichern"), [] { save(); }, false, g_have);
    btn(516, 4, 52, 22, T("Undo", "Zurück-"), [] { undo(); }, false, !g_undo.empty());
    btn(572, 4, 60, 22, T("Exit", "Ende"), [] {}, false, true);  // handled in the loop (needs to leave it)
    drawPreview();
    const int by = PV_Y + PV_H + 4;
    for (int i = 0; i < kPoses; ++i)
        btn(PV_X + i * 54, by, 50, 20, poseName(i), [i] {
            g_pose = i;
            g_time = 0;
        }, i == g_pose, g_have);
    btn(PV_X + 4 * 54, by, 44, 20, g_play ? "||" : ">", [] { g_play = !g_play; }, false, g_have);
    btn(PV_X + 4 * 54 + 48, by, 40, 20, T("Turn", "Dreh"), [] { g_facing = (g_facing + 1) & 3; }, false, g_have);
    if (g_have)
    {
        static const char* en[4] = {"Parts", "Solids", "Animation", "AI & stats"};
        static const char* de[4] = {"Teile", "Körper", "Animation", "KI & Werte"};
        for (int i = 0; i < 4; ++i)
            btn(RX + i * 77, 32, 74, 22, T(en[i], de[i]), [i] { g_tab = i; }, i == g_tab);
        g_rowY = ROW_Y0 - g_scroll[(size_t)g_tab];
        switch (g_tab)
        {
        case 0: tabParts(); break;
        case 1: tabSolids(); break;
        case 2: tabAnimation(); break;
        default: tabAI(); break;
        }
        const int content   = g_rowY + g_scroll[(size_t)g_tab] - ROW_Y0;
        const int maxScroll = std::max(0, content - (ROW_Y1 - ROW_Y0));
        g_scroll[(size_t)g_tab] = std::clamp(g_scroll[(size_t)g_tab], 0, maxScroll);
        if (maxScroll > 0)
        {
            const float h = (float)(ROW_Y1 - ROW_Y0);
            p.box(RX + RW + 1.f, (float)ROW_Y0, 4, h, rgb(40, 20, 0));
            p.box(RX + RW + 1.f, ROW_Y0 + h * g_scroll[(size_t)g_tab] / content, 4, h * h / content, kFrame);
        }
    }
    p.setFont(pb::FONT_SMALL);
    std::string s = g_status;
    if (s.empty() || p.elapsedMs() - g_statusTime > 8000)
        s = g_have ? T("Click: select solid  Arrows / PgUp / PgDn: move it  Del: delete  Space: play  1-4: pose  R: turn  Z: undo  ESC: exit",
                       "Klick: Körper wählen  Pfeile / Bild: verschieben  Entf: löschen  Leer: abspielen  1-4: Pose  R: drehen  Z: zurück  ESC: Ende")
                   : T("ESC: back to the menu", "ESC: zurück ins Menü");
    p.text(8, 462, shorten_text(s, 624), g_status.empty() ? kGrey : rgb(255, 255, 160));
    g_ctl.swap(g_ctlNext);
}

void previewClick(int mx, int my)
{
    if (!g_have || !hit(mx, my, PV_X, PV_Y, PV_W, PV_H) || g_m.solids.empty())
        return;
    // nearest solid centre (rest pose), front ones win when close
    int best      = -1;
    float bestD   = 24.f * 24.f;
    for (size_t i = 0; i < g_m.solids.size(); ++i)
    {
        const Solid& s = g_m.solids[i];
        float sx, sy;
        project(s.x, s.y, s.z, sx, sy);
        const float d = (sx - mx) * (sx - mx) + (sy - my) * (sy - my);
        if (d < bestD)
            bestD = d, best = (int)i;
    }
    if (best < 0)
    {
        g_solid = -1;
        return;
    }
    g_solid = best;
    g_part  = g_m.solids[(size_t)best].part;
    g_track = -1;
    if (g_tab == 0 || g_tab == 3)
        g_tab = 1;
}

// moves the selected solid with the keyboard (in the model's axes, the preview turned with "Turn")
void nudge(float dx, float dy, float dz)
{
    if (g_solid < 0 || g_solid >= (int)g_m.solids.size())
        return;
    pushUndo();
    Solid& s = g_m.solids[(size_t)g_solid];
    // screen right / up -> model axes for the current facing
    const int f = g_facing & 3;
    const float mx = f == 0 ? dx : f == 1 ? -dy : f == 2 ? -dx : dy;
    const float my = f == 0 ? dy : f == 1 ? dx : f == 2 ? -dy : -dx;
    s.x = std::clamp(s.x + mx, -16.f, 16.f);
    s.y = std::clamp(s.y + my, -16.f, 16.f);
    s.z = std::clamp(s.z + dz, -4.f, 32.f);
    changed();
}
}  // namespace

// ================================================================ public
void mesh_editor()
{
    auto& p = P();
    if (g_have)
        publish();
    p.takeClick();
    p.mouseWheel();
    bool key_lock = true;
    uint32_t last = p.elapsedMs();
    for (;;)
    {
        p.examineKeyboard();
        const int mx = p.mouseX(), my = p.mouseY();
        const uint32_t now = p.elapsedMs();
        const float dt     = std::min(0.1f, (now - last) / 1000.f);
        last               = now;
        if (g_have && g_play)
        {
            g_time += dt;
            const float len = g_m.poses[(size_t)g_pose].length;
            if (poseLoops(g_pose))
                g_time = std::fmod(g_time, std::max(len, 0.01f));
            else if (g_time > len + 0.6f)
                g_time = 0;  // fight / dead play again after a short pause
        }
        if (const int wheel = p.mouseWheel(); wheel != 0 && mx >= RX)
            g_scroll[(size_t)g_tab] = std::max(0, g_scroll[(size_t)g_tab] - wheel * ROW_H * 3);
        bool leave = false;
        if (p.takeClick())
        {
            if (hit(mx, my, 572, 4, 60, 22))
                leave = true;
            else
            {
                bool used = false;
                for (auto& c : g_ctl)
                    if (hit(mx, my, c.x, c.y, c.w, c.h))
                    {
                        auto act = c.act;  // the action may rebuild the list
                        act();
                        used = true;
                        break;
                    }
                if (!used)
                    previewClick(mx, my);
            }
            p.takeClick();
        }
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_ESCAPE))
                leave = true;
            else if (p.keyPushed(pb::K_SPACE))
                g_play = !g_play, key_lock = true;
            else if (p.keyPushed(pb::letterKey('Z')))
                undo(), key_lock = true;
            else if (p.keyPushed(pb::letterKey('R')))
                g_facing = (g_facing + 1) & 3, key_lock = true;
            else if (p.keyPushed(pb::K_LEFT))
                nudge(-0.25f, 0, 0), key_lock = true;
            else if (p.keyPushed(pb::K_RIGHT))
                nudge(0.25f, 0, 0), key_lock = true;
            else if (p.keyPushed(pb::K_UP))
                nudge(0, 0.25f, 0), key_lock = true;
            else if (p.keyPushed(pb::K_DOWN))
                nudge(0, -0.25f, 0), key_lock = true;
            else if (p.keyPushed(pb::K_PAGE_UP))
                nudge(0, 0, 0.25f), key_lock = true;
            else if (p.keyPushed(pb::K_PAGE_DOWN))
                nudge(0, 0, -0.25f), key_lock = true;
            else if (p.keyPushed(pb::K_DELETE) && g_solid >= 0 && g_solid < (int)g_m.solids.size())
            {
                pushUndo();
                g_m.solids.erase(g_m.solids.begin() + g_solid);
                g_solid = -1;
                changed();
                key_lock = true;
            }
            else
                for (int i = 0; i < kPoses; ++i)
                    if (p.keyPushed(pb::K_0 + 1 + i))
                    {
                        g_pose = i, g_time = 0, key_lock = true;
                        break;
                    }
        }
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;
        if (leave)
        {
            if (maybeSave())
                break;
            key_lock = true;
        }
        drawFrame();
        p.flip();
    }
    p.takeClick();
}

}  // namespace ll

#endif  // BUILD_MESHEDITOR
