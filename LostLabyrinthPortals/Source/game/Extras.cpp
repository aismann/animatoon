// Lost Labyrinth: Portals - additions to the game: message log (L), automap (M), auto-walk path,
// visible monsters (stops auto-walk / held E), equipped items on the character screen.
#include <algorithm>
#include <deque>
#include <queue>

#include "game/Game.h"

namespace ll
{
using pb::str;

int damage_taken_counter = 0;

// ================================================================ message log
namespace
{
constexpr size_t kLogMax = 200;
std::deque<log_entry_struct> g_log;
}  // namespace

void log_message(const std::string& line1, const std::string& line2, uint32_t color)
{
    if (line1.empty() && line2.empty())
        return;
    // the same message again right away (e.g. "An item lies here" on every redraw) is kept once
    if (!g_log.empty() && g_log.back().line1 == line1 && g_log.back().line2 == line2)
        return;
    g_log.push_back({line1, line2, color == 0 ? 0xffffffu : color});
    while (g_log.size() > kLogMax)
        g_log.pop_front();
}

void clear_message_log()
{
    g_log.clear();
}

// newest message at the bottom; Up/Down, Page Up/Down or the mouse wheel scroll, Return/Esc/L or the exit button leave
void message_log_screen()
{
    auto& p             = P();
    const int line_h    = 16;
    const int top       = 48, bottom = 432;
    const int visible   = (bottom - top) / line_h;
    int scroll          = 0;  // lines scrolled up from the newest
    bool leave          = false;
    bool key_lock       = p.keyPushed(pb::K_ALL);
    p.takeClick();
    p.mouseWheel();
    while (!leave)
    {
        p.examineKeyboard();
        // every entry gives one or two lines
        std::vector<std::pair<std::string, uint32_t>> lines;
        for (const auto& e : g_log)
        {
            if (!e.line1.empty())
                lines.emplace_back(e.line1, e.color);
            if (!e.line2.empty())
                lines.emplace_back("   " + e.line2, e.color);
        }
        const int max_scroll = std::max(0, (int)lines.size() - visible);
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_UP))
                ++scroll, key_lock = true;
            else if (p.keyPushed(pb::K_DOWN))
                --scroll, key_lock = true;
            else if (p.keyPushed(pb::K_PAGE_UP))
                scroll += visible - 1, key_lock = true;
            else if (p.keyPushed(pb::K_PAGE_DOWN))
                scroll -= visible - 1, key_lock = true;
            else if (p.keyPushed(pb::K_RETURN) || p.keyPushed(pb::K_ESCAPE) || p.keyPushed(pb::letterKey('L')))
                leave = true;
        }
        if (p.keyReleased(pb::K_ALL))
            key_lock = false;
        if (const int w = p.mouseWheel(); w != 0)
            scroll += w > 0 ? 3 : -3;
        if (p.takeClick() && exit_button_hit(p.mouseX(), p.mouseY()))
            leave = true;
        scroll = std::clamp(scroll, 0, max_scroll);

        draw_standard_frame(tr("Message log", "Nachrichten-Log"),
                            tr("Up/Down: scroll   Return: back", "Hoch/Runter: blättern   Return: zurück"));
        p.setFont(pb::FONT_SMALL);
        if (lines.empty())
            p.text(40, (float)top, tr("No messages yet.", "Noch keine Nachrichten."), rgb(160, 160, 160));
        const int first = std::max(0, (int)lines.size() - visible - scroll);
        for (int i = 0; i < visible && first + i < (int)lines.size(); ++i)
        {
            const auto& [text, color] = lines[(size_t)(first + i)];
            p.text(40, (float)(top + i * line_h), shorten_text(text, 560), color);
        }
        if (max_scroll > 0)  // scroll bar
        {
            const float bar_h = (float)(bottom - top);
            const float knob  = std::max(12.f, bar_h * visible / (float)lines.size());
            const float pos   = (bar_h - knob) * (1.f - (float)scroll / (float)max_scroll);
            p.box(612, (float)top, 6, bar_h, rgb(60, 30, 0));
            p.box(612, top + pos, 6, knob, rgb(255, 100, 0));
        }
        p.setFont(pb::FONT_DEFAULT);
        draw_exit_button();
        p.flip();
    }
    while (p.keyPushed(pb::K_ALL))
    {
        p.examineKeyboard();
        p.delayMs(10);
    }
    p.examineKeyboard();
}

