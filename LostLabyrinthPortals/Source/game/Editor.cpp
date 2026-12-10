// Lost Labyrinth: Portals - level editor
//
// Opened from the main menu ("Level-Editor"). Loads a map XML (Content/maps/*.xml) or creates a new one, places
// tiles, monsters (incl. the DrawNode spiders / ant lions / scorpions), items, dungeon entrances and edits every
// attribute the map XML knows (field: portal, message, event, hidden, power_used; monsters, items, dungeons,
// transformations; map: name, tileset, lighting, powers ...). Saves through save_map(), i.e. exactly the format
// load_map() reads. "Test" starts a test game on the map in a separate savegame folder (savegame_test); ESC or
// death in the test game comes back into the editor, the real savegame is not touched.
//
// Where maps are saved: into the folder the bundled files come from (Windows: build/.../Content links to the
// project's Content folder, so Content/maps/*.xml is written directly, new maps are added to manifest.txt). Where
// that is not writable (Android APK) the map goes to <writable>/editor/maps and is used from there on.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>

#include "game/Game.h"
#include "pb/Xml.h"

namespace ll
{
using pb::str;
using pb::val;

const char* const EDITOR_TEST_CHOICE = "\x01" "editor_test";
std::string editor_test_map;
int editor_test_x = 0, editor_test_y = 0;
int editor_active = 0;

#ifdef BUILD_EDITOR_DIALOGS  // BuildConfig.h: map editor and/or monster editor
#if !defined(BUILD_MAPEDITOR) && (defined(__clang__) || defined(__GNUC__))
// only the monster editor is built: it uses the dialogs below, the map editor's helpers / state stay unused
#    pragma GCC diagnostic ignored "-Wunused-function"
#    pragma GCC diagnostic ignored "-Wunused-variable"
#endif
namespace
{
// ================================================================ small helpers
bool german()
{
    return preferences.language == "Deutsch";
}
std::string T(const char* en, const char* de)
{
    return german() ? de : en;
}

bool in_map_(int x, int y)
{
    return x >= 0 && x < MAP_DIMENSION_X && y >= 0 && y < MAP_DIMENSION_Y;
}
bool hit(int mx, int my, int x, int y, int w, int h)
{
    return mx >= x && mx < x + w && my >= y && my < y + h;
}

const uint32_t kFrame   = rgb(255, 150, 0);
const uint32_t kFill    = rgb(70, 25, 0);
const uint32_t kActive  = rgb(255, 200, 125);
const uint32_t kText    = rgb(255, 200, 125);
const uint32_t kGrey    = rgb(160, 160, 160);
const uint32_t kYellow  = rgb(255, 255, 0);

void frame_rect(float x, float y, float w, float h, uint32_t c)
{
    auto& p = P();
    p.line(x, y, x + w - 1, y, c);
    p.line(x, y + h - 1, x + w - 1, y + h - 1, c);
    p.line(x, y, x, y + h - 1, c);
    p.line(x + w - 1, y, x + w - 1, y + h - 1, c);
}

void button(int x, int y, int w, int h, const std::string& label, bool active = false, bool enabled = true)
{
    auto& p = P();
    p.box((float)x, (float)y, (float)w, (float)h, enabled ? kFrame : rgb(90, 90, 90));
    p.box(x + 1.f, y + 1.f, w - 2.f, h - 2.f, active ? kActive : kFill);
    p.setFont(pb::FONT_SMALL);
    std::string l = shorten_text(label, w - 4, "");
    p.text(x + (w - p.textWidth(l)) / 2, y + (h - p.textHeight(l)) / 2, l,
           active ? rgb(0, 0, 0) : (enabled ? 0xffffff : kGrey));
}

// ================================================================ editor state
map_struct g_map;  // the edited map (its monsters / items / dungeons / transformations live in the game globals)
bool g_loaded = false, g_dirty = false;
int g_vx = -1, g_vy = -1;   // map field in the top left corner of the view
int g_cx = 6, g_cy = 6;     // selected field (yellow frame), test games start here
bool g_grid = false;
int g_web_w = 2, g_web_h = 2, g_web_style = -1;  // size / style of new webs (web tool)
int g_web_thick = 1;                             // thread thickness of new webs: 0 thin, 1 medium, 2 thick
int g_web_ax = 0, g_web_ay = 0;                  // point of the clicked field the middle of new webs sits on

enum Tool
{
    TOOL_TILE = 0,
    TOOL_MONSTER,
    TOOL_ITEM,
    TOOL_DUNGEON,
    TOOL_FIELD,
    TOOL_ERASE,
    TOOL_PAN,
    TOOL_WEB,  // spider webs (DrawNode, any size in fields, see WebShape.h)
    TOOL_COUNT
};
int g_tool = TOOL_TILE;
// how the tile tool draws (row of buttons above the tile palette, key B cycles)
enum TileMode
{
    MODE_PEN = 0,  // paint field by field while the button is held
    MODE_RECT,     // drag a filled rectangle
    MODE_LINE,     // drag a straight line
    MODE_FILL,     // flood fill the connected area of the same tile
    MODE_COUNT
};
int g_mode = MODE_PEN;
bool g_select   = false;  // selection mode (key A): drag a rectangle, then copy / cut / paste / clear
bool g_has_sel  = false;
int g_sx0 = 0, g_sy0 = 0, g_sx1 = 0, g_sy1 = 0;  // selected rectangle (fields, inclusive, normalised)
bool g_overview = false;  // whole map in small (key O), click = jump there
int g_drag = 0;           // mouse drag on the map: 1 rectangle / line of the tile tool, 2 selection
int g_dx0 = 0, g_dy0 = 0, g_dx1 = 0, g_dy1 = 0;  // start / current field of that drag
int g_sel[3]    = {-1, -1, -1};  // selected tile / monster type / item type
int g_scroll[3] = {0, 0, 0};    // first palette row shown
std::string g_status;
uint32_t g_status_time = 0;

void status(const std::string& s)
{
    g_status      = s;
    g_status_time = P().elapsedMs();
}

std::string tool_name(int t)
{
    switch (t)
    {
    case TOOL_TILE: return T("Tiles", "Kacheln");
    case TOOL_MONSTER: return T("Monster", "Monster");
    case TOOL_ITEM: return T("Items", "Items");
    case TOOL_DUNGEON: return T("Dungeon", "Dungeon");
    case TOOL_FIELD: return T("Field", "Feld");
    case TOOL_ERASE: return T("Erase", "Löschen");
    case TOOL_PAN: return T("Move", "Schieben");
    case TOOL_WEB: return T("Web", "Netz");
    }
    return "";
}

std::string editor_dir()
{
    return P().writeRoot() + "/editor/";
}
std::string override_dir()
{
    return editor_dir() + "maps/";
}

// ---------------------------------------------------------------- palettes
std::vector<int> tile_ids()
{
    std::vector<int> v;
    for (int i = 0; i < MAX_NUMBER_OF_TILE_TYPES; ++i)
        if (g_map.tileset.tile_type_db[i].in_use)
            v.push_back(i);
    if (v.empty())  // no definition: every tile of the image
        for (int i = 0; i < std::min(MAX_NUMBER_OF_TILE_TYPES, g_map.tileset.rows * g_map.tileset.columns); ++i)
            v.push_back(i);
    return v;
}
std::vector<int> monster_ids()
{
    std::vector<int> v;
    for (int i = 1; i < (int)monster_type_db.size(); ++i)
        if (!monster_type_db[i].name.empty())
            v.push_back(i);
    return v;
}
std::vector<int> item_ids()
{
    std::vector<int> v;
    for (int i = 1; i < (int)item_db.size(); ++i)
        if (!item_db[i].name.empty())
            v.push_back(i);
    return v;
}
std::vector<int> palette_ids(int kind)  // 0 tiles, 1 monsters, 2 items
{
    return kind == 0 ? tile_ids() : kind == 1 ? monster_ids() : item_ids();
}

std::string tile_name(int t)
{
    if (t < 0 || t >= MAX_NUMBER_OF_TILE_TYPES)
        return "?";
    const auto& d = g_map.tileset.tile_type_db[t];
    return d.name.empty() ? std::string("-") : d.name;
}
std::string monster_name(int t)
{
    return t > 0 && t < (int)monster_type_db.size() ? monster_type_db[t].name : std::string("?");
}
std::string item_name(int t)
{
    return t > 0 && t < (int)item_db.size() ? item_db[t].name : std::string("?");
}
std::string palette_name(int kind, int id)
{
    std::string n = kind == 0 ? tile_name(id) : kind == 1 ? monster_name(id) : item_name(id);
    return str(id) + " " + n;
}

void draw_tile(int t, float x, float y)
{
    if (t < 0 || t >= MAX_NUMBER_OF_TILE_TYPES || g_map.tileset.sheet < 0)
        return;
    if (g_map.tileset.tile_type_db[t].transparent == 1)
    {
        draw_map_tile(g_map, g_map.background_tile, x, y, false);
        draw_map_tile(g_map, t, x, y, true);
    }
    else
        draw_map_tile(g_map, t, x, y, false);
}
void draw_monster_icon(int type, float x, float y)
{
    if (type <= 0 || type >= (int)monster_type_db.size())
        return;
    int kind = creature_kind(type);
    if (kind < 0)
        draw_sheet_tile(SPRITE_MONSTER, monster_type_db[type].tile, x, y);
    else
    {
        uint32_t stagger = (uint32_t)(((int)x * 37 + (int)y * 91) % 2000);
        P().creature(kind, creature_variant(type), pb::CREATURE_IDLE, 2, 0u - stagger, x, y, 32, 32);
    }
}
void draw_item_icon(int type, float x, float y)
{
    if (type > 0 && type < (int)item_db.size())
        draw_sheet_tile(SPRITE_ITEMS, item_db[type].tile, x, y);
}
void draw_palette_icon(int kind, int id, float x, float y)
{
    if (kind == 0)
        draw_tile(id, x, y);
    else if (kind == 1)
        draw_monster_icon(id, x, y);
    else
        draw_item_icon(id, x, y);
}

// ---------------------------------------------------------------- map content lookups
mapfield_struct& field(int x, int y)
{
    return g_map.mapfield[x + y * MAP_DIMENSION_Y];
}
monster_struct* monster_at(int x, int y)
{
    for (auto& m : monster)
        if (m.xpos == x && m.ypos == y)
            return &m;
    return nullptr;
}
dungeon_struct* dungeon_at(int x, int y)
{
    for (auto& d : dungeon_on_map)
        if (d.xpos == x && d.ypos == y)
            return &d;
    return nullptr;
}
int items_at(int x, int y)
{
    int n = 0;
    for (auto& i : item_on_map)
        n += i.xpos == x && i.ypos == y;
    return n;
}
map_web_struct* web_at_(int x, int y)
{
    for (auto& w : map_web)
        if (!w.random && x >= w.left() && x < w.left() + w.span_w() && y >= w.top() && y < w.top() + w.span_h())
            return &w;
    return nullptr;
}
int transformations_at(int x, int y)
{
    int n = 0;
    for (auto& t : map_transformation)
        n += t.x == x && t.y == y;
    return n;
}

// ---------------------------------------------------------------- undo
struct Snapshot
{
    std::vector<mapfield_struct> fields;
    std::list<monster_struct> monsters;
    std::list<item_on_map_struct> items;
    std::list<dungeon_struct> dungeons;
    std::list<map_transformation_struct> transformations;
    std::list<map_web_struct> webs;
    int tile_outside_map, default_tile, background_tile;
};
std::vector<Snapshot> g_undo, g_redo;

Snapshot make_snapshot()
{
    Snapshot s;
    s.fields           = g_map.mapfield;
    s.monsters         = monster;
    s.items            = item_on_map;
    s.dungeons         = dungeon_on_map;
    s.transformations  = map_transformation;
    s.webs             = map_web;
    s.tile_outside_map = g_map.tile_outside_map;
    s.default_tile     = g_map.default_tile;
    s.background_tile  = g_map.background_tile;
    return s;
}
void apply_snapshot(const Snapshot& s)
{
    g_map.mapfield         = s.fields;
    monster                = s.monsters;
    item_on_map            = s.items;
    dungeon_on_map         = s.dungeons;
    map_transformation     = s.transformations;
    map_web                = s.webs;
    g_map.tile_outside_map = s.tile_outside_map;
    g_map.default_tile     = s.default_tile;
    g_map.background_tile  = s.background_tile;
}
void push_undo()
{
    g_undo.push_back(make_snapshot());
    if (g_undo.size() > 60)
        g_undo.erase(g_undo.begin());
    g_redo.clear();  // a new change: what was undone can't come back
}
// takes back the last push_undo() without keeping anything for redo (a long press that opened the ring menu)
void drop_last_change()
{
    if (g_undo.empty())
        return;
    apply_snapshot(g_undo.back());
    g_undo.pop_back();
}
void pop_undo()
{
    if (g_undo.empty())
    {
        status(T("Nothing to undo", "Nichts rückgängig zu machen"));
        return;
    }
    g_redo.push_back(make_snapshot());
    apply_snapshot(g_undo.back());
    g_undo.pop_back();
    g_dirty = true;
    status(T("Undone", "Rückgängig gemacht") + std::string(" (") + str((int)g_undo.size()) + ")");
}
void pop_redo()
{
    if (g_redo.empty())
    {
        status(T("Nothing to redo", "Nichts wiederherzustellen"));
        return;
    }
    g_undo.push_back(make_snapshot());
    apply_snapshot(g_redo.back());
    g_redo.pop_back();
    g_dirty = true;
    status(T("Redone", "Wiederhergestellt") + std::string(" (") + str((int)g_redo.size()) + ")");
}

// ================================================================ text input dialog (ui::EditBox overlay)
bool text_input(const std::string& title, std::string& value)
{
    auto& p        = P();
    const int bx = 100, by = 150, bw = 440, bh = 150;
    const int ex = bx + 20, ey = by + 50, ew = bw - 40, eh = 30;
    const int okx = bx + bw - 20 - 200, oky = by + bh - 40;
    p.textInputOpen(value, (float)ex, (float)ey, (float)ew, (float)eh);
    p.takeClick();
    bool key_lock = true, result = false, done = false;
    while (!done)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY();
        if (p.takeClick())
        {
            if (hit(mx, my, okx, oky, 95, 26))
                value = p.textInputText(), result = done = true;
            else if (hit(mx, my, okx + 105, oky, 95, 26))
                done = true;
        }
        if (!done)
        {
            if (auto out = p.textInputTakeReturn())
                value = std::move(*out), result = done = true;
        }
        if (!done && !key_lock && p.keyPushed(pb::K_ESCAPE))
            done = true;
        if (!done && !key_lock && p.keyPushed(pb::K_RETURN))
            value = p.textInputText(), result = done = true;
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;

        p.clearScreen(0);
        p.box((float)bx, (float)by, (float)bw, (float)bh, kFrame);
        p.box(bx + 2.f, by + 2.f, bw - 4.f, bh - 4.f, rgb(30, 12, 0));
        p.setFont(pb::FONT_VERDANA_BOLD);
        p.text(bx + 20.f, by + 16.f, shorten_text(title, bw - 40), kText);
        p.box((float)ex - 1, (float)ey - 1, (float)ew + 2, (float)eh + 2, rgb(255, 255, 255));  // under the EditBox
        button(okx, oky, 95, 26, "OK");
        button(okx + 105, oky, 95, 26, T("Cancel", "Abbrechen"));
        p.setFont(pb::FONT_SMALL);
        p.text(bx + 20.f, by + bh - 34.f, T("RETURN = OK", "RETURN = OK"), kGrey);
        p.flip();
    }
    p.textInputClose();
    p.takeClick();
    return result;
}

// yes / no (/ cancel) question; returns 0 yes, 1 no, 2 cancel
int ask(const std::string& question, bool with_cancel)
{
    auto& p        = P();
    const int bx = 120, by = 170, bw = 400, bh = 120;
    std::vector<std::string> labels = {T("Yes", "Ja"), T("No", "Nein")};
    if (with_cancel)
        labels.push_back(T("Cancel", "Abbrechen"));
    const int n = (int)labels.size(), w = 100, gap = 10;
    const int x0 = bx + (bw - (n * w + (n - 1) * gap)) / 2, y0 = by + bh - 40;
    p.takeClick();
    bool key_lock = true;
    for (;;)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY();
        if (p.takeClick())
            for (int i = 0; i < n; ++i)
                if (hit(mx, my, x0 + i * (w + gap), y0, w, 26))
                    return i;
        if (!key_lock)
        {
            if (p.keyPushed(pb::letterKey('J')) || p.keyPushed(pb::letterKey('Y')) || p.keyPushed(pb::K_RETURN))
                return 0;
            if (p.keyPushed(pb::letterKey('N')))
                return 1;
            if (p.keyPushed(pb::K_ESCAPE))
                return with_cancel ? 2 : 1;
        }
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;
        p.box((float)bx, (float)by, (float)bw, (float)bh, kFrame);
        p.box(bx + 2.f, by + 2.f, bw - 4.f, bh - 4.f, rgb(30, 12, 0));
        p.setFont(pb::FONT_DEFAULT);
        wrap_text(bx + 20, by + 18, question, bw - 40, 16, kText);
        for (int i = 0; i < n; ++i)
            button(x0 + i * (w + gap), y0, w, 26, labels[i]);
        p.flip();
    }
}

