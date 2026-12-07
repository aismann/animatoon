// graphics.pb and menu.pb
#include "game/Game.h"
#include "pb/Xml.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>

namespace ll
{

using pb::str;
using pb::XmlDoc;

// ================================================================ sprites
void load_sprites()
{
    struct S
    {
        int id;
        const char* file;
        int cell = 0;  // tile grid (square cells, 0 = one picture): xBRZ scales every cell on its own
    };
    static const S list[]     = {{SPRITE_Characters, "graphics/characters.png", 32},
                                 {SPRITE_Frame, "graphics/frame.png", 16},
                                 {SPRITE_ABILITIES, "graphics/abilities.png", 32},
                                 // {SPRITE_SPLASH, "graphics/splash.png"},
                                 {SPRITE_MONSTER, "graphics/monster.png", 32},
                                 {SPRITE_MOUSEPOINTER, "graphics/mousepointer.png"},
                                 {SPRITE_BLOOD, "graphics/blood.png"},
                                 {SPRITE_POWERS, "graphics/powers.png", 32},
                                 {SPRITE_CURSOR, "graphics/cursor.png", 32},
                                 {SPRITE_STARS, "graphics/starsprites.png", 9},
                                 {SPRITE_MISSILES, "graphics/missiles.png", 32},
                                 {SPRITE_ITEMS, "graphics/items.png", 32},
                                 {SPRITE_FX, "graphics/fx.png", 32},
                                 {SPRITE_BACKGROUND, "graphics/DesignerSmall.png"}};
    sheets[SPRITE_SILHOUETTE] = -1;  // body outline is a DrawNode now (pb::SHAPE_BODY, BodyShape.cpp)
    for (auto& s : list)
    {
        if (pb::fileSize(res_path(s.file)) < 0)
        {
            if (s.id == SPRITE_BACKGROUND)
            {
                sheets[s.id] = -1;
                continue;
            }
            error_message("load_sprites(): can't load {}", s.file);
        }
        sheets[s.id] = P().loadSheet(s.file, s.cell, s.cell);
    }
    for (int i = 0; i < 7; ++i)
        sheets[SPRITE_LIGHT1 + i] = P().loadSheet("graphics/light" + str(i + 1) + ".png");
    for (int i = 0; i < SPRITE_COUNT; ++i)
        tile_columns[i] = sheets[i] >= 0 ? std::max(1, P().sheet(sheets[i]).w / 32) : 1;
}

// draws tile `tile` of a 32x32 tile sheet
void draw_sheet_tile(int sheet, int tile, float x, float y, bool transparent, int alpha)
{
    int cols = tile_columns[sheet];
    int ty   = tile / cols;
    int tx   = tile - ty * cols;
    P().blit(sheets[sheet], tx * 32, ty * 32, 32, 32, x, y, alpha, !transparent);
}

void draw_map_tile(const map_struct& map, int tile, float x, float y, bool transparent)
{
    int cols = std::max(1, map.tileset.columns);
    int ty   = tile / cols;
    int tx   = tile - ty * cols;
    P().blit(map.tileset.sheet, tx * 32, ty * 32, 32, 32, x, y, 255, !transparent);
}

// ================================================================ text helpers
static size_t utf8_prev(const std::string& s, size_t len)  // length after dropping the last character
{
    if (len == 0)
        return 0;
    size_t i = len - 1;
    while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80)
        --i;
    return i;
}

std::string shorten_text(std::string text, int width, const std::string& append)
{
    if (P().textWidth(text + append) > width)
    {
        while (!text.empty() && P().textWidth(text + append) > width)
            text.resize(utf8_prev(text, text.size()));
        text += append;
    }
    return text;
}

int wrap_text(int x, int y, const std::string& text, int width, int height, uint32_t color)
{
    auto tw  = [&](const std::string& s) { return P().textWidth(s); };
    auto mid = [](const std::string& s, size_t start1, size_t len = std::string::npos) {
        return start1 > s.size() ? std::string() : s.substr(start1 - 1, len);
    };
    auto find1 = [](const std::string& s, size_t from1) -> size_t {
        size_t p = s.find(' ', from1 - 1);
        return p == std::string::npos ? 0 : p + 1;
    };
    int rc           = 0;
    std::string rest = text;
    size_t pos = 0, pos_old = 0;  // pos_old deliberately persists, as in the original
    int line_y = y;
    while (tw(rest) > width)
    {
        pos = find1(rest, 1);
        while (pos > 0 && tw(mid(rest, 1, pos)) < width)
        {
            pos_old = pos;
            pos     = find1(rest, pos_old + 1);
        }
        if (pos == 0)
        {
            if (pos_old == 0)
                P().text((float)x, (float)line_y, rest, color);
            else
            {
                P().text((float)x, (float)line_y, mid(rest, 1, pos_old), color);
                line_y += height;
                ++rc;
                P().text((float)x, (float)line_y, mid(rest, pos_old + 1), color);
            }
            rest.clear();
        }
        else
        {
            if (pos_old == 0)
            {
                P().text((float)x, (float)line_y, mid(rest, 1, pos), color);
                rest = mid(rest, pos + 1);
            }
            else
            {
                P().text((float)x, (float)line_y, mid(rest, 1, pos_old), color);
                rest = mid(rest, pos_old + 1);
            }
        }
        line_y += height;
        ++rc;
    }
    if (!rest.empty())
    {
        P().text((float)x, (float)line_y, rest, color);
        ++rc;
    }
    return rc;
}

void draw_text_centered_number(int x, int y, const std::string& text)
{
    P().setFont(pb::FONT_DEFAULT);
    P().text(x + 16 - P().textWidth(text) / 2, y + 16 - P().textHeight(text) / 2, text, 0xffffff);
}

void screenshot(const std::string&)
{
    // the original grabbed a JPEG that is never read back; nothing to do in the port
}

// ================================================================ frames
void draw_frame_main_screen()
{
    auto& p   = P();
    int sh    = sheets[SPRITE_Frame];
    int frame = 1;
    p.blit(sh, 0, 6 * 16, 16, 16, 0, 26 * 16);
    for (int i = 1; i <= 39; ++i)
    {
        p.blit(sh, 0, 7 * 16 + frame * 16, 16, 16, i * 16.f, 26 * 16.f, 255, true);
        if (i > 25)
        {
            p.blit(sh, 0, 7 * 16 + frame * 16, 16, 16, i * 16.f, 18, 255, true);
            p.blit(sh, 0, 7 * 16 + frame * 16, 16, 16, i * 16.f, 66, 255, true);
        }
        if (++frame > 4)
            frame = 0;
    }
    p.blit(sh, 0, 0, 16, 16, 13 * 32.f, 0, 255, true);
    frame = 1;
    for (int i = 1; i <= 25; ++i)
    {
        p.blit(sh, 0, frame * 16 + 16, 16, 16, 13 * 32.f, i * 16.f, 255, true);
        if (++frame > 4)
            frame = 0;
    }
}

void draw_standard_frame(const std::string& title, const std::string& subtitle)
{
    auto& p   = P();
    int sh    = sheets[SPRITE_Frame];
    int frame = 1;
    p.clearScreen(0);
    for (int i = 0; i <= 29; ++i)
    {
        p.blit(sh, 0, frame * 16 + 16, 16, 16, 0, i * 16.f, 255, true);
        p.blit(sh, 0, frame * 16 + 16, 16, 16, 624, i * 16.f, 255, true);
        if (++frame > 4)
            frame = 0;
    }
    p.setFont(pb::FONT_DEFAULT);
    for (int i = 1; i <= 38; ++i)
    {
        p.blit(sh, 0, 7 * 16 + frame * 16, 16, 16, i * 16.f, 0, 255, true);
        p.blit(sh, 0, 7 * 16 + frame * 16, 16, 16, i * 16.f, 32, 255, true);
        if (!subtitle.empty())
            p.blit(sh, 0, 7 * 16 + frame * 16, 16, 16, i * 16.f, 432, 255, true);
        p.blit(sh, 0, 7 * 16 + frame * 16, 16, 16, i * 16.f, 464, 255, true);
        if (++frame > 4)
            frame = 0;
    }
    p.text(320 - p.textWidth(title) / 2, 16, title, rgb(255, 255, 255));
    if (!subtitle.empty())
        p.text(320 - p.textWidth(subtitle) / 2, 448, subtitle, rgb(255, 255, 255));
}

