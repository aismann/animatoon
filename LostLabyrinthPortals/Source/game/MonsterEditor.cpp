// Lost Labyrinth: Portals - monster editor
//
// Opened from the main menu ("Monster Editor"). Turns an image (PNG / JPG) into an animated DrawNode monster:
// pb::mon::buildFromImage traces the colours into polygons, AutoRig ("the small AI") cuts the shape into body,
// head, legs, tail, wings ... and generates idle / run / fight / dead animations. Everything can be corrected:
//   Image     : trace settings (colours, detail, smoothing, view from above / side, turn, mirror, outline)
//   Parts     : select / rename / role / parent / pivot, assign polygons to parts, drawing order, colours
//   Animation : pose, time line, per part tracks (sine wave + keyframes) for turn, move, scale, brightness, alpha
//   AI & stats: behaviour in the game (chase, coward, hit and run, keep distance, wander, guard, ambush, pack),
//               "AI suggestion" from the shape, monster stats and names
// Saved as Content/monsters/<name>.xml (Windows: straight into the project, added to manifest.txt; Android:
// <writable>/editor/monsters). Saving registers the monster type at once: the map editor can place it.
//
// Images are looked for in Content/monster_images/ (on disk) and <writable>/editor/monster_images/, or any path
// typed in.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>

#include "game/Game.h"

#ifdef BUILD_MONSTEREDITOR  // BuildConfig.h
#include "pb/MonsterBuild.h"
#include "pb/MonsterModel.h"

namespace ll
{
namespace
{
using namespace pb::mon;
namespace fs = std::filesystem;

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

// preview: model box (32 units) drawn 8x
constexpr int PV_X = 8, PV_Y = 32, PV_W = 304, PV_H = 372;
constexpr float PV_SCALE = 8.f;
constexpr float PV_CX = PV_X + PV_W * 0.5f, PV_CY = PV_Y + 16 + 128 + 24;
// right panel
constexpr int RX = 324, RW = 308, ROW_Y0 = 58, ROW_H = 19, ROW_Y1 = 440;

// ================================================================ state
Model g_m;
bool g_have = false, g_dirty = false;
Image g_img;
bool g_imgOk     = false;
int g_imgSheet   = -1;
std::string g_imgPath;  // as read (res:..., or a disk path)
BuildInfo g_info;
std::vector<Model> g_undo;

int g_tab = 0;  // 0 image, 1 parts, 2 animation, 3 AI & stats
std::array<int, 4> g_scroll{};
int g_pose = 0;
bool g_play = true;
float g_time = 0;
int g_facing = 0;
int g_part = 1, g_poly = -1, g_track = -1, g_partTop = 0;
enum ClickMode
{
    CLICK_SELECT = 0,
    CLICK_ASSIGN,  // click a polygon: it goes to the selected part
    CLICK_PIVOT    // click: pivot of the selected part
};
int g_click = CLICK_SELECT;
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
    case Channel::Rot: return T("Turn", "Drehen");
    case Channel::X: return T("Move X", "Verschieben X");
    case Channel::Y: return T("Move Y", "Verschieben Y");
    case Channel::ScaleX: return T("Scale X", "Skalieren X");
    case Channel::ScaleY: return T("Scale Y", "Skalieren Y");
    case Channel::Bright: return T("Brightness", "Helligkeit");
    case Channel::RotX: return T("Turn X (3D)", "Drehen X (3D)");
    case Channel::RotY: return T("Turn Y (3D)", "Drehen Y (3D)");
    case Channel::Z: return T("Move Z (3D)", "Verschieben Z (3D)");
    default: return T("Opacity", "Deckkraft");
    }
}
float channelStep(Channel c)
{
    switch (c)
    {
    case Channel::Rot: return 2.f;
    case Channel::X:
    case Channel::Y: return 0.25f;
    default: return 0.05f;
    }
}