// ================================================================ picker (full screen grid of tiles / monsters / items)
int picker(int kind, int current)
{
    auto& p                  = P();
    std::vector<int> ids     = palette_ids(kind);
    const int cols = 18, rows = 11, x0 = 32, y0 = 40, cell = 32;
    int total_rows = ((int)ids.size() + cols - 1) / cols;
    int top        = 0;
    for (size_t i = 0; i < ids.size(); ++i)
        if (ids[i] == current)
            top = std::max(0, (int)i / cols - rows / 2);
    p.takeClick();
    p.mouseWheel();
    bool key_lock = true;
    for (;;)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY();
        int hover = -1;
        if (hit(mx, my, x0, y0, cols * cell, rows * cell))
        {
            int i = (top + (my - y0) / cell) * cols + (mx - x0) / cell;
            if (i >= 0 && i < (int)ids.size())
                hover = i;
        }
        int wheel = p.mouseWheel();
        if (wheel > 0)
            top = std::max(0, top - 2);
        else if (wheel < 0)
            top = std::min(std::max(0, total_rows - rows), top + 2);
        if (p.takeClick())
        {
            if (hover >= 0)
                return ids[hover];
            if (hit(mx, my, 20, 440, 100, 26))
                top = std::max(0, top - rows + 1);
            else if (hit(mx, my, 130, 440, 100, 26))
                top = std::min(std::max(0, total_rows - rows), top + rows - 1);
            else if (hit(mx, my, 520, 440, 100, 26))
                return -1;
        }
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_ESCAPE))
                return -1;
            if (p.keyPushed(pb::K_UP) || p.keyPushed(pb::K_PAGE_UP))
                top = std::max(0, top - 1), key_lock = true;
            if (p.keyPushed(pb::K_DOWN) || p.keyPushed(pb::K_PAGE_DOWN))
                top = std::min(std::max(0, total_rows - rows), top + 1), key_lock = true;
        }
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;

        p.clearScreen(0);
        p.setFont(pb::FONT_VERDANA_BOLD);
        p.text(32, 12,
               kind == 0 ? T("Choose a tile", "Kachel wählen")
                         : kind == 1 ? T("Choose a monster", "Monster wählen") : T("Choose an item", "Item wählen"),
               kText);
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
            {
                int i = (top + r) * cols + c;
                if (i >= (int)ids.size())
                    break;
                float x = (float)(x0 + c * cell), y = (float)(y0 + r * cell);
                draw_palette_icon(kind, ids[i], x, y);
                if (ids[i] == current)
                    frame_rect(x, y, 32, 32, kYellow);
                if (i == hover)
                    frame_rect(x, y, 32, 32, 0xffffff);
            }
        p.setFont(pb::FONT_DEFAULT);
        if (hover >= 0)
            p.text(32, 410, palette_name(kind, ids[hover]), 0xffffff);
        button(20, 440, 100, 26, T("Page up", "Seite hoch"));
        button(130, 440, 100, 26, T("Page down", "Seite runter"));
        button(520, 440, 100, 26, T("Cancel", "Abbrechen"));
        p.flip();
    }
}

// ================================================================ property screen
struct Prop
{
    enum class Kind
    {
        HEADER,
        INT,
        STR,
        BOOL,
        TILE,
        MONSTER,
        ITEM,
        ACTION
    };
    using enum Kind;
    std::string label;
    Kind kind  = HEADER;
    int* ip    = nullptr;
    std::string* sp = nullptr;
    std::function<void()> action;   // ACTION: run; others: called after a change
    bool closes = false;            // ACTION: leave the screen afterwards
};

Prop header(const std::string& l)
{
    Prop p;
    p.label = l;
    return p;
}
Prop pint(const std::string& l, int* v, std::function<void()> changed = nullptr)
{
    Prop p;
    p.label  = l;
    p.kind   = Prop::INT;
    p.ip     = v;
    p.action = std::move(changed);
    return p;
}
Prop pstr(const std::string& l, std::string* v, std::function<void()> changed = nullptr)
{
    Prop p;
    p.label  = l;
    p.kind   = Prop::STR;
    p.sp     = v;
    p.action = std::move(changed);
    return p;
}
Prop pbool(const std::string& l, int* v)
{
    Prop p;
    p.label = l;
    p.kind  = Prop::BOOL;
    p.ip    = v;
    return p;
}
Prop ptype(const std::string& l, Prop::Kind k, int* v, std::function<void()> changed = nullptr)
{
    Prop p;
    p.label  = l;
    p.kind   = k;
    p.ip     = v;
    p.action = std::move(changed);
    return p;
}
Prop paction(const std::string& l, std::function<void()> a, bool closes = false)
{
    Prop p;
    p.label  = l;
    p.kind   = Prop::ACTION;
    p.action = std::move(a);
    p.closes = closes;
    return p;
}

std::string prop_value(const Prop& pr)
{
    switch (pr.kind)
    {
    case Prop::INT: return str(*pr.ip);
    case Prop::STR: return *pr.sp;
    case Prop::BOOL: return *pr.ip ? T("yes", "ja") : T("no", "nein");
    case Prop::TILE: return str(*pr.ip) + " " + tile_name(*pr.ip);
    case Prop::MONSTER: return str(*pr.ip) + " " + monster_name(*pr.ip);
    case Prop::ITEM: return str(*pr.ip) + " " + item_name(*pr.ip);
    default: return "";
    }
}

// edits one property; returns true if something changed
bool edit_prop(Prop& pr)
{
    bool changed = false;
    switch (pr.kind)
    {
    case Prop::INT:
    {
        std::string v = str(*pr.ip);
        if (text_input(pr.label, v))
        {
            *pr.ip  = (int)val(pb::trim(v));
            changed = true;
        }
        break;
    }
    case Prop::STR:
    {
        std::string v = *pr.sp;
        if (text_input(pr.label, v))
        {
            *pr.sp  = pb::trim(v);
            changed = true;
        }
        break;
    }
    case Prop::BOOL:
        *pr.ip  = *pr.ip ? 0 : 1;
        changed = true;
        break;
    case Prop::TILE:
    case Prop::MONSTER:
    case Prop::ITEM:
    {
        int v = picker(pr.kind == Prop::TILE ? 0 : pr.kind == Prop::MONSTER ? 1 : 2, *pr.ip);
        if (v >= 0)
        {
            *pr.ip  = v;
            changed = true;
        }
        break;
    }
    case Prop::ACTION:
        if (pr.action)
            pr.action();
        return true;
    default:
        break;
    }
    if (changed && pr.action)
        pr.action();
    return changed;
}

// shows the list from build() (rebuilt after every change); RETURN / click edits, ESC or "Back" leaves
void property_screen(const std::string& title, const std::function<std::vector<Prop>()>& build)
{
    auto& p              = P();
    std::vector<Prop> props = build();
    const int x0 = 16, y0 = 40, w = 608, row_h = 22, rows = 17;
    int selected = 0, top = 0, last_mx = p.mouseX(), last_my = p.mouseY();  // a resting pointer selects nothing
    auto selectable = [&](int i) { return i >= 0 && i < (int)props.size() && props[i].kind != Prop::HEADER; };
    while (!selectable(selected) && selected < (int)props.size())
        ++selected;
    bool key_lock = true;
    int drag_y = -1, drag_top = 0;
    bool dragged = false;
    p.takeClick();
    p.mouseWheel();
    for (;;)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY();
        int n = (int)props.size();
        int hover = -1;
        if (hit(mx, my, x0, y0, w, rows * row_h))
            hover = top + (my - y0) / row_h;
        if (!selectable(hover))
            hover = -1;
        if (hover >= 0 && (mx != last_mx || my != last_my) && drag_y < 0)
            selected = hover;
        last_mx = mx, last_my = my;

        int wheel = p.mouseWheel();
        if (wheel > 0)
            top = std::max(0, top - 3);
        else if (wheel < 0)
            top = std::min(std::max(0, n - rows), top + 3);

        int activate = -1;
        bool leave   = false;
        if (p.takeClick())
        {
            if (hit(mx, my, 520, 446, 100, 26))
                leave = true;
            else if (hit(mx, my, x0, y0, w, rows * row_h))
            {
                drag_y = my, drag_top = top, dragged = false;
            }
        }
        if (drag_y >= 0)
        {
            if (p.mouseLeft())
            {
                if (std::abs(my - drag_y) > 8)
                    dragged = true;
                if (dragged)
                    top = std::min(std::max(0, n - rows), std::max(0, drag_top - (my - drag_y) / row_h));
            }
            else
            {
                if (!dragged && hover >= 0)
                    activate = hover;
                drag_y = -1;
            }
        }
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_ESCAPE) || p.keyPushed(pb::K_BACKSPACE))
                leave = true;
            else if (p.keyPushed(pb::K_UP))
            {
                int s = selected - 1;
                while (s >= 0 && !selectable(s))
                    --s;
                if (s >= 0)
                    selected = s;
                key_lock = true;
            }
            else if (p.keyPushed(pb::K_DOWN))
            {
                int s = selected + 1;
                while (s < n && !selectable(s))
                    ++s;
                if (s < n)
                    selected = s;
                key_lock = true;
            }
            else if (p.keyPushed(pb::K_RETURN) || p.keyPushed(pb::K_SPACE))
                activate = selected, key_lock = true;
        }
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;
        if (leave)
            return;
        if (selected < top)
            top = selected;
        if (selected >= top + rows)
            top = selected - rows + 1;

        if (selectable(activate))
        {
            Prop pr      = props[activate];
            bool changed = edit_prop(pr);
            if (changed)
                g_dirty = true;
            if (pr.kind == Prop::ACTION && pr.closes)
                return;
            props = build();
            n     = (int)props.size();
            if (selected >= n)
                selected = n - 1;
            while (selected > 0 && !selectable(selected))
                --selected;
            key_lock = true;
            p.takeClick();
            continue;
        }

        p.clearScreen(0);
        p.setFont(pb::FONT_VERDANA_BOLD);
        p.text(16, 12, shorten_text(title, 600), kText);
        for (int r = 0; r < rows; ++r)
        {
            int i = top + r;
            if (i >= n)
                break;
            const Prop& pr = props[i];
            float y        = (float)(y0 + r * row_h);
            if (pr.kind == Prop::HEADER)
            {
                p.setFont(pb::FONT_VERDANA_BOLD);
                p.text((float)x0, y + 4, pr.label, kFrame);
                p.line((float)x0, y + row_h - 2, (float)(x0 + w), y + row_h - 2, rgb(120, 60, 0));
                continue;
            }
            bool sel = i == selected;
            if (sel)
                p.box((float)x0, y + 1, (float)w, (float)row_h - 2, rgb(125, 75, 0));
            p.setFont(pb::FONT_DEFAULT);
            if (pr.kind == Prop::ACTION)
                p.text(x0 + 8.f, y + 3, "> " + pr.label, sel ? 0xffffff : rgb(120, 220, 255));
            else
            {
                p.text(x0 + 8.f, y + 3, shorten_text(pr.label, 250), sel ? 0xffffff : kText);
                p.text(x0 + 270.f, y + 3, shorten_text(prop_value(pr), w - 280), 0xffffff);
            }
        }
        if (n > rows)  // scroll bar
        {
            float bh = (float)(rows * row_h) * rows / n, by = y0 + (float)(rows * row_h) * top / n;
            p.box((float)(x0 + w + 4), (float)y0, 6, (float)(rows * row_h), rgb(40, 20, 0));
            p.box((float)(x0 + w + 4), by, 6, bh, kFrame);
        }
        p.setFont(pb::FONT_SMALL);
        p.text(16, 452,
               T("Click / RETURN: change   Wheel / swipe: scroll   ESC: back",
                 "Klick / RETURN: ändern   Mausrad / Wischen: scrollen   ESC: zurück"),
               kGrey);
        button(520, 446, 100, 26, T("Back", "Zurück"));
        p.flip();
    }
}

// list of choices built on the property screen; returns the index or -1
int choose(const std::string& title, const std::vector<std::string>& entries)
{
    int result = -1;
    property_screen(title, [&]() {
        std::vector<Prop> v;
        for (size_t i = 0; i < entries.size(); ++i)
            v.push_back(paction(entries[i], [&result, i]() { result = (int)i; }, true));
        return v;
    });
    return result;
}

#ifdef BUILD_MAPEDITOR
// ================================================================ load / save
void load_preferences_editor(std::string& last)
{
    pb::XmlDoc d;
    if (d.load(P().writeRoot() + "/config/map_editor_preferences.xml") && d.root)
        for (auto& c : d.root->children)
            if (c->name == "last_map_file")
                last = file_part(c->text);
}
void save_preferences_editor()
{
    pb::XmlDoc d;
    d.root       = std::make_unique<pb::XmlNode>();
    d.root->name = "Lost_Labyrinth_Map_Editor_Preferences";
    d.root->add("last_map_file", file_part(g_map.filename));
    d.save(P().writeRoot() + "/config/map_editor_preferences.xml");
}