// ================================================================ main screen
void message(const std::string& line1,
             const std::string& line2,
             uint32_t color,
             int tile,
             int tile_type,
             int display_for)
{
    message_.color       = color;
    message_.line1       = line1;
    message_.line2       = line2;
    message_.tile        = tile;
    message_.tile_type   = tile_type;
    message_.start_time  = P().elapsedMs();
    message_.display_for = (uint32_t)display_for;
    log_message(line1, line2, color);
}

void draw_web(const map_web_struct& w, float x, float y, int alpha)
{
    // x, y = top left of field left() / top(); the rect may start half a field further in (anchor, size)
    P().web((uint32_t)w.seed, w.style, w.width, w.height, x + w.rect_x(), y + w.rect_y(), w.width * 32.f,
            w.height * 32.f, alpha, std::clamp(w.thickness, 0, 2));
}

map_zoom_scope::map_zoom_scope() { P().mapZoomGroup(true); }
map_zoom_scope::~map_zoom_scope() { P().mapZoomGroup(false); }

void map_view_point(int sx, int sy, int& mx, int& my)
{
    constexpr float c = pb::Platform::kMapZoomCenter;
    const float z     = P().mapZoom();
    mx                = (int)std::floor(c + (sx - c) / z);
    my                = (int)std::floor(c + (sy - c) / z);
}

int map_view_field(int v) { return v >= 0 ? v / 32 : -((31 - v) / 32); }

int map_view_tiles() { return std::max(6, (int)std::ceil(6.5f / P().mapZoom() - 0.5f)); }

void draw_map_screen(map_struct& map, int x_offset, int y_offset, int fade)
{
    auto& p = P();
    if (&map == &current_map)
        update_automap_seen();  // what is lit now goes onto the automap (M)
    // zoomed out, more fields around the player are visible
    const int r = map_view_tiles();
    p.mapZoomGroup(true);
    for (int y = 5 - r; y <= 7 + r; ++y)
        for (int x = 5 - r; x <= 7 + r; ++x)
        {
            int wx = current_character.xpos - 6 + x, wy = current_character.ypos - 6 + y;
            int tile_type = read_map_tile_type(map, wx, wy);
            if (read_map_hidden(map, wx, wy) == 1)
                tile_type = map.background_tile;
            float px = (float)(x * 32 + x_offset), py = (float)(y * 32 + y_offset);
            if (map.tileset.tile_type_db[tile_type].transparent == 1)
            {
                draw_map_tile(map, current_map.background_tile, px, py, false);
                draw_map_tile(map, tile_type, px, py, true);
            }
            else
                draw_map_tile(map, tile_type, px, py, false);
        }
    // items
    auto in_view = [&](int x, int y) {
        return std::abs(x - current_character.xpos) <= r + 1 && std::abs(y - current_character.ypos) <= r + 1;
    };
    for (auto& it : item_on_map)
        if (in_view(it.xpos, it.ypos))
        {
            int tile_type = read_map_tile_type(map, it.xpos, it.ypos);
            if (map.tileset.tile_type_db[tile_type].container == 0)
                draw_sheet_tile(SPRITE_ITEMS, item_db[it.type].tile,
                                (float)((it.xpos - current_character.xpos + 6) * 32 + x_offset),
                                (float)((it.ypos - current_character.ypos + 6) * 32 + y_offset));
        }
    // spider webs (over tiles and items, under monsters and the player)
    for (auto& w : map_web)
    {
        if (w.random)
            continue;
        const int vx = w.left() - current_character.xpos + 6, vy = w.top() - current_character.ypos + 6;
        if (vx + w.span_w() < 5 - r || vx > 7 + r || vy + w.span_h() < 5 - r || vy > 7 + r)
            continue;
        draw_web(w, (float)(vx * 32 + x_offset), (float)(vy * 32 + y_offset));
    }
    // dying DrawNode monsters (death animation, see SpiderShape.cpp); removed once the animation is over
    const uint32_t now = p.elapsedMs();
    for (auto it = monster_corpse.begin(); it != monster_corpse.end();)
    {
        if (now - it->start > 3000)
        {
            it = monster_corpse.erase(it);
            continue;
        }
        if (in_view(it->xpos, it->ypos))
            p.creature(creature_kind(it->type), creature_variant(it->type), pb::CREATURE_DEAD, it->facing, it->start,
                       (float)((it->xpos - current_character.xpos + 6) * 32 + x_offset),
                       (float)((it->ypos - current_character.ypos + 6) * 32 + y_offset), 32, 32);
        ++it;
    }
    // monsters
    for (auto& mo : monster)
        if (in_view(mo.xpos, mo.ypos))
        {
            const float mx = (float)((mo.xpos - current_character.xpos + 6) * 32 + x_offset + mo.x_offset);
            const float my = (float)((mo.ypos - current_character.ypos + 6) * 32 + y_offset + mo.y_offset);
            const int kind = creature_kind(mo.type);
            if (kind < 0)
            {
                draw_sheet_tile(SPRITE_MONSTER, monster_type_db[mo.type].tile, mx, my);
                continue;
            }
            // animated DrawNode monster (spider, ant lion, scorpion): a finished fight goes on as idle without a jump in the animation
            if (mo.pose == pb::CREATURE_FIGHT && now - mo.pose_start > 600)
            {
                mo.pose = pb::CREATURE_IDLE;
                mo.pose_start += 600;
            }
            uint32_t start = mo.pose_start;
            if (mo.pose == pb::CREATURE_IDLE)  // idle spiders don't move in sync
            {
                const uint32_t stagger = (uint32_t)((mo.xpos * 37 + mo.ypos * 91) % 2000);
                start = start >= stagger ? start - stagger : start + stagger;
            }
            p.creature(kind, creature_variant(mo.type), mo.pose, mo.facing, start, mx, my, 32, 32);
        }
    int lighting = current_light_radius();
    if (lighting >= 0 && lighting < 7)
    {
        p.blitFull(sheets[SPRITE_LIGHT1 + lighting], 0, 0);
        if (p.mapZoom() < 1.f)
        {
            // zoomed out: the light picture covers the 13 x 13 fields only, beyond them it is dark
            constexpr float m = 13 * 32, far = 2000;
            p.box(-far, -far, m + 2 * far, far, 0);
            p.box(-far, m, m + 2 * far, far, 0);
            p.box(-far, 0, far, m, 0);
            p.box(m, 0, far, m, 0);
        }
    }
    if (fade > 0 && preferences.fade_effect == 1)
        p.box(-2000, -2000, 416 + 4000, 416 + 4000, rgb(1, 1, 1), fade);
    p.mapZoomGroup(false);

    p.box(0, 416, 640, 3 * 16, 0);
    p.box(416, 0, 640 - 416, 480, 0);
    // messages
    bool display_message = false;
    if (message_.display_for > P().elapsedMs() - message_.start_time)
    {
        int x = 36;
        if (message_.tile < 0)
            x = 0;
        p.setFont(pb::FONT_DEFAULT);
        if (!message_.line1.empty() && !message_.line2.empty())
        {
            p.text((float)x, 440, message_.line1, message_.color);
            p.text((float)x, 456, message_.line2, message_.color);
            display_message = true;
        }
        else if (!message_.line1.empty())
        {
            wrap_text(x, 440, message_.line1, 640 - x, 16, message_.color);
            display_message = true;
        }
        else if (!message_.line2.empty())
        {
            p.text((float)x, 448, message_.line2, message_.color);
            display_message = true;
        }
    }
    if (display_message && message_.tile >= 0)
    {
        switch (message_.tile_type)
        {
        case 0:
            draw_map_tile(map, message_.tile, 0, 440, false);
            break;
        case 1:
            draw_sheet_tile(SPRITE_ITEMS, message_.tile, 0, 440, false);
            break;
        case 2:
            draw_sheet_tile(SPRITE_POWERS, message_.tile, 0, 440, false);
            break;
        case 3:
            draw_sheet_tile(SPRITE_MONSTER, message_.tile, 0, 440, false);
            break;
        case 4:
            draw_sheet_tile(SPRITE_ABILITIES, message_.tile, 0, 440, false);
            break;
        }
    }
}