// ================================================================ what the character sees
namespace
{
// fields around the character that are lit: light radius r covers a circle of r + 1/2 fields; 7 and more = all
bool field_lit(int dx, int dy)
{
    if (std::abs(dx) > 6 || std::abs(dy) > 6)
        return false;
    const int light = current_light_radius();
    if (light >= 7)
        return true;
    const float r = light + 1.5f;  // light1.png (radius 0) lights the character's field and its neighbours
    return dx * dx + dy * dy <= r * r;
}
}  // namespace

void update_automap_seen()
{
    for (int dy = -6; dy <= 6; ++dy)
        for (int dx = -6; dx <= 6; ++dx)
            if (field_lit(dx, dy))
                set_map_seen(current_map, current_character.xpos + dx, current_character.ypos + dy);
}

int visible_monster_count()
{
    int n = 0;
    for (const auto& mo : monster)
        if (field_lit(mo.xpos - current_character.xpos, mo.ypos - current_character.ypos))
            ++n;
    return n;
}

// ================================================================ automap
// every seen field as a small tile (8 px for the 50 x 50 map), the character as a blinking yellow frame
void automap_screen()
{
    auto& p        = P();
    update_automap_seen();
    const int cell = 8;
    const float ox = 320.f - MAP_DIMENSION_X * cell / 2.f, oy = 40.f;
    bool leave = false, key_lock = p.keyPushed(pb::K_ALL);
    p.takeClick();
    while (!leave)
    {
        p.examineKeyboard();
        if (!key_lock && (p.keyPushed(pb::K_RETURN) || p.keyPushed(pb::K_ESCAPE) || p.keyPushed(pb::letterKey('M'))))
            leave = true;
        if (p.keyReleased(pb::K_ALL))
            key_lock = false;
        if (p.takeClick())
            leave = true;  // any click / tap closes the map

        draw_standard_frame(current_map.name.empty() ? tr("Map", "Karte") : current_map.name,
                            tr("M / Return: back", "M / Return: zurück"));
        p.box(ox - 2, oy - 2, MAP_DIMENSION_X * cell + 4.f, MAP_DIMENSION_Y * cell + 4.f, rgb(255, 100, 0));
        p.box(ox, oy, (float)(MAP_DIMENSION_X * cell), (float)(MAP_DIMENSION_Y * cell), rgb(0, 0, 1));
        const int cols = std::max(1, current_map.tileset.columns);
        for (int y = 0; y < MAP_DIMENSION_Y; ++y)
            for (int x = 0; x < MAP_DIMENSION_X; ++x)
            {
                if (!read_map_seen(current_map, x, y))
                    continue;
                int tile = read_map_tile_type(current_map, x, y);
                if (read_map_hidden(current_map, x, y) == 1)
                    tile = current_map.background_tile;
                const float px = ox + x * cell, py = oy + y * cell;
                if (current_map.tileset.tile_type_db[tile].transparent == 1)
                {
                    const int bt = current_map.background_tile;
                    p.blit(current_map.tileset.sheet, (bt % cols) * 32, (bt / cols) * 32, 32, 32, px, py, 255, true,
                           (float)cell, (float)cell);
                }
                p.blit(current_map.tileset.sheet, (tile % cols) * 32, (tile / cols) * 32, 32, 32, px, py, 255,
                       current_map.tileset.tile_type_db[tile].transparent != 1, (float)cell, (float)cell);
            }
        // character: yellow frame, blinking
        if ((p.elapsedMs() / 400) % 2 == 0)
        {
            const float cx = ox + current_character.xpos * cell, cy = oy + current_character.ypos * cell;
            const uint32_t yel = rgb(255, 255, 0);
            p.box(cx - 2, cy - 2, cell + 4.f, 2, yel);
            p.box(cx - 2, cy + cell, cell + 4.f, 2, yel);
            p.box(cx - 2, cy, 2, (float)cell, yel);
            p.box(cx + cell, cy, 2, (float)cell, yel);
        }
        draw_exit_button();
        p.flip();
    }
    while (p.keyPushed(pb::K_ALL))
    {
        p.examineKeyboard();
        p.delayMs(10);
    }
    p.examineKeyboard();
}