std::vector<std::string> map_files()
{
    std::vector<std::string> v;
    for (auto& n : P().resourceNames())
        if (n.compare(0, 5, "maps/") == 0 && n.size() > 9 && n.compare(n.size() - 4, 4, ".xml") == 0)
            v.push_back(n.substr(5));
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

void reset_view()
{
    g_vx = -1, g_vy = -1, g_cx = 6, g_cy = 6;
    g_undo.clear();
    g_scroll[0] = 0;
    std::vector<int> t = tile_ids();
    if (std::ranges::find(t, g_sel[0]) == t.end())
        g_sel[0] = t.empty() ? 0 : t.front();
}

void load_editor_map(const std::string& file)
{
    load_map(g_map, res_path("maps/" + file_part(file)));
    g_loaded = true;
    g_dirty  = false;
    reset_view();
    save_preferences_editor();
    status(T("Loaded ", "Geladen: ") + g_map.filename);
}

bool has_resource(const std::string& rel)
{
    for (auto& n : P().resourceNames())
        if (n == rel)
            return true;
    return false;
}

void ensure_xml_ext(std::string& f)
{
    f = file_part(pb::trim(f));
    if (f.size() < 4 || pb::lcase(f.substr(f.size() - 4)) != ".xml")
        f += ".xml";
}

bool new_editor_map()
{
    std::string file = "map_new.xml";
    for (int i = 1; has_resource("maps/" + file); ++i)
        file = "map_new" + str(i) + ".xml";
    if (!text_input(T("File name of the new map", "Dateiname der neuen Karte"), file) || pb::trim(file).empty())
        return false;
    ensure_xml_ext(file);
    if (has_resource("maps/" + file) &&
        ask(T("A map with this name exists. Replace it (when saving)?",
              "Es gibt schon eine Karte mit diesem Namen. Beim Speichern ersetzen?"),
            false) != 0)
        return false;
    std::vector<std::string> sets;
    for (auto& n : P().resourceNames())
        if (n.compare(0, 9, "tilesets/") == 0 && n.size() > 13 && n.compare(n.size() - 4, 4, ".xml") == 0)
            sets.push_back(n.substr(9));
    if (sets.empty())
        return false;
    int s = sets.size() == 1 ? 0 : choose(T("Tileset of the new map", "Tileset der neuen Karte"), sets);
    if (s < 0)
        return false;
    std::string def = sets[s], img = def.substr(0, def.size() - 4) + ".png";
    if (!has_resource("tilesets/" + img))
        img = def.substr(0, def.size() - 4) + ".jpg";

    reset_map(g_map);
    g_map.name                        = file.substr(0, file.size() - 4);
    g_map.filename                    = file;
    g_map.tileset.definition_filename = def;
    g_map.tileset.image_filename      = img;
    load_tileset(g_map.tileset);
    std::vector<int> ids = tile_ids();
    int t                = ids.empty() ? 0 : ids.front();
    g_map.default_tile = g_map.background_tile = g_map.tile_outside_map = t;
    g_map.spawn_monster_level = 1;
    g_map.lighting            = 8;
    fill_map(g_map, t);
    g_loaded = true;
    g_dirty  = true;
    reset_view();
    status(T("New map ", "Neue Karte ") + file);
    return true;
}

// returns false if the user cancelled
bool save_editor_map()
{
    std::string file = file_part(g_map.filename);
    if (file.empty())
    {
        file = "map_new.xml";
        if (!text_input(T("File name", "Dateiname"), file))
            return false;
    }
    ensure_xml_ext(file);
    g_map.filename = file;
    std::string tmp = editor_dir() + "tmp/" + file;
    pb::makeDirs(editor_dir() + "tmp");
    save_map(g_map, tmp);
    std::string data = pb::readFile(tmp).value_or(std::string{});
    pb::removeFile(tmp);
    if (data.empty())
    {
        status(T("Saving failed!", "Speichern fehlgeschlagen!"));
        return false;
    }
    const std::string rel = "maps/" + file;
    bool new_file         = !has_resource(rel);
    P().setResource(rel, data);  // the running game uses the new map right away (new game / portals)

    std::string where;
    const std::string& root = P().resourceDiskRoot();
    if (!root.empty() && pb::writeFile(root + rel, data))
    {
        where = root + rel;
        pb::removeFile(override_dir() + file);
        if (new_file)  // new maps must be listed in manifest.txt, or the game won't see them after a restart
        {
            if (auto mf = pb::readFile(root + "manifest.txt"); mf && !mf->contains(rel))
            {
                if (!mf->empty() && mf->back() != '\n')
                    *mf += mf->find("\r\n") != std::string::npos ? "\r\n" : "\n";
                *mf += rel + (mf->find("\r\n") != std::string::npos ? "\r\n" : "\n");
                pb::writeFile(root + "manifest.txt", *mf);
            }
        }
    }
    else
    {
        where = override_dir() + file;
        pb::writeFile(where, data);
    }
    g_dirty = false;
    save_preferences_editor();
    status(T("Saved: ", "Gespeichert: ") + where);
    return true;
}

// work copy, so unsaved changes survive a test game and trips to the main menu
std::string work_path()
{
    return editor_dir() + "work/" + (g_map.filename.empty() ? std::string("map_new.xml") : file_part(g_map.filename));
}
void save_work_copy()
{
    pb::makeDirs(editor_dir() + "work");
    save_map(g_map, work_path());
}
void load_work_copy()
{
    std::string path = work_path();
    if (pb::fileSize(path) > 0)
        load_map(g_map, path);
}

// the game globals (monsters, items ...) belong to the real savegame again
void restore_game_state()
{
    editor_active = 0;
    if (pb::fileSize(save_path("character.xml")) > 0)
    {
        load_character(current_character, save_path("character.xml"));
        std::string mp = save_path(file_part(current_character.map_filename));
        if (pb::fileSize(mp) > 0)
        {
            load_map(current_map, mp);
            return;
        }
    }
    reset_map(current_map);
}

// ================================================================ property screens for map / field / dungeon
void dungeon_props(std::vector<Prop>& v, dungeon_struct& d)
{
    v.push_back(pstr(T("Name", "Name"), &d.name));
    v.push_back(pstr(T("Level file prefix (map_filename)", "Level-Dateien (map_filename)"), &d.map_filename));
    v.push_back(pint(T("Number of levels", "Anzahl Level"), &d.number_of_levels));
    v.push_back(pint(T("Width (dimension_x)", "Breite (dimension_x)"), &d.dimension_x));
    v.push_back(pint(T("Height (dimension_y)", "Höhe (dimension_y)"), &d.dimension_y));
    v.push_back(pint(T("Entrance to level", "Eingang zu Level"), &d.entrance_to_level));
    v.push_back(pint(T("Difficulty", "Schwierigkeit"), &d.difficulty_level));
    v.push_back(pint(T("Lighting", "Licht (lighting)"), &d.lighting));
    v.push_back(pint(T("Default tile (dungeon tileset)", "Standard-Kachel (Dungeon-Tileset)"), &d.default_tile));
    v.push_back(pint(T("Background tile", "Hintergrund-Kachel"), &d.background_tile));
    v.push_back(pint(T("Tile outside map", "Kachel außerhalb"), &d.tile_outside_map));
    v.push_back(pint(T("Main treasure", "Haupt-Schatz (main_treasure)"), &d.main_treasure));
    v.push_back(pstr(T("Bottom portal map", "Portal unten: Karte"), &d.bottom_portal));
    v.push_back(pint(T("Bottom portal target x", "Portal unten: Ziel x"), &d.bottom_portal_target_x));
    v.push_back(pint(T("Bottom portal target y", "Portal unten: Ziel y"), &d.bottom_portal_target_y));
    v.push_back(pint(T("Bottom portal tile", "Portal unten: Kachel"), &d.bottom_portal_tile));
    v.push_back(pint(T("Traps per level", "Fallen pro Level"), &d.traps_per_level));
    v.push_back(pstr(T("Test powers (powers)", "Test-Kräfte (powers)"), &d.powers));
}

dungeon_struct new_dungeon(int x, int y)
{
    dungeon_struct d;
    d.xpos = x, d.ypos = y;
    d.name                   = T("New Dungeon", "Neuer Dungeon");
    d.map_filename           = "map_dungeon_" + str(x) + "_" + str(y);
    d.number_of_levels       = 3;
    d.dimension_x            = 31;
    d.dimension_y            = 31;
    d.entrance_to_level      = 1;
    d.difficulty_level       = 1;
    d.lighting               = 0;
    d.default_tile           = 1;
    d.background_tile        = 4;
    d.tile_outside_map       = 1;
    d.bottom_portal          = file_part(g_map.filename);
    d.bottom_portal_target_x = x;
    d.bottom_portal_target_y = y;
    d.bottom_portal_tile     = 144;
    d.traps_per_level        = 3;
    return d;
}

bool g_test_requested = false;

void field_screen(int x, int y)
{
    if (!in_map_(x, y))
        return;
    push_undo();
    property_screen(T("Field ", "Feld ") + str(x) + ", " + str(y), [x, y]() {
        std::vector<Prop> v;
        mapfield_struct& f = field(x, y);
        v.push_back(header(T("Field", "Feld")));
        v.push_back(ptype(T("Tile", "Kachel"), Prop::TILE, &f.tile_type));
        v.push_back(pbool(T("Hidden (secret)", "Versteckt (hidden)"), &f.hidden));
        v.push_back(pstr(T("Portal: map file", "Portal: Karte"), &f.portal_mapfile));
        v.push_back(pint(T("Portal: target x", "Portal: Ziel x"), &f.portal_x));
        v.push_back(pint(T("Portal: target y", "Portal: Ziel y"), &f.portal_y));
        v.push_back(pstr(T("Message line 1", "Nachricht Zeile 1"), &f.message_line1));
        v.push_back(pstr(T("Message line 2", "Nachricht Zeile 2"), &f.message_line2));
        v.push_back(ptype(T("Message tile", "Nachricht-Kachel"), Prop::TILE, &f.message_tile));
        v.push_back(pstr(T("Event", "Ereignis (event)"), &f.event, [&f]() {
            if (!f.event.empty())
                add_map_event(f.event, 0, f.event_xp);
        }));
        v.push_back(pint(T("Event XP", "Ereignis-XP"), &f.event_xp));
        if (f.event.empty())
            v.push_back(paction(T("New event on this field...", "Neues Ereignis auf diesem Feld..."), [&f]() {
                std::string name = "event_" + str(rnd(9999));
                if (text_input(T("Name of the new event", "Name des neuen Ereignisses"), name) && !pb::trim(name).empty())
                {
                    f.event = pb::trim(name);
                    add_map_event(f.event, 0, f.event_xp);
                }
            }));
        else
            v.push_back(paction(T("Delete event of this field", "Ereignis dieses Feldes löschen"), [&f]() {
                f.event.clear();
                f.event_xp = 0;
            }));
        v.push_back(pstr(T("Power used (power_used)", "Benutzte Kraft (power_used)"), &f.power_used));

        v.push_back(header(T("Monster", "Monster")));
        if (monster_struct* m = monster_at(x, y))
        {
            v.push_back(ptype(T("Type", "Typ"), Prop::MONSTER, &m->type));
            v.push_back(pint(T("Hitpoints", "Trefferpunkte"), &m->hitpoints));
            v.push_back(pbool(T("Alerted", "Alarmiert"), &m->alerted));
            v.push_back(pstr(T("Effect", "Effekt"), &m->effect));
            v.push_back(paction(T("Remove monster", "Monster entfernen"), [x, y]() {
                std::erase_if(monster, [x, y](const monster_struct& mo) { return mo.xpos == x && mo.ypos == y; });
            }));
        }
        else
            v.push_back(paction(T("Add monster (selected in the palette)", "Monster hinzufügen (aus der Palette)"),
                                [x, y]() {
                                    int t = g_sel[1] > 0 ? g_sel[1] : picker(1, -1);
                                    if (t <= 0)
                                        return;
                                    monster_struct nm;
                                    nm.type = t, nm.xpos = x, nm.ypos = y;
                                    nm.hitpoints = monster_type_db[t].hitpoints;
                                    add_monster(g_map, nm);
                                }));

        v.push_back(header(T("Items", "Items")));
        int n = 0;
        for (auto& item : item_on_map)
            if (item.xpos == x && item.ypos == y)
            {
                ++n;
                v.push_back(ptype(T("Item ", "Item ") + str(n), Prop::ITEM, &item.type));
                item_on_map_struct* ptr = &item;
                v.push_back(paction(T("Remove item ", "Item entfernen ") + str(n), [ptr]() {
                    std::erase_if(item_on_map, [ptr](const item_on_map_struct& i) { return &i == ptr; });
                }));
            }
        v.push_back(paction(T("Add item (selected in the palette)", "Item hinzufügen (aus der Palette)"), [x, y]() {
            int t = g_sel[2] > 0 ? g_sel[2] : picker(2, -1);
            if (t <= 0)
                return;
            item_on_map_struct it;
            it.xpos = x, it.ypos = y, it.type = t;
            item_on_map.push_back(it);
        }));

        v.push_back(header(T("Dungeon entrance", "Dungeon-Eingang")));
        if (dungeon_struct* d = dungeon_at(x, y))
        {
            dungeon_props(v, *d);
            v.push_back(paction(T("Remove dungeon", "Dungeon entfernen"), [x, y]() {
                std::erase_if(dungeon_on_map, [x, y](const dungeon_struct& dd) { return dd.xpos == x && dd.ypos == y; });
            }));
        }
        else
            v.push_back(paction(T("Add dungeon entrance", "Dungeon-Eingang hinzufügen"),
                                [x, y]() { dungeon_on_map.push_back(new_dungeon(x, y)); }));

        v.push_back(header(T("Transformations (field changes on an event)", "Verwandlungen (Feld ändert sich bei Ereignis)")));
        n = 0;
        for (auto& t : map_transformation)
            if (t.x == x && t.y == y)
            {
                ++n;
                std::string k = "#" + str(n) + " ";
                v.push_back(pstr(k + T("on event", "bei Ereignis"), &t.event));
                v.push_back(ptype(k + T("new tile", "neue Kachel"), Prop::TILE, &t.new_field.tile_type));
                v.push_back(pstr(k + T("portal map", "Portal-Karte"), &t.new_field.portal_mapfile));
                v.push_back(pint(k + T("portal x", "Portal x"), &t.new_field.portal_x));
                v.push_back(pint(k + T("portal y", "Portal y"), &t.new_field.portal_y));
                v.push_back(pstr(k + T("message line 1", "Nachricht Zeile 1"), &t.new_field.message_line1));
                v.push_back(pstr(k + T("message line 2", "Nachricht Zeile 2"), &t.new_field.message_line2));
                v.push_back(ptype(k + T("message tile", "Nachricht-Kachel"), Prop::TILE, &t.new_field.message_tile));
                v.push_back(pstr(k + T("new event", "neues Ereignis"), &t.new_field.event));
                v.push_back(pbool(k + T("already triggered", "schon ausgelöst"), &t.triggered));
                map_transformation_struct* ptr = &t;
                v.push_back(paction(k + T("remove", "entfernen"), [ptr]() {
                    std::erase_if(map_transformation, [ptr](const map_transformation_struct& tt) { return &tt == ptr; });
                }));
            }
        v.push_back(paction(T("Add transformation", "Verwandlung hinzufügen"), [x, y]() {
            map_transformation_struct t;
            t.x = x, t.y = y;
            t.new_field.tile_type = field(x, y).tile_type;
            map_transformation.push_back(t);
        }));

        v.push_back(header(T("Test", "Test")));
        v.push_back(paction(T("Test game starting on this field", "Test-Spiel ab diesem Feld"), [x, y]() {
            g_cx = x, g_cy = y;
            g_test_requested = true;
        }, true));
        return v;
    });
}

void map_screen()
{
    push_undo();
    property_screen(T("Map properties", "Karten-Eigenschaften"), []() {
        std::vector<Prop> v;
        auto reload_tileset = []() {
            if (has_resource("tilesets/" + file_part(g_map.tileset.definition_filename)) &&
                has_resource("tilesets/" + file_part(g_map.tileset.image_filename)))
                load_tileset(g_map.tileset);
            else
                status(T("Tileset file not found", "Tileset-Datei nicht gefunden"));
        };
        v.push_back(header(T("Map", "Karte")));
        v.push_back(pstr(T("Name", "Name"), &g_map.name));
        v.push_back(pstr(T("File name (save as)", "Dateiname (speichern als)"), &g_map.filename,
                         []() { ensure_xml_ext(g_map.filename); }));
        v.push_back(pstr(T("Tileset definition", "Tileset-Definition"), &g_map.tileset.definition_filename,
                         reload_tileset));
        v.push_back(pstr(T("Tileset image", "Tileset-Bild"), &g_map.tileset.image_filename, reload_tileset));
        v.push_back(ptype(T("Tile outside the map", "Kachel außerhalb der Karte"), Prop::TILE,
                          &g_map.tile_outside_map));
        v.push_back(ptype(T("Background tile", "Hintergrund-Kachel"), Prop::TILE, &g_map.background_tile));
        v.push_back(ptype(T("Default tile", "Standard-Kachel"), Prop::TILE, &g_map.default_tile));
        v.push_back(pint(T("Spawn monster level", "Monster-Level (spawn)"), &g_map.spawn_monster_level));
        v.push_back(pint(T("Spawn monster chance", "Monster-Chance (spawn)"), &g_map.spawn_monster_chance));
        v.push_back(pint(T("Lighting (0 dark .. 8 bright)", "Licht (0 dunkel .. 8 hell)"), &g_map.lighting));
        v.push_back(pstr(T("Test powers (ids or names, e.g. 2, 8)", "Test-Kräfte (IDs oder Namen, z. B. 2, 8)"),
                         &g_map.powers));
        v.push_back(header(T("Actions", "Aktionen")));
        v.push_back(paction(T("Fill the whole map with the selected tile", "Ganze Karte mit gewählter Kachel füllen"),
                            []() {
                                if (ask(T("Really fill the whole map?", "Wirklich die ganze Karte füllen?"), false) == 0)
                                    fill_map(g_map, g_sel[0] >= 0 ? g_sel[0] : 0);
                            }));
        v.push_back(paction(T("Remove all monsters", "Alle Monster entfernen"), []() {
            if (ask(T("Remove all monsters?", "Alle Monster entfernen?"), false) == 0)
                monster.clear();
        }));
        v.push_back(paction(T("Remove all items", "Alle Items entfernen"), []() {
            if (ask(T("Remove all items?", "Alle Items entfernen?"), false) == 0)
                item_on_map.clear();
        }));
        v.push_back(header(T("Dungeons on this map", "Dungeons auf dieser Karte")));
        for (auto& d : dungeon_on_map)
        {
            dungeon_struct* dp = &d;
            v.push_back(paction(d.name + " (" + str(d.xpos) + ", " + str(d.ypos) + ")", [dp]() {
                g_cx = dp->xpos, g_cy = dp->ypos;
                g_vx = dp->xpos - 6, g_vy = dp->ypos - 6;
            }, true));
        }
        return v;
    });
}

// all events of the map: fields that trigger one, transformations that wait for one
void events_screen()
{
    push_undo();
    property_screen(T("Events", "Ereignisse"), []() {
        std::vector<Prop> v;
        v.push_back(header(T("New", "Neu")));
        v.push_back(paction(T("New event on the selected field ", "Neues Ereignis auf gewähltem Feld ") + str(g_cx) +
                                ", " + str(g_cy) + "...",
                            []() {
                                if (!in_map_(g_cx, g_cy))
                                    return;
                                mapfield_struct& f = field(g_cx, g_cy);
                                std::string name   = f.event.empty() ? "event_" + str(rnd(9999)) : f.event;
                                if (text_input(T("Name of the event", "Name des Ereignisses"), name) &&
                                    !pb::trim(name).empty())
                                {
                                    f.event = pb::trim(name);
                                    add_map_event(f.event, 0, f.event_xp);
                                }
                            }));
        v.push_back(header(T("Fields that trigger an event (click = edit field)",
                             "Felder, die ein Ereignis auslösen (Klick = Feld bearbeiten)")));
        int n = 0;
        for (int y = 0; y < MAP_DIMENSION_Y; ++y)
            for (int x = 0; x < MAP_DIMENSION_X; ++x)
            {
                mapfield_struct& f = field(x, y);
                if (f.event.empty())
                    continue;
                ++n;
                v.push_back(paction(f.event + "   @ " + str(x) + ", " + str(y) + "   XP " + str(f.event_xp), [x, y]() {
                    g_cx = x, g_cy = y;
                    field_screen(x, y);
                }));
                mapfield_struct* fp = &f;
                v.push_back(paction(T("   delete ", "   löschen: ") + f.event, [fp]() {
                    fp->event.clear();
                    fp->event_xp = 0;
                }));
            }
        if (n == 0)
            v.push_back(header(T("(none)", "(keine)")));
        v.push_back(header(T("Transformations waiting for an event", "Verwandlungen, die auf ein Ereignis warten")));
        n = 0;
        for (auto& t : map_transformation)
        {
            ++n;
            int x = t.x, y = t.y;
            v.push_back(paction((t.event.empty() ? std::string("?") : t.event) + "   -> " + T("field ", "Feld ") +
                                    str(x) + ", " + str(y) + "   " + T("tile ", "Kachel ") + str(t.new_field.tile_type),
                                [x, y]() {
                                    g_cx = x, g_cy = y;
                                    field_screen(x, y);
                                }));
            map_transformation_struct* ptr = &t;
            v.push_back(paction(T("   delete transformation", "   Verwandlung löschen"), [ptr]() {
                std::erase_if(map_transformation, [ptr](const map_transformation_struct& tt) { return &tt == ptr; });
            }));
        }
        if (n == 0)
            v.push_back(header(T("(none)", "(keine)")));
        v.push_back(paction(T("New transformation on the selected field", "Neue Verwandlung auf gewähltem Feld"), []() {
            if (!in_map_(g_cx, g_cy))
                return;
            map_transformation_struct t;
            t.x = g_cx, t.y = g_cy;
            t.new_field.tile_type = field(g_cx, g_cy).tile_type;
            map_transformation.push_back(t);
            field_screen(g_cx, g_cy);
        }));
        return v;
    });
}

// ---------------------------------------------------------------- auto-generated dungeon levels
// Generates a level with the game's own dungeon generator (create_dungeon_level) into the editor. Saved as
// Content/maps/<prefix>_<level>.xml it replaces the random level of that dungeon entrance in the game.
dungeon_struct g_gen;
std::string g_gen_back_map;
int g_gen_back_x = 0, g_gen_back_y = 0;
bool g_gen_init = false;

bool generate_dungeon_screen()
{
    if (dungeon_struct* d = dungeon_at(g_cx, g_cy))  // selected field is a dungeon entrance: take its values
    {
        g_gen          = *d;
        g_gen_back_map = file_part(g_map.filename);
        g_gen_back_x = g_cx, g_gen_back_y = g_cy;
        g_gen_init     = true;
    }
    else if (!g_gen_init)
    {
        g_gen              = new_dungeon(g_cx, g_cy);
        g_gen.name         = T("Generated Dungeon", "Generierter Dungeon");
        g_gen.map_filename = "map_generated";
        g_gen_init         = true;
    }
    else if (file_part(g_map.filename).compare(0, g_gen.map_filename.size() + 1, g_gen.map_filename + "_") != 0)
    {
        // way back: to the selected field of the map that is open now (kept while a generated level is open,
        // so "generate again" keeps it)
        g_gen_back_map = file_part(g_map.filename);
        g_gen_back_x = g_cx, g_gen_back_y = g_cy;
    }
    if (g_gen_back_map.empty())
    {
        g_gen_back_map = file_part(g_map.filename);
        g_gen_back_x = g_cx, g_gen_back_y = g_cy;
    }
    bool go = false;
    property_screen(T("Auto-generated dungeon level", "Automatisch generierter Dungeon-Level"), [&go]() {
        std::vector<Prop> v;
        v.push_back(header(T("Generate", "Generieren")));
        v.push_back(paction(T("Generate level now (random, press again for another one)",
                              "Level jetzt generieren (Zufall, nochmal = neuer Level)"),
                            [&go]() { go = true; }, true));
        v.push_back(header(T("Dungeon values (as in a <dungeon> entry)", "Dungeon-Werte (wie im <dungeon>-Eintrag)")));
        v.push_back(pint(T("Level to generate (entrance_to_level)", "Welcher Level (entrance_to_level)"),
                         &g_gen.entrance_to_level));
        dungeon_props(v, g_gen);
        v.push_back(header(T("Way back (portal on the start field)", "Rückweg (Portal auf dem Startfeld)")));
        v.push_back(pstr(T("Back to map", "Zurück zur Karte"), &g_gen_back_map));
        v.push_back(pint(T("Back to x", "Zurück nach x"), &g_gen_back_x));
        v.push_back(pint(T("Back to y", "Zurück nach y"), &g_gen_back_y));
        return v;
    });
    if (!go)
        return false;
    g_gen.dimension_x       = std::clamp(g_gen.dimension_x, 5, MAP_DIMENSION_X - 2);
    g_gen.dimension_y       = std::clamp(g_gen.dimension_y, 5, MAP_DIMENSION_Y - 2);
    g_gen.entrance_to_level = std::max(1, g_gen.entrance_to_level);
    if (g_gen.map_filename.empty())
        g_gen.map_filename = "map_generated";
    // the generator puts the way back where the character stands; current_character is reloaded when leaving
    current_character.map_filename = g_gen_back_map;
    current_character.xpos         = g_gen_back_x;
    current_character.ypos         = g_gen_back_y;
    create_dungeon_level(g_map, g_gen);
    g_loaded = true;
    g_dirty  = true;
    reset_view();
    g_cx = g_cy = 1;
    status(T("Generated ", "Generiert: ") + g_map.filename +
           T(" - save it to use this level instead of a random one", " - speichern = dieser Level statt Zufall"));
    return true;
}

// ================================================================ tools on the map
// ---------------------------------------------------------------- spider webs
std::string web_style_text(int style)
{
    switch (style)
    {
    case 0: return T("orb web", "Radnetz");
    case 1: return T("corner web", "Ecknetz");
    case 2: return T("tattered", "zerrissen");
    }
    return T("random", "zufällig");
}
std::string web_thickness_text(int thickness)
{
    switch (thickness)
    {
    case 0: return T("thin", "dünn");
    case 1: return T("medium", "mittel");
    case 2: return T("thick", "dick");
    }
    return T("random", "zufällig");
}
// thin -> medium -> thick (-> random, only where allowed) -> thin
int next_web_thickness(int thickness, bool allow_random)
{
    if (thickness < 0)
        return 0;
    if (thickness >= 2)
        return allow_random ? -1 : 0;
    return thickness + 1;
}
int next_web_style(int style)
{
    return style >= 2 ? -1 : style + 1;
}
void clamp_web(map_web_struct& w)
{
    w.width  = std::clamp(w.width, 1, 8);
    w.height = std::clamp(w.height, 1, 8);
    if (w.width_max)
        w.width_max = std::clamp(w.width_max, w.width, 8);
    if (w.height_max)
        w.height_max = std::clamp(w.height_max, w.height, 8);
    w.anchor_x = std::clamp(w.anchor_x, -1, 1);
    w.anchor_y = std::clamp(w.anchor_y, -1, 1);
    if (!w.random)
    {
        // x / y is the field of the middle (hub): keep all touched fields on the map
        w.xpos = std::max(-w.left_off(), std::min(MAP_DIMENSION_X - w.span_w() - w.left_off(), w.xpos));
        w.ypos = std::max(-w.top_off(), std::min(MAP_DIMENSION_Y - w.span_h() - w.top_off(), w.ypos));
    }
}

// the 9 points of the field the middle of a web can sit on
std::string anchor_text(int ax, int ay)
{
    static const char* const en[3][3] = {{"top left", "top", "top right"},
                                         {"left", "centre", "right"},
                                         {"bottom left", "bottom", "bottom right"}};
    static const char* const de[3][3] = {{"oben links", "oben", "oben rechts"},
                                         {"links", "Mitte", "rechts"},
                                         {"unten links", "unten", "unten rechts"}};
    return T(en[ay + 1][ax + 1], de[ay + 1][ax + 1]);
}
// header + one line per point (the current one marked), optional "random" for random webs
void add_anchor_props(std::vector<Prop>& v, int& ax, int& ay, int* random, std::function<void()> fix)
{
    v.push_back(header(T("Middle of the web on the field (9 points)", "Mitte des Netzes auf der Kachel (9 Punkte)")));
    int* pax = &ax;
    int* pay = &ay;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            bool on = (!random || !*random) && ax == x && ay == y;
            v.push_back(paction((on ? "> " : "   ") + anchor_text(x, y), [pax, pay, random, x, y, fix]() {
                *pax = x, *pay = y;
                if (random)
                    *random = 0;
                if (fix)
                    fix();
            }));
        }
    if (random)
        v.push_back(paction(std::string(*random ? "> " : "   ") + T("random (picked by the game)", "zufällig (wählt das Spiel)"),
                            [random]() { *random = 1; }));
}