std::string behaviorText(Behavior b)
{
    switch (b)
    {
    case Behavior::Chase: return T("Chase", "Jagen");
    case Behavior::Coward: return T("Coward", "Feigling");
    case Behavior::HitAndRun: return T("Hit and run", "Zuschlagen + Rückzug");
    case Behavior::KeepDistance: return T("Keep distance", "Abstand halten");
    case Behavior::Wander: return T("Wander", "Umherstreifen");
    case Behavior::Guard: return T("Guard", "Wache");
    case Behavior::Ambush: return T("Ambush", "Hinterhalt");
    case Behavior::Pack: return T("Pack", "Rudel");
    default: return "";
    }
}
std::string behaviorHelp(Behavior b)
{
    switch (b)
    {
    case Behavior::Chase:
        return T("Walks straight at you once it noticed you (like the old monsters).",
                 "Läuft direkt auf dich zu, sobald es dich bemerkt hat (wie die alten Monster).");
    case Behavior::Coward:
        return T("Fights, but runs away below the flee HP. Cornered it fights back.",
                 "Kämpft, flieht aber unter den Flucht-HP. In der Ecke wehrt es sich.");
    case Behavior::HitAndRun:
        return T("Attacks, steps back one field and comes again.",
                 "Greift an, weicht ein Feld zurück und kommt wieder.");
    case Behavior::KeepDistance:
        return T("Stays 'radius' fields away until you come close.",
                 "Hält 'Radius' Felder Abstand, bis du herankommst.");
    case Behavior::Wander:
        return T("Strolls around while it has not seen you.", "Streift umher, solange es dich nicht gesehen hat.");
    case Behavior::Guard:
        return T("Never leaves 'radius' fields around its start field.",
                 "Verlässt nie 'Radius' Felder um sein Startfeld.");
    case Behavior::Ambush:
        return T("Does not move until you are within aggro range, then jumps at you (faster).",
                 "Bewegt sich nicht, bis du in Aggro-Reichweite bist, dann springt es dich an (schneller).");
    case Behavior::Pack:
        return T("Waits until 'pack size' of its kind are near you, then all attack.",
                 "Wartet, bis 'Rudelgröße' seiner Art bei dir sind, dann greifen alle an.");
    default: return "";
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
    if (g_undo.size() > 30)
        g_undo.erase(g_undo.begin());
}
void changed(bool geometry)
{
    if (geometry)
        g_m.triangulate();
    g_m.ensureRoot();
    g_m.fixPoseLengths();
    g_dirty = true;
    publish();
}
void clampSelection()
{
    g_part = std::clamp(g_part, 0, std::max(0, (int)g_m.parts.size() - 1));
    if (g_poly >= (int)g_m.polys.size())
        g_poly = -1;
}

bool rebuild()
{
    if (!g_imgOk)
    {
        status(T("No image loaded", "Kein Bild geladen"));
        return false;
    }
    Model m = g_m;
    BuildInfo info;
    if (!buildFromImage(g_img, m, &info))
    {
        status(T("Nothing visible in the image (transparency / background?)",
                 "Im Bild ist nichts sichtbar (Transparenz / Hintergrund?)"));
        return false;
    }
    g_m    = std::move(m);
    g_info = info;
    g_part = std::min(1, (int)g_m.parts.size() - 1);
    g_poly = g_track = -1;
    changed(false);
    std::string s = std::format("{}: {} {}, {} {}, {} {}", info.bodyType, info.parts, T("parts", "Teile"),
                                info.polys, T("polygons", "Polygone"), info.triangles, T("triangles", "Dreiecke"));
    status(s);
    return true;
}

// ================================================================ files
std::vector<std::string> imageDirs()
{
    std::vector<std::string> v;
    if (!P().resourceDiskRoot().empty())
        v.push_back(P().resourceDiskRoot() + "monster_images/");
    v.push_back(P().writeRoot() + "/editor/monster_images/");
    return v;
}
bool isImageName(const std::string& n)
{
    const std::string l = pb::lcase(n);
    return l.ends_with(".png") || l.ends_with(".jpg") || l.ends_with(".jpeg");
}

bool loadImage(const std::string& path)
{
    auto data = pb::readFile(path);
    if (!data || data->empty())
    {
        status(T("Can't read ", "Kann nicht lesen: ") + path);
        return false;
    }
    Image img;
    if (!P().decodeImage(*data, img.w, img.h, img.rgba) || img.w <= 0 || img.h <= 0)
    {
        status(T("Not a PNG / JPG image: ", "Kein PNG/JPG-Bild: ") + path);
        return false;
    }
    g_img     = std::move(img);
    g_imgOk   = true;
    g_imgPath = path;
    // the preview shows the file through Axmol's texture cache (relative paths = bundled files)
    const std::string tex = path.starts_with("res:") ? path.substr(4) : path;
    g_imgSheet            = P().loadSheetFile(tex, g_img.w, g_img.h);
    return true;
}

// picks an image file; returns "" if cancelled
std::string chooseImage()
{
    std::vector<std::string> paths, labels;
    for (auto& n : P().resourceNames())
        if (n.starts_with("monster_images/") && isImageName(n))
            paths.push_back("res:" + n), labels.push_back(n);
    for (auto& d : imageDirs())
    {
        std::error_code ec;
        for (auto& e : fs::directory_iterator(d, ec))
            if (e.is_regular_file() && isImageName(e.path().filename().string()))
            {
                const std::string full = e.path().string();
                if (std::ranges::find(labels, "monster_images/" + e.path().filename().string()) != labels.end())
                    continue;
                paths.push_back(full);
                labels.push_back(full);
            }
    }
    labels.push_back(T("> Type a path ...", "> Pfad eingeben ..."));
    const int c = editor_choose(T("Image for the monster (PNG / JPG)", "Bild für das Monster (PNG / JPG)"), labels);
    if (c < 0)
        return "";
    if (c < (int)paths.size())
        return paths[(size_t)c];
    std::string path = g_imgPath.starts_with("res:") ? std::string() : g_imgPath;
    std::string hint = T("Path of the image, e.g. ", "Pfad des Bildes, z.B. ") + imageDirs().back() + "monster.png";
    if (!editor_text_input(hint, path) || pb::trim(path).empty())
        return "";
    return pb::trim(path);
}

std::string sanitize(std::string n)
{
    n = pb::trim(n);
    for (auto& c : n)
        if (!(std::isalnum((unsigned char)c) || c == '_' || c == '-'))
            c = '_';
    return n.empty() ? std::string("monster") : n;
}

std::string stem(const std::string& path)
{
    std::string f = file_part(path.starts_with("res:") ? path.substr(4) : path);
    const size_t dot = f.find_last_of('.');
    return dot == std::string::npos ? f : f.substr(0, dot);
}

std::vector<std::string> modelFiles()
{
    std::vector<std::string> v;
    for (auto& n : P().resourceNames())
        if (n.starts_with("monsters/") && n.ends_with(".xml") && n.find('/', 9) == std::string::npos)
            v.push_back(n.substr(9));
    std::ranges::sort(v);
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

bool save()
{
    if (!g_have)
        return false;
    if (g_m.name.empty())
    {
        std::string n = "monster";
        if (!editor_text_input(T("Name of the monster (file name)", "Name des Monsters (Dateiname)"), n))
            return false;
        g_m.name = sanitize(n);
    }
    if (g_m.game.nameEn.empty() && g_m.game.nameDe.empty())
        g_m.game.nameEn = g_m.game.nameDe = g_m.name;
    // the monster type id is fixed on the first save (maps store it)
    const int id = register_custom_monster(g_m);
    if (id <= 0)
    {
        status(T("No free monster type id!", "Keine freie Monster-Typ-ID!"));
        return false;
    }
    g_m.game.id            = id;
    const std::string xml  = toXml(g_m);
    const std::string rel  = "monsters/" + g_m.name + ".xml";
    const bool newFile     = !pb::fileExists("res:" + rel);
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
    g_have   = true;
    g_dirty  = false;
    g_undo.clear();
    g_part   = std::min(1, (int)g_m.parts.size() - 1);
    g_poly   = g_track = -1;
    g_time   = 0;
    g_pose   = 0;
    g_facing = g_m.view == View::Side ? 1 : 0;
    g_click  = CLICK_SELECT;
    publish();
}

void newMonster()
{
    if (!maybeSave())
        return;
    const std::string path = chooseImage();
    if (path.empty() || !loadImage(path))
        return;
    const int v = editor_choose(T("How does the image show the monster?", "Wie zeigt das Bild das Monster?"),
                                {T("From above (head up)", "Von oben (Kopf nach oben)"),
                                 T("From the side (head right)", "Von der Seite (Kopf nach rechts)")});
    if (v < 0)
        return;
    Model m;
    m.name  = sanitize(stem(path));
    m.image = path;
    m.view  = v == 1 ? View::Side : View::Top;
    m.game.nameEn = m.game.nameDe = m.name;
    startModel(m);
    g_dirty = true;
    if (rebuild())
    {
        g_m.behavior = suggestBehavior(g_m);
        suggestStats(g_m);
        g_undo.clear();
        changed(false);
    }
}

void openMonster()
{
    if (!maybeSave())
        return;
    const auto files = modelFiles();
    if (files.empty())
    {
        status(T("No monsters saved yet", "Noch keine Monster gespeichert"));
        return;
    }
    const int c = editor_choose(T("Open monster", "Monster öffnen"), files);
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
        m.name = stem(files[(size_t)c]);
    g_imgOk    = false;
    g_imgSheet = -1;
    if (!m.image.empty())
        loadImage(m.image);  // for the thumbnail and tracing again; the model works without it
    startModel(m);
    status(T("Loaded ", "Geladen: ") + files[(size_t)c] + (g_imgOk ? "" : T("  (image not found)", "  (Bild nicht gefunden)")));
}

// ================================================================ preview coordinates (default facing only)
bool overlaysValid()
{
    return g_facing == (g_m.view == View::Side ? 1 : 0);
}
float screenX(float mx)
{
    return PV_CX + mx * PV_SCALE;
}
float screenY(float my)
{
    return PV_CY - my * PV_SCALE;
}
Pt toModel(int sx, int sy)
{
    return {(sx - PV_CX) / PV_SCALE, (PV_CY - sy) / PV_SCALE};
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

// a row of the right panel (scrolled); returns the y it was drawn at or -1 when outside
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
// label, value and - / + buttons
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
// label, value and one button
void actRow(const std::string& l, const std::string& v, const std::string& b, std::function<void()> act)
{
    const int y = g_rowY;
    g_rowY += ROW_H;
    if (!rowVisible(y))
        return;
    label(y, l, v);
    btn(RX + RW - 90, y, 88, ROW_H - 2, b, std::move(act));
}
// a full width button row (up to 3 buttons)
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
    p.text(RX + 4.f, y + 3.f, h, kFrame);
    p.line(RX + 4.f, y + ROW_H - 2.f, RX + RW - 4.f, y + ROW_H - 2.f, rgb(120, 60, 0));
}
std::string fmt1(float v)
{
    return std::format("{:.2f}", v);
}
std::string yesNo(bool b)
{
    return b ? T("yes", "ja") : T("no", "nein");
}

// int property with - / +: changes rebuild the model from the image if `retrace`
void intRow(const std::string& l, int& v, int lo, int hi, int step, bool retrace, const std::string& unit = "")
{
    int* pv = &v;
    numRow(l, std::to_string(v) + unit,
           [=] {
               if (*pv - step < lo)
                   return;
               pushUndo();
               *pv -= step;
               retrace ? (void)rebuild() : changed(false);
           },
           [=] {
               if (*pv + step > hi)
                   return;
               pushUndo();
               *pv += step;
               retrace ? (void)rebuild() : changed(false);
           });
}
void floatRow(const std::string& l, float& v, float lo, float hi, float step, bool retrace)
{
    float* pv = &v;
    numRow(l, fmt1(v),
           [=] {
               pushUndo();
               *pv = std::max(lo, *pv - step);
               retrace ? (void)rebuild() : changed(false);
           },
           [=] {
               pushUndo();
               *pv = std::min(hi, *pv + step);
               retrace ? (void)rebuild() : changed(false);
           });
}
void boolRow(const std::string& l, bool& v, bool retrace)
{
    bool* pv = &v;
    actRow(l, yesNo(v), T("Switch", "Umschalten"), [=] {
        pushUndo();
        *pv = !*pv;
        retrace ? (void)rebuild() : changed(false);
    });
}

// ================================================================ tabs
void tabImage()
{
    auto& p = P();
    // thumbnail
    const int ty = g_rowY, th = 96;
    g_rowY += th + 4;
    if (rowVisible(ty) || rowVisible(ty + th - ROW_H))
    {
        p.box((float)RX + 4, (float)ty, (float)RW - 8, (float)th, rgb(20, 20, 20));
        if (g_imgOk && g_imgSheet >= 0 && g_img.w > 0 && g_img.h > 0)
        {
            const float s = std::min((RW - 12.f) / g_img.w, (th - 4.f) / g_img.h);
            const float dw = g_img.w * s, dh = g_img.h * s;
            p.blit(g_imgSheet, 0, 0, g_img.w, g_img.h, RX + 4 + (RW - 8 - dw) / 2, ty + (th - dh) / 2, 255, false, dw, dh);
        }
        else
        {
            p.setFont(pb::FONT_SMALL);
            p.text(RX + 12.f, ty + th / 2.f - 6, T("No image loaded", "Kein Bild geladen"), kGrey);
        }
    }
    buttonRow({{T("Load image...", "Bild laden..."),
                [] {
                    const std::string path = chooseImage();
                    if (!path.empty() && loadImage(path))
                    {
                        pushUndo();
                        g_m.image = path;
                        rebuild();
                    }
                }},
               {T("Trace again", "Neu berechnen"), [] {
                    pushUndo();
                    rebuild();
                }}});
    headerRow(T("Tracing", "Umwandlung"));
    actRow(T("View", "Ansicht"), g_m.view == View::Side ? T("side", "Seite") : T("above", "oben"),
           T("Switch", "Umschalten"), [] {
               pushUndo();
               g_m.view = g_m.view == View::Side ? View::Top : View::Side;
               g_facing = g_m.view == View::Side ? 1 : 0;
               if (!rebuild())
                   changed(false);
           });
    intRow(T("Turn image (x90°)", "Bild drehen (x90°)"), g_m.trace.rotate, 0, 3, 1, true);
    boolRow(T("Mirror image", "Bild spiegeln"), g_m.trace.flipX, true);
    intRow(T("Colours", "Farben"), g_m.trace.colors, 2, 16, 1, true);
    intRow(T("Detail (pixels)", "Detail (Pixel)"), g_m.trace.detail, 32, 256, 16, true);
    floatRow(T("Simplify", "Vereinfachen"), g_m.trace.simplify, 0.f, 3.f, 0.2f, true);
    intRow(T("Smooth", "Glätten"), g_m.trace.smooth, 0, 3, 1, true);
    intRow(T("Min. speck size", "Min. Fleckgröße"), g_m.trace.minArea, 1, 80, 2, true);
    floatRow(T("Size in the field", "Größe im Feld"), g_m.trace.fill, 0.3f, 1.f, 0.05f, true);
    boolRow(T("Remove background", "Hintergrund entfernen"), g_m.trace.keyBackground, true);
    intRow(T("Background tolerance", "Hintergrund-Toleranz"), g_m.trace.bgTolerance, 0, 160, 10, true);
    boolRow(T("AutoRig (AI)", "Auto-Rig (KI)"), g_m.trace.autoRig, true);
    headerRow(T("Look", "Aussehen"));
    floatRow(T("Outline", "Umriss"), g_m.outline, 0.f, 3.f, 0.1f, false);
    floatRow(T("Seam", "Naht"), g_m.seam, 0.f, 1.5f, 0.05f, false);
    actRow(T("Outline colour", "Umrissfarbe"), std::format("{:06x}", g_m.outlineColor & 0xffffff), T("Change", "Ändern"),
           [] {
               std::string v = std::format("{:06x}", g_m.outlineColor & 0xffffff);
               if (editor_text_input(T("Outline colour (hex RRGGBB)", "Umrissfarbe (hex RRGGBB)"), v))
               {
                   pushUndo();
                   g_m.outlineColor = 0xff000000u | (uint32_t)std::strtoul(pb::trim(v).c_str(), nullptr, 16);
                   changed(false);
               }
           });
    if (!g_info.notes.empty())
    {
        headerRow(T("AutoRig found", "Auto-Rig hat erkannt"));
        for (auto& n : g_info.notes)
        {
            const int y = g_rowY;
            g_rowY += ROW_H;
            if (rowVisible(y))
            {
                p.setFont(pb::FONT_SMALL);
                p.text(RX + 8.f, y + 3.f, shorten_text(n, RW - 12), 0xffffff);
            }
        }
    }
}

void tabParts()
{
    auto& p = P();
    clampSelection();
    // part list
    const int rows = 9, ly = g_rowY, rh = 17;
    g_rowY += rows * rh + 4;
    const int n = (int)g_m.parts.size();
    g_partTop   = std::clamp(g_partTop, 0, std::max(0, n - rows));
    if (rowVisible(ly) || rowVisible(ly + rows * rh - ROW_H))
    {
        p.box((float)RX + 4, (float)ly, (float)RW - 8, (float)rows * rh, rgb(25, 10, 0));
        for (int r = 0; r < rows && g_partTop + r < n; ++r)
        {
            const int i = g_partTop + r;
            const Part& pt = g_m.parts[(size_t)i];
            const int y    = ly + r * rh;
            if (i == g_part)
                p.box((float)RX + 5, (float)y, (float)RW - 10, (float)rh, kSel);
            int polys = 0;
            for (auto& q : g_m.polys)
                polys += q.part == i ? 1 : 0;
            p.setFont(pb::FONT_SMALL);
            const std::string par = pt.parent >= 0 && pt.parent < n ? g_m.parts[(size_t)pt.parent].name : "-";
            p.text(RX + 8.f, y + 2.f, shorten_text(pt.name, 100), i == g_part ? 0xffffff : kText);
            p.text(RX + 112.f, y + 2.f, shorten_text(roleText(pt.role), 70), 0xffffff);
            p.text(RX + 186.f, y + 2.f, shorten_text("< " + par, 80), kGrey);
            p.text(RX + 270.f, y + 2.f, std::to_string(polys), kGrey);
            g_ctlNext.push_back({RX + 4, y, RW - 8, rh, [i] {
                                     g_part  = i;
                                     g_track = -1;
                                 }});
        }
        if (n > rows)
        {
            btn(RX + RW - 22, ly, 18, 16, "^", [] { g_partTop = std::max(0, g_partTop - 3); });
            btn(RX + RW - 22, ly + rows * rh - 16, 18, 16, "v", [] { g_partTop += 3; });
        }
    }
    const bool root = g_part == 0;
    buttonRow({{T("New part", "Neues Teil"),
                [] {
                    pushUndo();
                    Part pt;
                    pt.name   = std::format("part{}", g_m.parts.size());
                    pt.role   = Role::Other;
                    pt.parent = g_m.parts.size() > 1 ? 1 : 0;
                    g_m.parts.push_back(pt);
                    g_part  = (int)g_m.parts.size() - 1;
                    g_click = CLICK_ASSIGN;
                    changed(false);
                    status(T("Click polygons in the preview to give them to the new part",
                             "Polygone in der Vorschau anklicken, um sie dem neuen Teil zu geben"));
                }},
               {T("Delete part", "Teil löschen"),
                [root] {
                    if (root || g_part <= 0 || g_part >= (int)g_m.parts.size())
                        return;
                    pushUndo();
                    const int dead = g_part, parent = g_m.parts[(size_t)dead].parent;
                    for (auto& q : g_m.polys)
                        if (q.part == dead)
                            q.part = parent;
                    for (auto& pa : g_m.poses)
                        std::erase_if(pa.tracks, [dead](const Track& t) { return t.part == dead; });
                    g_m.parts.erase(g_m.parts.begin() + dead);
                    auto fix = [dead](int& i) {
                        if (i == dead)
                            i = 0;
                        else if (i > dead)
                            --i;
                    };
                    for (auto& pt : g_m.parts)
                        if (pt.parent >= 0)
                            fix(pt.parent);
                    for (auto& q : g_m.polys)
                        fix(q.part);
                    for (auto& pa : g_m.poses)
                        for (auto& t : pa.tracks)
                            fix(t.part);
                    g_part = std::max(0, parent > dead ? parent - 1 : parent);
                    changed(false);
                }}});
    if (g_part >= 0 && g_part < n)
    {
        Part& pt = g_m.parts[(size_t)g_part];
        actRow(T("Name", "Name"), pt.name, T("Rename", "Umbenennen"), [] {
            std::string v = g_m.parts[(size_t)g_part].name;
            if (editor_text_input(T("Name of the part", "Name des Teils"), v) && !pb::trim(v).empty())
            {
                pushUndo();
                g_m.parts[(size_t)g_part].name = pb::trim(v);
                changed(false);
            }
        });
        if (!root)
        {
            actRow(T("Role", "Rolle"), roleText(pt.role), T("Next", "Weiter"), [] {
                pushUndo();
                Part& q = g_m.parts[(size_t)g_part];
                q.role  = (Role)(((int)q.role % ((int)Role::COUNT - 1)) + 1);  // never root
                changed(false);
            });
            actRow(T("Hangs on", "Hängt an"), g_m.parts[(size_t)std::clamp(pt.parent, 0, n - 1)].name,
                   T("Next", "Weiter"), [] {
                       pushUndo();
                       Part& q  = g_m.parts[(size_t)g_part];
                       q.parent = (q.parent + 1) % std::max(1, g_part);  // only parts before it
                       changed(false);
                   });
            intRow(T("Side (-1 left, 1 right)", "Seite (-1 links, 1 rechts)"), pt.side, -1, 1, 1, false);
            intRow(T("Order (legs)", "Reihenfolge (Beine)"), pt.index, 0, 20, 1, false);
        }
        actRow(T("Pivot", "Drehpunkt"), std::format("{:.1f}, {:.1f}", pt.pivot.x, pt.pivot.y),
               g_click == CLICK_PIVOT ? T("Click...", "Klicken...") : T("Set", "Setzen"), [] {
                   g_click = g_click == CLICK_PIVOT ? CLICK_SELECT : CLICK_PIVOT;
                   if (g_click == CLICK_PIVOT)
                       status(T("Click the pivot in the preview", "Drehpunkt in der Vorschau anklicken"));
               });
    }
    headerRow(T("Polygons", "Polygone"));
    actRow(T("Click in preview", "Klick in Vorschau"),
           g_click == CLICK_ASSIGN ? T("gives to part", "gibt an Teil") : T("selects", "wählt aus"),
           T("Switch", "Umschalten"), [] { g_click = g_click == CLICK_ASSIGN ? CLICK_SELECT : CLICK_ASSIGN; });
    if (g_poly >= 0 && g_poly < (int)g_m.polys.size())
    {
        const Poly& q = g_m.polys[(size_t)g_poly];
        label(g_rowY, T("Selected", "Ausgewählt"),
              std::format("#{} {} {}", g_poly, T("of", "von"), g_m.parts[(size_t)std::clamp(q.part, 0, n - 1)].name));
        g_rowY += ROW_H;
        buttonRow({{T("To front", "Nach vorne"),
                    [] {
                        if (g_poly + 1 >= (int)g_m.polys.size())
                            return;
                        pushUndo();
                        std::swap(g_m.polys[(size_t)g_poly], g_m.polys[(size_t)g_poly + 1]);
                        ++g_poly;
                        changed(false);
                    }},
                   {T("To back", "Nach hinten"),
                    [] {
                        if (g_poly <= 0)
                            return;
                        pushUndo();
                        std::swap(g_m.polys[(size_t)g_poly], g_m.polys[(size_t)g_poly - 1]);
                        --g_poly;
                        changed(false);
                    }},
                   {T("Delete", "Löschen"), [] {
                        pushUndo();
                        g_m.polys.erase(g_m.polys.begin() + g_poly);
                        g_poly = -1;
                        changed(false);
                    }}});
        actRow(T("Colour", "Farbe"), std::format("{:06x}", q.color & 0xffffff), T("Change", "Ändern"), [] {
            std::string v = std::format("{:06x}", g_m.polys[(size_t)g_poly].color & 0xffffff);
            if (editor_text_input(T("Colour (hex RRGGBB)", "Farbe (hex RRGGBB)"), v))
            {
                pushUndo();
                g_m.polys[(size_t)g_poly].color = 0xff000000u | (uint32_t)std::strtoul(pb::trim(v).c_str(), nullptr, 16);
                changed(false);
            }
        });
    }
    headerRow(T("AI", "KI"));
    buttonRow({{T("New animations from the parts (AI)", "Animationen aus den Teilen neu (KI)"), [] {
                    pushUndo();
                    generateAnimations(g_m);
                    changed(false);
                    status(T("Animations generated", "Animationen erzeugt"));
                }}});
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
            for (int i = 0; i < kPoses; ++i)
                btn(RX + 4 + i * 64, y, 60, ROW_H, poseName(i), [i] {
                    g_pose  = i;
                    g_time  = 0;
                    g_track = -1;
                }, i == g_pose);
        if (rowVisible(y))
            btn(RX + 4 + 4 * 64, y, RW - 8 - 4 * 64, ROW_H, g_play ? T("Pause", "Pause") : T("Play", "Abspielen"),
                [] { g_play = !g_play; });
    }
    // time line with the keys of the selected track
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
                 g_pose == 0 ? 0.25f : 0.05f, false);
    else
        label((g_rowY += ROW_H) - ROW_H, T("Length (s)", "Länge (s)"), fmt1(pa.length) + T("  (fixed)", "  (fest)"), kGrey);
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
        p.text(RX + 8.f, y + 2.f, channelText(t.ch), ti == g_track ? 0xffffff : kText);
        std::string d;
        if (t.amp != 0)
            d += std::format("~{:.2f} x{}", t.amp, t.cycles);
        if (!t.keys.empty())
            d += std::format("  {} {}", t.keys.size(), T("keys", "Keys"));
        p.text(RX + 130.f, y + 2.f, shorten_text(d, 170), 0xffffff);
        g_ctlNext.push_back({RX + 4, y, RW - 8, ROW_H - 2, [ti] { g_track = ti; }});
    }
    buttonRow({{T("Add track", "Spur +"),
                [] {
                    pushUndo();
                    Track t;
                    t.part = g_part;
                    t.ch   = Channel::Rot;
                    t.amp  = 0;
                    g_m.poses[(size_t)g_pose].tracks.push_back(t);
                    g_track = (int)g_m.poses[(size_t)g_pose].tracks.size() - 1;
                    changed(false);
                }},
               {T("Remove track", "Spur -"), [] {
                    auto& tr = g_m.poses[(size_t)g_pose].tracks;
                    if (g_track < 0 || g_track >= (int)tr.size())
                        return;
                    pushUndo();
                    tr.erase(tr.begin() + g_track);
                    g_track = -1;
                    changed(false);
                }}});
    if (g_track >= 0 && g_track < (int)pa.tracks.size())
    {
        Track& t = pa.tracks[(size_t)g_track];
        headerRow(channelText(t.ch));
        numRow(T("Channel", "Kanal"), channelText(t.ch), [] {
            pushUndo();
            Track& q = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
            q.ch     = (Channel)(((int)q.ch + kChannels2D - 1) % kChannels2D);  // 3D channels: mesh editor
            changed(false);
        }, [] {
            pushUndo();
            Track& q = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
            q.ch     = (Channel)(((int)q.ch + 1) % kChannels2D);
            changed(false);
        });
        const float st = channelStep(t.ch);
        floatRow(T("Wave strength", "Wellen-Stärke"), t.amp, -360.f, 360.f, st, false);
        intRow(T("Waves per pose", "Wellen pro Pose"), t.cycles, 0, 64, 1, false);
        floatRow(T("Wave offset", "Wellen-Versatz"), t.phase, 0.f, 1.f, 0.05f, false);
        const float len  = std::max(pa.length, 0.01f);
        const float uNow = std::clamp(g_time / len, 0.f, 1.f);
        actRow(T("Key at the time mark", "Key an der Zeitmarke"), std::format("{:.2f}", uNow), T("Set...", "Setzen..."),
               [uNow] {
                   Track& q      = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
                   std::string v = fmt1(trackValue(Track{q.part, q.ch, 0, 1, 0, q.keys}, uNow, poseLoops(g_pose)));
                   if (!editor_text_input(T("Value at this time (degrees / units / factor)",
                                            "Wert zu dieser Zeit (Grad / Einheiten / Faktor)"),
                                          v))
                       return;
                   pushUndo();
                   std::erase_if(q.keys, [uNow](const Key& k) { return std::abs(k.t - uNow) < 0.01f; });
                   q.keys.push_back({uNow, std::strtof(pb::trim(v).c_str(), nullptr)});
                   changed(false);
               });
        actRow(T("Nearest key", "Nächster Key"), std::to_string(t.keys.size()) + T(" keys", " Keys"),
               T("Delete", "Löschen"), [uNow] {
                   Track& q = g_m.poses[(size_t)g_pose].tracks[(size_t)g_track];
                   if (q.keys.empty())
                       return;
                   pushUndo();
                   auto it = std::ranges::min_element(q.keys, {}, [uNow](const Key& k) { return std::abs(k.t - uNow); });
                   q.keys.erase(it);
                   changed(false);
               });
    }
    headerRow(T("AI", "KI"));
    buttonRow({{T("All animations new (AI)", "Alle Animationen neu (KI)"), [] {
                    pushUndo();
                    generateAnimations(g_m);
                    g_track = -1;
                    changed(false);
                }}});
}