// 3D player (preferences.models_3d): walking while steps come in, the fight pose after an attack
namespace
{
uint32_t g_player_last_step   = 0;  // ms of the last step frame
uint32_t g_player_walk_start  = 0;  // ms when the current walk began
uint32_t g_player_attack      = 0;  // ms of the last attack (0 = none yet)
constexpr uint32_t kWalkLinger = 350;  // the walk pose stays this long after the last step
constexpr uint32_t kAttackMs   = 600;  // = player3dshape::kPoseFight
}  // namespace

void character_attack_animation()
{
    g_player_attack = std::max(1u, P().elapsedMs());
}

void draw_character(int y_offset)
{
    map_zoom_scope zoomed;
    int facing = current_character.facing & 3, frame = current_character.frame & 1;
    if (!preferences.models_3d)
    {
        P().blit(sheets[SPRITE_Characters], facing * 64 + frame * 32, 0, 32, 32, 6 * 32.f, 6 * 32.f + y_offset);
        return;
    }
    const uint32_t now = P().elapsedMs();
    pb::CreaturePose pose = pb::CREATURE_IDLE;
    uint32_t start        = g_player_last_step + kWalkLinger;
    if (g_player_attack != 0 && now - g_player_attack < kAttackMs)
        pose = pb::CREATURE_FIGHT, start = g_player_attack;
    else if (g_player_last_step != 0 && now - g_player_last_step < kWalkLinger)
        pose = pb::CREATURE_RUN, start = g_player_walk_start;
    else if (g_player_attack != 0 && g_player_attack + kAttackMs > start)
        start = g_player_attack + kAttackMs;  // idle goes on after the fight without a jump
    P().creature(pb::CREATURE_PLAYER3D, 0, pose, facing, start, 6 * 32.f, 6 * 32.f + y_offset, 32, 32);
}

void current_character_change_frame()
{
    if (++current_character.frame > 1)
        current_character.frame = 0;
    const uint32_t now = P().elapsedMs();
    if (g_player_last_step == 0 || now - g_player_last_step > kWalkLinger)
        g_player_walk_start = now;
    g_player_last_step = now;
}

void draw_right_panel()
{
    auto& p = P();
    struct T
    {
        int x, y, tile, type;
    };
    std::vector<T> tiles;
    p.setFont(pb::FONT_VERDANA);
    p.text(416 + 16 + 2, 0, program_title, rgb(255, 100, 0));
    int y = 86;
    wrap_text(434, 34, "Location: " + current_map.name, 640 - 434, 16, 0xffffff);
    p.setFont(pb::FONT_SMALL);
    for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
        for (const auto& dsp : ability_db[i].display)
        {
            if (dsp.type != 1)
                continue;
            int cur = attribute_current_val(i);
            if ((cur >= dsp.start_value && cur <= dsp.end_value) || (dsp.start_value == 0 && dsp.end_value == 0))
            {
                std::string value = str(cur);
                if (dsp.expanded_value_display == 1)
                    value = ability_expanded_value_display(i);
                p.text(468, (float)y, replace_string(dsp.message, "[value]", value, true), dsp.color);
                tiles.push_back({434, y, ability_db[i].tile, 1});
                y += 12;
                if (!dsp.message2.empty())
                    p.text(468, (float)y, replace_string(dsp.message2, "[value]", value, true), dsp.color);
                y += 12 + 10;
            }
        }
    for (int i = 0; i < MAX_NUMBER_OF_ABILITIES; ++i)
    {
        const auto& ab = current_character.ability[i];
        if (!ab.adjustment_name.empty())
        {
            T t{434, y, 0, 0};
            if (ab.adjustment_power_id > 0)
            {
                t.tile = power_db[ab.adjustment_power_id].tile;
                t.type = 2;
            }
            if (ab.adjustment_item_id > 0)
            {
                t.tile = item_db[ab.adjustment_item_id].tile;
                t.type = 3;
            }
            tiles.push_back(t);
            p.text(434 + 34, (float)y, ab.adjustment_name, 0xffffff);
            y += 12;
            p.text(434 + 34, (float)y,
                   message_list[MESSAGE_STRENGTH] + ": " + str(ab.power_adjustment) + " " +
                       message_list[MESSAGE_DURATION] + ": " + str(ab.adjustment_duration),
                   0xffffff);
            y += 22;
        }
        if (ab.activated == 1)
        {
            tiles.push_back({434, y, ability_db[i].tile, 1});
            p.text(434 + 34, (float)y, ability_db[i].name_display, 0xffffff);
            y += 12;
            p.text(434 + 34, (float)y, ability_expanded_value_display(i), 0xffffff);
            y += 22;
        }
    }
    for (auto& t : tiles)
    {
        if (t.type == 1)
            draw_sheet_tile(SPRITE_ABILITIES, t.tile, (float)t.x, (float)t.y, false);
        else if (t.type == 2)
            draw_sheet_tile(SPRITE_POWERS, t.tile, (float)t.x, (float)t.y, false);
        else if (t.type == 3)
            draw_sheet_tile(SPRITE_ITEMS, t.tile, (float)t.x, (float)t.y, false);
    }
}

void draw_game_scene()
{
    P().clearScreen(0);
    P().requestMapZoomInput();  // on the map screen the mouse wheel / pinch zoom the map
    draw_map_screen(current_map);
    draw_frame_main_screen();
    draw_right_panel();
    draw_character();
}

void draw_main_screen_complete(map_struct& map, int x_offset, int y_offset, int fade, int char_y_offset)
{
    P().clearScreen(0);
    P().requestMapZoomInput();  // the game's main screen: mouse wheel / pinch zoom the map
    draw_map_screen(map, x_offset, y_offset, fade);
    draw_frame_main_screen();
    draw_right_panel();
    draw_character(char_y_offset);
    P().flip();
}

void fade_map_screen_out(map_struct& map)
{
    for (int i = 1; i <= 255; i += 5)
        draw_main_screen_complete(map, 0, 0, i);
}

void fade_map_screen_in(map_struct& map)
{
    for (int i = 255; i >= 0; i -= 5)
        draw_main_screen_complete(map, 0, 0, i);
}

// ================================================================ cursor
void blink_cursor(cursor_struct& c)
{
    if (c.dir == 1)
    {
        if (++c.frame > 3)
            c.dir = -1;
    }
    else
    {
        if (--c.frame < 1)
            c.dir = 1;
    }
}

void reset_cursor(cursor_struct& c)
{
    c = cursor_struct{};
}