// all values of one web (fixed or random)
void web_screen(map_web_struct* w)
{
    property_screen(w->random ? T("Random spider web", "Zufälliges Spinnennetz") : T("Spider web", "Spinnennetz"),
                    [w]() {
        std::vector<Prop> v;
        auto fix = [w]() { clamp_web(*w); };
        v.push_back(header(w->random ? T("Placed at random when the game loads the map",
                                         "Wird beim Laden der Karte im Spiel zufällig platziert")
                                     : T("Web", "Netz")));
        if (!w->random)
        {
            v.push_back(pint(T("x (middle field)", "x (Mittelfeld)"), &w->xpos, fix));
            v.push_back(pint(T("y (middle field)", "y (Mittelfeld)"), &w->ypos, fix));
            v.push_back(pint(T("Width (fields)", "Breite (Felder)"), &w->width, fix));
            v.push_back(pint(T("Height (fields)", "Höhe (Felder)"), &w->height, fix));
        }
        else
        {
            v.push_back(pint(T("Width min (fields)", "Breite min (Felder)"), &w->width, fix));
            v.push_back(pint(T("Width max (0 = same)", "Breite max (0 = gleich)"), &w->width_max, fix));
            v.push_back(pint(T("Height min (fields)", "Höhe min (Felder)"), &w->height, fix));
            v.push_back(pint(T("Height max (0 = same)", "Höhe max (0 = gleich)"), &w->height_max, fix));
            v.push_back(pint(T("Area x1 (-1 = used part of the map)", "Bereich x1 (-1 = belegter Teil der Karte)"),
                             &w->area_x1));
            v.push_back(pint(T("Area y1", "Bereich y1"), &w->area_y1));
            v.push_back(pint(T("Area x2", "Bereich x2"), &w->area_x2));
            v.push_back(pint(T("Area y2", "Bereich y2"), &w->area_y2));
        }
        v.push_back(paction(T("Style: ", "Stil: ") + web_style_text(w->style),
                            [w]() { w->style = next_web_style(w->style); }));
        v.push_back(paction(T("Thread thickness: ", "Fadendicke: ") + web_thickness_text(w->thickness),
                            [w]() { w->thickness = next_web_thickness(w->thickness, w->random != 0); }));
        add_anchor_props(v, w->anchor_x, w->anchor_y, &w->anchor_random, fix);
        v.push_back(header(T("Shape", "Form")));
        v.push_back(pint(T("Seed (shape, 0 = random in the game)", "Seed (Form, 0 = zufällig im Spiel)"), &w->seed));
        v.push_back(paction(T("New random shape", "Neue zufällige Form"),
                            [w]() { w->seed = (int)(new_web_seed() & 0x7fffffff); }));
        v.push_back(header(T("Actions", "Aktionen")));
        if (!w->random)
            v.push_back(paction(T("Place at random in the game instead", "Stattdessen im Spiel zufällig platzieren"),
                                [w]() { w->random = 1; }));
        v.push_back(paction(T("Delete web", "Netz löschen"), [w]() {
            std::erase_if(map_web, [w](const map_web_struct& o) { return &o == w; });
        }, true));
        return v;
    });
}