// ================================================================ auto-walk path
// shortest way over fields the character has seen and that are free (no wall, no monster); the target
// itself may hold a monster (the last step attacks it). Returns the steps without the start field.
std::vector<std::pair<int, int>> find_walk_path(int tx, int ty)
{
    const int sx = current_character.xpos, sy = current_character.ypos;
    std::vector<std::pair<int, int>> path;
    if (tx < 0 || ty < 0 || tx >= MAP_DIMENSION_X || ty >= MAP_DIMENSION_Y || (tx == sx && ty == sy))
        return path;
    if (!read_map_seen(current_map, tx, ty) || field_is_blocked(current_map, tx, ty) != 0)
        return path;
    constexpr int N = MAP_DIMENSION_X * MAP_DIMENSION_Y;
    std::vector<int> from(N, -1);
    std::queue<int> q;
    const int start = sx + sy * MAP_DIMENSION_X, goal = tx + ty * MAP_DIMENSION_X;
    from[start] = start;
    q.push(start);
    static const int dirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    while (!q.empty() && from[goal] < 0)
    {
        const int cur = q.front();
        q.pop();
        const int cx = cur % MAP_DIMENSION_X, cy = cur / MAP_DIMENSION_X;
        for (const auto& d : dirs)
        {
            const int nx = cx + d[0], ny = cy + d[1];
            if (nx < 0 || ny < 0 || nx >= MAP_DIMENSION_X || ny >= MAP_DIMENSION_Y)
                continue;
            const int ni = nx + ny * MAP_DIMENSION_X;
            if (from[ni] >= 0 || !read_map_seen(current_map, nx, ny) || field_is_blocked(current_map, nx, ny) != 0)
                continue;
            if (ni != goal && field_contains_monster(nx, ny))
                continue;
            if (ni != goal && !read_map_portal_mapfilename(current_map, nx, ny).empty())
                continue;  // never walk through a portal on the way
            from[ni] = cur;
            q.push(ni);
        }
    }
    if (from[goal] < 0)
        return path;
    for (int i = goal; i != start; i = from[i])
        path.emplace_back(i % MAP_DIMENSION_X, i / MAP_DIMENSION_X);
    std::ranges::reverse(path);
    return path;
}

