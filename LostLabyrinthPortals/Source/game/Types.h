// Lost Labyrinth: Portals - data structures (port of constants.pb)
#pragma once

#include <array>
#include <cstdint>
#include <list>
#include <string>
#include <vector>

#include "pb/Platform.h"
#include "pb/Xml.h"

namespace ll
{

// ---------------------------------------------------------------- constants
constexpr int MAP_DIMENSION_X = 50;
constexpr int MAP_DIMENSION_Y = 50;
constexpr int MAX_NUMBER_OF_TILE_TYPES = 500;
constexpr int MAX_NUMBER_OF_ATTRIBUTES_MODIFIED_BY_TILE = 3;
constexpr int MAX_NUMBER_OF_ABILITIES = 255;
constexpr int MAX_NUMBER_OF_ATTRIBUTE_BONI = 10;
constexpr int MAX_NUMBER_OF_ABILITY_CAPS = 3;
constexpr int MAX_NUMBER_OF_ABILITY_REQUIREMENTS = 3;
constexpr int MAX_NUMBER_OF_ABILITY_DISPLAYS = 5;
constexpr int MAX_NUMBER_OF_ABILITY_ADJUSTMENTS = 5;
constexpr int MAX_NUMBER_OF_ABILITY_STARTING_EQUIPMENT = 3;
constexpr int MAX_NUMBER_OF_POWERS = 255;
constexpr int MAX_NUMBER_OF_POWER_REQUIREMENTS = 3;
constexpr int MAX_NUMBER_OF_MONSTER_TYPES = 300;
constexpr int MAX_NUMBER_OF_MONSTER_AFFLICTIONS = 5;
constexpr int MAX_NUMBER_OF_ITEMS = 255;
constexpr int MAX_NUMBER_OF_ITEM_ABILITY_BONI = 5;
constexpr int MAX_NUMBER_OF_ITEM_UNEQUIP_CLASSES = 5;
constexpr int MAX_NUMBER_OF_MESSAGES = 81;
constexpr int MAX_SAVE_SLOTS = 5;
constexpr int SETTING_MAP_SCREEN_SCROLLING_STEP = 2;
constexpr int INVENTORY_ROWS = 6;
constexpr int INVENTORY_COLUMNS = 6;
constexpr int TILE_ITEM_EQUIPPED = 47;
constexpr int TILE_STANDARD_GOLD = 9;
constexpr int TILE_STANDARD_SANCTUM = 140;
constexpr int TILE_STANDARD_NEXUS = 141;
constexpr int EXPERIENCE_SCREEN_ABILITIES_LEFT_BORDER = 56;
constexpr int EXPERIENCE_SCREEN_ABILITIES_TOP_BORDER = 52;
constexpr int EXPERIENCE_SCREEN_ABILITIES_ON_SCREEN = 11;

// message ids
enum Msg
{
    MESSAGE_NULL = 0,
    MESSAGE_CHARACTER_INFO,
    MESSAGE_PRESS_RETURN_TO_LEAVE,
    MESSAGE_NOT_AVAILABLE,
    MESSAGE_CAPPED,
    MESSAGE_CURRENT_VALUE,
    MESSAGE_CAPPED_AT,
    MESSAGE_REQUIRED,
    MESSAGE_NEW_POWER,
    MESSAGE_YOU_GAIN_SOME_EXPERIENCE,
    MESSAGE_CHOOSE_STARTING_ABILITIES,
    MESSAGE_STRENGTH,
    MESSAGE_DURATION,
    MESSAGE_INVENTORY,
    MESSAGE_ITEMS,
    MESSAGE_AMOUNT,
    MESSAGE_WEIGHT,
    MESSAGE_POUND,
    MESSAGE_DROP,
    MESSAGE_CANCEL,
    MESSAGE_EQUIPMENT_LIMIT_REACHED,
    MESSAGE_PICKUP_ITEMS,
    MESSAGE_NO_ITEMS_TO_PICKUP,
    MESSAGE_PICKUP_AN_ITEM,
    MESSAGE_PICKUP_SOME_ITEMS,
    MESSAGE_LEVEL,
    MESSAGE_AN_ITEM_LIES_ON_THE_GROUND,
    MESSAGE_SOME_ITEMS_LIE_ON_THE_GROUND,
    MESSAGE_ENTER_DUNGEON,
    MESSAGE_MENU_SPLASH_NEW_GAME,
    MESSAGE_MENU_SPLASH_CONTINUE_GAME,
    MESSAGE_MENU_SPLASH_EXIT,
    MESSAGE_ITEM_MENU_UNEQUIP,
    MESSAGE_ITEM_MENU_EQUIP,
    MESSAGE_ITEM_MENU_DROP_ALL,
    MESSAGE_USE_A_POWER,
    MESSAGE_SUCCESS_CHANCE,
    MESSAGE_COST,
    MESSAGE_RANGE,
    MESSAGE_RANGE_SELF,
    MESSAGE_RANGE_TOUCH,
    MESSAGE_RANGE_SIGHT,
    MESSAGE_MONSTER_NOTICES_YOU,
    MESSAGE_YOU_SNEAK_UNNOTICED_BY,
    MESSAGE_YOU_WERE_KILLED_BY,
    MESSAGE_SUCCESSFUL_BACKSTAB,
    MESSAGE_INSUFFICIENT_POWER_RESOURCE,
    MESSAGE_INSUFFICIENT_POWER_RESOURCE2,
    MESSAGE_COOLDOWN_TOO_HIGH,
    MESSAGE_COOLDOWN,
    MESSAGE_MONSTER_REGENERATES,
    MESSAGE_MONSTER_IS_IMMUNE_VS_POWER,
    MESSAGE_MONSTER_ALREADY_AFFECTED_BY_POWER,
    MESSAGE_MONSTER_HAS_RESISTED,
    MESSAGE_UNIDENTIFIED_ITEM,
    // main menu: settings / help / credits (messages.xml ids 55..70)
    MESSAGE_MENU_SPLASH_SETTINGS,
    MESSAGE_MENU_SPLASH_HELP,
    MESSAGE_MENU_SPLASH_CREDITS,
    MESSAGE_SETTINGS_TITLE,
    MESSAGE_SETTINGS_MUSIC,
    MESSAGE_SETTINGS_SFX,
    MESSAGE_SETTINGS_LANGUAGE,
    MESSAGE_ON,
    MESSAGE_OFF,
    MESSAGE_BACK,
    MESSAGE_HELP_TITLE,
    MESSAGE_HELP_TEXT,
    MESSAGE_CREDITS_TITLE,
    MESSAGE_CREDITS_TEXT,
    MESSAGE_SETTINGS_HINT,
    MESSAGE_TEXT_SCREEN_HINT,
    MESSAGE_SETTINGS_CONTROLLER,  // id 71: on-screen controller buttons on/off
    MESSAGE_POWER_MARK,           // id 72: power menu popup "Mark"
    MESSAGE_POWER_UNMARK,         // id 73: power menu popup "Unmark"
    MESSAGE_MENU_SPLASH_EDITOR,   // id 74: main menu "Map Editor"
    MESSAGE_SETTINGS_DRAW_MODE,   // id 75: settings "Drawing mode" (DrawNode / Sprite / SpritePolygon)
    MESSAGE_MENU_SPLASH_MONSTER_EDITOR,  // id 76: main menu "Monster Editor"
    MESSAGE_SETTINGS_SPRITE_FILTER,      // id 77: settings "Sprite filter" (Normal / xBRZ 2x / 3x / 4x)
    MESSAGE_MENU_SPLASH_SAVE_SLOT,       // id 78: main menu "Save slot"
    MESSAGE_MENU_SPLASH_MESH_EDITOR,     // id 79: main menu "Mesh Editor"
    MESSAGE_SETTINGS_MODELS_3D           // id 80: settings "3D models" (on / off)
};

// sprite sheets (ids into pb::Platform sheets, filled by load_sprites())
enum SheetId
{
    SPRITE_Characters,
    SPRITE_Frame,
    SPRITE_ABILITIES,
//    SPRITE_SPLASH,
    SPRITE_MONSTER,
    SPRITE_MOUSEPOINTER,
    SPRITE_BLOOD,
    SPRITE_POWERS,
    SPRITE_CURSOR,
    SPRITE_STARS,
    SPRITE_MISSILES,
    SPRITE_LIGHT1,  // .. SPRITE_LIGHT1 + 6
    SPRITE_LIGHT7 = SPRITE_LIGHT1 + 6,
    SPRITE_ITEMS,
    SPRITE_FX,
    SPRITE_SILHOUETTE,
    SPRITE_BACKGROUND,
    SPRITE_COUNT
};

// fx tiles
constexpr int SPRITE_FX_GREY_BOX = 0;
constexpr int SPRITE_FX_CLOUD_RED = 1;
constexpr int SPRITE_FX_CLOUD_GREEN = 2;
constexpr int SPRITE_FX_CLOUD_BLUE = 3;
constexpr int SPRITE_FX_BLOOD_SKULL = 4;
constexpr int SPRITE_FX_MAGIC_SHIELD = 5;
constexpr int SPRITE_FX_RAGE = 6;
constexpr int SPRITE_FX_FIRE = 7;
constexpr int SPRITE_FX_WIND = 8;
constexpr int SPRITE_FX_CROSS = 9;
// missile tiles
constexpr int SPRITE_MISSILE_RED_BALL = 0;
constexpr int SPRITE_MISSILE_BLUE_BALL = 1;
constexpr int SPRITE_MISSILE_GREEN_BALL = 2;
constexpr int SPRITE_MISSILE_PURPLE_BALL = 3;
constexpr int SPRITE_MISSILE_LIGHTNING = 4;
constexpr int SPRITE_MISSILE_BLUE_LIGHTNING = 5;

// actions / key bindings
enum Action
{
    ACTION_TEST,
    ACTION_EXIT,
    ACTION_ESCAPE,
    ACTION_UP,
    ACTION_DOWN,
    ACTION_LEFT,
    ACTION_RIGHT,
    ACTION_RETURN,
    ACTION_END_TURN,
    MAX_NUMBER_OF_ACTIONS
};

struct key_binding_struct
{
    std::string name;
    int keycode = 0;
};

// ---------------------------------------------------------------- tiles / tilesets
struct modify_attribute_by_tile_struct
{
    int attribute = 0;
    std::string attribute_name;
    int amount = 0;
    int amount_randomized = 0;
    int amount_reduced_by_ability = 0;
    std::string amount_reduced_by_ability_name;
    int replenish = 0;
    int trigger_hidden = 0;
    int turn_ends = 0;
};

struct tile_type_db_struct
{
    int in_use = 0;
    std::string name;
    int solid = 0;
    int blocks_flight = 0;
    int transparent = 0;
    std::string message;
    int remove_after_entering = 0;
    std::string sound;
    std::string class_;
    int transforms_into = 0;
    int container = 0;
    int hidden = 0;
    std::string detection_message;
    std::string detection_sound;
    std::string animation_enter;
    std::array<modify_attribute_by_tile_struct, MAX_NUMBER_OF_ATTRIBUTES_MODIFIED_BY_TILE> modify_attribute;
};

struct tileset_struct
{
    std::string name;
    std::string image_filename;
    int sheet = -1;  // platform sheet id (the "sprite")
    int rows = 0;
    int columns = 0;
    std::string definition_filename;
    std::vector<tile_type_db_struct> tile_type_db = std::vector<tile_type_db_struct>(MAX_NUMBER_OF_TILE_TYPES);
};

// ---------------------------------------------------------------- map
struct map_event_struct
{
    std::string name;
    int xp = 0;
    int triggered = 0;
};

struct mapfield_struct
{
    int tile_type = 0;
    std::string portal_mapfile;
    int portal_x = 0;
    int portal_y = 0;
    std::string message_line1;
    std::string message_line2;
    int message_tile = 0;
    std::string event;
    int event_xp = 0;
    std::string power_used;
    int hidden = 0;
    int visited = 0;
    int seen = 0;  // the character has seen this field (automap); saved as map root attribute "automap"
};

struct map_struct
{
    std::string name;
    std::string filename;
    tileset_struct tileset;
    std::vector<mapfield_struct> mapfield = std::vector<mapfield_struct>(MAP_DIMENSION_X * MAP_DIMENSION_Y);
    int tile_outside_map = 0;
    int default_tile = 0;
    int background_tile = 0;
    int spawn_monster_level = 0;
    int spawn_monster_chance = 0;
    int visited = 0;
    int lighting = 0;
    // extra powers usable on this map, from the map XML root attribute powers="2, 8" (power ids from
    // powers.xml, or names in the current language, comma separated). Meant for tests; shown in the power menu in addition
    // to the powers the character's abilities unlock.
    std::string powers;
};

// spider web over width x height fields (drawn with DrawNode, see WebShape.h), map XML:
//   <web x="5" y="8" w="3" h="3" style="random" seed="1234"/>      fixed web, x/y = middle field: the web is
//                                                                 spun from the centre of that field (hub) and spreads
//                                                                 evenly to all sides (w x h fields big; with an even
//                                                                 size the outer fields are covered by half)
//   anchor="bottom_right"                                         where the middle of the web (hub) sits on field x/y:
//                                                                 one of 9 points - top_left, top, top_right, left,
//                                                                 center (default), right, bottom_left, bottom,
//                                                                 bottom_right; "random" picks one when the game loads
//                                                                 the map (default for random webs). The w x h rect
//                                                                 is centred on that point.
//   <web random="yes" w="1-3" h="1-2" area="1,1,20,23"/>         position (and size range / seed) picked when the
//                                                                 game loads the map; the savegame keeps the result
//   thickness="medium"                                            thread thickness: thin, medium (default), thick, or
//                                                                 random (picked on load, default for random webs)
// style: random (from the seed), orb, corner, tattered. seed 0 = new random seed. Webs are only decoration.
struct map_web_struct
{
    int xpos = -1, ypos = -1;
    int width = 1, height = 1;
    int width_max = 0, height_max = 0;  // random size up to this (0 = fixed)
    int seed  = 0;
    int anchor_x = 0, anchor_y = 0;  // hub on field xpos / ypos: -1 left / top, 0 centre, 1 right / bottom edge
    int anchor_random = 0;           // anchor picked by the game when it loads the map
    int style = -1;  // webshape::Style, -1 = from the seed
    int thickness = 1;  // threads: 0 thin, 1 medium, 2 thick, -1 = picked at random when the game loads the map
    int random = 0;  // position not chosen yet
    int area_x1 = -1, area_y1 = -1, area_x2 = -1, area_y2 = -1;  // where a random web may go (-1 = used part of the map)
    // The drawn rect is width x height fields, centred on the anchor point of field xpos / ypos. In half fields from
    // the top left corner of that field the rect goes from 1 + anchor - size to 1 + anchor + size.
    // Fields touched: left()..left()+span_w()-1, top()..top()+span_h()-1; rect_x()/rect_y() = pixel offset of the
    // rect inside field left() / top() (0 or 16).
    static int floor_half(int v) { return v >= 0 ? v / 2 : -((1 - v) / 2); }
    int left_off() const { return floor_half(1 + anchor_x - width); }
    int top_off() const { return floor_half(1 + anchor_y - height); }
    int left() const { return xpos + left_off(); }
    int top() const { return ypos + top_off(); }
    int span_w() const { return floor_half(2 + anchor_x + width) - left_off(); }
    int span_h() const { return floor_half(2 + anchor_y + height) - top_off(); }
    float rect_x() const { return (float)((1 + anchor_x - width - 2 * left_off()) * 16); }
    float rect_y() const { return (float)((1 + anchor_y - height - 2 * top_off()) * 16); }
};

struct map_transformation_struct
{
    std::string event;
    int x = 0;
    int y = 0;
    mapfield_struct new_field;
    int triggered = 0;
};

struct dungeon_tunnel_struct
{
    int start_xpos = 0, start_ypos = 0, end_xpos = 0, end_ypos = 0;
    int length = 0, minimum_length = 0, first_tunnel = 0;
};

struct dungeon_struct
{
    int xpos = 0, ypos = 0;
    std::string name;
    std::string map_filename;
    int number_of_levels = 0;
    int dimension_x = 0, dimension_y = 0;
    int entrance_to_level = 0;
    int difficulty_level = 0;
    int lighting = 0;
    int default_tile = 0;
    int background_tile = 0;
    int tile_outside_map = 0;
    int main_treasure = 0;
    std::string bottom_portal;
    int bottom_portal_target_x = 0, bottom_portal_target_y = 0;
    int bottom_portal_tile = 0;
    int traps_per_level = 0;
    std::string powers;  // test powers for every generated level, same format as map_struct::powers
};

struct coordinates_struct
{
    int x = 0, y = 0;
};

// ---------------------------------------------------------------- misc
struct preferences_struct
{
    int fullscreen = 0;
    int message_delay = 0;
    int DDD_effects = 0;
    int fade_effect = 1;
    int inventory_smooth_scrolling = 0;
    int music = 1;  // background music on/off
    int sfx = 1;    // sound effects on/off
    int touch_controller = 0;  // old on-screen controller buttons (d-pad, C U P I E, Esc, OK ...) on/off
    int stack_items = 0;  // 0 = every item holds its own inventory slot, 1 = identical items are stacked
    int draw_mode = pb::DRAW_MODE_SPRITE;  // how the DrawNode graphics are shown (pb::DrawMode)
    int sprite_filter = pb::SPRITE_FILTER_XBRZ2;  // how the PNG sheets are shown (pb::SpriteFilter, 1 = old way)
    float map_zoom = 1.f;  // zoom of the map view (mouse wheel / pinch), see Platform::mapZoom
    int models_3d = 1;  // 1 = player, spiders, ant lion and scorpion as 3D models, 0 = the old 2D graphics
    int save_slot = 1;  // savegame slot 1..MAX_SAVE_SLOTS (1 = folder "savegame", n = "savegame_n")
    std::string language = "English";
};

struct message_struct
{
    uint32_t color = 0xffffff;
    std::string line1, line2;
    int tile = -1;
    int tile_type = 0;  // 0=map tileset, 1=item, 2=power, 3=monster, 4=ability
    uint32_t start_time = 0;
    uint32_t display_for = 0;
};

struct cursor_struct
{
    int x = 6, y = 6;
    int frame = 0;
    int dir = 1;
    int esc = 0;
};

// ---------------------------------------------------------------- abilities
struct attribute_bonus_struct
{
    int attribute = 0;
    std::string name;
    int bonus = 0;
    int displayed = 0;
};

struct ability_cap_struct
{
    int ability = 0;
    std::string name;
    int bonus = 0;
    int multiplier = 1;
    int divisor = 1;
};

struct ability_requirement_struct
{
    int attribute = 0;
    std::string name;
    int value = 0;
};

struct ability_display_struct
{
    int type = 0;
    int start_value = 0;
    int end_value = 0;
    std::string message, message2;
    uint32_t color = 0xffffff;
    int expanded_value_display = 0;
};

struct ability_attribute_adjustment_struct
{
    int attribute = 0;
    std::string attribute_name;
    int value = 0;
    int percentage = 100;
    int percentage_attribute_multiplier = 0;
    int percentage_bonus = 0;
};

struct ability_starting_equipment_struct
{
    int item = 0;
    std::string item_name;
    int amount = 1;
};

struct ability_db_struct
{
    std::string name, name_display, description;
    int tile = 0;
    uint32_t color = 0xffffff;
    int attribute = 0, depletable = 0, percentage = 0, displayed_as_bonus = 0;
    int randomizer_ability = 0;
    std::string randomizer_ability_name;
    int main_screen = 0;
    int attribute_start_value = 0;
    int xp = 0;
    int game_ends = 0;
    int game_ends_val = 0;
    std::string game_ends_message;
    int not_shown_if_zero = 0;
    int minimum = -1;
    int change_per_turn_chance = 0;
    int change_per_turn = 0;
    int change_per_move = 0;
    int turn_ends_if_lower = -32000;
    int restore_at_end_of_turn = 0;
    int attack_melee = 0, critical_hit_melee = 0, defense_melee = 0, damage_in_melee = 0;
    int modify_with_each_kill = 0;
    int lightradius = 0;
    int modify_per_point_of_damage = 0;
    int hit_multiplier = 0;
    int hit_attribute = 0;
    std::string hit_attribute_name;
    int sneaking = 0, backstab = 0;
    std::string perception_tile_class;
    int modify_attribute = 0;
    std::string modify_attribute_name;
    int modify_multiplier = 1, modify_divisor = 1;
    std::string modify_animation, modify_sound;
    int armor = 0, movement = 0;
    int buffer_for_attribute = 0;
    std::string buffer_for_attribute_name;
    std::string buffer_animation;
    std::array<attribute_bonus_struct, MAX_NUMBER_OF_ATTRIBUTE_BONI> attribute_bonus;
    std::array<ability_cap_struct, MAX_NUMBER_OF_ABILITY_CAPS> ability_cap;
    std::array<ability_requirement_struct, MAX_NUMBER_OF_ABILITY_REQUIREMENTS> ability_requirement;
    std::array<ability_display_struct, MAX_NUMBER_OF_ABILITY_DISPLAYS> display;
    std::array<ability_attribute_adjustment_struct, MAX_NUMBER_OF_ABILITY_ADJUSTMENTS> adjustment;
    std::array<ability_starting_equipment_struct, MAX_NUMBER_OF_ABILITY_STARTING_EQUIPMENT> starting_equipment;
};

struct ability_struct
{
    int ability_value = 0;
    int attribute_max_value = 0;
    int attribute_current_value = 0;
    int power_adjustment = 0;
    int adjustment_duration = 0;
    std::string adjustment_name;
    int adjustment_power_id = 0;
    int adjustment_item_id = 0;
    int item_bonus = 0;
    int activated = 0;
    int adjustment_other = 0;
    int adjustment_percentage = 100;
};

// ---------------------------------------------------------------- monsters
struct monster_affliction_struct
{
    std::string class_;
    int chance = 0;
    int attribute = 0;
    std::string attribute_name;
    int value = 0;
    int randomized = 0;
    std::string animation, sound, message;
};

struct monster_type_db_struct
{
    std::string name, class_;
    int tile = 0, attack = 0, defense = 0, strength = 0, hitpoints = 0, armor = 0, level = 0;
    int speed = 0, flying = 0, regeneration = 0;
    std::string resistance_class, immune_class, vulnerable_class;
    std::array<monster_affliction_struct, MAX_NUMBER_OF_MONSTER_AFFLICTIONS> affliction;
    // monster editor models (Content/monsters/*.xml): slot in pb::mon::Library (CREATURE_CUSTOM), -1 = none
    int custom_slot = -1;
    // behaviour AI (pb::mon::Behavior); set by the monster editor, monster.xml may use the same attributes
    // (behavior="ambush" aggro="3" flee_hp="30" wander="30" guard_radius="3" pack_min="2" random="no")
    int behavior = 0;
    int aggro = 0, flee_hp = 30, wander = 30, guard_radius = 3, pack_min = 2;
    int no_random = 0;  // never appears as random monster
};

struct monster_struct
{
    int type = 0;
    int xpos = 0, ypos = 0;
    int hitpoints = 0;
    int alerted = 0;
    int x_offset = 0, y_offset = 0;
    int selected = 0;
    std::string effect;
    // DrawNode monsters (spider): facing 0 up, 1 right, 2 down, 3 left; pose = pb::CreaturePose,
    // pose_start = P().elapsedMs() when the pose began (MainScene animates from there)
    int facing = 2;
    pb::CreaturePose pose = pb::CREATURE_IDLE;
    uint32_t pose_start = 0;
    // behaviour AI: start field (Guard), step back after an attack (HitAndRun), ran away this turn (no attack)
    int home_x = -1, home_y = -1;
    int retreat = 0;
    int fled = 0;
};

// a killed DrawNode monster that still plays its death animation on the map
struct monster_corpse_struct
{
    int type = 0;
    int xpos = 0, ypos = 0;
    int facing = 2;
    uint32_t start = 0;
};

// ---------------------------------------------------------------- powers
struct power_requirement_struct
{
    int attribute = 0;
    std::string attribute_name;
    int value = 0;
};

struct power_db_struct
{
    std::string name, description;
    int tile = 0;
    int effect = 0;
    std::string effect_name;
    int effect_strength = 0;
    int strength_bonus_attribute = 0;
    std::string strength_bonus_attribute_name;
    int strength_multiplier = 1, strength_divisor = 1;
    int strength_randomized = 0;
    int randomized_strength_bonus = 0;
    int randomized_strength_bonus_attribute = 0;
    std::string randomized_strength_bonus_attribute_name;
    int randomized_strength_multiplier = 1, randomized_strength_divisor = 1;
    int success_attribute = 0;
    std::string success_attribute_name;
    int success_attribute_multiplier = 1, success_attribute_divisor = 1;
    int success_bonus = 0;
    std::string success_message, failure_message, wrong_use_message, already_used_message;
    std::string animation;
    int end_turn = 0;
    std::string sound, failure_sound, wrong_use_sound;
    int cost = 0;
    int cost_attribute = 0;
    std::string cost_attribute_name;
    std::string class_;
    int range = 0;
    int modify_attribute = 0;
    std::string modify_attribute_name;
    int adjust_attribute = 0;
    std::string adjust_attribute_name;
    int duration = 0;
    int duration_bonus_attribute = 0;
    std::string duration_bonus_attribute_name;
    int duration_multiplier = 1, duration_divisor = 1;
    int activates_ability_id = 0;
    std::string activates_ability_name;
    int deplete_attribute_id = 0;
    std::string deplete_attribute_name;
    int cooldown = 0;
    std::string affects_only_monster_class;
    std::string monster_effect;
    std::string field_effect;
    std::array<power_requirement_struct, MAX_NUMBER_OF_POWER_REQUIREMENTS> power_requirement;
};

struct char_power_struct
{
    int cooldown = 0;
    int marked = 0;  // marked in the power menu (stays marked, saved with the character)
    int learned = 0;  // granted by a level's powers="..." and kept for good (saved with the character)
};

struct power_selection_struct
{
    int selected_power = 0;
    int selected_power_id = 0;
    cursor_struct cursor;
};

// ---------------------------------------------------------------- items
struct item_bonus_struct
{
    int attribute = 0;
    std::string attribute_name;
    int value = 0;
    int magic_bonus_multiplier = 0;
    int randomized = 0;
    int randomized_bonus = 0;
    int duration = 0;
};

struct item_db_struct
{
    std::string name;
    int tile = 0, tile_equipped = 0;
    int weight = 0;
    int starting_equipment = 0;
    std::string class_, class_name, description;
    int can_be_equipped = 0;
    int price = 0;
    int fuel = 0;
    int fuel_consumed_per_turn = 0;
    int fuel_consumed_per_use = 0;
    int fuel_randomized = 0;
    std::string fuel_name, use_name, use_animation;
    int consumed_after_use = 0;
    int turn_ends_after_use = 0;
    std::string use_message;
    int artefact = 0;
    int equipment_limit = 0;
    int identified = 0;
    int identified_when_used = 0;
    int power_id = 0;
    std::string power_name;
    std::array<item_bonus_struct, MAX_NUMBER_OF_ITEM_ABILITY_BONI> ability_bonus;
    std::array<std::string, MAX_NUMBER_OF_ITEM_UNEQUIP_CLASSES> unequip_item_class;
};

struct item_in_inventory_struct
{
    int type = 0;
    int amount = 1;
    int fuel = 0;
    int equipped = 0;
    int selected = 0;
    int magic_bonus = 0;
};

struct item_on_map_struct
{
    int xpos = 0, ypos = 0;
    int type = 0;
    int amount = 1;
    int fuel = 0;
    int selected = 0;
    int selected_for_pickup = 0;
    int magic_bonus = 0;
};

struct item_identification_struct
{
    int identified = 0;
};

struct item_tile_list_struct
{
    int item = 0, tile = 0;
};

// ---------------------------------------------------------------- character
struct char_struct
{
    std::string name;
    int xpos = 0, ypos = 0;
    int facing = 0;
    int frame = 0;
    std::string map_filename;
    int inventory_cursor_x = 0, inventory_cursor_y = 0;
    int last_used_power_id = 0;  // "Use a power" cursor starts here (saved)
    std::vector<ability_struct> ability = std::vector<ability_struct>(MAX_NUMBER_OF_ABILITIES);
    std::vector<char_power_struct> power = std::vector<char_power_struct>(MAX_NUMBER_OF_POWERS);
    std::vector<item_identification_struct> item_identification =
        std::vector<item_identification_struct>(MAX_NUMBER_OF_ITEMS);
    std::string game_end_message;
};

struct star_sprites_struct
{
    int x = 0, y = 0, frame = 0, dir = 1, color = 0, delay = 0;
};

}  // namespace ll