// size / style of new webs, all webs of the map, random webs
void webs_screen()
{
    push_undo();
    property_screen(T("Spider webs", "Spinnennetze"), []() {
        std::vector<Prop> v;
        auto fix = []() {
            g_web_w = std::clamp(g_web_w, 1, 8);
            g_web_h = std::clamp(g_web_h, 1, 8);
        };
        v.push_back(header(T("New webs (web tool, click on the map)", "Neue Netze (Netz-Werkzeug, Klick in die Karte)")));
        v.push_back(pint(T("Width (fields)", "Breite (Felder)"), &g_web_w, fix));
        v.push_back(pint(T("Height (fields)", "Höhe (Felder)"), &g_web_h, fix));
        v.push_back(paction(T("Style: ", "Stil: ") + web_style_text(g_web_style),
                            []() { g_web_style = next_web_style(g_web_style); }));
        v.push_back(paction(T("Thread thickness: ", "Fadendicke: ") + web_thickness_text(g_web_thick),
                            []() { g_web_thick = next_web_thickness(g_web_thick, false); }));
        add_anchor_props(v, g_web_ax, g_web_ay, nullptr, nullptr);
        v.push_back(paction(T("+ New random web (placed when the game loads the map)",
                              "+ Neues Zufallsnetz (wird beim Laden im Spiel platziert)"),
                            []() {
                                map_web_struct w;
                                w.random = 1, w.width = 1, w.width_max = std::max(1, g_web_w);
                                w.height = 1, w.height_max = std::max(1, g_web_h);
                                w.style  = g_web_style;
                                w.thickness = -1;
                                clamp_web(w);
                                map_web.push_back(w);
                                web_screen(&map_web.back());
                            }));
        v.push_back(header(T("Webs on this map", "Netze auf dieser Karte")));
        int k = 0;
        for (auto& w : map_web)
        {
            map_web_struct* wp = &w;
            std::string size   = str(w.width) + (w.width_max > w.width ? "-" + str(w.width_max) : "") + " x " +
                               str(w.height) + (w.height_max > w.height ? "-" + str(w.height_max) : "");
            ++k;
            if (w.random)
                v.push_back(paction(str(k) + ". " + T("random, ", "zufällig, ") + size + ", " + web_style_text(w.style),
                                    [wp]() { web_screen(wp); }));
            else
                v.push_back(paction(str(k) + ". " + str(w.xpos) + ", " + str(w.ypos) + "  " + size + ", " +
                                        web_style_text(w.style) + T("  (go there)", "  (hinspringen)"),
                                    [wp]() {
                                        g_cx = wp->xpos, g_cy = wp->ypos;
                                        g_vx = wp->xpos - 6, g_vy = wp->ypos - 6;
                                    }, true));
        }
        if (!map_web.empty())
            v.push_back(paction(T("Remove all webs", "Alle Netze entfernen"), []() {
                if (ask(T("Remove all spider webs?", "Alle Spinnennetze entfernen?"), false) == 0)
                    map_web.clear();
            }));
        return v;
    });
}

// web tool: click on a web edits it, elsewhere a new web (size / style from webs_screen) starts at the field
// which of the 9 points of field (x, y) the view position (mx, my) is nearest to: -1 / 0 / 1 per axis
void anchor_under(int mx, int my, int x, int y, int& ax, int& ay)
{
    int fx = mx - (x - g_vx) * 32, fy = my - (y - g_vy) * 32;
    ax     = std::clamp((fx * 3) / 32 - 1, -1, 1);
    ay     = std::clamp((fy * 3) / 32 - 1, -1, 1);
}

// web tool: a click on a web edits it, elsewhere a new web gets its middle on the clicked point of the field
void web_click(int x, int y, int mx, int my)
{
    push_undo();
    if (map_web_struct* w = web_at_(x, y))
    {
        web_screen(w);
        return;
    }
    anchor_under(mx, my, x, y, g_web_ax, g_web_ay);
    map_web_struct w;
    w.xpos = x, w.ypos = y, w.width = g_web_w, w.height = g_web_h, w.style = g_web_style;
    w.anchor_x = g_web_ax, w.anchor_y = g_web_ay;
    w.thickness = g_web_thick;
    w.seed = (int)(new_web_seed() & 0x7fffffff);
    clamp_web(w);
    map_web.push_back(w);
    g_dirty = true;
    status(T("Spider web placed - click it to edit, W: size / style / random webs",
             "Spinnennetz gesetzt - anklicken zum Bearbeiten, W: Größe / Stil / Zufallsnetze"));
}

void apply_tool(int x, int y, bool first)
{
    if (!in_map_(x, y))
        return;
    switch (g_tool)
    {
    case TOOL_TILE:
        if (g_sel[0] >= 0 && field(x, y).tile_type != g_sel[0])
        {
            set_map_tile_type(g_map, x, y, g_sel[0]);
            g_dirty = true;
        }
        break;
    case TOOL_MONSTER:
        if (!first || g_sel[1] <= 0)
            break;
        if (monster_struct* m = monster_at(x, y))
        {
            m->type      = g_sel[1];
            m->hitpoints = monster_type_db[g_sel[1]].hitpoints;
        }
        else
        {
            monster_struct nm;
            nm.type = g_sel[1], nm.xpos = x, nm.ypos = y;
            nm.hitpoints = monster_type_db[g_sel[1]].hitpoints;
            add_monster(g_map, nm);
        }
        g_dirty = true;
        break;
    case TOOL_ITEM:
        if (!first || g_sel[2] <= 0)
            break;
        {
            item_on_map_struct it;
            it.xpos = x, it.ypos = y, it.type = g_sel[2];
            item_on_map.push_back(it);
            g_dirty = true;
        }
        break;
    case TOOL_ERASE:
    {
        if (!first)
            break;
        mapfield_struct& f = field(x, y);
        if (monster_at(x, y))
        {
            std::erase_if(monster, [x, y](const monster_struct& m) { return m.xpos == x && m.ypos == y; });
            status(T("Monster removed", "Monster entfernt"));
        }
        else if (items_at(x, y))
        {
            std::erase_if(item_on_map, [x, y](const item_on_map_struct& i) { return i.xpos == x && i.ypos == y; });
            status(T("Items removed", "Items entfernt"));
        }
        else if (dungeon_at(x, y))
        {
            std::erase_if(dungeon_on_map, [x, y](const dungeon_struct& d) { return d.xpos == x && d.ypos == y; });
            status(T("Dungeon entrance removed", "Dungeon-Eingang entfernt"));
        }
        else if (transformations_at(x, y))
        {
            std::erase_if(map_transformation, [x, y](const map_transformation_struct& t) { return t.x == x && t.y == y; });
            status(T("Transformations removed", "Verwandlungen entfernt"));
        }
        else if (map_web_struct* w = web_at_(x, y))
        {
            std::erase_if(map_web, [w](const map_web_struct& o) { return &o == w; });
            status(T("Spider web removed", "Spinnennetz entfernt"));
        }
        else if (!f.portal_mapfile.empty() || !f.message_line1.empty() || !f.message_line2.empty() || !f.event.empty() ||
                 f.hidden || !f.power_used.empty())
        {
            int t = f.tile_type;
            f     = mapfield_struct{};
            f.tile_type = t;
            status(T("Portal / message / event removed", "Portal / Nachricht / Ereignis entfernt"));
        }
        else if (f.tile_type != g_map.default_tile)
        {
            f.tile_type = g_map.default_tile;
            status(T("Tile reset", "Kachel zurückgesetzt"));
        }
        else
            break;
        g_dirty = true;
        break;
    }
    default:
        break;
    }
}

// ---------------------------------------------------------------- tile shapes (rectangle, line, flood fill)
std::vector<std::pair<int, int>> shape_fields(int mode, int x0, int y0, int x1, int y1)
{
    std::vector<std::pair<int, int>> v;
    if (mode == MODE_RECT)
    {
        for (int y = std::min(y0, y1); y <= std::max(y0, y1); ++y)
            for (int x = std::min(x0, x1); x <= std::max(x0, x1); ++x)
                v.emplace_back(x, y);
    }
    else  // line (Bresenham)
    {
        int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int err = dx + dy, x = x0, y = y0;
        for (;;)
        {
            v.emplace_back(x, y);
            if (x == x1 && y == y1)
                break;
            int e2 = 2 * err;
            if (e2 >= dy)
                err += dy, x += sx;
            if (e2 <= dx)
                err += dx, y += sy;
        }
    }
    return v;
}

void paint_tiles(const std::vector<std::pair<int, int>>& fields, int tile)
{
    for (auto& f : fields)
        if (in_map_(f.first, f.second) && field(f.first, f.second).tile_type != tile)
        {
            set_map_tile_type(g_map, f.first, f.second, tile);
            g_dirty = true;
        }
}

int flood_fill(int x, int y, int tile)
{
    if (!in_map_(x, y) || tile < 0)
        return 0;
    const int from = field(x, y).tile_type;
    if (from == tile)
        return 0;
    std::vector<std::pair<int, int>> todo{{x, y}};
    int n = 0;
    while (!todo.empty())
    {
        auto [cx, cy] = todo.back();
        todo.pop_back();
        if (!in_map_(cx, cy) || field(cx, cy).tile_type != from)
            continue;
        set_map_tile_type(g_map, cx, cy, tile);
        ++n;
        todo.emplace_back(cx + 1, cy);
        todo.emplace_back(cx - 1, cy);
        todo.emplace_back(cx, cy + 1);
        todo.emplace_back(cx, cy - 1);
    }
    g_dirty = g_dirty || n > 0;
    return n;
}

// ---------------------------------------------------------------- selection / clipboard
struct Clip
{
    int w = 0, h = 0;
    std::vector<mapfield_struct> fields;  // w * h, row by row
    std::list<monster_struct> monsters;   // positions relative to the top left corner
    std::list<item_on_map_struct> items;
    std::list<dungeon_struct> dungeons;
    std::list<map_transformation_struct> transformations;
};
Clip g_clip;

bool in_rect(int x, int y, int x0, int y0, int x1, int y1)
{
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

void set_selection(int ax, int ay, int bx, int by)
{
    g_sx0 = std::max(0, std::min(ax, bx)), g_sx1 = std::min(MAP_DIMENSION_X - 1, std::max(ax, bx));
    g_sy0 = std::max(0, std::min(ay, by)), g_sy1 = std::min(MAP_DIMENSION_Y - 1, std::max(ay, by));
    g_has_sel = true;
}

// empties the fields of a rectangle: default tile, no monsters / items / dungeons / transformations / webs
void clear_area(int x0, int y0, int x1, int y1)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (in_map_(x, y))
            {
                field(x, y)           = mapfield_struct{};
                field(x, y).tile_type = g_map.default_tile;
            }
    std::erase_if(monster, [&](const monster_struct& m) { return in_rect(m.xpos, m.ypos, x0, y0, x1, y1); });
    std::erase_if(item_on_map, [&](const item_on_map_struct& i) { return in_rect(i.xpos, i.ypos, x0, y0, x1, y1); });
    std::erase_if(dungeon_on_map, [&](const dungeon_struct& d) { return in_rect(d.xpos, d.ypos, x0, y0, x1, y1); });
    std::erase_if(map_transformation,
                  [&](const map_transformation_struct& t) { return in_rect(t.x, t.y, x0, y0, x1, y1); });
    std::erase_if(map_web, [&](const map_web_struct& w) { return !w.random && in_rect(w.left(), w.top(), x0, y0, x1, y1); });
    g_dirty = true;
}

void copy_selection()
{
    if (!g_has_sel)
    {
        status(T("Select an area first (drag with the mouse)", "Erst einen Bereich auswählen (mit der Maus ziehen)"));
        return;
    }
    Clip c;
    c.w = g_sx1 - g_sx0 + 1, c.h = g_sy1 - g_sy0 + 1;
    for (int y = g_sy0; y <= g_sy1; ++y)
        for (int x = g_sx0; x <= g_sx1; ++x)
            c.fields.push_back(field(x, y));
    for (auto m : monster)
        if (in_rect(m.xpos, m.ypos, g_sx0, g_sy0, g_sx1, g_sy1))
            m.xpos -= g_sx0, m.ypos -= g_sy0, c.monsters.push_back(m);
    for (auto i : item_on_map)
        if (in_rect(i.xpos, i.ypos, g_sx0, g_sy0, g_sx1, g_sy1))
            i.xpos -= g_sx0, i.ypos -= g_sy0, c.items.push_back(i);
    for (auto d : dungeon_on_map)
        if (in_rect(d.xpos, d.ypos, g_sx0, g_sy0, g_sx1, g_sy1))
            d.xpos -= g_sx0, d.ypos -= g_sy0, c.dungeons.push_back(d);
    for (auto t : map_transformation)
        if (in_rect(t.x, t.y, g_sx0, g_sy0, g_sx1, g_sy1))
            t.x -= g_sx0, t.y -= g_sy0, c.transformations.push_back(t);
    g_clip = std::move(c);
    status(T("Copied ", "Kopiert: ") + str(g_clip.w) + " x " + str(g_clip.h));
}

void paste_clip(int px, int py)
{
    if (g_clip.w == 0)
    {
        status(T("Nothing copied yet (C)", "Noch nichts kopiert (C)"));
        return;
    }
    push_undo();
    const int x1 = px + g_clip.w - 1, y1 = py + g_clip.h - 1;
    clear_area(px, py, x1, y1);
    for (int y = 0; y < g_clip.h; ++y)
        for (int x = 0; x < g_clip.w; ++x)
            if (in_map_(px + x, py + y))
                field(px + x, py + y) = g_clip.fields[(size_t)(y * g_clip.w + x)];
    for (auto m : g_clip.monsters)
        if (in_map_(m.xpos + px, m.ypos + py))
            m.xpos += px, m.ypos += py, add_monster(g_map, m);
    for (auto i : g_clip.items)
        if (in_map_(i.xpos + px, i.ypos + py))
            i.xpos += px, i.ypos += py, item_on_map.push_back(i);
    for (auto d : g_clip.dungeons)
        if (in_map_(d.xpos + px, d.ypos + py))
            d.xpos += px, d.ypos += py, dungeon_on_map.push_back(d);
    for (auto t : g_clip.transformations)
        if (in_map_(t.x + px, t.y + py))
        {
            t.x += px, t.y += py;
            map_transformation.push_back(t);
        }
    set_selection(px, py, x1, y1);
    g_dirty = true;
    status(T("Pasted at ", "Eingefügt bei ") + str(px) + ", " + str(py));
}

// ---------------------------------------------------------------- pipette: take what is on a field into the palette
void pipette(int x, int y)
{
    if (!in_map_(x, y))
        return;
    if (g_tool == TOOL_MONSTER && monster_at(x, y))
        g_sel[1] = monster_at(x, y)->type;
    else if (g_tool == TOOL_ITEM && items_at(x, y))
    {
        for (auto& i : item_on_map)
            if (i.xpos == x && i.ypos == y)
                g_sel[2] = i.type;
    }
    else
    {
        g_sel[0] = field(x, y).tile_type;
        g_tool   = TOOL_TILE;
    }
    status(T("Pipette: ", "Pipette: ") +
           (g_tool == TOOL_MONSTER   ? monster_name(g_sel[1])
            : g_tool == TOOL_ITEM    ? item_name(g_sel[2])
                                     : str(g_sel[0]) + " " + tile_name(g_sel[0])));
}

// ================================================================ main screen
constexpr int VIEW = 13;          // fields shown in each direction
constexpr int PX   = 420;         // right panel
constexpr int MODE_Y = 162;  // row above the palette: tile modes, or the selection buttons
constexpr int PAL_Y = 187, PAL_COLS = 6, PAL_ROWS = 6, PAL_CELL = 34;

struct Btn
{
    int x, y, w, h;
};
const Btn B_LOAD{PX, 4, 51, 22}, B_SAVE{PX + 54, 4, 51, 22}, B_TEST{PX + 108, 4, 51, 22}, B_EXIT{PX + 162, 4, 54, 22};
const Btn B_UNDO{PX, 110, 51, 22}, B_REDO{PX + 54, 110, 51, 22}, B_GRID{PX + 108, 110, 51, 22},
    B_MAP{PX + 162, 110, 54, 22};
const Btn B_EVENTS{PX, 135, 51, 22}, B_SELECT{PX + 54, 135, 51, 22}, B_OVERVIEW{PX + 108, 135, 51, 22},
    B_GEN{PX + 162, 135, 54, 22};
const Btn B_WEBS{PX, 302, 216, 22};
Btn mode_btn(int i)  // 4 buttons in the row at MODE_Y
{
    return Btn{PX + i * 54, MODE_Y, i == 3 ? 54 : 51, 22};
}
std::string mode_name(int m)
{
    switch (m)
    {
    case MODE_PEN: return T("Pen", "Stift");
    case MODE_RECT: return T("Area", "Fläche");
    case MODE_LINE: return T("Line", "Linie");
    case MODE_FILL: return T("Fill", "Füllen");
    }
    return "";
}
const Btn B_UP{PX, PAL_Y + PAL_ROWS * PAL_CELL + 2, 106, 20}, B_DOWN{PX + 110, PAL_Y + PAL_ROWS * PAL_CELL + 2, 106, 20};
Btn tool_btn(int t)
{
    return Btn{PX + (t % 4) * 54, 58 + (t / 4) * 25, 51, 22};
}
bool hitb(int mx, int my, const Btn& b)
{
    return hit(mx, my, b.x, b.y, b.w, b.h);
}