void cursor_select_field(cursor_struct& c, int range)
{
    auto& p    = P();
    bool leave = false, key_lock = true;
    // mouse / touch: pointing at a field moves the cursor there, a click/tap on an allowed field
    // picks it (like Return), a click/tap outside the map cancels (like Esc)
    auto allowed = [range](int x, int y) {
        if (range == 1)
            return x >= 5 && x <= 7 && y >= 5 && y <= 7;
        return x >= 0 && x <= 12 && y >= 0 && y <= 12;
    };
    int last_mx = p.mouseX(), last_my = p.mouseY();
    p.takeClick();
    while (!leave)
    {
        p.examineKeyboard();
        {
            const int mx = p.mouseX(), my = p.mouseY();
            const bool pressed = p.takeClick();
            const bool on_map  = mx >= 0 && mx < 13 * 32 && my >= 0 && my < 13 * 32;
            int vx, vy;  // the map is drawn zoomed
            map_view_point(mx, my, vx, vy);
            const int fx = map_view_field(vx), fy = map_view_field(vy);
            if ((pressed || mx != last_mx || my != last_my) && on_map && allowed(fx, fy))
            {
                c.x = fx;
                c.y = fy;
                if (pressed)
                    leave = true;
            }
            else if (pressed && !on_map)
            {
                leave = true;
                c.esc = 1;
            }
            last_mx = mx;
            last_my = my;
        }
        if (p.keyPushed(pb::K_UP) && !key_lock)
            if ((range > 1 && c.y > 0) || (range == 1 && c.y > 5))
            {
                --c.y;
                key_lock = true;
            }
        if (p.keyPushed(pb::K_DOWN) && !key_lock)
            if ((range > 1 && c.y < 12) || (range == 1 && c.y < 7))
            {
                ++c.y;
                key_lock = true;
            }
        if (p.keyPushed(pb::K_LEFT) && !key_lock)
            if ((range > 1 && c.x > 0) || (range == 1 && c.x > 5))
            {
                --c.x;
                key_lock = true;
            }
        if (p.keyPushed(pb::K_RIGHT) && !key_lock)
            if ((range > 1 && c.x < 12) || (range == 1 && c.x < 7))
            {
                ++c.x;
                key_lock = true;
            }
        if (p.keyReleased(pb::K_RETURN) && !key_lock)
            leave = true;
        if (p.keyReleased(pb::K_ESCAPE))
        {
            leave = true;
            c.esc = 1;
        }
        if (p.keyReleased(pb::K_ALL))
            key_lock = false;
        draw_game_scene();
        {
            map_zoom_scope zoomed;
            p.blit(sheets[SPRITE_CURSOR], c.frame * 32, 0, 32, 32, c.x * 32.f, c.y * 32.f);
        }
        blink_cursor(c);
        p.flip();
    }
}

// ================================================================ animations
void star_sprite_animation(int star_sprite, int x, int y, int number_of_stars, int mixed, int second_star_sprite)
{
    std::vector<star_sprites_struct> stars;
    auto pick_color = [&](star_sprites_struct& s) {
        s.color = star_sprite;
        if (mixed == 1)
            s.color = rnd(4);
        else if (second_star_sprite > 0 && rnd(1) == 0)
            s.color = second_star_sprite;
    };
    for (int i = 1; i <= number_of_stars; ++i)
    {
        star_sprites_struct s;
        s.x     = x * 32 + rnd(30);
        s.y     = y * 32 + rnd(30);
        s.frame = 0;
        s.delay = rnd(9);
        s.dir   = 1;
        pick_color(s);
        stars.push_back(s);
    }
    for (int count = 0; count < 50; ++count)
    {
        draw_game_scene();
        {
            map_zoom_scope zoomed;
            for (auto& s : stars)
            {
                if (s.delay > 0)
                {
                    --s.delay;
                    continue;
                }
                P().blit(sheets[SPRITE_STARS], s.frame * 9, s.color * 9, 9, 9, (float)s.x, (float)s.y);
                if (s.dir == 1)
                {
                    if (++s.frame > 3)
                    {
                        s.frame = 4;
                        s.dir   = -1;
                    }
                }
                else if (--s.frame < 1)
                {
                    s.frame = 0;
                    s.x     = x * 32 + rnd(30);
                    s.y     = y * 32 + rnd(30);
                    s.dir   = 1;
                    pick_color(s);
                }
            }
        }
        P().flip();
        P().delayMs(25);
    }
}

void star_circle_animation(int star_sprite, int x, int y)
{
    for (int i = 0; i <= 200; i += 5)
    {
        draw_game_scene();
        {
            map_zoom_scope zoomed;
            for (int a = 0; a <= 360; a += 20)
                P().blit(sheets[SPRITE_STARS], 4 * 9, star_sprite * 9, 9, 9, x * 32 + 12 + std::sin((double)(a + i)) * 20,
                         y * 32 + 12 + std::cos((double)(a + i)) * 20);
        }
        P().flip();
        P().delayMs(25);
    }
}

void missile_animation(int tile, int source_x, int source_y, int destination_x, int destination_y)
{
    int x = source_x * 32, y = source_y * 32;
    int step_x = destination_x - source_x, step_y = destination_y - source_y;
    int count = 32;
    if (std::abs(step_x) > std::abs(step_y) && step_y != 0)
        count = (std::abs(step_x) / std::abs(step_y)) * 32;
    if (std::abs(step_y) > std::abs(step_x) && step_x != 0)
        count = (std::abs(step_y) / std::abs(step_x)) * 32;
    for (int i = 0; i <= count; ++i)
    {
        draw_game_scene();
        {
            map_zoom_scope zoomed;
            draw_sheet_tile(SPRITE_MISSILES, tile, (float)x, (float)y);
        }
        P().flip();
        x += step_x;
        y += step_y;
    }
}

void display_tile_animation(int tile, int type, int x, int y, int display_number, int number)
{
    {
        map_zoom_scope zoomed;
        if (type == 1)
            draw_map_tile(current_map, tile, x * 32.f, y * 32.f, true);
        else
            draw_sheet_tile(SPRITE_FX, tile, x * 32.f, y * 32.f);
        if (display_number == 1)
            draw_text_centered_number(x * 32, y * 32, str(number));
    }
    P().flip();
    P().delayMs(turn_delay(250));
    draw_game_scene();
    P().flip();
    P().delayMs(turn_delay(250));
}

void display_tile_flood_animation(int tile)
{
    P().clearScreen(0);
    draw_map_screen(current_map);
    {
        map_zoom_scope zoomed;
        const int r = map_view_tiles();
        for (int x = 6 - r; x <= 6 + r; ++x)
            for (int y = 6 - r; y <= 6 + r; ++y)
                draw_sheet_tile(SPRITE_FX, tile, x * 32.f, y * 32.f);
    }
    draw_frame_main_screen();
    draw_right_panel();
    draw_character();
    P().flip();
    P().delayMs(500);
    draw_game_scene();
    P().flip();
}

