// main.pb - the main game loop (runs on the game thread, uses blocking calls like the original)
#include "game/Game.h"

#include <algorithm>
#include <cmath>

namespace ll
{

static void init_resources()
{
    load_preferences();
    load_message_list();
    load_sound();
    load_sprites();
    load_abilities_db();
    load_monster_db();
    load_power_db();
    load_item_db();
    ability_db_resolve_names();
    item_db_resolve_names();
}

// ================================================================ circle menu around the character
// Opened by a click/tap on the character (or Tab). Shows the action keys in a ring around the
// character; picking one returns its pb key, which the main loop treats like a pressed key.
// Mouse: hover + click. Touch: tap. Keyboard: Left/Right/Up/Down select, Return picks,
// Esc/Tab closes, or press the key letter directly. A click/tap outside the ring closes it.
#ifdef BUILD_GAME  // circle menu and pause screen of the game (BuildConfig.h)
namespace
{
struct RadialEntry
{
    int key;
    const char* label;
    const char* name;
};
const RadialEntry kRadial[] = {
    {pb::letterKey('P'), "P", "Pick up"},     {pb::letterKey('I'), "I", "Inventory"},
    {pb::letterKey('E'), "E", "End turn"},    {pb::letterKey('U'), "U", "Use power"},
    {pb::letterKey('C'), "C", "Character"},   {pb::letterKey('M'), "M", "Map"},
    {pb::letterKey('L'), "L", "Message log"}, {pb::K_ESCAPE, "Esc", "Main menu"},
    {pb::K_RETURN, "OK", "OK / continue"},
};
constexpr int kRadialCount   = static_cast<int>(std::size(kRadial));
constexpr float kRadialCx    = 6 * 32 + 16;  // character tile centre (screen coords, y down)
constexpr float kRadialCy    = 6 * 32 + 16;
constexpr float kRadialRing  = 92.f;         // distance of the buttons from the character
constexpr float kRadialBtn   = 22.f;         // button radius

void radial_pos(int i, float& x, float& y)
{
    const float a = -1.5707963f + i * (6.2831853f / kRadialCount);  // start at the top, clockwise
    x             = kRadialCx + std::cos(a) * kRadialRing;
    y             = kRadialCy + std::sin(a) * kRadialRing;
}

void fill_circle(float cx, float cy, float r, uint32_t color, int alpha)
{
    for (float yy = -r; yy < r; yy += 2.f)
    {
        float mid = yy + 1.f;
        float w   = std::sqrt(std::max(0.f, r * r - mid * mid));
        P().box(cx - w, cy + yy, 2.f * w, 2.f, color, alpha);
    }
}

void ring_circle(float cx, float cy, float r, uint32_t color)
{
    constexpr int seg = 28;
    for (int i = 0; i < seg; ++i)
    {
        float a0 = i * 6.2831853f / seg, a1 = (i + 1) * 6.2831853f / seg;
        P().line(cx + std::cos(a0) * r, cy + std::sin(a0) * r, cx + std::cos(a1) * r, cy + std::sin(a1) * r, color);
    }
}

int radial_hit(int mx, int my)
{
    for (int i = 0; i < kRadialCount; ++i)
    {
        float x, y;
        radial_pos(i, x, y);
        float dx = mx - x, dy = my - y;
        if (dx * dx + dy * dy <= (kRadialBtn + 4) * (kRadialBtn + 4))
            return i;
    }
    return -1;
}

void wait_all_keys_released()
{
    auto& p = P();
    while (p.keyPushed(pb::K_ALL))
    {
        p.examineKeyboard();
        p.delayMs(10);
    }
    p.examineKeyboard();  // drop the release events, they belong to the menu
}
}  // namespace

static int radial_menu()
{
    auto& p      = P();
    int selected = -1;  // keyboard/mouse highlight
    int result   = 0;
    bool key_lock = true;  // ignore keys still held from opening the menu
    int last_mx = p.mouseX(), last_my = p.mouseY();
    p.takeClick();  // the click that opened the menu

    for (;;)
    {
        p.examineKeyboard();

        // ---- mouse / touch
        int mx = p.mouseX(), my = p.mouseY();
        if (mx != last_mx || my != last_my)
        {
            int h = radial_hit(mx, my);
            if (h >= 0)
                selected = h;
            last_mx = mx;
            last_my = my;
        }
        if (p.takeClick())
        {
            int h = radial_hit(p.mouseX(), p.mouseY());
            if (h >= 0)
                result = kRadial[h].key;
            break;  // a click outside the ring just closes the menu
        }

        // ---- keyboard
        if (!key_lock)
        {
            bool done = false;
            if (p.keyPushed(pb::K_RIGHT) || p.keyPushed(pb::K_DOWN))
            {
                selected = (selected + 1) % kRadialCount;
                key_lock = true;
            }
            else if (p.keyPushed(pb::K_LEFT) || p.keyPushed(pb::K_UP))
            {
                selected = selected <= 0 ? kRadialCount - 1 : selected - 1;
                key_lock = true;
            }
            else if (p.keyPushed(pb::K_RETURN) && selected >= 0)
            {
                result = kRadial[selected].key;
                done   = true;
            }
            else if (p.keyPushed(pb::K_ESCAPE) || p.keyPushed(pb::K_TAB) || p.keyPushed(pb::K_RETURN))
                done = true;  // Return without a highlight closes too
            else
            {
                for (const auto& entry : kRadial)
                    if (entry.key != pb::K_ESCAPE && entry.key != pb::K_RETURN && p.keyPushed(entry.key))
                    {
                        result = entry.key;
                        done   = true;
                        break;
                    }
            }
            if (done)
            {
                wait_all_keys_released();
                break;
            }
        }
        if (!p.keyPushed(pb::K_ALL))
            key_lock = false;

        // ---- draw
        draw_game_scene();
        {
            map_zoom_scope zoomed;  // with the map: the player (map, drawn next) stays above it
            p.box(-2000, -2000, 13 * 32 + 4000, 13 * 32 + 4000, rgb(0, 0, 1), 120);  // dim the map
        }
        draw_character();
    //    ring_circle(kRadialCx, kRadialCy, kRadialRing, rgb(255, 100, 0));
        p.setFont(pb::FONT_VERDANA_BOLD);
        for (int i = 0; i < kRadialCount; ++i)
        {
            float x, y;
            radial_pos(i, x, y);
            bool sel = i == selected;
            fill_circle(x, y, kRadialBtn, sel ? rgb(255, 100, 0) : rgb(40, 40, 40), sel ? 255 : 220);
            ring_circle(x, y, kRadialBtn, sel ? rgb(255, 200, 125) : rgb(255, 100, 0));
            const char* l = kRadial[i].label;
            p.text(x - p.textWidth(l) / 2, y - p.textHeight(l) / 2, l, sel ? rgb(0, 0, 1) : rgb(255, 255, 255));
        }
        if (selected >= 0)
        {
            p.setFont(pb::FONT_DEFAULT);
            const char* n = kRadial[selected].name;
            p.text(kRadialCx - p.textWidth(n) / 2, kRadialCy + 22, n, rgb(255, 200, 125), rgb(0, 0, 1));
        }
        p.flip();
    }
    return result;
}

static void leave_to_menu_screen()
{
    // draws the paused game once more under a fade (the screenshot is not needed in the port)
    draw_game_scene();
    if (preferences.fade_effect == 1)
        P().box(0, 0, 640, 480, rgb(1, 1, 1), 150);
    P().flip();
}

#endif  // BUILD_GAME

void game_main()
{
    pb::makeDirs(P().writeRoot() + "/savegame");
    pb::makeDirs(P().writeRoot() + "/config");
    init_resources();
#ifdef BUILD_MAPEDITOR
    editor_apply_overrides();
#endif
#ifndef BUILD_GAME
    // only editors built: the main menu (settings, editors, help, credits) is the whole program
    try
    {
        while (program_ends == 0)
            main_menu();
    }
    catch (const pb::QuitException&)
    {
    }
    P().requestQuit();
#else
    auto& p                 = P();
    int editor_test_running = 0;  // a test game started from the level editor is running

    if (pb::fileSize(save_path("character.xml")) > 0)
    {
        load_character(current_character, save_path("character.xml"));
        load_map(current_map, save_path(file_part(current_character.map_filename)));
    }

    float drawn_map_zoom = -1.f;  // map zoom of the last drawn main screen
    int update_screen = 1, game_paused = 0, turn_ends = 0, goto_main_menu = 1, character_died_flag = 0;
    int key_lock = 0, update_equipment_boni_flag = 0, blocked_by_monster;
    int dx = 0, dy = 0;
    int character_moved = 0;
    int mouse_walk = 0;  // 1 while a click/touch that started on the game screen is held
    uint32_t mouse_walk_start = 0;  // elapsedMs() when that click/touch went down
    int radial_key = 0;             // key chosen in the circle menu, handled in the next iteration
    uint32_t e_repeat_at = 0;       // E held down: elapsedMs() when it ends the next turn (0 = E not held)
    int e_hold_monsters = 0, e_hold_damage = 0;  // visible monsters / damage counter when E was pressed
    // auto-walk to a clicked field (path from find_walk_path); stops on a key, a click, a new monster or damage
    std::vector<std::pair<int, int>> walk_path;
    size_t walk_next     = 0;
    int walk_monsters    = 0, walk_damage = 0;
    std::string walk_map;  // map the path belongs to (a portal ends the walk)
    auto stop_walk       = [&]() {
        walk_path.clear();
        walk_next = 0;
    };

    try
    {
        while (program_ends == 0)
        {
            p.examineKeyboard();
            character_moved = 0;
            dx = dy = 0;
            // key picked in the circle menu (last iteration); counts as pressed for this iteration
            const int menu_key = radial_key;
            radial_key         = 0;
            auto pushed        = [&](int key) { return p.keyPushed(key) || menu_key == key; };
            if (menu_key != 0)
                key_lock = 0;  // no physical key involved, so no key release would ever unlock it

            // ---- main menu
            if (goto_main_menu == 1)
            {
                update_screen = 1;
                goto_main_menu = 0;
                game_paused = 0;
                program_ends = 0;
                character_died_flag = 0;
                std::string choice;
                if (editor_test_running)
                {
                    // test game over (ESC or death): back into the level editor, the real savegame is used again
                    editor_test_running = 0;
                    set_save_dir(save_slot_dir(preferences.save_slot));
#ifdef BUILD_MAPEDITOR
                    choice = level_editor(true) ? EDITOR_TEST_CHOICE : main_menu();
#else
                    choice = main_menu();
#endif
                }
                else
                    choice = main_menu();
                if (choice == EDITOR_TEST_CHOICE)
                {
#ifdef BUILD_MAPEDITOR
                    if (program_ends == 0)
                    {
                        start_editor_test_game();
                        editor_test_running = 1;
                    }
#endif
                }
                else if (choice == message_list[MESSAGE_MENU_SPLASH_NEW_GAME])
                {
                    if (program_ends == 0)
                    {
                        delete_savegame();
                        clear_message_log();
                        init_character(current_character);
                        experience(3, 1);
                        character_gets_starting_equipment();
                        load_map(current_map, res_path("maps/" + file_part(current_character.map_filename)));
                        save_character(current_character, save_path("character.xml"));
                        save_map(current_map, save_path(file_part(current_map.filename)));
                    }
                }
                else if (choice == message_list[MESSAGE_MENU_SPLASH_CONTINUE_GAME])
                {
                    if (program_ends == 0)
                    {
                        load_character(current_character, save_path("character.xml"));
                        load_map(current_map, save_path(file_part(current_character.map_filename)));
                    }
                }
                else if (choice == message_list[MESSAGE_MENU_SPLASH_EXIT])
                    program_ends = 1;
                if (program_ends)
                    break;
            }

            // ---- escape: back to the main menu
            if (p.keyReleased(pb::K_ESCAPE) || menu_key == pb::K_ESCAPE)
            {
                leave_to_menu_screen();
                save_map(current_map, save_path(file_part(current_map.filename)));
                save_character(current_character, save_path("character.xml"));
                goto_main_menu = 1;
                game_paused = 1;
            }

            // ---- ALT-X ends the program without saving
            if (p.keyPushed(pb::K_LEFT_ALT) && p.keyPushed(pb::letterKey('X')))
                program_ends = 1;

            // ---- movement keys
            auto steer = [&](int action, int ddx, int ddy, int facing)
            {
                if (p.keyPushed(key_binding[action].keycode) && game_paused == 0)
                {
                    if (movement_left() > 0)
                    {
                        dx = ddx;
                        dy = ddy;
                    }
                    current_character.facing = facing;
                    update_screen = 1;
                }
            };
            steer(ACTION_UP, 0, -1, 0);
            steer(ACTION_DOWN, 0, 1, 2);
            steer(ACTION_RIGHT, 1, 0, 1);
            steer(ACTION_LEFT, -1, 0, 3);

            // ---- touch / mouse on the map: walk towards the pointer
            // (map view is 13x13 tiles of 32px at the top-left, the character sits on tile 6/6)
            // A click/tap steps one field; while the button/finger stays down the character keeps
            // walking field by field towards the current pointer position, like a held arrow key.
            // Only presses that started here count, so a click held over from a menu doesn't walk.
            // A click/tap gives exactly one step; only after holding for kMouseRepeatMs does the
            // character keep walking (otherwise a normal click, still held during the ~250 ms step
            // animation, produced a second step).
            constexpr uint32_t kMouseRepeatMs = 450;
            bool mouse_step = false;
            const bool clicked = p.takeClick();
            if (clicked)
            {
                mouse_walk       = 1;  // also catches a quick tap that was already released again
                mouse_walk_start = p.elapsedMs();
                mouse_step       = true;
            }
            else if (mouse_walk && p.mouseLeft() && p.elapsedMs() - mouse_walk_start >= kMouseRepeatMs)
                mouse_step = true;
            // a key ends the auto-walk (arrow keys then steer as usual)
            if (!walk_path.empty() && p.keyPushed(pb::K_ALL))
                stop_walk();
            // click on a field further away than one step: walk there along the shortest known path
            if (clicked && game_paused == 0 && dx == 0 && dy == 0)
            {
                stop_walk();
                const int mx = p.mouseX(), my = p.mouseY();
                if (mx >= 0 && mx < 13 * 32 && my >= 0 && my < 13 * 32)
                {
                    int vx, vy;  // the map is drawn zoomed
                    map_view_point(mx, my, vx, vy);
                    const int tx = current_character.xpos + map_view_field(vx) - 6,
                              ty = current_character.ypos + map_view_field(vy) - 6;
                    if (std::abs(tx - current_character.xpos) + std::abs(ty - current_character.ypos) > 1)
                    {
                        walk_path = find_walk_path(tx, ty);
                        if (!walk_path.empty())
                        {
                            walk_next     = 0;
                            walk_monsters = visible_monster_count();
                            walk_damage   = damage_taken_counter;
                            walk_map      = current_map.filename;
                            mouse_walk    = 0;  // no extra step towards the pointer
                            mouse_step    = false;
                        }
                    }
                }
            }
            if (!walk_path.empty())
                mouse_step = false;  // holding the button doesn't steer while walking a path
            if (mouse_step && game_paused == 0 && dx == 0 && dy == 0)
            {
                int mx = p.mouseX(), my = p.mouseY();
                if (mx >= 0 && mx < 13 * 32 && my >= 0 && my < 13 * 32)
                {
                    int ox = mx - (6 * 32 + 16), oy = my - (6 * 32 + 16);
                    const int half = (int)(16 * p.mapZoom());  // the character's field, zoomed
                    if (std::abs(ox) > half || std::abs(oy) > half)  // the character itself opens the circle menu (below)
                    {
                        int ddx = 0, ddy = 0, facing;
                        if (std::abs(ox) >= std::abs(oy))
                        {
                            ddx    = ox > 0 ? 1 : -1;
                            facing = ox > 0 ? 1 : 3;
                        }
                        else
                        {
                            ddy    = oy > 0 ? 1 : -1;
                            facing = oy > 0 ? 2 : 0;
                        }
                        if (movement_left() > 0)
                        {
                            dx = ddx;
                            dy = ddy;
                        }
                        current_character.facing = facing;
                        update_screen            = 1;
                    }
                }
            }

            // ---- next step of the auto-walk
            if (!walk_path.empty() && game_paused == 0 && dx == 0 && dy == 0 && turn_ends == 0)
            {
                const int seen_now = visible_monster_count();
                const bool moved_as_planned =
                    walk_next == 0 || (walk_path[walk_next - 1].first == current_character.xpos &&
                                       walk_path[walk_next - 1].second == current_character.ypos);
                if (walk_next >= walk_path.size() || !moved_as_planned || current_map.filename != walk_map)
                    stop_walk();  // arrived, blocked, attacked instead of moving, or went through a portal
                else if (seen_now > walk_monsters || damage_taken_counter != walk_damage)
                {
                    stop_walk();
                    message(seen_now > walk_monsters ? tr("A monster comes into view!", "Ein Monster taucht auf!")
                                                     : tr("You are hurt - you stop.", "Du wirst verletzt und bleibst stehen."),
                            "", rgb(255, 255, 0));
                    update_screen = 1;
                }
                else if (movement_left() <= 0)
                    stop_walk();
                else
                {
                    walk_monsters      = std::min(walk_monsters, seen_now);  // one leaving and another coming counts
                    const auto [nx, ny] = walk_path[walk_next++];
                    dx = nx - current_character.xpos;
                    dy = ny - current_character.ypos;
                    if (std::abs(dx) + std::abs(dy) != 1)
                    {
                        dx = dy = 0;
                        stop_walk();
                    }
                    else
                    {
                        current_character.facing = dx > 0 ? 1 : dx < 0 ? 3 : dy > 0 ? 2 : 0;
                        update_screen            = 1;
                    }
                }
            }

            // ---- click/tap on the character (or Tab): circle menu with the action keys.
            // Also works while paused, so "OK" is reachable without a keyboard.
            if (const int half = (int)(16 * p.mapZoom());
                clicked && std::abs(p.mouseX() - (6 * 32 + 16)) <= half && std::abs(p.mouseY() - (6 * 32 + 16)) <= half)
            {
                mouse_walk    = 0;
                radial_key    = radial_menu();
                update_screen = 1;
            }
            else if (p.keyPushed(pb::K_TAB) && key_lock == 0)
            {
                wait_all_keys_released();
                radial_key    = radial_menu();
                update_screen = 1;
            }

            // ---- click/tap on the message bar bottom left (item icon + "An item lies here on the ground")
            // picks up the items on the character's field, same as the P key
            if (clicked && game_paused == 0 && p.mouseY() >= 26 * 16 && p.mouseX() < 13 * 32)
            {
                bool item_here = false;
                for (const auto& it : item_on_map)
                    if (it.xpos == current_character.xpos && it.ypos == current_character.ypos)
                        item_here = true;
                if (item_here)
                {
                    mouse_walk = 0;
                    pickup_items(current_character.xpos, current_character.ypos);
                    key_lock      = 0;  // mouse/touch only: no key release would unlock it
                    update_screen = 1;
                }
            }

            if (!p.mouseLeft())
                mouse_walk = 0;

            if ((dx != 0 || dy != 0) && game_paused == 0)
            {
                update_screen = 1;
                blocked_by_monster = 0;
                int nx = current_character.xpos + dx, ny = current_character.ypos + dy;
                if (nx >= 0 && nx < MAP_DIMENSION_X && ny >= 0 && ny < MAP_DIMENSION_Y)
                {
                    if (field_contains_monster(nx, ny))
                    {
                        blocked_by_monster = 1;
                        if (sneaking_val(1) > 0 && backstabbing_val(1) == 0)
                        {
                            if (rnd(99) >= sneaking_val(1) || monster_is_alerted(nx, ny))
                            {
                                play_sound("oh_no");
                                alert_monster(nx, ny);
                                message(message_list[MESSAGE_MONSTER_NOTICES_YOU], "");
                                turn_ends = 1;
                            }
                            else
                            {
                                blocked_by_monster = 0;
                                play_sound("evasion");
                                message(message_list[MESSAGE_YOU_SNEAK_UNNOTICED_BY], "");
                            }
                        }
                        else
                        {
                            character_attacks_monster(current_map, nx, ny);
                            turn_ends = 1;
                        }
                    }
                    if (blocked_by_monster == 0)
                    {
                        trigger_map_event(current_map, nx, ny);
                        trigger_map_message(current_map, nx, ny);
                        if (field_is_blocked(current_map, nx, ny) == 0)
                        {
                            current_character_change_frame();
                            if (dx > 0 || dy > 0)
                            {
                                current_character.xpos += dx;
                                current_character.ypos += dy;
                                for (int i = 30; i >= 2; i -= SETTING_MAP_SCREEN_SCROLLING_STEP)
                                {
                                    draw_main_screen_complete(current_map, dx * i, dy * i);
                                    current_character_change_frame();
                                }
                            }
                            else
                            {
                                for (int i = 2; i <= 30; i += SETTING_MAP_SCREEN_SCROLLING_STEP)
                                {
                                    draw_main_screen_complete(current_map, std::abs(dx) * i, std::abs(dy) * i);
                                    current_character_change_frame();
                                }
                                current_character.xpos += dx;
                                current_character.ypos += dy;
                            }
                            character_moved = 1;
                        }
                    }
                }
            }

            // ---- character info
            if (pushed(pb::letterKey('C')) && game_paused == 0)
            {
                character_info_screen();
                p.flip();
                game_paused = 1;
            }
            if (pushed(pb::letterKey('U')) && game_paused == 0 && key_lock == 0)
            {
                if (use_power() == 1)
                    turn_ends = 1;
                update_screen = 1;
                key_lock = 1;
            }
            if (pushed(pb::letterKey('P')) && game_paused == 0 && key_lock == 0)
            {
                pickup_items(current_character.xpos, current_character.ypos);
                key_lock = 1;
                update_screen = 1;
            }
            if (pushed(pb::letterKey('I')) && game_paused == 0 && key_lock == 0)
            {
                open_inventory();
                update_screen = 1;
                key_lock = 1;
            }
            if (pushed(pb::letterKey('E')) && game_paused == 0 && key_lock == 0)
            {
                turn_ends = 1;
                fast_turn = 1;  // E = just wait: show the monsters' turn quickly
                update_screen = 1;
                key_lock = 1;
                e_repeat_at = p.elapsedMs() + 400;  // keep holding E: one turn after the other
                e_hold_monsters = visible_monster_count();
                e_hold_damage   = damage_taken_counter;
            }
            else if (e_repeat_at != 0 && game_paused == 0 && turn_ends == 0 && p.elapsedMs() >= e_repeat_at)
            {
                turn_ends = 1;
                fast_turn = 1;
                update_screen = 1;
            }
            if (!p.keyPushed(pb::letterKey('E')) || game_paused != 0)
                e_repeat_at = 0;
#ifndef NDEBUG  // debug builds only: T shuffles the potion pictures (test of the identification)
            if (p.keyPushed(pb::letterKey('T')) && key_lock == 0)
                scramble_item_db_tiles("Potion");
#endif
            // ---- automap / message log
            if (pushed(pb::letterKey('M')) && game_paused == 0 && key_lock == 0)
            {
                stop_walk();
                automap_screen();
                update_screen = 1;
            }
            if (pushed(pb::letterKey('L')) && game_paused == 0 && key_lock == 0)
            {
                stop_walk();
                message_log_screen();
                update_screen = 1;
            }

            // ---- field effects after the character has moved
            if (character_moved == 1 && game_paused == 0)
            {
                if (enter_field() == 1)
                    turn_ends = 1;
                if (detect_hidden_fields() == 1)
                {
                    draw_main_screen_complete(current_map, 0, 0);
                    p.delayMs(1000);
                }
                if (field_is_open_portal(current_map, current_character.xpos, current_character.ypos) == 1)
                {
                    enter_portal();
                    update_screen = 1;
                }
                else if (field_contains_dungeon_entrance(current_character.xpos, current_character.ypos))
                {
                    enter_dungeon();
                    update_screen = 1;
                }
                for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
                {
                    if (ability_db[i].change_per_move != 0)
                        modify_attribute(i, ability_db[i].change_per_move);
                    if (turn_ends == 0 && ability_db[i].turn_ends_if_lower > -32000)
                        if (attribute_current_val(i) < ability_db[i].turn_ends_if_lower)
                            turn_ends = 1;
                }
            }

            // ---- leave paused status
            if ((pushed(pb::K_RETURN) || (clicked && exit_button_hit(p.mouseX(), p.mouseY()))) && game_paused == 1)
            {
                game_paused = 0;
                update_screen = 1;
            }
            if (p.keyReleased(pb::K_ALL))
                key_lock = 0;

            // ---- end of turn
            if (turn_ends == 1)
            {
                for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
                {
                    const auto& db = ability_db[i];
                    if (db.modify_attribute > 0)
                    {
                        int mv = attribute_current_val(i);
                        if (mv != 0)
                        {
                            if (db.modify_divisor > 1)
                                mv = (mv + db.modify_divisor - 1) / db.modify_divisor;
                            if (db.modify_multiplier != 1)
                                mv *= db.modify_multiplier;
                        }
                        if (mv != 0)
                        {
                            modify_attribute(db.modify_attribute, mv);
                            if (!db.modify_sound.empty())
                                play_sound(db.modify_sound);
                            if (!db.modify_animation.empty())
                                animation(db.modify_animation, 6, 6, std::abs(mv));
                        }
                    }
                    if (db.change_per_turn != 0 && rnd(99) < db.change_per_turn_chance)
                        modify_attribute(i, db.change_per_turn);
                    auto& ca = current_character.ability[i];
                    if (ca.power_adjustment != 0 || ca.adjustment_duration != 0)
                    {
                        if (--ca.adjustment_duration < 1)
                        {
                            ca.power_adjustment = 0;
                            ca.adjustment_duration = 0;
                            ca.adjustment_name.clear();
                            ca.adjustment_power_id = 0;
                        }
                    }
                }
                for (int i = 1; i < MAX_NUMBER_OF_POWERS; ++i)
                    if (current_character.power[i].cooldown > 0)
                        current_character.power[i].cooldown = std::max(0, current_character.power[i].cooldown - 1);
                move_all_monster();
                monster_attacks_character(current_character.xpos, current_character.ypos - 1);
                monster_attacks_character(current_character.xpos + 1, current_character.ypos);
                monster_attacks_character(current_character.xpos, current_character.ypos + 1);
                monster_attacks_character(current_character.xpos - 1, current_character.ypos);
                monster_turn_ends();
                spawn_random_monster(current_map);
                for (auto& it : inventory)
                    if (it.equipped == 1 && item_db[it.type].fuel > 0)
                    {
                        it.fuel -= item_db[it.type].fuel_consumed_per_turn;
                        if (it.fuel < 1)
                        {
                            it.fuel = 0;
                            it.equipped = 0;
                            update_equipment_boni_flag = 1;
                        }
                    }
                for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
                    if (ability_db[i].restore_at_end_of_turn == 1)
                        restore_attribute(i);
                turn_ends = 0;
                fast_turn = 0;
                if (e_repeat_at != 0)
                {
                    // held E stops when a monster comes into view or the character got hurt
                    const int seen_now = visible_monster_count();
                    if (seen_now > e_hold_monsters || damage_taken_counter != e_hold_damage)
                    {
                        e_repeat_at = 0;
                        message(seen_now > e_hold_monsters ? tr("A monster comes into view!", "Ein Monster taucht auf!")
                                                           : tr("You are hurt - you stop waiting.",
                                                                "Du wirst verletzt und wartest nicht weiter."),
                                "", rgb(255, 255, 0));
                    }
                    else
                    {
                        e_hold_monsters = std::min(e_hold_monsters, seen_now);
                        e_repeat_at     = p.elapsedMs() + 150;  // short breath between the repeated turns
                    }
                }
                update_screen = 1;
            }

            // ---- death
            if (character_died() && program_ends == 0)
            {
                play_sound("deathcry");
                fade_map_screen_out(current_map);
                draw_game_scene();
                if (preferences.fade_effect == 1)
                    p.box(0, 0, 640, 480, rgb(1, 1, 1), 150);
                p.flip();
                if (startLastPoint == 0)
                    delete_savegame();
                character_died_flag = 1;
                goto_main_menu = 1;
                game_paused = 1;
                update_screen = 0;
            }

            if (update_equipment_boni_flag == 1)
            {
                update_equipment_boni();
                update_equipment_boni_flag = 0;
            }

            // the mouse wheel / pinch changed the map zoom (main thread): draw the map again
            if (const float zoom = p.mapZoom(); zoom != drawn_map_zoom)
            {
                drawn_map_zoom = zoom;
                update_screen  = 1;
            }
            if (update_screen == 1)
            {
                draw_main_screen_complete(current_map, 0, 0);
                update_screen = 0;
            }
            else
                p.delayMs(8);  // nothing drawn this round: don't spin
        }

        if (pb::fileSize(save_path("character.xml")) > 0 && pb::fileSize(save_path(file_part(current_map.filename))) >= 0 &&
            !current_map.filename.empty())
        {
            save_map(current_map, save_path(file_part(current_map.filename)));
            save_character(current_character, save_path("character.xml"));
        }
    }
    catch (const pb::QuitException&)
    {
        // window closed: same behaviour as the original (save and leave)
        if (!editor_active && !current_map.filename.empty() && pb::fileSize(save_path("character.xml")) > 0 &&
            !character_died_flag)
        {
            try
            {
                save_map(current_map, save_path(file_part(current_map.filename)));
                save_character(current_character, save_path("character.xml"));
            }
            catch (...)
            {
            }
        }
    }
    P().requestQuit();
#endif  // BUILD_GAME
}

}  // namespace ll