int palette_kind()
{
    if (g_select)
        return -1;
    return g_tool == TOOL_TILE ? 0 : g_tool == TOOL_MONSTER ? 1 : g_tool == TOOL_ITEM ? 2 : -1;
}

void draw_editor(int hx, int hy, int pal_hover)
{
    auto& p = P();
    p.clearScreen(0);
    // ---- map
    for (int y = 0; y < VIEW; ++y)
        for (int x = 0; x < VIEW; ++x)
        {
            int wx = g_vx + x, wy = g_vy + y;
            float px = x * 32.f, py = y * 32.f;
            draw_tile(read_map_tile_type(g_map, wx, wy), px, py);
            if (!in_map_(wx, wy))
            {
                p.box(px, py, 32, 32, rgb(0, 0, 0), 140);
                continue;
            }
            const mapfield_struct& f = field(wx, wy);
            if (f.hidden)
                p.box(px, py, 32, 32, rgb(80, 0, 120), 110);
        }
    for (auto& it : item_on_map)
        if (it.xpos >= g_vx && it.xpos < g_vx + VIEW && it.ypos >= g_vy && it.ypos < g_vy + VIEW)
            draw_item_icon(it.type, (it.xpos - g_vx) * 32.f, (it.ypos - g_vy) * 32.f);
    for (auto& w : map_web)
        if (!w.random && w.left() + w.span_w() > g_vx && w.left() < g_vx + VIEW && w.top() + w.span_h() > g_vy &&
            w.top() < g_vy + VIEW)
            draw_web(w, (w.left() - g_vx) * 32.f, (w.top() - g_vy) * 32.f);
    for (auto& m : monster)
        if (m.xpos >= g_vx && m.xpos < g_vx + VIEW && m.ypos >= g_vy && m.ypos < g_vy + VIEW)
            draw_monster_icon(m.type, (m.xpos - g_vx) * 32.f, (m.ypos - g_vy) * 32.f);
    // markers: portal (cyan), dungeon (orange), message (i), event (E), transformation (T)
    p.setFont(pb::FONT_SMALL);
    for (int y = 0; y < VIEW; ++y)
        for (int x = 0; x < VIEW; ++x)
        {
            int wx = g_vx + x, wy = g_vy + y;
            if (!in_map_(wx, wy))
                continue;
            const mapfield_struct& f = field(wx, wy);
            float px = x * 32.f, py = y * 32.f;
            if (!f.portal_mapfile.empty())
            {
                frame_rect(px, py, 32, 32, rgb(0, 255, 255));
                frame_rect(px + 1, py + 1, 30, 30, rgb(0, 255, 255));
            }
            if (!f.message_line1.empty() || !f.message_line2.empty())
                p.text(px + 2, py + 1, "i", kYellow, rgb(0, 0, 0));
            if (!f.event.empty())
                p.text(px + 22, py + 1, "E", rgb(255, 80, 255), rgb(0, 0, 0));
            if (g_grid)
            {
                p.line(px, py, px + 31, py, rgb(60, 60, 60));
                p.line(px, py, px, py + 31, rgb(60, 60, 60));
            }
        }
    for (auto& t : map_transformation)
        if (t.x >= g_vx && t.x < g_vx + VIEW && t.y >= g_vy && t.y < g_vy + VIEW)
            p.text((t.x - g_vx) * 32.f + 2, (t.y - g_vy) * 32.f + 19, "T", rgb(120, 255, 120), rgb(0, 0, 0));
    for (auto& d : dungeon_on_map)
        if (d.xpos >= g_vx && d.xpos < g_vx + VIEW && d.ypos >= g_vy && d.ypos < g_vy + VIEW)
        {
            float px = (d.xpos - g_vx) * 32.f, py = (d.ypos - g_vy) * 32.f;
            frame_rect(px, py, 32, 32, rgb(255, 120, 0));
            frame_rect(px + 1, py + 1, 30, 30, rgb(255, 120, 0));
            p.text(px + 22, py + 19, "D", rgb(255, 120, 0), rgb(0, 0, 0));
        }
    if (g_cx >= g_vx && g_cx < g_vx + VIEW && g_cy >= g_vy && g_cy < g_vy + VIEW)
    {
        float px = (g_cx - g_vx) * 32.f, py = (g_cy - g_vy) * 32.f;
        frame_rect(px, py, 32, 32, kYellow);
        frame_rect(px + 1, py + 1, 30, 30, kYellow);
    }
    if (in_map_(hx, hy))
    {
        frame_rect((hx - g_vx) * 32.f, (hy - g_vy) * 32.f, 32, 32, 0xffffff);
        if (g_tool == TOOL_WEB && !web_at_(hx, hy))
        {
            // the point of the field the middle of the new web would sit on
            int ax, ay;
            anchor_under(p.mouseX(), p.mouseY(), hx, hy, ax, ay);
            float px = (hx - g_vx) * 32.f + 16 + ax * 16, py = (hy - g_vy) * 32.f + 16 + ay * 16;
            p.box(px - 3, py - 3, 6, 6, rgb(0, 0, 0));
            p.box(px - 2, py - 2, 4, 4, kYellow);
        }
    }

    // ---- previews: rectangle / line being dragged, selection, where a paste would go
    if (g_drag == 1)
        for (auto& f : shape_fields(g_mode, g_dx0, g_dy0, g_dx1, g_dy1))
            if (f.first >= g_vx && f.first < g_vx + VIEW && f.second >= g_vy && f.second < g_vy + VIEW)
            {
                float px = (f.first - g_vx) * 32.f, py = (f.second - g_vy) * 32.f;
                if (g_sel[0] >= 0)
                    draw_tile(g_sel[0], px, py);
                frame_rect(px, py, 32, 32, rgb(120, 255, 120));
            }
    auto view_rect = [&](int x0, int y0, int x1, int y1, uint32_t c) {
        float a = (x0 - g_vx) * 32.f, b = (y0 - g_vy) * 32.f;
        float w = (x1 - x0 + 1) * 32.f, h = (y1 - y0 + 1) * 32.f;
        frame_rect(a, b, w, h, c);
        frame_rect(a + 1, b + 1, w - 2, h - 2, c);
    };
    if (g_drag == 2)
        view_rect(std::min(g_dx0, g_dx1), std::min(g_dy0, g_dy1), std::max(g_dx0, g_dx1), std::max(g_dy0, g_dy1),
                  rgb(0, 200, 255));
    else if (g_has_sel)
        view_rect(g_sx0, g_sy0, g_sx1, g_sy1, rgb(0, 200, 255));
    if (g_select && g_drag == 0 && g_clip.w > 0 && in_map_(hx, hy))
        view_rect(hx, hy, hx + g_clip.w - 1, hy + g_clip.h - 1, rgb(120, 255, 120));

    // ---- overview of the whole map (key O): 8 pixels per field
    if (g_overview)
    {
        const float s = 8.f, ox = 8.f, oy = 8.f;
        p.box(0, 0, 416, 416, rgb(0, 0, 0));
        for (int y = 0; y < MAP_DIMENSION_Y; ++y)
            for (int x = 0; x < MAP_DIMENSION_X; ++x)
            {
                int t    = field(x, y).tile_type;
                int cols = std::max(1, g_map.tileset.columns);
                if (g_map.tileset.sheet >= 0)
                    p.blit(g_map.tileset.sheet, (t % cols) * 32, (t / cols) * 32, 32, 32, ox + x * s, oy + y * s, 255,
                           true, s, s);
                const mapfield_struct& f = field(x, y);
                if (!f.portal_mapfile.empty())
                    p.box(ox + x * s + 1, oy + y * s + 1, s - 2, s - 2, rgb(0, 255, 255));
                if (!f.event.empty())
                    p.box(ox + x * s + 5, oy + y * s, 3, 3, rgb(255, 80, 255));
            }
        for (auto& it : item_on_map)
            p.box(ox + it.xpos * s + 2, oy + it.ypos * s + 2, 4, 4, rgb(255, 255, 0));
        for (auto& m : monster)
            p.box(ox + m.xpos * s + 1, oy + m.ypos * s + 1, 6, 6, rgb(255, 40, 40));
        for (auto& d : dungeon_on_map)
            frame_rect(ox + d.xpos * s, oy + d.ypos * s, s, s, rgb(255, 120, 0));
        frame_rect(ox + g_vx * s, oy + g_vy * s, VIEW * s, VIEW * s, 0xffffff);
        p.box(ox + g_cx * s + 2, oy + g_cy * s + 2, 4, 4, kYellow);
        p.setFont(pb::FONT_SMALL);
        p.text(ox, 406, T("Overview: click = go there, O / ESC = close", "Überblick: Klick = dorthin, O / ESC = schließen"),
               0xffffff, rgb(0, 0, 0));
    }

    // ---- status lines under the map
    p.box(0, 416, 416, 64, 0);
    p.box(416, 0, 224, 480, 0);
    p.setFont(pb::FONT_SMALL);
    int ix = in_map_(hx, hy) ? hx : g_cx, iy = in_map_(hx, hy) ? hy : g_cy;
    if (in_map_(ix, iy))
    {
        const mapfield_struct& f = field(ix, iy);
        std::string l1 = "x " + str(ix) + "  y " + str(iy) + "   " + T("Tile ", "Kachel ") + str(f.tile_type) + " " +
                         tile_name(f.tile_type);
        if (monster_struct* m = monster_at(ix, iy))
            l1 += "   " + T("Monster: ", "Monster: ") + monster_name(m->type) + " (" + str(m->hitpoints) + ")";
        std::string l2;
        int ni = items_at(ix, iy);
        if (ni)
        {
            l2 += T("Items: ", "Items: ");
            int k = 0;
            for (auto& it : item_on_map)
                if (it.xpos == ix && it.ypos == iy && k++ < 3)
                    l2 += item_name(it.type) + (k < ni && k < 3 ? ", " : "");
            if (ni > 3)
                l2 += " ...";
            l2 += "   ";
        }
        if (!f.portal_mapfile.empty())
            l2 += T("Portal: ", "Portal: ") + f.portal_mapfile + " " + str(f.portal_x) + "," + str(f.portal_y) + "   ";
        if (dungeon_struct* d = dungeon_at(ix, iy))
            l2 += "Dungeon: " + d->name + "   ";
        if (!f.event.empty())
            l2 += T("Event: ", "Ereignis: ") + f.event + "   ";
        if (map_web_struct* w = web_at_(ix, iy))
            l2 += T("Web ", "Netz ") + str(w->width) + "x" + str(w->height);
        p.text(4, 420, shorten_text(l1, 408), 0xffffff);
        p.text(4, 434, shorten_text(l2, 408), rgb(200, 200, 200));
    }
    if (!g_status.empty() && p.elapsedMs() - g_status_time < 5000)
        p.text(4, 450, shorten_text(g_status, 408), kYellow);
    else
        p.text(4, 450,
               shorten_text(T("Hold on a field or R: ring menu  Z/Y: undo/redo  B: mode  P: pipette  A: select  O: overview",
                              "Feld gedrückt halten oder R: Ringmenü  Z/Y: rückg./wiederh.  B: Modus  P: Pipette  "
                              "A: Auswahl  O: Überblick"),
                            408),
               kGrey);
    p.text(4, 464, shorten_text(T("1-8 tool  S save  T test  E events  D dungeon  G grid  ESC back",
                                  "1-8 Werkzeug  S speichern  T testen  E Ereignisse  D Dungeon  G Raster  ESC zurück"),
                                408),
           kGrey);

    // ---- right panel
    button(B_LOAD.x, B_LOAD.y, B_LOAD.w, B_LOAD.h, T("Load", "Laden"));
    button(B_SAVE.x, B_SAVE.y, B_SAVE.w, B_SAVE.h, T("Save", "Speich."), false);
#ifdef BUILD_GAME
    button(B_TEST.x, B_TEST.y, B_TEST.w, B_TEST.h, "Test");
#else
    button(B_TEST.x, B_TEST.y, B_TEST.w, B_TEST.h, "Test", false, false);  // no game built (BuildConfig.h)
#endif
    button(B_EXIT.x, B_EXIT.y, B_EXIT.w, B_EXIT.h, T("Back", "Zurück"));
    p.setFont(pb::FONT_VERDANA_BOLD);
    p.text(PX, 30, shorten_text(g_map.name, 216), kText);
    p.setFont(pb::FONT_SMALL);
    p.text(PX, 44, shorten_text(file_part(g_map.filename) + (g_dirty ? T("  (changed)", "  (geändert)") : ""), 216),
           g_dirty ? rgb(255, 120, 80) : kGrey);
    for (int t = 0; t < TOOL_COUNT; ++t)
    {
        Btn b = tool_btn(t);
        button(b.x, b.y, b.w, b.h, str(t + 1) + " " + tool_name(t), g_tool == t);
    }
    button(B_UNDO.x, B_UNDO.y, B_UNDO.w, B_UNDO.h, T("Undo", "Rückg."), false, !g_undo.empty());
    button(B_REDO.x, B_REDO.y, B_REDO.w, B_REDO.h, T("Redo", "Wiederh."), false, !g_redo.empty());
    button(B_GRID.x, B_GRID.y, B_GRID.w, B_GRID.h, T("Grid", "Raster"), g_grid);
    button(B_MAP.x, B_MAP.y, B_MAP.w, B_MAP.h, T("Map", "Karte"));
    button(B_EVENTS.x, B_EVENTS.y, B_EVENTS.w, B_EVENTS.h, T("Events", "Ereign."));
    button(B_SELECT.x, B_SELECT.y, B_SELECT.w, B_SELECT.h, T("Select", "Auswahl"), g_select);
    button(B_OVERVIEW.x, B_OVERVIEW.y, B_OVERVIEW.w, B_OVERVIEW.h, T("Overview", "Überbl."), g_overview);
    button(B_GEN.x, B_GEN.y, B_GEN.w, B_GEN.h, "Dungeon");
    if (g_select)
    {
        const std::string labels[4] = {T("Copy", "Kopie"), T("Cut", "Ausschn."), T("Paste", "Einfüg."),
                                       T("Clear", "Leeren")};
        for (int i = 0; i < 4; ++i)
        {
            Btn b = mode_btn(i);
            button(b.x, b.y, b.w, b.h, labels[i], false, i == 2 ? g_clip.w > 0 : g_has_sel);
        }
        p.setFont(pb::FONT_DEFAULT);
        wrap_text(PX, PAL_Y + 4,
                  T("Drag over the map to select an area. Copy (C), cut (X), paste (V: at the field under the mouse, "
                    "green frame) or clear it (Del). Everything on the fields comes along: tiles, portals, messages, "
                    "events, monsters, items, dungeons, transformations. A or the button again: selection off.",
                    "Mit der Maus über die Karte ziehen: Bereich auswählen. Kopieren (C), ausschneiden (X), einfügen "
                    "(V: am Feld unter der Maus, grüner Rahmen) oder leeren (Entf). Alles auf den Feldern kommt mit: "
                    "Kacheln, Portale, Nachrichten, Ereignisse, Monster, Items, Dungeons, Verwandlungen. A oder der "
                    "Knopf nochmal: Auswahl aus."),
                  214, 16, rgb(200, 200, 200));
    }
    else if (g_tool == TOOL_TILE)
        for (int i = 0; i < MODE_COUNT; ++i)
        {
            Btn b = mode_btn(i);
            button(b.x, b.y, b.w, b.h, mode_name(i), g_mode == i);
        }

    int kind = palette_kind();
    if (kind >= 0)
    {
        std::vector<int> ids = palette_ids(kind);
        for (int r = 0; r < PAL_ROWS; ++r)
            for (int c = 0; c < PAL_COLS; ++c)
            {
                int i = (g_scroll[kind] + r) * PAL_COLS + c;
                if (i >= (int)ids.size())
                    break;
                float x = (float)(PX + c * PAL_CELL), y = (float)(PAL_Y + r * PAL_CELL);
                draw_palette_icon(kind, ids[i], x, y);
                if (ids[i] == g_sel[kind])
                {
                    frame_rect(x - 1, y - 1, 34, 34, kYellow);
                    frame_rect(x, y, 32, 32, kYellow);
                }
                if (i == pal_hover)
                    frame_rect(x, y, 32, 32, 0xffffff);
            }
        button(B_UP.x, B_UP.y, B_UP.w, B_UP.h, T("Up", "Hoch"), false, g_scroll[kind] > 0);
        button(B_DOWN.x, B_DOWN.y, B_DOWN.w, B_DOWN.h, T("Down", "Runter"), false,
               (g_scroll[kind] + PAL_ROWS) * PAL_COLS < (int)ids.size());
        p.setFont(pb::FONT_SMALL);
        int show = pal_hover >= 0 ? ids[pal_hover] : g_sel[kind];
        if (show >= 0)
            p.text(PX, 440, shorten_text(palette_name(kind, show), 216), 0xffffff);
        if (kind == 1 && show > 0 && show < (int)monster_type_db.size())
        {
            const auto& m = monster_type_db[show];
            p.text(PX, 454,
                   shorten_text("L" + str(m.level) + "  HP " + str(m.hitpoints) + "  A" + str(m.attack) + " D" +
                                    str(m.defense) + (creature_kind(show) >= 0 ? "  DrawNode" : ""),
                                216),
                   kGrey);
        }
        else if (kind == 2 && show > 0 && show < (int)item_db.size())
            p.text(PX, 454, shorten_text(item_db[show].class_, 216), kGrey);
    }
    else if (!g_select)
    {
        std::string help;
        switch (g_tool)
        {
        case TOOL_DUNGEON:
            help = T("Click a field to add a dungeon entrance there (or edit the one that is there). All dungeon "
                     "values can be set in the field screen.",
                     "Feld anklicken: Dungeon-Eingang anlegen (oder vorhandenen bearbeiten). Alle Dungeon-Werte "
                     "stellst Du im Feld-Fenster ein.");
            break;
        case TOOL_FIELD:
            help = T("Click a field to edit everything on it: tile, hidden, portal, message, event, monster, items, "
                     "dungeon, transformations. All events of the map: button 'Events' (E).",
                     "Feld anklicken und alles darauf bearbeiten: Kachel, versteckt, Portal, Nachricht, Ereignis, "
                     "Monster, Items, Dungeon, Verwandlungen. Alle Ereignisse der Karte: Knopf 'Ereign.' (E).");
            break;
        case TOOL_ERASE:
            help = T("Each click removes one thing from the field: monster, then items, dungeon, transformations, "
                     "portal/message/event, then the tile.",
                     "Jeder Klick entfernt eine Sache vom Feld: zuerst Monster, dann Items, Dungeon, Verwandlungen, "
                     "Portal/Nachricht/Ereignis, zuletzt die Kachel.");
            break;
        case TOOL_PAN:
            help = T("Drag the map to move the view. Arrow keys and the mouse wheel scroll too.",
                     "Karte ziehen, um die Ansicht zu verschieben. Pfeiltasten und Mausrad scrollen auch.");
            break;
        case TOOL_WEB:
            help = T("Click on one of the 9 points of a field (centre, corner, edge, yellow dot): the middle of "
                     "the web sits there. Click a web to edit it. Random webs are placed by the game.",
                     "Auf einen der 9 Punkte einer Kachel klicken (Mitte, Ecke, Kante, gelber Punkt): dort sitzt "
                     "die Mitte des Netzes. Netz anklicken: bearbeiten. Zufallsnetze platziert das Spiel.");
            break;
        }
        p.setFont(pb::FONT_DEFAULT);
        wrap_text(PX, PAL_Y + 4, help, 214, 16, rgb(200, 200, 200));
        if (g_tool == TOOL_WEB)
        {
            int nrand = 0;
            for (auto& w : map_web)
                nrand += w.random;
            button(B_WEBS.x, B_WEBS.y, B_WEBS.w, B_WEBS.h, T("Webs / random webs... (W)", "Netze / Zufallsnetze... (W)"));
            p.setFont(pb::FONT_SMALL);
            p.text(PX, B_WEBS.y + 28,
                   shorten_text(T("New web: ", "Neues Netz: ") + str(g_web_w) + " x " + str(g_web_h) + ", " +
                                    anchor_text(g_web_ax, g_web_ay) + ", " + web_style_text(g_web_style) + ", " +
                                    web_thickness_text(g_web_thick),
                                216),
                   0xffffff);
            p.text(PX, B_WEBS.y + 42,
                   shorten_text(T("Webs: ", "Netze: ") + str((int)map_web.size()) + T(", random: ", ", zufällig: ") +
                                    str(nrand),
                                216),
                   kGrey);
        }
    }
}