void animation(const std::string& name, int x, int y, int param)
{
    if (name.empty())
        return;
    static const char* colors[] = {"blue", "red", "purple", "green", "yellow", "aqua", "grey", "skull"};
    for (int i = 0; i < 8; ++i)
    {
        if (name == std::string(colors[i]) + " stars")
            return star_sprite_animation(i, x, y, 25);
        if (name == std::string(colors[i]) + " circle")
            return star_circle_animation(i, x, y);
    }
    if (name == "mixed stars")
        return star_sprite_animation(0, x, y, 25, 1);
    if (name == "red fireball")
        return missile_animation(SPRITE_MISSILE_RED_BALL, 6, 6, x, y);
    if (name == "blue fireball")
        return missile_animation(SPRITE_MISSILE_BLUE_BALL, 6, 6, x, y);
    if (name == "green fireball")
        return missile_animation(SPRITE_MISSILE_GREEN_BALL, 6, 6, x, y);
    if (name == "purple fireball")
        return missile_animation(SPRITE_MISSILE_PURPLE_BALL, 6, 6, x, y);
    if (name == "lightning")
        return missile_animation(SPRITE_MISSILE_LIGHTNING, 6, 6, x, y);
    if (name == "blue lightning")
        return missile_animation(SPRITE_MISSILE_BLUE_LIGHTNING, 6, 6, x, y);
    if (name == "red cloud")
        return display_tile_animation(SPRITE_FX_CLOUD_RED, 0, x, y, 1, param);
    if (name == "green cloud")
        return display_tile_animation(SPRITE_FX_CLOUD_GREEN, 0, x, y, 1, param);
    if (name == "magic shield")
        return display_tile_animation(SPRITE_FX_MAGIC_SHIELD, 0, x, y, 1, param);
    if (name == "battle rage")
        return display_tile_animation(SPRITE_FX_RAGE, 0, x, y, 1, param);
    if (name == "fire flood")
        return display_tile_flood_animation(SPRITE_FX_FIRE);
    if (name == "wind flood")
        return display_tile_flood_animation(SPRITE_FX_WIND);
    if (name == "cross flood")
        return display_tile_flood_animation(SPRITE_FX_CROSS);
    error_message("animation(): unknown animation: \"{}\"", name);
}

// ================================================================ menu (menu.pb)
void reset_menu(menu_struct& m)
{
    m = menu_struct{};
    m.menu_entry.assign(30, "");
}

void menu_reset_entries(menu_struct& m)
{
    for (auto& e : m.menu_entry)
        e.clear();
    m.number_of_entries = 0;
}

int add_menu_entry(menu_struct& m, const std::string& option)
{
    for (size_t i = 0; i < m.menu_entry.size(); ++i)
        if (m.menu_entry[i].empty())
        {
            m.menu_entry[i] = option;
            return (int)i;
        }
    return 0;
}

void menu_auto_set(menu_struct& m)
{
    m.number_of_entries = 0;
    P().setFont(m.font);
    for (auto& e : m.menu_entry)
    {
        int w = (int)P().textWidth(e) + m.padding + m.padding;
        if (w > m.width)
            m.width = w;
        int h = (int)P().textHeight(e) + m.padding + m.padding;
        if (h > m.entry_height)
            m.entry_height = h;
        if (!e.empty())
            ++m.number_of_entries;
    }
}

void display_menu(menu_struct& m)
{
    if (m.menu_open != 1)
        return;
    auto& p = P();
    p.setFont(m.font);
    int x = m.x, y = m.y;
    if (m.width == 0)
        menu_auto_set(m);
    m.mouse_over_entry = -1;
    if (m.border > 0)
    {
        p.box(x - 1.f, y - 1.f, m.width + 3.f,
              (m.entry_height + m.padding + m.padding + m.spacing) * m.number_of_entries + 3.f, m.color);
        p.box((float)x, (float)y, (float)m.width, (float)((m.entry_height + m.spacing) * m.number_of_entries), 0);
    }
    for (int i = 0; i < m.number_of_entries; ++i)
    {
        if (m.entry_border > 0 || m.selected_entry == i)
        {
            p.box((float)x, (float)y, (float)m.width, (float)m.entry_height, m.color);
            if (m.selected_entry == i && m.entry_highlight == 1)
            {
                p.line((float)x, (float)y, (float)(x + m.width), (float)y, m.entry_highlight_color1);
                p.line((float)x, (float)y, (float)x, (float)(y + m.entry_height), m.entry_highlight_color1);
                p.line((float)(x + m.width), y + 1.f, (float)(x + m.width), (float)(y + m.entry_height),
                       m.entry_highlight_color2);
                p.line(x + 1.f, (float)(y + m.entry_height), (float)(x + m.width), (float)(y + m.entry_height),
                       m.entry_highlight_color2);
            }
        }
        if (m.use_mouse == 1)
            if (m.mouse_x >= m.x && m.mouse_x <= m.x + m.width && m.mouse_y >= y && m.mouse_y <= y + m.entry_height &&
                m.mouse_over_entry == -1)
            {
                m.selected_entry   = i;
                m.mouse_over_entry = i;
            }
        float tx = (float)(x + m.padding + m.entry_border + m.border);
        float ty = (float)(y + m.padding + m.entry_border + m.border);
        if (m.selected_entry == i)
        {
            // black text on the coloured entry (fixed colour: 0 means "transparent" in this port)
            p.text(tx, ty, m.menu_entry[i], rgb(0, 0, 1));
        }
        else
        {
            p.box(x + 1.f, y + 1.f, (float)(m.width - m.entry_border * 2), m.entry_height - 2.f, 0);
            p.text(tx, ty, m.menu_entry[i], m.color);
        }
        y += m.entry_height + m.spacing + m.padding;
    }
}

// ================================================================ settings / help / credits
namespace
{
const uint32_t kMenuColor = rgb(255, 100, 0);
const uint32_t kBlack     = rgb(0, 0, 1);  // 0 means "transparent" in this port

bool point_in(int x, int y, int bx, int by, int bw, int bh)
{
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

// a button in the style of the main menu: orange with bevel when selected, orange frame otherwise
void draw_button(int x, int y, int w, int h, bool selected)
{
    auto& p = P();
    p.box((float)x, (float)y, (float)w, (float)h, kMenuColor);
    if (selected)
    {
        p.line((float)x, (float)y, (float)(x + w), (float)y, rgb(255, 200, 125));
        p.line((float)x, (float)y, (float)x, (float)(y + h), rgb(255, 200, 125));
        p.line((float)(x + w), y + 1.f, (float)(x + w), (float)(y + h), rgb(125, 75, 0));
        p.line(x + 1.f, (float)(y + h), (float)(x + w), (float)(y + h), rgb(125, 75, 0));
    }
    else
        p.box(x + 1.f, y + 1.f, w - 2.f, h - 2.f, kBlack);
}

// "Back" button at the bottom, below the on-screen controller's button row
void back_button_rect(int& x, int& y, int& w, int& h)
{
    P().setFont(pb::FONT_DEFAULT);
    w = (int)P().textWidth(message_list[MESSAGE_BACK]) + 48;
    h = 26;
    x = 320 - w / 2;
    y = 442;
}

void draw_back_button(bool selected)
{
    int x, y, w, h;
    back_button_rect(x, y, w, h);
    draw_button(x, y, w, h, selected);
    const std::string& t = message_list[MESSAGE_BACK];
    P().text(320 - P().textWidth(t) / 2, y + 5.f, t, selected ? kBlack : kMenuColor);
}

// word wrap; '|' or a line break starts a new line, "||" gives an empty line
std::vector<std::string> layout_text(const std::string& text, int width)
{
    std::vector<std::string> out;
    auto wrap = [&](const std::string& para) {
        std::string line;
        size_t i = 0;
        while (i <= para.size())
        {
            size_t sp = para.find(' ', i);
            if (sp == std::string::npos)
                sp = para.size();
            std::string word = para.substr(i, sp - i);
            i                = sp + 1;
            if (word.empty())
                continue;
            std::string cand = line.empty() ? word : line + " " + word;
            if (!line.empty() && P().textWidth(cand) > width)
            {
                out.push_back(line);
                line = word;
            }
            else
                line = cand;
        }
        out.push_back(line);
    };
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); ++i)
        if (i == text.size() || text[i] == '|' || text[i] == '\n')
        {
            std::string para = text.substr(start, i - start);
            para.erase(std::remove(para.begin(), para.end(), '\r'), para.end());
            para.erase(std::remove(para.begin(), para.end(), '\t'), para.end());
            wrap(pb::trim(para));
            start = i + 1;
        }
    while (!out.empty() && out.front().empty())
        out.erase(out.begin());
    while (!out.empty() && out.back().empty())
        out.pop_back();
    return out;
}