// ================================================================ equipment on the body (character screen)
// The body outline is drawn at bx, by with size bw x bh (front view: the character's right hand is on the
// left of the picture). Equipped items are shown in boxes beside it with a line to their place on the body.
void draw_equipment_on_body(float bx, float by, float bw, float bh)
{
    auto& p = P();
    struct Slot
    {
        const char* en;
        const char* de;
        float px, py;  // place on the body, as fraction of the body picture (379 x 811 Body.png)
        bool left;     // box left (true) or right of the body
        float box_y;   // top of the box (screen)
        int item = 0;  // item type shown (0 = empty)
    };
    // points measured on Body.png: hands at y 430, chest 230, waist 380, head 60
    Slot slots[] = {
        {"Weapon", "Waffe", 30 / 379.f, 430 / 811.f, true, 0, 0},
        {"Ring", "Ring", 22 / 379.f, 455 / 811.f, true, 0, 0},
        {"Belt", "Gürtel", 190 / 379.f, 380 / 811.f, true, 0, 0},
        {"Shield", "Schild", 350 / 379.f, 430 / 811.f, false, 0, 0},
        {"Ring", "Ring", 357 / 379.f, 455 / 811.f, false, 0, 0},
        {"Armor", "Rüstung", 190 / 379.f, 230 / 811.f, false, 0, 0},
        {"Light", "Licht", 330 / 379.f, 330 / 811.f, false, 0, 0},
    };
    enum
    {
        S_WEAPON,
        S_RING1,
        S_BELT,
        S_SHIELD,
        S_RING2,
        S_ARMOR,
        S_LIGHT,
        S_COUNT
    };
    // boxes 34 px high, one column on each side
    const float box = 34.f;
    slots[S_BELT].box_y   = by + 8;
    slots[S_WEAPON].box_y = by + 8 + 1 * (box + 18);
    slots[S_RING1].box_y  = by + 8 + 2 * (box + 18);
    slots[S_ARMOR].box_y  = by + 8;
    slots[S_LIGHT].box_y  = by + 8 + 1 * (box + 18);
    slots[S_SHIELD].box_y = by + 8 + 2 * (box + 18);
    slots[S_RING2].box_y  = by + 8 + 3 * (box + 18);

    bool two_handed = false;
    for (const auto& it : inventory)
    {
        if (it.equipped != 1 || it.type <= 0 || it.type >= (int)item_db.size())
            continue;
        const std::string& c = item_db[it.type].class_;
        auto put = [&](int s) {
            if (slots[s].item == 0)
            {
                slots[s].item = it.type;
                return true;
            }
            return false;
        };
        if (c == "One-handed weapon" || c == "Staff")
            put(S_WEAPON) || put(S_SHIELD);  // a second one-handed weapon goes into the other hand
        else if (c == "Two-handed weapon")
        {
            put(S_WEAPON);
            two_handed = true;
        }
        else if (c == "Shield")
            put(S_SHIELD);
        else if (c == "Ring")
            put(S_RING1) || put(S_RING2);
        else if (c == "Belt")
            put(S_BELT);
        else if (c == "Armor")
            put(S_ARMOR);
        else if (c == "Light source")
            put(S_LIGHT);
    }

    const uint32_t frame = rgb(255, 100, 0), line_c = rgb(160, 90, 30);
    p.setFont(pb::FONT_SMALL);
    for (int s = 0; s < S_COUNT; ++s)
    {
        Slot& sl          = slots[s];
        const bool filled = sl.item != 0;
        if (s == S_SHIELD && !filled && two_handed)
            continue;  // both hands hold the two-handed weapon
        const float tx = bx + sl.px * bw, ty = by + sl.py * bh;  // point on the body
        const float x  = sl.left ? bx - 46.f : bx + bw + 16.f;   // box
        const float y  = sl.box_y;
        // connector: horizontal from the box to above/below the point, then vertical to it
        const float ex = sl.left ? x + box : x;
        const float my = y + box / 2;
        p.box(std::min(ex, tx), my, std::abs(tx - ex) + 1, 1, filled ? frame : line_c);
        p.box(tx, std::min(my, ty), 1, std::abs(ty - my) + 1, filled ? frame : line_c);
        p.box(tx - 1.5f, ty - 1.5f, 4, 4, filled ? frame : line_c);
        // box
        p.box(x, y, box, box, filled ? frame : line_c);
        p.box(x + 1, y + 1, box - 2, box - 2, rgb(0, 0, 1));
        if (filled)
        {
            const auto& db = item_db[sl.item];
            draw_sheet_tile(SPRITE_ITEMS, db.tile_equipped > 0 ? db.tile_equipped : db.tile, x + 1, y + 1);
        }
        const std::string label = filled ? item_db[sl.item].name : tr(sl.en, sl.de);
        // left column: the label must not run into the ability list, right column: up to the screen edge
        const std::string text = shorten_text(label, sl.left ? 56 : 100);
        p.text(x, y + box + 1, text, filled ? rgb(255, 200, 125) : rgb(120, 120, 120));
    }
    p.setFont(pb::FONT_DEFAULT);
}

}  // namespace ll