// ---------------------------------------------------------------- ring menu around a field
// Everything that can be done on one field, in a ring around it. Opens with a long press on a field
// (mouse / touch held still for ~0.45 s) or key R (field under the mouse, else the selected one).
void field_ring_menu(int x, int y)
{
    if (!in_map_(x, y))
        return;
    auto& p = P();
    enum
    {
        R_ALL,
        R_TILE,
        R_MONSTER,
        R_ITEM,
        R_DUNGEON,
        R_PORTAL,
        R_MESSAGE,
        R_EVENT,
        R_TRANSFORM,
        R_PIPETTE,
        R_CLEAR,
        R_TEST
    };
    struct Entry
    {
        std::string label;
        int id;
    };
    std::vector<Entry> e = {{T("All...", "Alles..."), R_ALL},       {T("Tile", "Kachel"), R_TILE},
                            {T("Monster", "Monster"), R_MONSTER},   {T("Item", "Item"), R_ITEM},
                            {T("Dungeon", "Dungeon"), R_DUNGEON},   {T("Portal", "Portal"), R_PORTAL},
                            {T("Message", "Nachricht"), R_MESSAGE}, {T("Event", "Ereignis"), R_EVENT},
                            {T("Transform", "Verwandl."), R_TRANSFORM}, {T("Pipette", "Pipette"), R_PIPETTE},
                            {T("Clear", "Leeren"), R_CLEAR}};
#ifdef BUILD_GAME
    e.push_back({T("Test here", "Test hier"), R_TEST});
#endif
    const int n = (int)e.size(), bw = 62, bh = 20;
    const float rx = 135.f, ry = 100.f;
    const float fx = (x - g_vx) * 32.f + 16, fy = (y - g_vy) * 32.f + 16;
    const float cx = std::max(166.f, std::min(250.f, fx)), cy = std::max(110.f, std::min(306.f, fy));
    std::vector<float> ex(n), ey(n);
    for (int i = 0; i < n; ++i)
    {
        float a = 6.2831853f * i / n;
        ex[i]   = cx + rx * std::sin(a) - bw / 2.f;
        ey[i]   = cy - ry * std::cos(a) - bh / 2.f;
    }
    int sel = -1, chosen = -1, last_mx = p.mouseX(), last_my = p.mouseY();
    bool key_lock = true, done = false;
    p.takeClick();
    while (!done)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY(), hover = -1;
        for (int i = 0; i < n; ++i)
            if (hit(mx, my, (int)ex[i] - 3, (int)ey[i] - 3, bw + 6, bh + 6))
                hover = i;
        if (hover >= 0 && (mx != last_mx || my != last_my))
            sel = hover;
        last_mx = mx, last_my = my;
        if (p.takeClick())
        {
            if (hover >= 0)
                chosen = hover;
            done = true;  // a click outside the ring closes it
        }
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_ESCAPE) || p.keyPushed(pb::letterKey('R')))
                done = true;
            else if (p.keyPushed(pb::K_RIGHT) || p.keyPushed(pb::K_DOWN))
                sel = (sel + 1) % n, key_lock = true;
            else if (p.keyPushed(pb::K_LEFT) || p.keyPushed(pb::K_UP))
                sel = (sel + n - 1) % n, key_lock = true;
            else if ((p.keyPushed(pb::K_RETURN) || p.keyPushed(pb::K_SPACE)) && sel >= 0)
                chosen = sel, done = true;
        }
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;

        draw_editor(-999, -999, -1);
        p.box(0, 0, 416, 416, rgb(0, 0, 0), 110);
        draw_tile(field(x, y).tile_type, fx - 16, fy - 16);
        if (monster_struct* m = monster_at(x, y))
            draw_monster_icon(m->type, fx - 16, fy - 16);
        frame_rect(fx - 17, fy - 17, 34, 34, kYellow);
        p.line(cx, cy, fx, fy, kYellow);
        p.setFont(pb::FONT_SMALL);
        std::string c = str(x) + ", " + str(y);
        p.text(cx - p.textWidth(c) / 2, cy - 6, c, 0xffffff, rgb(0, 0, 0));
        for (int i = 0; i < n; ++i)
            button((int)ex[i], (int)ey[i], bw, bh, e[i].label, i == sel);
        p.flip();
    }
    p.takeClick();
    if (chosen < 0)
        return;

    mapfield_struct& f = field(x, y);
    g_cx = x, g_cy = y;
    switch (e[chosen].id)
    {
    case R_ALL:
        field_screen(x, y);
        break;
    case R_TILE:
    {
        int t = picker(0, f.tile_type);
        if (t >= 0)
        {
            push_undo();
            set_map_tile_type(g_map, x, y, t);
            g_sel[0] = t, g_dirty = true;
        }
        break;
    }
    case R_MONSTER:
    {
        monster_struct* m = monster_at(x, y);
        int t             = picker(1, m ? m->type : g_sel[1]);
        if (t > 0)
        {
            push_undo();
            if ((m = monster_at(x, y)) != nullptr)
                m->type = t, m->hitpoints = monster_type_db[t].hitpoints;
            else
            {
                monster_struct nm;
                nm.type = t, nm.xpos = x, nm.ypos = y, nm.hitpoints = monster_type_db[t].hitpoints;
                add_monster(g_map, nm);
            }
            g_sel[1] = t, g_dirty = true;
        }
        break;
    }
    case R_ITEM:
    {
        int t = picker(2, g_sel[2]);
        if (t > 0)
        {
            push_undo();
            item_on_map_struct it;
            it.xpos = x, it.ypos = y, it.type = t;
            item_on_map.push_back(it);
            g_sel[2] = t, g_dirty = true;
        }
        break;
    }
    case R_DUNGEON:
        push_undo();
        if (!dungeon_at(x, y))
            dungeon_on_map.push_back(new_dungeon(x, y)), g_dirty = true;
        field_screen(x, y);
        break;
    case R_PORTAL:
    {
        std::string file = f.portal_mapfile.empty() ? std::string("map_start.xml") : f.portal_mapfile;
        if (!text_input(T("Portal: target map (empty = no portal)", "Portal: Zielkarte (leer = kein Portal)"), file))
            break;
        file = pb::trim(file);
        push_undo();
        g_dirty = true;
        if (file.empty())
        {
            f.portal_mapfile.clear();
            f.portal_x = f.portal_y = 0;
            status(T("Portal removed", "Portal entfernt"));
            break;
        }
        ensure_xml_ext(file);
        std::string sx = str(f.portal_x), sy = str(f.portal_y);
        text_input(T("Portal: target x", "Portal: Ziel x"), sx);
        text_input(T("Portal: target y", "Portal: Ziel y"), sy);
        f.portal_mapfile = file;
        f.portal_x       = (int)val(sx);
        f.portal_y       = (int)val(sy);
        status(T("Portal to ", "Portal nach ") + file + " " + str(f.portal_x) + ", " + str(f.portal_y));
        break;
    }
    case R_MESSAGE:
    {
        std::string l1 = f.message_line1, l2 = f.message_line2;
        if (!text_input(T("Message line 1 (both empty = no message)", "Nachricht Zeile 1 (beide leer = keine)"), l1))
            break;
        text_input(T("Message line 2", "Nachricht Zeile 2"), l2);
        push_undo();
        f.message_line1 = pb::trim(l1), f.message_line2 = pb::trim(l2), g_dirty = true;
        break;
    }
    case R_EVENT:
    {
        std::string ev = f.event.empty() ? "event_" + str(rnd(9999)) : f.event;
        if (!text_input(T("Event name (empty = delete)", "Ereignis-Name (leer = löschen)"), ev))
            break;
        push_undo();
        f.event = pb::trim(ev);
        if (f.event.empty())
            f.event_xp = 0;
        else
            add_map_event(f.event, 0, f.event_xp);
        g_dirty = true;
        break;
    }
    case R_TRANSFORM:
    {
        push_undo();
        map_transformation_struct t;
        t.x = x, t.y = y;
        t.new_field.tile_type = f.tile_type;
        map_transformation.push_back(t);
        g_dirty = true;
        field_screen(x, y);
        break;
    }
    case R_PIPETTE:
        pipette(x, y);
        break;
    case R_CLEAR:
        push_undo();
        clear_area(x, y, x, y);
        status(T("Field cleared", "Feld geleert"));
        break;
    case R_TEST:
        g_test_requested = true;
        break;
    }
}

void clamp_view()
{
    g_vx = std::max(-3, std::min(MAP_DIMENSION_X - VIEW + 3, g_vx));
    g_vy = std::max(-3, std::min(MAP_DIMENSION_Y - VIEW + 3, g_vy));
}

// nearest free field (not solid, no monster) for the test start
void free_start(int& x, int& y)
{
    for (int r = 0; r < 50; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx)
            {
                if (std::abs(dx) != r && std::abs(dy) != r)
                    continue;
                int nx = x + dx, ny = y + dy;
                if (!in_map_(nx, ny) || monster_at(nx, ny))
                    continue;
                int t = field(nx, ny).tile_type;
                if (g_map.tileset.tile_type_db[t].solid)
                    continue;
                x = nx, y = ny;
                return;
            }
}

// asks to save unsaved changes; false = cancelled
bool maybe_save()
{
    if (!g_dirty)
        return true;
    int a = ask(T("Save the changes?", "Änderungen speichern?"), true);
    if (a == 2)
        return false;
    if (a == 0)
        return save_editor_map();
    return true;
}

// the caller (main menu / game loop) reacts to key releases: let go of all keys first, then forget them
void wait_keys_released()
{
    auto& p = P();
    for (int i = 0; i < 300 && p.keyPushed(pb::K_ALL); ++i)
    {
        draw_editor(-999, -999, -1);
        p.flip();
        p.delayMs(10);
    }
    p.examineKeyboard();
    p.examineKeyboard();
    p.takeClick();
}

bool prepare_test()
{
#ifndef BUILD_GAME
    status(T("Test games need the game (BUILD_GAME in BuildConfig.h)",
             "Test-Spiele brauchen das Spiel (BUILD_GAME in BuildConfig.h)"));
    return false;
#endif
    int x = g_cx, y = g_cy;
    free_start(x, y);
    save_work_copy();
    editor_test_map = file_part(g_map.filename).empty() ? std::string("map_new.xml") : file_part(g_map.filename);
    editor_test_x   = x;
    editor_test_y   = y;
    set_save_dir("savegame_test");
    delete_savegame();
    save_map(g_map, save_path(editor_test_map));  // the test game plays the current state, saved or not
    return true;
}
#endif  // BUILD_MAPEDITOR
}  // namespace

// ================================================================ public
bool editor_text_input(const std::string& title, std::string& value)
{
    return text_input(title, value);
}
int editor_ask(const std::string& question, bool with_cancel)
{
    return ask(question, with_cancel);
}
int editor_choose(const std::string& title, const std::vector<std::string>& entries)
{
    const bool dirty = g_dirty;  // a choice is no change of the map
    const int r      = choose(title, entries);
    g_dirty          = dirty;
    return r;
}
void editor_button(int x, int y, int w, int h, const std::string& label, bool active, bool enabled)
{
    button(x, y, w, h, label, active, enabled);
}