// scrollable text page (help, credits). Lines starting with '#' are headings.
// Keys: Up/Down/PgUp/PgDn scroll, Esc/Return/Backspace back. Mouse: wheel scrolls, drag scrolls, click "Back".
// Touch: swipe scrolls, tap "Back".
void text_screen(int title_msg, int text_msg)
{
    auto& p          = P();
    const int area_x = 40, area_y = 52, area_w = 556, area_h = 324;  // ends above the controller buttons
    p.setFont(pb::FONT_DEFAULT);
    std::vector<std::string> lines = layout_text(message_list[text_msg], area_w);
    const int line_h               = 18;
    const int visible              = area_h / line_h;
    const int max_top              = std::max(0, (int)lines.size() - visible);
    int top = 0, drag_y = -1, drag_top = 0;
    bool leave = false, key_lock = p.keyPushed(pb::K_ALL);  // the key that opened the page may still be held
    p.takeClick();
    p.mouseWheel();
    while (!leave)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY();
        int bx, by, bw, bh;
        back_button_rect(bx, by, bw, bh);
        bool over_back = point_in(mx, my, bx, by, bw, bh);

        if (p.keyReleased(pb::K_ESCAPE))
            leave = true;
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_RETURN) || p.keyPushed(pb::K_BACKSPACE) || p.keyPushed(pb::K_SPACE))
                leave = true;
            else if (p.keyPushed(pb::K_UP))
                top -= 1, key_lock = true;
            else if (p.keyPushed(pb::K_DOWN))
                top += 1, key_lock = true;
            else if (p.keyPushed(pb::K_PAGE_UP) || p.keyPushed(pb::K_LEFT))
                top -= visible - 1, key_lock = true;
            else if (p.keyPushed(pb::K_PAGE_DOWN) || p.keyPushed(pb::K_RIGHT))
                top += visible - 1, key_lock = true;
        }
        if (p.keyReleased(pb::K_ALL))
            key_lock = false;

        int wheel = p.mouseWheel();
        if (wheel > 0)
            top -= 3;
        else if (wheel < 0)
            top += 3;

        bool clicked = p.takeClick();
        if (clicked && over_back)
            leave = true;
        // drag / swipe inside the text area
        if (p.mouseLeft() && !over_back)
        {
            if (drag_y < 0)
            {
                if (clicked)
                {
                    drag_y   = my;
                    drag_top = top;
                }
            }
            else
                top = drag_top + (drag_y - my) / line_h;
        }
        else
            drag_y = -1;
        top = std::max(0, std::min(top, max_top));

        draw_standard_frame(message_list[title_msg]);
        p.setFont(pb::FONT_DEFAULT);
        for (int i = 0; i < visible && top + i < (int)lines.size(); ++i)
        {
            const std::string& l = lines[top + i];
            if (!l.empty() && l[0] == '#')
                p.text((float)area_x, (float)(area_y + i * line_h), pb::trim(l.substr(1)), kMenuColor);
            else
                p.text((float)area_x, (float)(area_y + i * line_h), l, rgb(255, 255, 255));
        }
        if (max_top > 0)
        {
            // scroll bar
            int bar_h = std::max(20, area_h * visible / (int)lines.size());
            int bar_y = area_y + (area_h - bar_h) * top / max_top;
            p.box(606, (float)area_y, 4, (float)area_h, rgb(60, 30, 0));
            p.box(606, (float)bar_y, 4, (float)bar_h, kMenuColor);
            p.setFont(pb::FONT_SMALL);
            const std::string& hint = message_list[MESSAGE_TEXT_SCREEN_HINT];
            p.text(320 - p.textWidth(hint) / 2, 382, hint, rgb(160, 160, 160));
            p.setFont(pb::FONT_DEFAULT);
        }
        draw_back_button(over_back);
        p.flip();
    }
}

// ---------------------------------------------------------------- savegame slots
struct slot_info
{
    bool used = false;
    std::string text;  // "Hidden Valley - 06.12.2026 12:31" or "empty"
};

slot_info read_slot_info(int slot)
{
    namespace fs = std::filesystem;
    slot_info si;
    const std::string dir  = P().writeRoot() + "/" + save_slot_dir(slot) + "/";
    const std::string file = dir + "character.xml";
    std::error_code ec;
    if (!fs::exists(file, ec))
    {
        si.text = tr("empty", "leer");
        return si;
    }
    si.used = true;
    std::string where;
    XmlDoc c;
    if (c.load(file) && c.root)
    {
        const std::string map_file = c.root->attrOr("map_filename");
        XmlDoc m;
        if (!map_file.empty() && m.load(dir + map_file) && m.root)
            where = m.root->attrOr("name");
        if (where.empty())
            where = map_file;
        if (const std::string name = c.root->attrOr("name"); !name.empty())
            where = name + ", " + where;
    }
    const auto t = fs::last_write_time(file, ec);
    if (!ec)
    {
        // file time -> system_clock via the distance to "now" on both clocks (works with MSVC, libc++ and
        // libstdc++ alike; file_clock::to_sys / clock_cast are not available everywhere), then local time
        const auto sys = std::chrono::system_clock::now() +
                         std::chrono::duration_cast<std::chrono::system_clock::duration>(
                             t - std::filesystem::file_time_type::clock::now());
        const std::time_t tt = std::chrono::system_clock::to_time_t(sys);
        char when[32]        = {};
        if (const std::tm* lt = std::localtime(&tt))
            std::strftime(when, sizeof when, "%d.%m.%Y %H:%M", lt);
        where += (where.empty() ? "" : " - ") + std::string(when);
    }
    si.text = where;
    return si;
}

// Choose the savegame slot (1..MAX_SAVE_SLOTS). "Continue" / "New game" then use that slot.
void save_slot_screen_impl()
{
    auto& p = P();
    std::vector<slot_info> info;
    for (int i = 1; i <= MAX_SAVE_SLOTS; ++i)
        info.push_back(read_slot_info(i));
    const int row_x = 80, row_w = 480, row_h = 34, row_y0 = 90, row_step = 46;
    const int back  = MAX_SAVE_SLOTS;  // index of the back button
    int selected = preferences.save_slot - 1, last_mx = -1, last_my = -1;
    bool leave = false, key_lock = p.keyPushed(pb::K_ALL);
    auto row_rect = [&](int r, int& x, int& y, int& w, int& h) {
        if (r == back)
            return back_button_rect(x, y, w, h);
        x = row_x, y = row_y0 + r * row_step, w = row_w, h = row_h;
    };
    auto choose = [&](int r) {
        if (r < back)
        {
            preferences.save_slot = r + 1;
            set_save_dir(save_slot_dir(preferences.save_slot));
            save_preferences();
        }
        leave = true;
    };
    p.takeClick();
    while (!leave)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY(), hover = -1;
        for (int r = 0; r <= back; ++r)
        {
            int x, y, w, h;
            row_rect(r, x, y, w, h);
            if (point_in(mx, my, x, y, w, h))
                hover = r;
        }
        if (hover >= 0 && (mx != last_mx || my != last_my))
            selected = hover;
        last_mx = mx, last_my = my;
        if (p.takeClick() && hover >= 0)
            choose(hover);
        if (p.keyReleased(pb::K_ESCAPE) || p.keyReleased(pb::K_BACKSPACE))
            leave = true;
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_UP))
                selected = (selected + back) % (back + 1), key_lock = true;
            else if (p.keyPushed(pb::K_DOWN))
                selected = (selected + 1) % (back + 1), key_lock = true;
            else if (p.keyPushed(pb::K_RETURN) || p.keyPushed(pb::K_SPACE))
                choose(selected), key_lock = true;
        }
        if (p.keyReleased(pb::K_ALL))
            key_lock = false;
        if (leave)
            break;

        draw_standard_frame(message_list[MESSAGE_MENU_SPLASH_SAVE_SLOT]);
        p.setFont(pb::FONT_DEFAULT);
        for (int r = 0; r < back; ++r)
        {
            int x, y, w, h;
            row_rect(r, x, y, w, h);
            const bool sel = r == selected;
            draw_button(x, y, w, h, sel);
            const uint32_t c = sel ? kBlack : kMenuColor;
            const float ty   = y + (h - 16) / 2.f;
            std::string label = tr("Slot ", "Platz ") + str(r + 1) + (r + 1 == preferences.save_slot ? " *" : "");
            p.text(x + 14.f, ty, label, c);
            p.setFont(pb::FONT_SMALL);
            p.text(x + 110.f, ty + 2, shorten_text(info[(size_t)r].text, w - 124),
                   sel ? kBlack : (info[(size_t)r].used ? rgb(255, 200, 125) : rgb(140, 140, 140)));
            p.setFont(pb::FONT_DEFAULT);
        }
        p.setFont(pb::FONT_SMALL);
        const std::string hint = tr("* = slot in use. Continue / New game use the chosen slot.",
                                    "* = aktiver Platz. Weiter / Neues Spiel nutzen den gewählten Platz.");
        p.text(320 - p.textWidth(hint) / 2, row_y0 + back * row_step + 4.f, hint, rgb(160, 160, 160));
        p.setFont(pb::FONT_DEFAULT);
        draw_back_button(selected == back);
        p.flip();
    }
}