void tabAI()
{
    auto& p = P();
    auto& b = g_m.behavior;
    headerRow(T("Behaviour in the game", "Verhalten im Spiel"));
    numRow(T("Behaviour", "Verhalten"), behaviorText(b.type), [] {
        pushUndo();
        auto& t = g_m.behavior.type;
        t       = (Behavior)(((int)t + (int)Behavior::COUNT - 1) % (int)Behavior::COUNT);
        changed(false);
    }, [] {
        pushUndo();
        auto& t = g_m.behavior.type;
        t       = (Behavior)(((int)t + 1) % (int)Behavior::COUNT);
        changed(false);
    });
    {
        const int y = g_rowY;
        g_rowY += ROW_H * 2;
        if (rowVisible(y))
        {
            p.setFont(pb::FONT_SMALL);
            wrap_text(RX + 8, y + 2, behaviorHelp(b.type), RW - 16, 14, kGrey);
        }
    }
    intRow(T("Notices you at (fields)", "Bemerkt dich ab (Felder)"), b.aggro, 0, 12, 1, false);
    intRow(T("Flees below HP", "Flieht unter HP"), b.fleeHp, 0, 90, 5, false, " %");
    intRow(T("Wanders (per turn)", "Streift umher (pro Zug)"), b.wander, 0, 100, 5, false, " %");
    intRow(T("Radius (fields)", "Radius (Felder)"), b.radius, 1, 10, 1, false);
    intRow(T("Pack size", "Rudelgröße"), b.packMin, 1, 8, 1, false);
    buttonRow({{T("AI suggestion (behaviour + stats)", "KI-Vorschlag (Verhalten + Werte)"), [] {
                    pushUndo();
                    g_m.behavior = suggestBehavior(g_m);
                    suggestStats(g_m);
                    changed(false);
                    status(T("Suggested for ", "Vorschlag für ") + g_m.bodyType + ": " + behaviorText(g_m.behavior.type));
                }}});
    auto& g = g_m.game;
    headerRow(T("Monster type", "Monster-Typ"));
    actRow(T("Name (English)", "Name (Englisch)"), g.nameEn, T("Change", "Ändern"), [] {
        std::string v = g_m.game.nameEn;
        if (editor_text_input(T("Name (English)", "Name (Englisch)"), v))
        {
            pushUndo();
            g_m.game.nameEn = pb::trim(v);
            changed(false);
        }
    });
    actRow(T("Name (German)", "Name (Deutsch)"), g.nameDe, T("Change", "Ändern"), [] {
        std::string v = g_m.game.nameDe;
        if (editor_text_input(T("Name (German)", "Name (Deutsch)"), v))
        {
            pushUndo();
            g_m.game.nameDe = pb::trim(v);
            changed(false);
        }
    });
    intRow(T("Level", "Stufe"), g.level, 1, 50, 1, false);
    intRow(T("Hit points", "Trefferpunkte"), g.hitpoints, 1, 999, 1, false);
    intRow(T("Attack", "Angriff"), g.attack, 0, 150, 2, false);
    intRow(T("Defence", "Verteidigung"), g.defense, 0, 150, 2, false);
    intRow(T("Strength", "Stärke"), g.strength, 0, 99, 1, false);
    intRow(T("Armour", "Rüstung"), g.armor, 0, 50, 1, false);
    intRow(T("Speed (fields / turn)", "Tempo (Felder / Zug)"), g.speed, 0, 4, 1, false);
    intRow(T("Regeneration", "Regeneration"), g.regeneration, 0, 50, 1, false);
    boolRow(T("Flies", "Fliegt"), g.flying, false);
    boolRow(T("Appears randomly", "Erscheint zufällig"), g.randomSpawn, false);
    intRow(T("Icon (monster.png tile)", "Icon (monster.png Kachel)"), g.tile, 0, 200, 1, false);
    label((g_rowY += ROW_H) - ROW_H, T("Type id", "Typ-ID"),
          g.id > 0 ? std::to_string(g.id) : T("on saving", "beim Speichern"), kGrey);
}