#ifdef BUILD_MAPEDITOR
void editor_apply_overrides()
{
    namespace fs = std::filesystem;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(override_dir(), ec))
    {
        if (!e.is_regular_file() || e.path().extension() != ".xml")
            continue;
        if (auto data = pb::readFile(e.path().string()); data && !data->empty())
            P().setResource("maps/" + e.path().filename().string(), *data);
    }
}

void start_editor_test_game()
{
    init_character(current_character);
    character_gets_starting_equipment();
    current_character.map_filename = editor_test_map;
    current_character.xpos         = editor_test_x;
    current_character.ypos         = editor_test_y;
    load_map(current_map, save_path(editor_test_map));
    save_character(current_character, save_path("character.xml"));
    editor_active = 0;
    message(T("Test game - ESC goes back to the level editor", "Test-Spiel - ESC geht zurück in den Level-Editor"), "",
            rgb(255, 255, 0), -1, 0, 4000);
}

bool level_editor(bool resume)
{
    auto& p       = P();
    editor_active = 1;
    pb::makeDirs(editor_dir());
    if (g_loaded)
        load_work_copy();  // the game globals were used by the game in between
    else
    {
        std::string last = "map_start.xml";
        load_preferences_editor(last);
        if (!has_resource("maps/" + last))
            last = "map_start.xml";
        load_editor_map(last);
    }
    if (resume)
        status(T("Back from the test game", "Zurück vom Test-Spiel"));
    if (g_vx == -1 && g_vy == -1)
        clamp_view();

    p.takeClick();
    p.mouseWheel();
    bool key_lock = true;
    bool stroke = false, panning = false;
    int pan_mx = 0, pan_my = 0, pan_vx = 0, pan_vy = 0;
    int last_fx = -999, last_fy = -999;
    uint32_t key_time = 0;
    // long press on a field opens the ring menu; the change the press already made is taken back then
    bool press = false, press_changed = false;
    uint32_t press_time = 0;
    int press_mx = 0, press_my = 0, press_fx = 0, press_fy = 0;
    g_drag = 0;
    for (;;)
    {
        p.examineKeyboard();
        const int mx = p.mouseX(), my = p.mouseY();
        const bool over_map = mx >= 0 && mx < 416 && my >= 0 && my < 416;
        int hx = -999, hy = -999;
        if (over_map)
            hx = g_vx + mx / 32, hy = g_vy + my / 32;

        int kind      = palette_kind();
        int pal_hover = -1;
        std::vector<int> ids;
        if (kind >= 0)
        {
            ids = palette_ids(kind);
            if (hit(mx, my, PX, PAL_Y, PAL_COLS * PAL_CELL, PAL_ROWS * PAL_CELL))
            {
                int i = (g_scroll[kind] + (my - PAL_Y) / PAL_CELL) * PAL_COLS + (mx - PX) / PAL_CELL;
                if (i >= 0 && i < (int)ids.size())
                    pal_hover = i;
            }
        }
        auto scroll_palette = [&](int d) {
            if (kind < 0)
                return;
            int rows      = ((int)ids.size() + PAL_COLS - 1) / PAL_COLS;
            g_scroll[kind] = std::max(0, std::min(std::max(0, rows - PAL_ROWS), g_scroll[kind] + d));
        };

        int wheel = p.mouseWheel();
        if (wheel != 0)
        {
            if (kind >= 0 && mx >= PX)
                scroll_palette(wheel > 0 ? -1 : 1);
            else
                g_vy += wheel > 0 ? -1 : 1, clamp_view();
        }

        // ---- actions requested this round
        enum
        {
            A_NONE,
            A_LOAD,
            A_SAVE,
            A_TEST,
            A_EXIT,
            A_UNDO,
            A_MAP,
            A_EVENTS,
            A_GEN,
            A_WEBS,
            A_REDO,
            A_COPY,
            A_CUT,
            A_PASTE,
            A_CLEAR
        };
        int action = A_NONE;

        if (p.takeClick())
        {
            if (hitb(mx, my, B_LOAD))
                action = A_LOAD;
            else if (hitb(mx, my, B_SAVE))
                action = A_SAVE;
            else if (hitb(mx, my, B_TEST))
                action = A_TEST;
            else if (hitb(mx, my, B_EXIT))
                action = A_EXIT;
            else if (hitb(mx, my, B_UNDO))
                action = A_UNDO;
            else if (hitb(mx, my, B_REDO))
                action = A_REDO;
            else if (hitb(mx, my, B_SELECT))
                g_select = !g_select, g_overview = false;
            else if (hitb(mx, my, B_OVERVIEW))
                g_overview = !g_overview;
            else if (g_select && hit(mx, my, PX, MODE_Y, 216, 22))
            {
                const int acts[4] = {A_COPY, A_CUT, A_PASTE, A_CLEAR};
                for (int i = 0; i < 4; ++i)
                    if (hitb(mx, my, mode_btn(i)))
                        action = acts[i];
            }
            else if (!g_select && g_tool == TOOL_TILE && hit(mx, my, PX, MODE_Y, 216, 22))
            {
                for (int i = 0; i < MODE_COUNT; ++i)
                    if (hitb(mx, my, mode_btn(i)))
                        g_mode = i;
            }
            else if (hitb(mx, my, B_GRID))
                g_grid = !g_grid;
            else if (hitb(mx, my, B_MAP))
                action = A_MAP;
            else if (hitb(mx, my, B_EVENTS))
                action = A_EVENTS;
            else if (hitb(mx, my, B_GEN))
                action = A_GEN;
            else if (g_tool == TOOL_WEB && hitb(mx, my, B_WEBS))
                action = A_WEBS;
            else if (kind >= 0 && hitb(mx, my, B_UP))
                scroll_palette(-(PAL_ROWS - 1));
            else if (kind >= 0 && hitb(mx, my, B_DOWN))
                scroll_palette(PAL_ROWS - 1);
            else if (pal_hover >= 0)
                g_sel[kind] = ids[pal_hover];
            else if (over_map && g_overview)
            {
                int fx = (mx - 8) / 8, fy = (my - 8) / 8;
                if (in_map_(fx, fy))
                {
                    g_vx = fx - VIEW / 2, g_vy = fy - VIEW / 2;
                    g_cx = fx, g_cy = fy;
                    clamp_view();
                }
                g_overview = false;
            }
            else if (over_map && g_select)
            {
                if (in_map_(hx, hy))
                {
                    g_cx = hx, g_cy = hy;
                    g_drag = 2;
                    g_dx0 = g_dx1 = hx, g_dy0 = g_dy1 = hy;
                    press = true, press_changed = false, press_time = p.elapsedMs();
                    press_mx = mx, press_my = my, press_fx = hx, press_fy = hy;
                }
            }
            else if (over_map && g_tool == TOOL_TILE && g_mode != MODE_PEN)
            {
                if (in_map_(hx, hy))
                {
                    g_cx = hx, g_cy = hy;
                    press = true, press_changed = false, press_time = p.elapsedMs();
                    press_mx = mx, press_my = my, press_fx = hx, press_fy = hy;
                    if (g_mode == MODE_FILL)
                    {
                        push_undo();
                        press_changed = true;
                        int n = flood_fill(hx, hy, g_sel[0]);
                        status(T("Filled ", "Gefüllt: ") + str(n) + T(" fields", " Felder"));
                    }
                    else
                    {
                        g_drag = 1;
                        g_dx0 = g_dx1 = hx, g_dy0 = g_dy1 = hy;
                    }
                }
            }
            else if (over_map)
            {
                if (g_tool == TOOL_PAN)
                {
                    panning = true;
                    pan_mx = mx, pan_my = my, pan_vx = g_vx, pan_vy = g_vy;
                }
                else if (in_map_(hx, hy))
                {
                    g_cx = hx, g_cy = hy;
                    if (g_tool == TOOL_FIELD)
                        field_screen(hx, hy), key_lock = true;
                    else if (g_tool == TOOL_WEB)
                        web_click(hx, hy, mx, my), key_lock = true;
                    else if (g_tool == TOOL_DUNGEON)
                    {
                        push_undo();
                        if (!dungeon_at(hx, hy))
                        {
                            dungeon_on_map.push_back(new_dungeon(hx, hy));
                            g_dirty = true;
                        }
                        field_screen(hx, hy);
                        key_lock = true;  // the key that closed the field screen may still be down
                    }
                    else
                    {
                        push_undo();
                        apply_tool(hx, hy, true);
                        stroke  = true;
                        last_fx = hx, last_fy = hy;
                        press = true, press_changed = true, press_time = p.elapsedMs();
                        press_mx = mx, press_my = my, press_fx = hx, press_fy = hy;
                    }
                }
            }
            else
                for (int t = 0; t < TOOL_COUNT; ++t)
                    if (hitb(mx, my, tool_btn(t)))
                        g_tool = t;
        }
        if (stroke)
        {
            if (!p.mouseLeft())
                stroke = false;
            else if (g_tool == TOOL_TILE && in_map_(hx, hy) && (hx != last_fx || hy != last_fy))
            {
                apply_tool(hx, hy, false);
                last_fx = hx, last_fy = hy;
            }
        }
        // rectangle / line / selection drag
        if (g_drag)
        {
            if (in_map_(hx, hy))
                g_dx1 = hx, g_dy1 = hy;
            if (!p.mouseLeft())
            {
                if (g_drag == 1 && g_sel[0] >= 0)
                {
                    push_undo();
                    paint_tiles(shape_fields(g_mode, g_dx0, g_dy0, g_dx1, g_dy1), g_sel[0]);
                }
                else if (g_drag == 2)
                {
                    set_selection(g_dx0, g_dy0, g_dx1, g_dy1);
                    status(T("Selected ", "Ausgewählt: ") + str(g_sx1 - g_sx0 + 1) + " x " + str(g_sy1 - g_sy0 + 1));
                }
                g_drag = 0;
            }
        }
        // long press: ring menu
        if (press)
        {
            if (!p.mouseLeft() || std::abs(mx - press_mx) > 8 || std::abs(my - press_my) > 8)
                press = false;
            else if (p.elapsedMs() - press_time > 450)
            {
                press = false;
                if (press_changed)
                    drop_last_change();
                stroke = false;
                g_drag = 0;
                field_ring_menu(press_fx, press_fy);
                key_lock = true, key_time = p.elapsedMs();
            }
        }
        if (panning)
        {
            if (!p.mouseLeft())
                panning = false;
            else
            {
                g_vx = pan_vx - (mx - pan_mx) / 32;
                g_vy = pan_vy - (my - pan_my) / 32;
                clamp_view();
            }
        }

        // ---- keyboard
        const uint32_t now = p.elapsedMs();
        auto repeat_ok     = [&]() { return !key_lock || now - key_time > 110; };
        if (repeat_ok())
        {
            int dx = 0, dy = 0;
            if (p.keyPushed(pb::K_LEFT))
                dx = -1;
            else if (p.keyPushed(pb::K_RIGHT))
                dx = 1;
            if (p.keyPushed(pb::K_UP))
                dy = -1;
            else if (p.keyPushed(pb::K_DOWN))
                dy = 1;
            if (dx || dy)
            {
                g_vx += dx, g_vy += dy;
                clamp_view();
                key_lock = true, key_time = now + (key_lock ? 0 : 200);
            }
        }
        if (!key_lock)
        {
            for (int t = 0; t < TOOL_COUNT; ++t)
                if (p.keyPushed(pb::K_0 + 1 + t))
                    g_tool = t, key_lock = true, key_time = now;
            if (p.keyPushed(pb::K_TAB))
                g_tool = (g_tool + 1) % TOOL_COUNT, key_lock = true, key_time = now;
            if (p.keyPushed(pb::K_DELETE))
            {
                if (g_select && g_has_sel)
                    action = A_CLEAR;
                else
                    g_tool = TOOL_ERASE;
                key_lock = true, key_time = now;
            }
            const int fx = in_map_(hx, hy) ? hx : g_cx, fy = in_map_(hx, hy) ? hy : g_cy;
            if (p.keyPushed(pb::letterKey('Y')))
                action = A_REDO, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('B')))
                g_tool = TOOL_TILE, g_select = false, g_mode = (g_mode + 1) % MODE_COUNT, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('P')))
                pipette(fx, fy), key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('A')))
                g_select = !g_select, g_overview = false, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('O')))
                g_overview = !g_overview, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('R')))
                field_ring_menu(fx, fy), key_lock = true, key_time = p.elapsedMs();
            if (p.keyPushed(pb::letterKey('C')))
                action = A_COPY, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('X')))
                action = A_CUT, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('V')))
            {
                g_cx = fx, g_cy = fy;
                action = A_PASTE, key_lock = true, key_time = now;
            }
            if (p.keyPushed(pb::K_PAGE_UP))
                scroll_palette(-(PAL_ROWS - 1)), key_lock = true, key_time = now;
            if (p.keyPushed(pb::K_PAGE_DOWN))
                scroll_palette(PAL_ROWS - 1), key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('S')))
                action = A_SAVE, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('T')))
                action = A_TEST, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('Z')))
                action = A_UNDO, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('L')))
                action = A_LOAD, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('M')))
                action = A_MAP, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('E')))
                action = A_EVENTS, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('D')))
                action = A_GEN, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('G')))
                g_grid = !g_grid, key_lock = true, key_time = now;
            if (p.keyPushed(pb::letterKey('W')))
                action = A_WEBS, key_lock = true, key_time = now;
            if (p.keyPushed(pb::K_RETURN) && in_map_(g_cx, g_cy))
                field_screen(g_cx, g_cy), key_lock = true, key_time = now;
            if (p.keyPushed(pb::K_ESCAPE))
            {
                if (g_overview)
                    g_overview = false;
                else if (g_select)
                    g_select = false, g_has_sel = false;
                else
                    action = A_EXIT;
                key_lock = true, key_time = now;
            }
        }
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;

        if (action != A_NONE)
            key_lock = true, key_time = now;  // sub screens: the key that closed them may still be down
        switch (action)
        {
        case A_LOAD:
            if (maybe_save())
            {
                std::vector<std::string> files = map_files();
                std::vector<std::string> entries = {T("+ New map", "+ Neue Karte")};
                for (auto& f : files)
                    entries.push_back(f);
                int c = choose(T("Load map", "Karte laden"), entries);
                if (c == 0)
                {
                    if (new_editor_map())
                        map_screen();
                }
                else if (c > 0)
                    load_editor_map(files[c - 1]);
            }
            break;
        case A_SAVE:
            save_editor_map();
            break;
        case A_UNDO:
            pop_undo();
            break;
        case A_REDO:
            pop_redo();
            break;
        case A_COPY:
            copy_selection();
            break;
        case A_CUT:
            if (g_has_sel)
            {
                copy_selection();
                push_undo();
                clear_area(g_sx0, g_sy0, g_sx1, g_sy1);
            }
            break;
        case A_PASTE:
            paste_clip(g_cx, g_cy);
            break;
        case A_CLEAR:
            if (g_has_sel)
            {
                push_undo();
                clear_area(g_sx0, g_sy0, g_sx1, g_sy1);
                status(T("Area cleared", "Bereich geleert"));
            }
            break;
        case A_MAP:
            map_screen();
            break;
        case A_EVENTS:
            events_screen();
            break;
        case A_WEBS:
            webs_screen();
            break;
        case A_GEN:
            if (maybe_save())
                generate_dungeon_screen();
            break;
        case A_TEST:
            if (prepare_test())
            {
                wait_keys_released();
                return true;
            }
            break;
        case A_EXIT:
            if (maybe_save())
            {
                save_work_copy();
                wait_keys_released();
                restore_game_state();
                return false;
            }
            break;
        default:
            break;
        }
        if (g_test_requested)
        {
            g_test_requested = false;
            if (prepare_test())
            {
                wait_keys_released();
                return true;
            }
        }

        draw_editor(hx, hy, pal_hover);
        p.flip();
    }
}

#endif  // BUILD_MAPEDITOR
#endif  // BUILD_EDITOR_DIALOGS

}  // namespace ll