// Music on/off, sound effects on/off, language. Changes are saved at once.
// Keys: Up/Down select, Left/Right/Return/Space change, Esc back. Mouse/touch: click or tap a row to change it.
void settings_screen()
{
    auto& p                              = P();
    const std::vector<std::string> langs = available_languages();
    enum
    {
        ROW_MUSIC,
        ROW_SFX,
        ROW_LANGUAGE,
        ROW_CONTROLLER,
        ROW_DRAW_MODE,
        ROW_SPRITE_FILTER,
        ROW_MODELS_3D,
        ROW_BACK,
        ROW_COUNT
    };
    const int row_x = 140, row_w = 360, row_h = 34, row_y0 = 80, row_step = 42;
    int selected = 0, last_mx = -1, last_my = -1;
    bool leave = false, key_lock = p.keyPushed(pb::K_ALL);

    auto row_rect = [&](int r, int& x, int& y, int& w, int& h) {
        if (r == ROW_BACK)
            return back_button_rect(x, y, w, h);
        x = row_x, y = row_y0 + r * row_step, w = row_w, h = row_h;
    };
    auto change = [&](int row, int dir) {
        switch (row)
        {
        case ROW_MUSIC:
            preferences.music = !preferences.music;
            update_music();
            break;
        case ROW_SFX:
            preferences.sfx = !preferences.sfx;
            play_sound("ding");  // only audible when switched on
            break;
        case ROW_LANGUAGE:
        {
            int n = (int)langs.size(), cur = 0;
            for (int i = 0; i < n; ++i)
                if (langs[i] == preferences.language)
                    cur = i;
            std::string next = langs[(cur + dir + n) % n];
            if (next == preferences.language)
                return;
            preferences.language = next;
            apply_language();
            break;
        }
        case ROW_CONTROLLER:
            preferences.touch_controller = !preferences.touch_controller;
            P().setControllerVisible(preferences.touch_controller != 0);
            break;
        case ROW_DRAW_MODE:
            preferences.draw_mode = (preferences.draw_mode + dir + pb::DRAW_MODE_COUNT) % pb::DRAW_MODE_COUNT;
            P().setDrawMode(preferences.draw_mode);
            break;
        case ROW_SPRITE_FILTER:
            preferences.sprite_filter = pb::nextSpriteFilter(preferences.sprite_filter, dir);
            P().setSpriteFilter(preferences.sprite_filter);
            break;
        case ROW_MODELS_3D:
            preferences.models_3d = !preferences.models_3d;
            break;
        default:
            leave = true;
            return;
        }
        save_preferences();
    };

    p.takeClick();
    while (!leave)
    {
        p.examineKeyboard();
        int mx = p.mouseX(), my = p.mouseY();
        int hover = -1;
        for (int r = 0; r < ROW_COUNT; ++r)
        {
            int x, y, w, h;
            row_rect(r, x, y, w, h);
            if (point_in(mx, my, x, y, w, h))
                hover = r;
        }
        // hover selects only when the mouse moved, so a resting pointer doesn't fight the keys
        if (hover >= 0 && (mx != last_mx || my != last_my))
            selected = hover;
        last_mx = mx, last_my = my;

        if (p.takeClick() && hover >= 0)
        {
            selected = hover;
            change(hover, +1);
        }
        if (p.keyReleased(pb::K_ESCAPE) || p.keyReleased(pb::K_BACKSPACE))
            leave = true;
        if (!key_lock)
        {
            if (p.keyPushed(pb::K_UP))
                selected = (selected + ROW_COUNT - 1) % ROW_COUNT, key_lock = true;
            else if (p.keyPushed(pb::K_DOWN))
                selected = (selected + 1) % ROW_COUNT, key_lock = true;
            else if (p.keyPushed(pb::K_LEFT) && selected != ROW_BACK)
                change(selected, -1), key_lock = true;
            else if (p.keyPushed(pb::K_RIGHT) && selected != ROW_BACK)
                change(selected, +1), key_lock = true;
            else if (p.keyPushed(pb::K_RETURN) || p.keyPushed(pb::K_SPACE))
                change(selected, +1), key_lock = true;
        }
        if (p.keyReleased(pb::K_ALL))
            key_lock = false;
        if (leave)
            break;

        draw_standard_frame(message_list[MESSAGE_SETTINGS_TITLE]);
        p.setFont(pb::FONT_DEFAULT);
        auto on_off                 = [](int v) { return message_list[v ? MESSAGE_ON : MESSAGE_OFF]; };
        preferences.draw_mode       = P().drawMode();  // F2 may have changed it meanwhile
        constexpr int kRows         = ROW_BACK;  // rows above the back button
        const std::string labels[kRows] = {message_list[MESSAGE_SETTINGS_MUSIC], message_list[MESSAGE_SETTINGS_SFX],
                                           message_list[MESSAGE_SETTINGS_LANGUAGE],
                                           message_list[MESSAGE_SETTINGS_CONTROLLER],
                                           message_list[MESSAGE_SETTINGS_DRAW_MODE],
                                           message_list[MESSAGE_SETTINGS_SPRITE_FILTER],
                                           message_list[MESSAGE_SETTINGS_MODELS_3D]};
        const std::string values[kRows] = {
            on_off(preferences.music), on_off(preferences.sfx),
            langs.size() > 1 ? "< " + preferences.language + " >" : preferences.language,
            on_off(preferences.touch_controller), "< " + std::string(pb::drawModeName(preferences.draw_mode)) + " >",
            "< " + std::string(pb::spriteFilterName(preferences.sprite_filter)) + " >",
            on_off(preferences.models_3d)};
        for (int r = 0; r < kRows; ++r)
        {
            int x, y, w, h;
            row_rect(r, x, y, w, h);
            bool sel = r == selected;
            draw_button(x, y, w, h, sel);
            uint32_t c = sel ? kBlack : kMenuColor;
            float ty   = y + (h - 16) / 2.f;
            p.text(x + 14.f, ty, labels[r], c);
            p.text(x + w - 14.f - p.textWidth(values[r]), ty, values[r], c);
        }
        p.setFont(pb::FONT_SMALL);
        const std::string& hint = message_list[MESSAGE_SETTINGS_HINT];
        p.text(320 - p.textWidth(hint) / 2, row_y0 + kRows * row_step + 4.f, hint, rgb(160, 160, 160));
        p.setFont(pb::FONT_DEFAULT);
        draw_back_button(selected == ROW_BACK);
        p.flip();
    }
}
}  // namespace

