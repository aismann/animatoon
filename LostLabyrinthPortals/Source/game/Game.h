// Lost Labyrinth: Portals - shared globals and function declarations
#pragma once

#include <algorithm>
#include <format>
#include <functional>
#include <list>
#include <string>
#include <vector>

#include "BuildConfig.h"  // BUILD_GAME / BUILD_MAPEDITOR / BUILD_MONSTEREDITOR / BUILD_MESHEDITOR
#include "game/Types.h"
#include "pb/MonsterModel.h"

namespace ll
{

using pb::rgb;
using pb::rnd;

inline pb::Platform& P()
{
    return pb::Platform::get();
}

// ---------------------------------------------------------------- global state (see constants.pb)
extern const char* version_number;
extern std::string program_title;
extern char_struct current_character;
extern map_struct current_map;
extern preferences_struct preferences;
extern message_struct message_;
extern std::list<map_event_struct> map_event;
extern std::list<map_transformation_struct> map_transformation;
extern std::vector<ability_db_struct> ability_db;
extern int program_ends;
extern std::list<monster_struct> monster;
extern std::list<monster_corpse_struct> monster_corpse;  // dying DrawNode monsters (death animation)
extern std::vector<monster_type_db_struct> monster_type_db;
extern std::vector<key_binding_struct> key_binding;
extern std::vector<power_db_struct> power_db;
extern std::list<item_in_inventory_struct> inventory;
extern std::vector<item_db_struct> item_db;
extern std::list<item_on_map_struct> item_on_map;
extern std::list<dungeon_struct> dungeon_on_map;
extern std::list<map_web_struct> map_web;  // spider webs of the current map (see Types.h)
extern std::vector<std::string> message_list;
extern int silhouette;
extern int startLastPoint;
extern int item_identification_global;
extern int wWidth, wHeight;
extern int sheets[SPRITE_COUNT];
extern int tile_columns[SPRITE_COUNT];  // columns of 32x32 tiles in the sheet

// ---------------------------------------------------------------- paths
std::string res_path(const std::string& rel);   // read-only game data (Content/...)
std::string save_path(const std::string& rel);  // savegame dir (writable)
std::string save_slot_dir(int slot);            // "savegame" for slot 1, "savegame_<n>" for the others
std::string tr(const char* en, const char* de);  // text in the current language (English / Deutsch)

// ---------------------------------------------------------------- misc (misc.pb)
bool compare_string_lists(const std::string& a, const std::string& b, char sep = '|');
std::string add_string_list(std::string list, const std::string& add, char sep = '|');
std::string replace_string(std::string s, const std::string& what, const std::string& with, bool nocase = false);
[[noreturn]] void error_message(const std::string& msg);
template <class... Args>
[[noreturn]] void error_message(std::format_string<Args...> fmt, Args&&... args)
{
    error_message(std::format(fmt, std::forward<Args>(args)...));
}
std::string yes_no_attr(const pb::XmlNode& n, const char* a);

// ---------------------------------------------------------------- preferences / messages / sound
void reset_key_bindings();
void load_preferences();
void save_preferences();
void load_message_list();
void load_sound();
void play_sound(const std::string& name);
void update_music();                              // starts/stops the background music after preferences.music
std::vector<std::string> available_languages();  // languages found in data/messages.xml
void apply_language();                            // reloads all texts after preferences.language changed

// ---------------------------------------------------------------- graphics (graphics.pb)
void load_sprites();
void draw_sheet_tile(int sheet, int tile, float x, float y, bool transparent = true, int alpha = 255);
void draw_map_tile(const map_struct& map, int tile, float x, float y, bool transparent = true);
void draw_frame_main_screen();
void draw_map_screen(map_struct& map, int x_offset = 0, int y_offset = 0, int fade = 0);
void draw_character(int y_offset = 0);
// ---- map zoom (mouse wheel / pinch on the map screen, see pb::Platform::mapZoom)
// everything drawn in map coordinates (tiles, monsters, player, effects, cursor) goes inside a map_zoom_scope
struct map_zoom_scope
{
    map_zoom_scope();
    ~map_zoom_scope();
    map_zoom_scope(const map_zoom_scope&)            = delete;
    map_zoom_scope& operator=(const map_zoom_scope&) = delete;
};
// screen point (mouse) -> point of the unzoomed 416 x 416 map view
void map_view_point(int sx, int sy, int& mx, int& my);
int map_view_field(int v);  // map view point -> field 0..12 (6 = player), also outside when zoomed out
int map_view_tiles();       // fields drawn on each side of the player (6 unzoomed, more when zoomed out)
void current_character_change_frame();
void character_attack_animation();  // 3D player: show the sword strike (preferences.models_3d)
void draw_right_panel();
void draw_main_screen_complete(map_struct& map, int x_offset = 0, int y_offset = 0, int fade = 0,
                               int char_y_offset = 0);
void draw_game_scene();  // map + frame + panel + character (no flip)
void message(const std::string& line1, const std::string& line2, uint32_t color = 0xffffff, int tile = -1,
             int tile_type = 0, int display_for = 2000);
void fade_map_screen_out(map_struct& map);
void fade_map_screen_in(map_struct& map);
void draw_standard_frame(const std::string& title, const std::string& subtitle = "");
std::string shorten_text(std::string text, int width, const std::string& append = "...");
int wrap_text(int x, int y, const std::string& text, int width, int height = 16, uint32_t color = 0xffffff);
void screenshot(const std::string& filename);
void blink_cursor(cursor_struct& c);
void reset_cursor(cursor_struct& c);
void cursor_select_field(cursor_struct& c, int range = 2);
void star_sprite_animation(int star_sprite = 0, int x = 6, int y = 6, int number_of_stars = 7, int mixed = 0,
                           int second_star_sprite = 0);
void star_circle_animation(int star_sprite = 0, int x = 6, int y = 6);
void missile_animation(int tile, int source_x, int source_y, int destination_x, int destination_y);
void display_tile_animation(int tile, int type = 0, int x = 6, int y = 6, int display_number = 0, int number = 0);
void display_tile_flood_animation(int tile);
void animation(const std::string& name, int x = 6, int y = 6, int animation_parameter = 0);
void draw_text_centered_number(int x, int y, const std::string& text);  // damage numbers on a tile
std::string ability_value_display(int id);
std::string ability_expanded_value_display(int id);

// ---------------------------------------------------------------- menu (menu.pb)
struct menu_struct
{
    int x = 0, y = 0, width = 0, entry_height = 0, padding = 2, spacing = 4;
    int selected_entry = 0;
    int number_of_entries = 0;
    uint32_t color = 0xffffff;
    int use_mouse = 0;
    int mouse_x = 0, mouse_y = 0, mouse_over_entry = -1;
    std::vector<std::string> menu_entry;
    int menu_open = 1;
    int border = 0, entry_border = 1;
    int font = 0;
    int entry_highlight = 0;
    uint32_t entry_highlight_color1 = 0, entry_highlight_color2 = 0;
};
void reset_menu(menu_struct& m);
void menu_reset_entries(menu_struct& m);
int add_menu_entry(menu_struct& m, const std::string& option);
void menu_auto_set(menu_struct& m);
void display_menu(menu_struct& m);
std::string main_menu();
// close button ("X") of the game menus, top right corner of the map area (free of the controller buttons);
// a click/tap on it works like Esc
constexpr int EXIT_BUTTON_X = 382, EXIT_BUTTON_Y = 2, EXIT_BUTTON_W = 32, EXIT_BUTTON_H = 24;
void draw_exit_button();
bool exit_button_hit(int x, int y);
constexpr int OK_BUTTON_X = EXIT_BUTTON_X - 48, OK_BUTTON_W = 42;  // left of the close button
void draw_ok_button();
bool ok_button_hit(int x, int y);

// ---------------------------------------------------------------- map (map_handling.pb)
void reset_tile_type_db(tileset_struct& ts);
void load_tile_type_definition(tileset_struct& ts);
void reset_tileset(tileset_struct& ts);
void load_tileset(tileset_struct& ts);
int read_map_tile_type(const map_struct& m, int x, int y);
bool random_field(map_struct& m, coordinates_struct& c, int tile_type = -1, int limit_x = MAP_DIMENSION_X,
                  int limit_y = MAP_DIMENSION_Y);
void set_map_tile_type(map_struct& m, int x, int y, int tile_type);
void set_map_portal(map_struct& m, int x, int y, const std::string& file = "", int tx = 0, int ty = 0);
void set_map_message(map_struct& m, int x, int y, const std::string& l1, const std::string& l2, int tile = 0);
void set_map_event(map_struct& m, int x, int y, const std::string& ev, int xp = 0);
void set_map_power_used(map_struct& m, int x, int y, const std::string& p);
void add_map_power_used(map_struct& m, int x, int y, const std::string& p);
void set_map_visited(map_struct& m, int x, int y, int v = 1);
void set_map_hidden(map_struct& m, int x, int y, int h = 1);
std::string read_map_message_line1(const map_struct& m, int x, int y);
std::string read_map_message_line2(const map_struct& m, int x, int y);
int read_map_message_tile(const map_struct& m, int x, int y);
std::string read_map_event(const map_struct& m, int x, int y);
int read_map_event_xp(const map_struct& m, int x, int y);
std::string read_map_power_used(const map_struct& m, int x, int y);
int read_map_if_power_used(const map_struct& m, int x, int y, const std::string& power);
int read_map_visited(const map_struct& m, int x, int y);
int read_map_hidden(const map_struct& m, int x, int y);
int event_triggered(const std::string& ev);
int event_xp(const std::string& ev);
int field_contains_transformation(int x, int y);
int trigger_map_message(map_struct& m, int x, int y);
std::string read_map_portal_mapfilename(const map_struct& m, int x, int y);
int read_map_portal_target_x(const map_struct& m, int x, int y);
int read_map_portal_target_y(const map_struct& m, int x, int y);
int field_is_blocked(const map_struct& m, int x, int y);
int field_is_blocked_for_monster(const map_struct& m, int x, int y, int monster_type);
int field_blocks_flight(const map_struct& m, int x, int y);
int field_is_open_portal(const map_struct& m, int x, int y);
int field_contains_dungeon_entrance(int x, int y);
void fill_map(map_struct& m, int tile_type);
int most_used_tile(const map_struct& m);
int add_map_event(const std::string& ev, int triggered = 0, int xp = 0);
void build_map_event_list(map_struct& m, int include_transformation_events = 1);
int add_map_transformation(const map_transformation_struct& t);
void trigger_map_transformation(map_struct& m, const std::string& ev);
int trigger_map_event(map_struct& m, int x, int y);
void reset_map(map_struct& m);
void load_map(map_struct& m, const std::string& path, bool load_tileset_ = true);
void save_map(map_struct& m, const std::string& path);
// spider webs: style names for the XML, random placement of <web random="yes"> entries, drawing
std::string web_style_name(int style);
std::string web_anchor_name(const map_web_struct& w);  // "center", "top_left" ... or "random"
void web_anchor_from_name(const std::string& s, map_web_struct& w);
std::string web_thickness_name(int thickness);  // "thin", "medium", "thick", "random"
int web_thickness_from_name(const std::string& s);
int web_style_from_name(const std::string& s);
uint32_t new_web_seed();
void place_random_webs(map_struct& m);
const map_web_struct* web_at(int x, int y);  // web covering the field, nullptr = none
void draw_web(const map_web_struct& w, float x, float y, int alpha = 255);  // x, y = top left of field left() / top()
void create_dungeon_level(map_struct& m, const dungeon_struct& d);
void enter_portal();
int enter_field();
void enter_dungeon();
int current_light_radius();
int detect_hidden_fields();
std::string file_part(const std::string& p);

// ---------------------------------------------------------------- character (character.pb)
void init_character(char_struct& c);
void reset_ability(ability_db_struct& a);
void ability_db_resolve_names();
void load_abilities_db();
void save_character(char_struct& c, const std::string& path);
void load_character(char_struct& c, const std::string& path);
int attribute_cap(int id);
int attribute_max_val(int id, int cap = 1, int power_adj = 1, int item_adj = 1);
int attribute_current_val(int id, int cap = 1, int power_adj = 1, int item_adj = 1);
std::string ability_bonus_text(int id);
int ability_capped(int id, int bonus = 0);
int ability_available(int id);
void character_info_screen();  // draws (caller flips)
int abilities_available_for_xp();
int experience_screen(int selected_entry, int number_of_entries, int offset, const std::string& title,
                      uint32_t selected_entry_color = 0x500000);
void experience(int experience_points = 1, int game_start = 0);
void delete_savegame();
int restore_attribute(int id);
void reduce_ability(int id, int value, int negative_value_allowed = 0);
int increase_attribute(int id, int value);
int modify_attribute(int id, int value);
int modify_buffer_attribute(int id, int value);
int character_died();
int random_damage_in_melee();
int defense_in_melee();
int character_damage_buffer(int damage);
void character_takes_damage(int value, const std::string& game_end_message = "");
int sneaking_val(int only_when_activated = 0);
int backstabbing_val(int only_when_activated = 0);
int perception_val(const std::string& tile_class);
void update_abilities_adjustment_other();
int movement_left();
int armor_protection();
int random_armor_protection();

// ---------------------------------------------------------------- monsters (monster.pb)
void reset_monster_type(monster_type_db_struct& m);
void load_monster_db();
int field_contains_monster(int x, int y);
int add_monster(map_struct& m, const monster_struct& nm);
void clear_selected_monster();
int kill_monster(int kill_selected = 0);
// DrawNode monsters: kind (pb::CreatureId) of a monster type, -1 = normal sprite from monster.png,
// and the look (variant) within that kind
int creature_kind(int monster_type);
int creature_variant(int monster_type);
void set_monster_pose(monster_struct& m, pb::CreaturePose pose);
int facing_towards(int dx, int dy, int fallback);
void character_attacks_monster(map_struct& m, int x, int y);
void monster_attacks_character(int x, int y);
int random_monster_type(int max_level = 99999);
int place_random_monster(map_struct& m, int max_level = 99999);
int spawn_random_monster(map_struct& m);
// ---------------------------------------------------------------- extras (Extras.cpp)
// message log: every message() is kept (newest last), L shows it
struct log_entry_struct
{
    std::string line1, line2;
    uint32_t color = 0xffffff;
};
void log_message(const std::string& line1, const std::string& line2, uint32_t color);
void clear_message_log();
void message_log_screen();
// automap: fields the character has seen (light radius, view), M shows them
void set_map_seen(map_struct& m, int x, int y);
int read_map_seen(const map_struct& m, int x, int y);
void update_automap_seen();  // marks the fields around the character that are lit / in view
void automap_screen();
// monsters the character can see right now (view + light radius); used to stop auto-walk / held E
int visible_monster_count();
extern int damage_taken_counter;  // +1 every time the character takes damage
// walk along a path (BFS over seen, free fields) to the clicked field; empty = no path
std::vector<std::pair<int, int>> find_walk_path(int tx, int ty);
// savegame slots: main menu "Save slot"
void save_slot_screen();
// character screen: equipped items next to the body outline
void draw_equipment_on_body(float bx, float by, float bw, float bh);
void draw_body_condition(float x, float y);  // hunger / thirst bars and active conditions (character screen)

void move_all_monster();  // all monsters move at once, their slide animations run together
// 1 while a turn ended with the E key is processed: monster moves / attacks / effects are shown faster
extern int fast_turn;
int turn_delay(int ms);  // ms, or a quarter of it in a fast turn
// monster editor models: registers every monsters/*.xml of the resource store as monster type (called by
// load_monster_db) / one model (editor after saving); returns the monster type id or 0
void load_custom_monsters();
int register_custom_monster(const pb::mon::Model& m);
int custom_monster_type(const std::string& model_name);  // monster type of a model, 0 = none
void monster_editor();  // MonsterEditor.cpp, main menu "Monster Editor"
void mesh_editor();     // MeshEditor.cpp, main menu "Mesh Editor"
void monster_turn_ends();
int alert_monster(int x, int y);
int monster_is_alerted(int x, int y);
int monster_adjust_damage(int monster_type, int damage, const std::string& damage_class,
                          const std::string& affects_only = "");

// ---------------------------------------------------------------- powers (powers.pb)
void reset_power(power_db_struct& p);
void load_power_db();
void powers_db_resolve_names();
int power_available(int power_id, int gain_attribute = 0, int gain_bonus = 0);
void learn_map_powers();  // the character keeps the powers listed in current_map.powers for good
int use_power();
int power_strength(int id);
void use_power_effect(int power_id);

// ---------------------------------------------------------------- items (items.pb)
void load_item_db();
void item_db_resolve_names();
void scramble_item_db_tiles(const std::string& cls);
int number_of_equipped_items(const std::string& cls);
void update_equipment_boni();
void open_inventory();
void character_gets_item(int type, int amount = 1, int fuel = -1, int magic_bonus = -1);
int character_loses_items(int amount_lost = 1, int all = 0);
void character_gets_starting_equipment();
int pickup_items(int x, int y);
int number_of_item_types();
int magic_bonus();
int random_item_type(int rarity = 5, const std::string& cls = "", int artefact = 0);
void add_random_item(int x, int y, int rarity = 5, const std::string& cls = "");

// ---------------------------------------------------------------- level editor (Editor.cpp)
// main_menu() returns this when the level editor asked for a test game (map / start field in editor_test_*)
extern const char* const EDITOR_TEST_CHOICE;
extern std::string editor_test_map;
extern int editor_test_x, editor_test_y;
extern int editor_active;  // 1 while the editor owns the map globals (no savegame writes on quit)
void set_save_dir(const std::string& dir);  // "savegame" (default) or "savegame_test" (editor test games)
const std::string& save_dir();
void editor_apply_overrides();  // maps saved by the editor where the bundled files are read-only (Android)
// runs the editor; resume = come back from a test game. Returns true if a test game should start.
bool level_editor(bool resume);
void start_editor_test_game();  // character + map for the test game (after level_editor() returned true)
// dialogs of the level editor, also used by the monster editor
bool editor_text_input(const std::string& title, std::string& value);
int editor_ask(const std::string& question, bool with_cancel);  // 0 yes, 1 no, 2 cancel
int editor_choose(const std::string& title, const std::vector<std::string>& entries);  // index or -1
void editor_button(int x, int y, int w, int h, const std::string& label, bool active = false, bool enabled = true);

// ---------------------------------------------------------------- game thread entry
void game_main();  // runs the whole game (blocking); throws pb::QuitException on exit

}  // namespace ll