// ================================================================ drawing
void drawPreview()
{
    auto& p = P();
    p.box((float)PV_X, (float)PV_Y, (float)PV_W, (float)PV_H, rgb(28, 24, 20));
    // field grid (one map field = 32 units = 256 px here)
    const float fx = PV_CX - 128, fy = PV_CY - 128;
    p.line(fx, fy, fx + 256, fy, rgb(60, 50, 40));
    p.line(fx, fy + 256, fx + 256, fy + 256, rgb(60, 50, 40));
    p.line(fx, fy, fx, fy + 256, rgb(60, 50, 40));
    p.line(fx + 256, fy, fx + 256, fy + 256, rgb(60, 50, 40));
    if (!g_have)
    {
        p.setFont(pb::FONT_DEFAULT);
        wrap_text(PV_X + 20, (int)PV_CY - 40,
                  T("New: choose an image (PNG / JPG). The AI cuts it into parts and animates it.",
                    "Neu: ein Bild (PNG / JPG) wählen. Die KI zerlegt es in Teile und animiert es."),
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
    if (!overlaysValid() || g_m.parts.empty())
        return;
    std::vector<PartXf> xf;
    evaluate(g_m, g_pose, g_time, xf);
    // vertices of the selected part / polygon
    for (size_t i = 0; i < g_m.polys.size(); ++i)
    {
        const Poly& q = g_m.polys[i];
        const bool sel = (int)i == g_poly;
        if (!sel && q.part != g_part)
            continue;
        if (q.part < 0 || q.part >= (int)xf.size())
            continue;
        for (auto& v : q.outer)
        {
            const Pt w = apply(xf[(size_t)q.part], v);
            p.box(screenX(w.x) - 1, screenY(w.y) - 1, 2, 2, sel ? rgb(0, 255, 255) : rgb(255, 255, 0));
        }
    }
    // pivots (the selected one big)
    for (size_t i = 1; i < g_m.parts.size(); ++i)
    {
        const int par  = g_m.parts[i].parent;
        const Pt w     = par >= 0 && par < (int)xf.size() ? apply(xf[(size_t)par], g_m.parts[i].pivot) : g_m.parts[i].pivot;
        const float sx = screenX(w.x), sy = screenY(w.y);
        if ((int)i == g_part)
        {
            p.line(sx - 6, sy, sx + 6, sy, rgb(255, 60, 60));
            p.line(sx, sy - 6, sx, sy + 6, rgb(255, 60, 60));
            p.box(sx - 2, sy - 2, 4, 4, rgb(255, 60, 60));
        }
        else
            p.box(sx - 1, sy - 1, 2, 2, rgb(200, 200, 200));
    }
}

void drawFrame()
{
    auto& p = P();
    g_ctlNext.clear();
    p.clearScreen(0);
    // title + top buttons
    p.setFont(pb::FONT_VERDANA_BOLD);
    p.text(8, 8, shorten_text(T("Monster Editor", "Monster-Editor") + (g_have ? ": " + g_m.name + (g_dirty ? " *" : "") : ""), 300),
           kText);
    btn(324, 4, 60, 22, T("New", "Neu"), [] { newMonster(); });
    btn(388, 4, 60, 22, T("Open", "Öffnen"), [] { openMonster(); });
    btn(452, 4, 60, 22, T("Save", "Speichern"), [] { save(); }, false, g_have);
    btn(516, 4, 52, 22, T("Undo", "Zurück-"), [] {
        if (g_undo.empty())
            return;
        g_m = std::move(g_undo.back());
        g_undo.pop_back();
        clampSelection();
        changed(false);
    }, false, !g_undo.empty());
    btn(572, 4, 60, 22, T("Exit", "Ende"), [] {}, false, true);  // handled in the loop (needs to leave it)
    drawPreview();
    // preview controls
    const int by = PV_Y + PV_H + 4;
    for (int i = 0; i < kPoses; ++i)
        btn(PV_X + i * 54, by, 50, 20, poseName(i), [i] {
            g_pose = i;
            g_time = 0;
        }, i == g_pose, g_have);
    btn(PV_X + 4 * 54, by, 44, 20, g_play ? "||" : ">", [] { g_play = !g_play; }, false, g_have);
    btn(PV_X + 4 * 54 + 48, by, 40, 20, T("Turn", "Dreh"), [] {
        if (g_m.view == View::Side)
            g_facing = g_facing == 1 ? 3 : 1;
        else
            g_facing = (g_facing + 1) & 3;
    }, false, g_have);
    // tabs
    if (g_have)
    {
        static const char* en[4] = {"Image", "Parts", "Animation", "AI & stats"};
        static const char* de[4] = {"Bild", "Teile", "Animation", "KI & Werte"};
        for (int i = 0; i < 4; ++i)
            btn(RX + i * 77, 32, 74, 22, T(en[i], de[i]), [i] { g_tab = i; }, i == g_tab);
        g_rowY = ROW_Y0 - g_scroll[(size_t)g_tab];
        switch (g_tab)
        {
        case 0: tabImage(); break;
        case 1: tabParts(); break;
        case 2: tabAnimation(); break;
        default: tabAI(); break;
        }
        // scroll range of the tab
        const int content = g_rowY + g_scroll[(size_t)g_tab] - ROW_Y0;
        const int maxScroll = std::max(0, content - (ROW_Y1 - ROW_Y0));
        g_scroll[(size_t)g_tab] = std::clamp(g_scroll[(size_t)g_tab], 0, maxScroll);
        if (maxScroll > 0)
        {
            const float h = (float)(ROW_Y1 - ROW_Y0);
            p.box(RX + RW + 1.f, (float)ROW_Y0, 4, h, rgb(40, 20, 0));
            p.box(RX + RW + 1.f, ROW_Y0 + h * g_scroll[(size_t)g_tab] / (content), 4, h * h / content, kFrame);
        }
    }
    // status line
    p.setFont(pb::FONT_SMALL);
    std::string s = g_status;
    if (s.empty() || p.elapsedMs() - g_statusTime > 8000)
        s = g_have ? T("Click: select polygon  Wheel: scroll  Space: play  1-4: pose  Z: undo  ESC: exit",
                       "Klick: Polygon wählen  Rad: scrollen  Leertaste: abspielen  1-4: Pose  Z: zurück  ESC: Ende")
                   : T("ESC: back to the menu", "ESC: zurück ins Menü");
    p.text(8, 462, shorten_text(s, 624), g_status.empty() ? kGrey : rgb(255, 255, 160));
    g_ctl.swap(g_ctlNext);
}

void previewClick(int mx, int my)
{
    if (!g_have || !hit(mx, my, PV_X, PV_Y, PV_W, PV_H))
        return;
    if (!overlaysValid())
    {
        status(T("Turn the preview back to edit", "Vorschau zum Bearbeiten zurückdrehen"));
        return;
    }
    const Pt q = toModel(mx, my);
    if (g_click == CLICK_PIVOT && g_part > 0 && g_part < (int)g_m.parts.size())
    {
        // the pivot is stored in the rest pose: undo the parent's current transform
        std::vector<PartXf> xf;
        evaluate(g_m, g_pose, g_time, xf);
        const int par = g_m.parts[(size_t)g_part].parent;
        Pt local      = q;
        if (par >= 0 && par < (int)xf.size())
        {
            const PartXf& w = xf[(size_t)par];
            const float det = w.a * w.d - w.b * w.c;
            if (std::abs(det) > 1e-6f)
            {
                const float x = q.x - w.tx, y = q.y - w.ty;
                local         = {(w.d * x - w.c * y) / det, (-w.b * x + w.a * y) / det};
            }
        }
        pushUndo();
        g_m.parts[(size_t)g_part].pivot = local;
        g_click                         = CLICK_SELECT;
        changed(false);
        status(T("Pivot set", "Drehpunkt gesetzt"));
        return;
    }
    const int idx = hitTest(g_m, g_pose, g_time, q);
    if (idx < 0)
    {
        g_poly = -1;
        return;
    }
    if (g_click == CLICK_ASSIGN && g_part >= 0 && g_part < (int)g_m.parts.size())
    {
        pushUndo();
        g_m.polys[(size_t)idx].part = g_part;
        g_poly                      = idx;
        changed(false);
        status(std::format("{} #{} -> {}", T("Polygon", "Polygon"), idx, g_m.parts[(size_t)g_part].name));
        return;
    }
    g_poly  = idx;
    g_part  = g_m.polys[(size_t)idx].part;
    g_track = -1;
}
}  // namespace

// ================================================================ public
void monster_editor()
{
    auto& p = P();
    pb::makeDirs(P().writeRoot() + "/editor/monster_images");
    if (g_have)
        publish();
    p.takeClick();
    p.mouseWheel();
    bool key_lock      = true;
    uint32_t last      = p.elapsedMs();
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
            else if (p.keyPushed(pb::letterKey('Z')) && !g_undo.empty())
            {
                g_m = std::move(g_undo.back());
                g_undo.pop_back();
                clampSelection();
                changed(false);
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

#endif  // BUILD_MONSTEREDITOR