void save_slot_screen()
{
    save_slot_screen_impl();
}

static std::string main_menu_once(int& remembered_entry)
{
    auto& p = P();
    static menu_struct menu;
    reset_menu(menu);
#ifdef BUILD_GAME
    if (pb::fileSize(save_path("character.xml")) > 0)
        add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_CONTINUE_GAME]);
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_NEW_GAME]);
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_SAVE_SLOT]);
#endif
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_SETTINGS]);
#ifdef BUILD_MAPEDITOR
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_EDITOR]);
#endif
#ifdef BUILD_MONSTEREDITOR
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_MONSTER_EDITOR]);
#endif
#ifdef BUILD_MESHEDITOR
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_MESH_EDITOR]);
#endif
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_HELP]);
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_CREDITS]);
    add_menu_entry(menu, message_list[MESSAGE_MENU_SPLASH_EXIT]);
    menu.color = kMenuColor;
    // compact, so all six entries end above the on-screen controller's button row (y ~384)
    menu.padding                = 4;
    menu.spacing                = 2;
    menu.use_mouse              = 1;
    menu.entry_highlight        = 1;
    menu.entry_highlight_color1 = rgb(255, 200, 125);
    menu.entry_highlight_color2 = rgb(125, 75, 0);
    menu_auto_set(menu);
    menu.x = 320 - menu.width / 2;
    menu.y = 194 - std::max(0, menu.number_of_entries - 6) * 18;  // more than six entries: start higher
    if (remembered_entry >= 0 && remembered_entry < menu.number_of_entries)
        menu.selected_entry = remembered_entry;

    bool leave = false, key_lock = p.keyPushed(pb::K_ALL);  // a key held over from a sub screen must not trigger
    bool bg   = sheets[SPRITE_BACKGROUND] >= 0;
    auto draw = [&]() {
        p.clearScreen(0);
        if (bg)
        {
            p.blitFull(sheets[SPRITE_BACKGROUND], 0, 0, 255, true);
        }

        // int sw = p.sheet(sheets[SPRITE_SPLASH]).w;
        // p.blitFull(sheets[SPRITE_SPLASH], 320.f - sw / 2, 0);
        display_menu(menu);
        if (!current_character.game_end_message.empty())
        {
            p.setFont(pb::FONT_DEFAULT);
            p.text(320 - p.textWidth(current_character.game_end_message) / 2, 170, current_character.game_end_message,
                   rgb(255, 0, 0));
        }
    };
    draw();
    p.flip();
    p.takeClick();
    while (!leave)
    {
        p.examineKeyboard();
        menu.mouse_x = p.mouseX();
        menu.mouse_y = p.mouseY();
        if (p.takeClick() && menu.mouse_over_entry > -1)
            leave = true;
        if (p.keyReleased(pb::K_ESCAPE))
        {
            program_ends = 1;
            leave        = true;
        }
        if (p.keyPushed(pb::K_UP) && !key_lock)
        {
            if (--menu.selected_entry < 0)
                menu.selected_entry = menu.number_of_entries - 1;
            key_lock = true;
        }
        if (p.keyPushed(pb::K_DOWN) && !key_lock)
        {
            if (++menu.selected_entry >= menu.number_of_entries)
                menu.selected_entry = 0;
            key_lock = true;
        }
        if (p.keyPushed(pb::K_RETURN) && !key_lock)
            leave = true;
        if (p.keyReleased(pb::K_ALL))
            key_lock = false;
        draw();
        p.flip();
    }
    remembered_entry   = menu.selected_entry;
    std::string chosen = menu.menu_entry[menu.selected_entry];
    if (chosen == message_list[MESSAGE_MENU_SPLASH_NEW_GAME])
        delete_savegame();
    else if (chosen == message_list[MESSAGE_MENU_SPLASH_EXIT])
        program_ends = 1;
    return chosen;
}

// returns only for "continue", "new game" and "exit"; settings, help and credits come back to the menu
std::string main_menu()
{
    int entry = -1;
    for (;;)
    {
        std::string chosen = main_menu_once(entry);
        if (program_ends)
            return chosen;
        if (chosen == message_list[MESSAGE_MENU_SPLASH_SETTINGS])
            settings_screen();
#ifdef BUILD_GAME
        else if (chosen == message_list[MESSAGE_MENU_SPLASH_SAVE_SLOT])
            save_slot_screen();
#endif
#ifdef BUILD_MAPEDITOR
        else if (chosen == message_list[MESSAGE_MENU_SPLASH_EDITOR])
        {
            if (level_editor(false))
                return EDITOR_TEST_CHOICE;
        }
#endif
#ifdef BUILD_MONSTEREDITOR
        else if (chosen == message_list[MESSAGE_MENU_SPLASH_MONSTER_EDITOR])
            monster_editor();
#endif
#ifdef BUILD_MESHEDITOR
        else if (chosen == message_list[MESSAGE_MENU_SPLASH_MESH_EDITOR])
            mesh_editor();
#endif
        else if (chosen == message_list[MESSAGE_MENU_SPLASH_HELP])
            text_screen(MESSAGE_HELP_TITLE, MESSAGE_HELP_TEXT);
        else if (chosen == message_list[MESSAGE_MENU_SPLASH_CREDITS])
            text_screen(MESSAGE_CREDITS_TITLE, MESSAGE_CREDITS_TEXT);
        else
            return chosen;
    }
}

// ---------------------------------------------------------------- menu close button
void draw_exit_button()
{
    auto& p       = P();
    const float x = EXIT_BUTTON_X, y = EXIT_BUTTON_Y, w = EXIT_BUTTON_W, h = EXIT_BUTTON_H;
    p.box(x, y, w, h, rgb(255, 150, 0));
    p.box(x + 1, y + 1, w - 2, h - 2, rgb(70, 25, 0));
    p.line(x + 1, y + 1, x + w - 2, y + 1, rgb(255, 200, 125));
    p.setFont(pb::FONT_VERDANA_BOLD);
    p.text(x + (w - p.textWidth("X")) / 2, y + (h - p.textHeight("X")) / 2, "X", 0xffffff);
}

// "OK" button left of the close button (confirm without keyboard / controller)
void draw_ok_button()
{
    auto& p       = P();
    const float x = OK_BUTTON_X, y = EXIT_BUTTON_Y, w = OK_BUTTON_W, h = EXIT_BUTTON_H;
    p.box(x, y, w, h, rgb(255, 150, 0));
    p.box(x + 1, y + 1, w - 2, h - 2, rgb(70, 25, 0));
    p.line(x + 1, y + 1, x + w - 2, y + 1, rgb(255, 200, 125));
    p.setFont(pb::FONT_VERDANA_BOLD);
    p.text(x + (w - p.textWidth("OK")) / 2, y + (h - p.textHeight("OK")) / 2, "OK", 0xffffff);
}

bool ok_button_hit(int x, int y)
{
    const int grow = 6;
    return x >= OK_BUTTON_X - grow && x < OK_BUTTON_X + OK_BUTTON_W && y >= 0 &&
           y < EXIT_BUTTON_Y + EXIT_BUTTON_H + grow;
}

bool exit_button_hit(int x, int y)
{
    const int grow = 6;  // a bit larger than drawn, for fingers
    return x >= EXIT_BUTTON_X - grow && x < EXIT_BUTTON_X + EXIT_BUTTON_W + grow && y >= 0 &&
           y < EXIT_BUTTON_Y + EXIT_BUTTON_H + grow;
}

}  // namespace ll
