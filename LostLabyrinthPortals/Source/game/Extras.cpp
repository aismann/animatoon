// Lost Labyrinth: Portals - additions to the game: message log (L), automap (M), auto-walk path,
// visible monsters (stops auto-walk / held E), equipped items on the character screen.
#include <algorithm>
#include <deque>
#include <initializer_list>
#include <queue>

#include "game/Game.h"

namespace ll
{
using pb::str;

int damage_taken_counter = 0;
constexpr float BODY_IMAGE_W = 379.f, BODY_IMAGE_H = 811.f;  // Body.png, the body outline is traced from it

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
// left of the picture). Every body place gets a box beside the body with a line to its spot; equipped items
// are shown in their box, empty places keep the name of the place.
// Item classes (items.xml class="..."): head "Helmet"/"Head", neck "Amulet"/"Necklace"/"Neck", chest "Armor",
// cloak "Cloak"/"Cape", feet "Boots"/"Shoes"/"Feet", hands "One-handed weapon" (one in each hand possible) /
// "Two-handed weapon" / "Shield", ranged "Ranged weapon"/"Bow"/"Crossbow"/"Sling"/"Throwing weapon", "Belt",
// "Ring", "Light source".
void draw_equipment_on_body(float bx, float by, float bw, float bh)
{
    auto& p = P();
    enum
    {
        S_HEAD,
        S_NECK,
        S_CLOAK,
        S_RIGHT_HAND,
        S_RING1,
        S_FEET,
        S_CHEST,
        S_BELT,
        S_RANGED,
        S_LEFT_HAND,
        S_RING2,
        S_LIGHT,
        S_COUNT
    };
    struct Slot
    {
        const char* en;
        const char* de;
        float px, py;  // spot on the body, in pixels of the 379 x 811 Body.png (spread a little so the lines don't overlap)
        bool left;     // box in the left column (character's right side) or right column
        int row;       // row in its column
        int item;      // item type shown (0 = empty)
    };
    Slot slots[S_COUNT] = {
        {"Head", "Kopf", 190, 55, true, 0, 0},
        {"Neck", "Hals", 200, 125, true, 1, 0},
        {"Cloak", "Umhang", 95, 165, true, 2, 0},
        {"Right hand", "Rechte Hand", 30, 430, true, 3, 0},
        {"Ring", "Ring", 22, 458, true, 4, 0},
        {"Feet", "Füße", 145, 785, true, 5, 0},
        {"Chest", "Brust", 230, 230, false, 0, 0},
        {"Belt", "Gürtel", 250, 375, false, 1, 0},
        {"Ranged weapon", "Fernwaffe", 285, 160, false, 2, 0},
        {"Left hand", "Linke Hand", 350, 430, false, 3, 0},
        {"Ring", "Ring", 357, 458, false, 4, 0},
        {"Light source", "Lichtquelle", 320, 300, false, 5, 0},
    };

    bool two_handed = false;
    for (const auto& it : inventory)
    {
        if (it.equipped != 1 || it.type <= 0 || it.type >= (int)item_db.size())
            continue;
        const std::string& c = item_db[it.type].class_;
        auto put = [&](int s) {
            if (slots[s].item != 0)
                return false;
            slots[s].item = it.type;
            return true;
        };
        auto is = [&](std::initializer_list<const char*> names) {
            return std::ranges::any_of(names, [&](const char* n) { return c == n; });
        };
        if (is({"One-handed weapon", "Staff"}))
            put(S_RIGHT_HAND) || put(S_LEFT_HAND);  // the second one-handed weapon goes into the left hand
        else if (is({"Two-handed weapon"}))
        {
            put(S_RIGHT_HAND);
            two_handed = true;
        }
        else if (is({"Shield"}))
            put(S_LEFT_HAND);
        else if (is({"Ring"}))
            put(S_RING1) || put(S_RING2);
        else if (is({"Belt"}))
            put(S_BELT);
        else if (is({"Armor", "Chest"}))
            put(S_CHEST);
        else if (is({"Helmet", "Head"}))
            put(S_HEAD);
        else if (is({"Amulet", "Necklace", "Neck"}))
            put(S_NECK);
        else if (is({"Boots", "Shoes", "Feet"}))
            put(S_FEET);
        else if (is({"Light source"}))
            put(S_LIGHT);
        else if (is({"Cloak", "Cape"}))
            put(S_CLOAK);
        else if (is({"Ranged weapon", "Bow", "Crossbow", "Sling", "Throwing weapon"}))
            put(S_RANGED);
    }
    // a two-handed weapon fills both hands: the left hand shows it too (greyed)
    const int left_hand_two = two_handed && slots[S_LEFT_HAND].item == 0 ? slots[S_RIGHT_HAND].item : 0;

    const float box = 34.f, step = 52.f;  // box + label line + gap
    const float top = by - 50.f;          // 6 rows from y 50 to about 365 (body: 100 .. 303)
    const uint32_t frame = rgb(255, 100, 0), line_c = rgb(110, 70, 30);
    p.setFont(pb::FONT_SMALL);
    for (int s = 0; s < S_COUNT; ++s)
    {
        const Slot& sl    = slots[s];
        const int shown   = s == S_LEFT_HAND && left_hand_two ? left_hand_two : sl.item;
        const bool filled = shown != 0;
        const float tx = bx + sl.px / BODY_IMAGE_W * bw, ty = by + sl.py / BODY_IMAGE_H * bh;  // spot on the body
        const float x  = sl.left ? bx - 46.f : bx + bw + 16.f;
        const float y  = top + sl.row * step;
        // connector: horizontal from the box towards the spot, then vertical to it
        const float ex = sl.left ? x + box : x;
        const float my = y + box / 2;
        const uint32_t lc = filled ? frame : line_c;
        p.box(std::min(ex, tx), my, std::abs(tx - ex) + 1, 1, lc);
        p.box(tx, std::min(my, ty), 1, std::abs(ty - my) + 1, lc);
        p.box(tx - 1.5f, ty - 1.5f, 4, 4, lc);
        // box with the item
        p.box(x, y, box, box, lc);
        p.box(x + 1, y + 1, box - 2, box - 2, rgb(0, 0, 1));
        if (filled)
        {
            const auto& db = item_db[shown];
            const int tile = db.tile_equipped > 0 ? db.tile_equipped : db.tile;
            draw_sheet_tile(SPRITE_ITEMS, tile, x + 1, y + 1, true, shown == left_hand_two && s == S_LEFT_HAND ? 110 : 255);
        }
        // label: item name, or the body place when empty (left column must not run into the ability list)
        const std::string label = filled ? item_db[shown].name : tr(sl.en, sl.de);
        p.text(x, y + box + 1, shorten_text(label, sl.left ? 56 : 100),
               filled ? rgb(255, 200, 125) : rgb(120, 120, 120));
    }
    p.setFont(pb::FONT_DEFAULT);
}


// ================================================================ body condition (character screen)
// Hunger, thirst and every other value that ends the game when it climbs too high get a bar; diseases,
// poison, blindness, magic shield and the like (temporary values that run down each turn) are listed
// with their icon while they are active.
namespace
{
// text of the "main screen status panel" display that fits the current value, empty if none
std::string status_text(int id, int cur)
{
    for (const auto& dsp : ability_db[id].display)
        if (dsp.type == 1 && !dsp.message.empty() && dsp.start_value <= cur && dsp.end_value >= cur)
            return dsp.message;
    return {};
}

uint32_t status_color(int id, int cur, uint32_t fallback)
{
    for (const auto& dsp : ability_db[id].display)
        if (dsp.type == 1 && !dsp.message.empty() && dsp.start_value <= cur && dsp.end_value >= cur)
            return dsp.color;
    return fallback;
}

void small_ability_icon(int tile, float x, float y)
{
    const int cols = std::max(1, tile_columns[SPRITE_ABILITIES]);
    P().blit(sheets[SPRITE_ABILITIES], (tile % cols) * 32, (tile / cols) * 32, 32, 32, x, y, 255, false, 20, 20);
}
}  // namespace

void draw_body_condition(float x, float y)
{
    auto& p = P();
    p.setFont(pb::FONT_SMALL);
    const uint32_t grey = pb::rgb(170, 170, 170);

    // one row per bar (hunger above thirst ...), the conditions below them
    const float bx = x, rowH = 21;
    float by = y;
    for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
    {
        const auto& ab = ability_db[i];
        if (ab.name.empty() || ab.game_ends != 2 || ab.game_ends_val <= 0 || by > y + 3 * rowH)
            continue;
        const int cur     = attribute_current_val(i);
        const float ratio = std::clamp(cur / float(ab.game_ends_val), 0.f, 1.f);
        small_ability_icon(ab.tile, bx, by);
        p.text(bx + 24, by + 3, ab.name_display.empty() ? ab.name : ab.name_display, grey);
        const float barX = bx + 80, barY = by + 6, barW = 100, barH = 9;
        p.box(barX, barY, barW, barH, pb::rgb(90, 90, 90));
        p.box(barX + 1, barY + 1, barW - 2, barH - 2, pb::rgb(20, 20, 20));
        const uint32_t fill = ratio < 0.5f ? pb::rgb(60, 190, 60) : (ratio < 0.75f ? pb::rgb(230, 200, 40) : pb::rgb(220, 50, 40));
        if (ratio > 0.f)
            p.box(barX + 1, barY + 1, std::max(1.f, (barW - 2) * ratio), barH - 2, fill);
        std::string state = status_text(i, cur);
        if (state.empty())
            state = ab.name == "Hunger" ? tr("Fed", "Satt") : (ab.name == "Thirst" ? tr("Not thirsty", "Kein Durst") : tr("OK", "OK"));
        p.text(barX + barW + 6, by + 3, state, status_color(i, cur, pb::rgb(60, 190, 60)));
        by += rowH;
    }

    // active conditions under the bars
    float ry = by;
    std::string label = tr("Condition:", "Zustand:");
    p.text(x, ry + 3, label, grey);
    float cx = x + p.textWidth(label) + 8;
    bool any = false;
    for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
    {
        const auto& ab = ability_db[i];
        if (ab.name.empty() || ab.attribute != 0 || ab.not_shown_if_zero == 0 || ab.change_per_turn >= 0)
            continue;
        const int cur = attribute_current_val(i);
        if (cur <= 0)
            continue;
        std::string text = status_text(i, cur);
        if (text.empty())
            text = ab.name_display.empty() ? ab.name : ab.name_display;
        if (const auto semi = text.find(';'); semi != std::string::npos)  // "Poisoned; -1 HP per turn" -> "Poisoned"
            text.resize(semi);
        text += " (" + str(cur) + ")";
        const float w = 22 + p.textWidth(text) + 12;
        if (cx + w > 616 && any)  // next line under the first one, at most one extra line
        {
            if (ry + rowH > y + 3 * rowH)
            {
                p.text(cx, ry + 3, "...", grey);
                break;
            }
            ry += rowH;
            cx = x + p.textWidth(label) + 8;
        }
        small_ability_icon(ab.tile, cx, ry);
        p.text(cx + 22, ry + 3, text, status_color(i, cur, ab.color));
        cx += w;
        any = true;
    }
    if (!any)
        p.text(cx, ry + 3, tr("healthy", "gesund"), pb::rgb(60, 190, 60));
    p.setFont(pb::FONT_DEFAULT);
}

}  // namespace ll
