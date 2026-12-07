// monster.pb
#include "game/Game.h"

#include <cstdlib>
#include <filesystem>
#include <memory>

#include "pb/MonsterModel.h"

namespace ll
{

using pb::str;
using pb::val;
using pb::XmlDoc;

void reset_monster_type(monster_type_db_struct& m)
{
    m = monster_type_db_struct{};
}

void load_monster_db()
{
    for (auto& m : monster_type_db)
        reset_monster_type(m);
    XmlDoc d;
    if (!d.load(res_path("data/monster.xml")))
        error_message("load_monster_db(): could not open data/monster.xml: {}", d.error);
    for (auto& n : d.root->children)
    {
        if (n->name != "monster")
            continue;
        int id = 0;
        monster_type_db_struct nm;
        for (auto& a : n->attrs)
        {
            const std::string& k = a.first;
            const std::string& v = a.second;
            if (k == "id") id = (int)val(v);
            else if (k == "name") nm.name = v;
            else if (k == "class") nm.class_ = v;
            else if (k == "tile") nm.tile = (int)val(v);
            else if (k == "attack") nm.attack = (int)val(v);
            else if (k == "defense") nm.defense = (int)val(v);
            else if (k == "strength") nm.strength = (int)val(v);
            else if (k == "hitpoints") nm.hitpoints = (int)val(v);
            else if (k == "armor") nm.armor = (int)val(v);
            else if (k == "level") nm.level = (int)val(v);
            else if (k == "speed") nm.speed = (int)val(v);
            else if (k == "flying") nm.flying = v == "yes";
            else if (k == "regeneration") nm.regeneration = (int)val(v);
            else if (k == "resistance") nm.resistance_class = v;
            else if (k == "immune") nm.immune_class = v;
            else if (k == "vulnerable") nm.vulnerable_class = v;
            else if (k == "behavior") nm.behavior = (int)pb::mon::behaviorFromName(v);
            else if (k == "aggro") nm.aggro = (int)val(v);
            else if (k == "flee_hp") nm.flee_hp = (int)val(v);
            else if (k == "wander") nm.wander = (int)val(v);
            else if (k == "guard_radius") nm.guard_radius = (int)val(v);
            else if (k == "pack_min") nm.pack_min = (int)val(v);
            else if (k == "random") nm.no_random = v == "no";
        }
        if (id < 1 || id >= MAX_NUMBER_OF_MONSTER_TYPES || nm.name.empty())
            error_message("load_monster_db(): invalid monster entry id={}", id);
        monster_type_db[id] = nm;
        int aff_idx = 0;
        for (auto& c : n->children)
        {
            if (c->name == "name")
            {
                if (c->attrOr("language") == preferences.language)
                    monster_type_db[id].name = c->text;
            }
            else if (c->name == "affliction")
            {
                monster_affliction_struct af;
                af.chance = 100;
                for (auto& a : c->attrs)
                {
                    const std::string& k = a.first;
                    const std::string& v = a.second;
                    if (k == "class") af.class_ = v;
                    else if (k == "chance") af.chance = (int)val(v);
                    else if (k == "attribute") af.attribute = (int)val(v);
                    else if (k == "attribute_name") af.attribute_name = v;
                    else if (k == "value") af.value = (int)val(v);
                    else if (k == "randomized") af.randomized = v == "yes";
                    else if (k == "animation") af.animation = v;
                    else if (k == "sound") af.sound = v;
                    else if (k == "message") af.message = v;
                }
                if (aff_idx >= MAX_NUMBER_OF_MONSTER_AFFLICTIONS)
                    error_message("load_monster_db(): too many afflictions for monster {}", id);
                monster_type_db[id].affliction[aff_idx] = af;
                for (auto& g : c->children)
                    if (g->name == "message" && g->attrOr("language") == preferences.language)
                        monster_type_db[id].affliction[aff_idx].message = g->text;
                ++aff_idx;
            }
        }
    }
    load_custom_monsters();
    // resolve attribute names
    for (auto& m : monster_type_db)
        for (auto& af : m.affliction)
            if (af.attribute == 0 && !af.attribute_name.empty())
                for (int k = 0; k < MAX_NUMBER_OF_ABILITIES; ++k)
                    if (ability_db[k].name == af.attribute_name)
                        af.attribute = k;
}

int field_contains_monster(int x, int y)
{
    for (auto& m : monster)
        if (m.xpos == x && m.ypos == y)
            return 1;
    return 0;
}

int add_monster(map_struct&, const monster_struct& nm)
{
    if (nm.xpos >= 0 && nm.xpos < MAP_DIMENSION_X && nm.ypos >= 0 && nm.ypos < MAP_DIMENSION_Y)
    {
        for (auto& m : monster)
            if (m.xpos == nm.xpos && m.ypos == nm.ypos)
                return 0;
        monster_struct m;
        m.type = nm.type;
        m.xpos = nm.xpos;
        m.ypos = nm.ypos;
        m.hitpoints = nm.hitpoints;
        m.alerted = nm.alerted;
        m.y_offset = nm.y_offset;
        m.effect = nm.effect.empty() ? "" : nm.effect;
        m.home_x = nm.xpos;
        m.home_y = nm.ypos;
        monster.push_back(m);
        return 1;
    }
    return 0;
}

void clear_selected_monster()
{
    for (auto& m : monster)
        m.selected = 0;
}

namespace
{
// kind of the monster with the old 2D graphics (or the 3D monsters that have no 2D look)
int creature_kind_2d(int monster_type)
{
    if (monster_type <= 0 || monster_type >= MAX_NUMBER_OF_MONSTER_TYPES)
        return -1;
    const auto& mt = monster_type_db[monster_type];
    if (mt.custom_slot >= 0)
        return pb::CREATURE_CUSTOM;
    const std::string cls = pb::lcase(mt.class_), name = pb::lcase(mt.name);
    if (cls.find("antlion") != std::string::npos)
        return pb::CREATURE_ANTLION;
    if (cls.find("tiger") != std::string::npos)
        return pb::CREATURE_TIGER;
    if (cls.find("zombie") != std::string::npos)
        return pb::CREATURE_ZOMBIE;
    if (cls.find("crystal") != std::string::npos)
        return pb::CREATURE_CRYSTAL;
    if (cls.find("spider3d") != std::string::npos)  // before the other spider checks
        return pb::CREATURE_SPIDER3D;
    if (cls.find("ant3d") != std::string::npos)  // ant queen (type 78)
        return pb::CREATURE_ANT3D;
    if (mt.tile == 23 || name.find("scorpion") != std::string::npos)  // Black Scorpion
        return pb::CREATURE_SCORPION;
    // class "drawnode" marks a monster type explicitly as DrawNode monster (e.g. type 71, the animated giant
    // spider); type 4 "Giant Spider" (tile 2) stays the sprite from monster.png
    if (mt.tile == 10 || mt.tile == 31 || mt.tile == 32 ||
        (cls.find("spider") != std::string::npos && cls.find("drawnode") != std::string::npos))
        return pb::CREATURE_SPIDER;
    return -1;
}

// look of the spider / ant lion / scorpion in 2D (spidershape::Variant ...)
int creature_variant_2d(int monster_type, int kind)
{
    if (kind < 0)
        return -1;
    if (kind == pb::CREATURE_CUSTOM)  // slot of the model in pb::mon::Library
        return monster_type_db[monster_type].custom_slot;
    if (kind == pb::CREATURE_ZOMBIE)  // "pale" in the class: zombieshape::VARIANT_PALE
        return pb::lcase(monster_type_db[monster_type].class_).find("pale") != std::string::npos ? 1 : 0;
    if (kind == pb::CREATURE_CRYSTAL)  // "ice" in the class: crystalshape::VARIANT_ICE
        return pb::lcase(monster_type_db[monster_type].class_).find("ice") != std::string::npos ? 1 : 0;
    if (kind == pb::CREATURE_ANT3D)  // "queen" in the class: ant3dshape::VARIANT_QUEEN
        return pb::lcase(monster_type_db[monster_type].class_).find("queen") != std::string::npos ? 1 : 0;
    if (kind == pb::CREATURE_SPIDER3D)  // "pale" in the class: spider3dshape::VARIANT_PALE
        return pb::lcase(monster_type_db[monster_type].class_).find("pale") != std::string::npos ? 1 : 0;
    if (kind == pb::CREATURE_TIGER)  // "white" in the class: tigershape::VARIANT_WHITE
        return pb::lcase(monster_type_db[monster_type].class_).find("white") != std::string::npos ? 1 : 0;
    if (kind != pb::CREATURE_SPIDER)
        return 0;  // antlion / black scorpion: first look
    const auto& mt = monster_type_db[monster_type];
    switch (mt.tile)  // tiles of the spiders in graphics/monster.png
    {
    case 2:
        return 0;  // spidershape::VARIANT_GIANT  (Riesenspinne)
    case 10:
        return 1;  // spidershape::VARIANT_QUEEN  (Spinnenkoenigin)
    case 31:
        return 2;  // spidershape::VARIANT_TARANTULA
    case 32:
        return 3;  // spidershape::VARIANT_WIDOW
    default:
        break;
    }
    return 0;  // other spiders: giant spider look
}
}  // namespace

// with preferences.models_3d the DrawNode spiders, ant lions and scorpions are shown as 3D models
// the sprite monster "Giant Ant" (type 68) gets the 3D ant with preferences.models_3d
static bool is_giant_ant(int monster_type)
{
    return monster_type > 0 && monster_type < MAX_NUMBER_OF_MONSTER_TYPES &&
           pb::lcase(monster_type_db[monster_type].name) == "giant ant";
}

int creature_kind(int monster_type)
{
    const int kind = creature_kind_2d(monster_type);
    if (!preferences.models_3d)
        return kind;
    if (kind < 0 && is_giant_ant(monster_type))
        return pb::CREATURE_ANT3D;
    switch (kind)
    {
    case pb::CREATURE_SPIDER: return pb::CREATURE_SPIDER3D;
    case pb::CREATURE_ANTLION: return pb::CREATURE_ANTLION3D;
    case pb::CREATURE_SCORPION: return pb::CREATURE_SCORPION3D;
    default: return kind;
    }
}

int creature_variant(int monster_type)
{
    const int kind2d = creature_kind_2d(monster_type);
    if (kind2d < 0)
        return preferences.models_3d && is_giant_ant(monster_type) ? 0 : -1;  // ant3dshape::VARIANT_WORKER
    const int v = creature_variant_2d(monster_type, kind2d);
    if (!preferences.models_3d || kind2d != pb::CREATURE_SPIDER)
        return v;  // ant lion / scorpion: first look in 2D and 3D
    // spidershape::Variant -> spider3dshape::Variant (GIANT 2, TARANTULA 3, WIDOW 4, QUEEN 5; the game code
    // does not include the Axmol shape headers)
    switch (v)
    {
    case 1: return 5;  // queen
    case 2: return 3;  // tarantula
    case 3: return 4;  // black widow
    default: return 2;  // giant spider
    }
}

void set_monster_pose(monster_struct& m, pb::CreaturePose pose)
{
    m.pose = pose;
    m.pose_start = P().elapsedMs();
}

int facing_towards(int dx, int dy, int fallback)
{
    if (dx == 0 && dy == 0)
        return fallback;
    if (std::abs(dx) >= std::abs(dy))
        return dx > 0 ? 1 : 3;
    return dy > 0 ? 2 : 0;
}

int kill_monster(int kill_selected)
{
    int rc = 0;
    for (auto it = monster.begin(); it != monster.end();)
    {
        if ((it->selected == 1 && kill_selected == 1) || it->hitpoints < 1)
        {
            if (creature_kind(it->type) >= 0)  // DrawNode monster: keep it on the map for the death animation
            {
                monster_corpse_struct c;
                c.type = it->type;
                c.xpos = it->xpos;
                c.ypos = it->ypos;
                c.facing = it->facing;
                c.start = P().elapsedMs();
                monster_corpse.push_back(c);
            }
            it = monster.erase(it);
            ++rc;
            for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
                if (ability_db[i].modify_with_each_kill > 0)
                    modify_attribute(i, ability_db[i].modify_with_each_kill);
        }
        else
            ++it;
    }
    return rc;
}

void character_attacks_monster(map_struct&, int x, int y)
{
    character_attack_animation();
    monster_struct* target = nullptr;
    for (auto& m : monster)
    {
        m.selected = 0;
        if (m.xpos == x && m.ypos == y)
        {
            target = &m;
            m.selected = 1;
        }
    }
    if (!target)
        return;
    // the attacked monster turns to the character and fights back (DrawNode monsters)
    target->facing = facing_towards(current_character.xpos - x, current_character.ypos - y, target->facing);
    set_monster_pose(*target, pb::CREATURE_FIGHT);
    int chance_to_hit = 0, damage = 0, hit = 0, critical_hit = 0, backstab_attack = 0;
    for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
        if (ability_db[i].attack_melee == 1)
            chance_to_hit = attribute_current_val(i);
    chance_to_hit -= monster_type_db[target->type].defense;
    if (target->alerted == 0 && backstabbing_val(1) > 0)
    {
        chance_to_hit = sneaking_val(0);
        backstab_attack = 1;
    }
    chance_to_hit = std::clamp(chance_to_hit, 10, 90);
    target->alerted = 1;
    if (rnd(99) <= chance_to_hit)
    {
        hit = 1;
        play_sound("hit");
        damage = std::max(0, random_damage_in_melee() - monster_type_db[target->type].armor);
        if (backstab_attack == 1)
        {
            damage += backstabbing_val(0);
            message(replace_string(message_list[MESSAGE_SUCCESSFUL_BACKSTAB], "[damage]", str(damage)), "");
        }
        if (damage > 0)
            for (int i = 1; i < MAX_NUMBER_OF_ABILITIES; ++i)
            {
                if (ability_db[i].hit_multiplier > 0)
                    modify_attribute(i, ability_db[i].hit_multiplier);
                if (ability_db[i].hit_attribute > 0)
                    modify_attribute(i, attribute_current_val(ability_db[i].hit_attribute));
                if (ability_db[i].critical_hit_melee == 1 && rnd(99) <= attribute_current_val(i))
                {
                    critical_hit = 1;
                    damage = target->hitpoints;
                }
            }
    }
    else
        play_sound("evasion");

    P().clearScreen(0);
    draw_map_screen(current_map);
    draw_frame_main_screen();
    draw_right_panel();
    draw_character(-2);
    if (hit == 1)
    {
        map_zoom_scope zoomed;
        int x1 = (6 + x - current_character.xpos) * 32, y1 = (6 + y - current_character.ypos) * 32;
        if (critical_hit == 1)
            draw_sheet_tile(SPRITE_FX, SPRITE_FX_BLOOD_SKULL, (float)x1, (float)y1);
        else
        {
            draw_sheet_tile(SPRITE_FX, SPRITE_FX_CLOUD_RED, (float)x1, (float)y1);
            draw_text_centered_number(x1, y1, str(damage));
        }
        target->hitpoints -= damage;
    }
    P().flip();
    P().delayMs(250);
    kill_monster();
    draw_game_scene();
    P().flip();
    P().delayMs(250);
}

void monster_attacks_character(int x, int y)
{
    monster_struct* att = nullptr;
    for (auto& m : monster)
        if (m.xpos == x && m.ypos == y)
        {
            att = &m;
            m.y_offset = -2;
        }
    if (!att)
        return;
    if (att->fled)  // ran away this turn (coward / pack waiting): no attack
    {
        att->y_offset = 0;
        return;
    }
    if (att->type > 0 && att->type < MAX_NUMBER_OF_MONSTER_TYPES &&
        monster_type_db[att->type].behavior == (int)pb::mon::Behavior::HitAndRun)
        att->retreat = 1;  // steps back on its next move and comes again
    att->facing = facing_towards(current_character.xpos - x, current_character.ypos - y, att->facing);
    set_monster_pose(*att, pb::CREATURE_FIGHT);  // rear up and bite
    int hit = 0, damage = 0;
    const auto& mt = monster_type_db[att->type];
    att->alerted = 1;
    int chance_to_hit = std::clamp(mt.attack - defense_in_melee(), 10, 90);
    if (rnd(99) <= chance_to_hit)
    {
        hit = 1;
        play_sound("hit");
        damage = rnd(mt.strength + 2) + 1;
        damage = character_damage_buffer(damage);
        damage = std::max(0, damage - random_armor_protection());
        character_takes_damage(damage, message_list[MESSAGE_YOU_WERE_KILLED_BY] + " " + mt.name);
        for (const auto& af : mt.affliction)
        {
            if (af.chance > 0 && af.attribute > 0 && damage > 0 && rnd(99) < af.chance)
            {
                int value = af.value;
                if (af.randomized == 1)
                {
                    value = rnd(std::abs(value) - 1) + 1;
                    if (af.value < 0)
                        value = -value;
                }
                if (value != 0)
                    modify_attribute(af.attribute, value);
            }
        }
    }
    else
        play_sound("evasion");
    att->y_offset = -2;
    draw_game_scene();
    if (hit == 1)
    {
        map_zoom_scope zoomed;
        draw_sheet_tile(SPRITE_FX, SPRITE_FX_CLOUD_RED, 6 * 32.f, 6 * 32.f);
        draw_text_centered_number(6 * 32, 6 * 32, str(damage));
    }
    P().flip();
    P().delayMs(turn_delay(250));
    att->y_offset = 0;
    draw_game_scene();
    P().flip();
    P().delayMs(turn_delay(250));
}

int random_monster_type(int max_level)
{
    std::vector<int> list;
    for (int i = 1; i < MAX_NUMBER_OF_MONSTER_TYPES; ++i)
        if (!monster_type_db[i].name.empty() && monster_type_db[i].level <= max_level && !monster_type_db[i].no_random)
            list.push_back(i);
    if (list.empty())
        return 0;
    return list[rnd((int)list.size() - 1)];
}

int place_random_monster(map_struct& m, int max_level)
{
    int type = random_monster_type(max_level);
    int x = 0, y = 0, stop_counter = 0;
    bool found;
    do
    {
        x = rnd(MAP_DIMENSION_X - 1);
        y = rnd(MAP_DIMENSION_Y - 1);
        ++stop_counter;
        found = field_is_blocked_for_monster(m, x, y, type) != 1;
    } while (!(found && stop_counter < 100) && stop_counter < 100);
    if (stop_counter < 100)
    {
        monster_struct nm;
        nm.type = type;
        nm.xpos = x;
        nm.ypos = y;
        nm.hitpoints = monster_type_db[type].hitpoints;
        return add_monster(m, nm);
    }
    return 0;
}

int spawn_random_monster(map_struct& m)
{
    if (m.spawn_monster_chance > 0 && m.spawn_monster_level > 0 && rnd(99) <= m.spawn_monster_chance)
    {
        int top = 0;
        for (int i = 0; i < MAX_NUMBER_OF_MONSTER_TYPES; ++i)
            if (!monster_type_db[i].name.empty())
                top = i;
        if (top > 0)
        {
            int type = 0, guard = 0;
            do
            {
                type = rnd(top);
            } while (monster_type_db[type].level != m.spawn_monster_level && ++guard < 10000);
            if (guard >= 10000)
                return 0;
            int x, y;
            guard = 0;
            do
            {
                x = rnd(MAP_DIMENSION_X - 1);
                y = rnd(MAP_DIMENSION_Y - 1);
            } while (!(field_is_blocked(m, x, y) == 0 && field_contains_monster(x, y) == 0) && ++guard < 10000);
            if (guard >= 10000)
                return 0;
            monster_struct nm;
            nm.type = type;
            nm.xpos = x;
            nm.ypos = y;
            nm.hitpoints = monster_type_db[type].hitpoints;
            return add_monster(m, nm);
        }
    }
    return 0;
}

static int sgn(int v)
{
    return v < 0 ? -1 : 1;
}

// ================================================================ behaviour AI (monster editor, monster.xml)
namespace
{
using pb::mon::Behavior;

int dist_to_character(const monster_struct& mo)
{
    return std::abs(current_character.xpos - mo.xpos) + std::abs(current_character.ypos - mo.ypos);
}

bool free_for(const monster_struct& mo, int dx, int dy)
{
    const int x = mo.xpos + dx, y = mo.ypos + dy;
    if (x == current_character.xpos && y == current_character.ypos)
        return false;
    return field_is_blocked_for_monster(current_map, x, y, mo.type) == 0;
}

// one step towards the character (the old monsters' rule: along the longer axis)
void step_towards(const monster_struct& mo, int tx, int ty, int& dx, int& dy)
{
    dx = dy = 0;
    if (tx == mo.xpos && ty == mo.ypos)
        return;
    if (std::abs(ty - mo.ypos) > std::abs(tx - mo.xpos))
        dy = sgn(ty - mo.ypos);
    else
        dx = sgn(tx - mo.xpos);
}

// one step away from the character (the axis it is farther along first, then the other one, then sideways
// without coming closer); false if cornered
bool step_away(const monster_struct& mo, int& dx, int& dy)
{
    const int ax = mo.xpos - current_character.xpos, ay = mo.ypos - current_character.ypos;
    const int sx = ax == 0 ? (rnd(1) ? 1 : -1) : sgn(ax), sy = ay == 0 ? (rnd(1) ? 1 : -1) : sgn(ay);
    const bool xFirst  = std::abs(ax) >= std::abs(ay);
    const int cand[4][2] = {{xFirst ? sx : 0, xFirst ? 0 : sy},  // straight away
                            {xFirst ? 0 : sx, xFirst ? sy : 0},  // away on the other axis
                            {xFirst ? 0 : 1, xFirst ? 1 : 0},    // sideways
                            {xFirst ? 0 : -1, xFirst ? -1 : 0}};
    const int before = std::abs(ax) + std::abs(ay);
    for (const auto& c : cand)
    {
        const int after = std::abs(ax + c[0]) + std::abs(ay + c[1]);
        if (after >= before && free_for(mo, c[0], c[1]))
        {
            dx = c[0], dy = c[1];
            return true;
        }
    }
    return false;
}

void random_step(const monster_struct& mo, int& dx, int& dy)
{
    static const int dirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    const int start = rnd(3);
    dx = dy = 0;
    for (int k = 0; k < 4; ++k)
    {
        const int* d = dirs[(start + k) & 3];
        if (free_for(mo, d[0], d[1]))
        {
            dx = d[0], dy = d[1];
            return;
        }
    }
}

int pack_near_character(int type)
{
    int n = 0;
    for (auto& o : monster)
        if (o.type == type && std::abs(o.xpos - current_character.xpos) <= 4 &&
            std::abs(o.ypos - current_character.ypos) <= 4)
            ++n;
    return n;
}

// decides this monster's step. Returns false if it does not move (dx = dy = 0); `away` = the step leads away
// from the character (no random detour if blocked)
bool ai_step(monster_struct& mo, int& dx, int& dy, bool& away)
{
    dx = dy = 0;
    away = false;
    const auto& mt   = monster_type_db[mo.type];
    const auto b     = (Behavior)std::clamp(mt.behavior, 0, (int)Behavior::COUNT - 1);
    const int dist   = dist_to_character(mo);
    const int cx = current_character.xpos, cy = current_character.ypos;
    if (mo.home_x < 0)
        mo.home_x = mo.xpos, mo.home_y = mo.ypos;
    // sees the character coming
    if (mo.alerted != 1 && mt.aggro > 0 && std::abs(cx - mo.xpos) <= mt.aggro && std::abs(cy - mo.ypos) <= mt.aggro)
    {
        mo.alerted = 1;
        if (b == Behavior::Pack)  // calls the others of its kind
            for (auto& o : monster)
                if (o.type == mo.type && std::abs(o.xpos - mo.xpos) <= 6 && std::abs(o.ypos - mo.ypos) <= 6)
                    o.alerted = 1;
    }
    if (mo.alerted != 1)
    {
        if (b == Behavior::Wander && rnd(99) < mt.wander)
            random_step(mo, dx, dy);
        else if (b == Behavior::Guard && (mo.xpos != mo.home_x || mo.ypos != mo.home_y))
            step_towards(mo, mo.home_x, mo.home_y, dx, dy);
        return dx || dy;
    }
    switch (b)
    {
    case Behavior::Coward:
        if (mo.hitpoints * 100 < mt.flee_hp * std::max(1, mt.hitpoints))
        {
            away    = true;
            mo.fled = step_away(mo, dx, dy) ? 1 : 0;  // cornered: fights back
            return dx || dy;
        }
        break;
    case Behavior::HitAndRun:
        if (mo.retreat)
        {
            mo.retreat = 0;
            away       = true;
            mo.fled    = step_away(mo, dx, dy) ? 1 : 0;
            return dx || dy;
        }
        break;
    case Behavior::KeepDistance:
    {
        const int want = std::max(2, mt.guard_radius);
        if (dist <= 1)
            return false;  // close enough: fights
        if (dist < want)
        {
            away = true;
            step_away(mo, dx, dy);
            return dx || dy;
        }
        if (dist == want)
            return false;
        break;
    }
    case Behavior::Guard:
    {
        // never leaves its area; gives up when the character is far beyond it
        const int r = std::max(1, mt.guard_radius);
        if (std::abs(cx - mo.home_x) > r + 3 || std::abs(cy - mo.home_y) > r + 3)
        {
            mo.alerted = 0;
            step_towards(mo, mo.home_x, mo.home_y, dx, dy);
            return dx || dy;
        }
        step_towards(mo, cx, cy, dx, dy);
        if (std::abs(mo.xpos + dx - mo.home_x) > r || std::abs(mo.ypos + dy - mo.home_y) > r)
            dx = dy = 0;
        return dx || dy;
    }
    case Behavior::Pack:
        if (pack_near_character(mo.type) < std::max(1, mt.pack_min) && dist <= 3)
        {
            // waits at a distance until the pack is together
            away    = true;
            mo.fled = step_away(mo, dx, dy) ? 1 : 0;
            return dx || dy;
        }
        break;
    default:
        break;
    }
    step_towards(mo, cx, cy, dx, dy);
    if (mo.xpos + dx == cx && mo.ypos + dy == cy)
        dx = dy = 0;  // next to the character: attacks instead
    return dx || dy;
}
}  // namespace

namespace
{
// a monster that moves this turn: its steps are animated together with all other monsters (see move_all_monster)
struct MonsterMove
{
    monster_struct* mo = nullptr;
    int start_x = 0, start_y = 0;
    std::vector<std::pair<int, int>> steps;
};

bool monster_on_screen(int x, int y)
{
    return x >= current_character.xpos - 7 && x <= current_character.xpos + 7 && y >= current_character.ypos - 7 &&
           y <= current_character.ypos + 7;
}

// slides every moving monster one step at a time, all at once: step k of all monsters, then step k + 1 ...
void animate_monster_moves(std::vector<MonsterMove>& moves)
{
    size_t max_steps = 0;
    for (auto& m : moves)
        max_steps = std::max(max_steps, m.steps.size());
    // pixels per frame: 4 normally (8 frames per field), 8 when the turn was ended with E (4 frames)
    const int px_step = fast_turn ? 8 : 4;
    for (size_t k = 0; k < max_steps; ++k)
    {
        bool any = false;
        for (auto& m : moves)
        {
            if (k >= m.steps.size())
                continue;
            int x = m.start_x, y = m.start_y;
            for (size_t j = 0; j < k; ++j)
                x += m.steps[j].first, y += m.steps[j].second;
            if (!monster_on_screen(x, y) && !monster_on_screen(m.mo->xpos, m.mo->ypos))
                continue;
            any = true;
            m.mo->facing = facing_towards(m.steps[k].first, m.steps[k].second, m.mo->facing);
            set_monster_pose(*m.mo, pb::CREATURE_RUN);
        }
        if (!any)
            continue;
        for (int i = px_step; i <= 32; i += px_step)
        {
            for (auto& m : moves)
            {
                int x = m.start_x, y = m.start_y;
                const size_t n = std::min(k, m.steps.size());
                for (size_t j = 0; j < n; ++j)
                    x += m.steps[j].first, y += m.steps[j].second;
                int ox = (x - m.mo->xpos) * 32, oy = (y - m.mo->ypos) * 32;  // drawn relative to the final field
                if (k < m.steps.size())
                    ox += i * m.steps[k].first, oy += i * m.steps[k].second;
                m.mo->x_offset = ox, m.mo->y_offset = oy;
            }
            draw_game_scene();
            P().flip();
        }
        if (const int pause = turn_delay(80); pause > 0)
            P().delayMs(pause);
    }
    for (auto& m : moves)
    {
        m.mo->x_offset = m.mo->y_offset = 0;
        if (m.mo->pose == pb::CREATURE_RUN)
            set_monster_pose(*m.mo, pb::CREATURE_IDLE);
    }
}
}  // namespace

int fast_turn = 0;

int turn_delay(int ms)
{
    return fast_turn ? ms / 4 : ms;
}

void move_all_monster()
{
    int char_x = current_character.xpos, char_y = current_character.ypos;
    // every monster decides and moves at once (later monsters see the new fields), the slide animation of all
    // monsters runs afterwards together instead of one monster after the other
    std::vector<MonsterMove> moves;
    for (monster_struct& mo : monster)
    {
        MonsterMove mv{.mo = &mo, .start_x = mo.xpos, .start_y = mo.ypos, .steps = {}};
        int monster_type = mo.type;
        int speed = monster_type_db[monster_type].speed;
        if (compare_string_lists(mo.effect, "slowed"))
            speed = 1;
        const auto behavior = (Behavior)monster_type_db[monster_type].behavior;
        if (behavior == Behavior::Ambush && mo.alerted == 1)
            ++speed;  // jumps out of its hiding place
        mo.fled = 0;
        while (speed > 0)
        {
            int dx = 0, dy = 0;
            bool away = false;
            if (behavior == Behavior::Chase && monster_type_db[monster_type].aggro <= 0)
            {
                // the old monsters, unchanged
                if (mo.alerted == 1)
                {
                    if (char_x != mo.xpos || char_y != mo.ypos)
                    {
                        if (std::abs(char_y - mo.ypos) > std::abs(char_x - mo.xpos))
                            dy = sgn(current_character.ypos - mo.ypos);
                        else
                            dx = sgn(current_character.xpos - mo.xpos);
                        if (mo.xpos + dx == char_x && mo.ypos + dy == char_y)
                        {
                            speed = 0;
                            dx = dy = 0;
                        }
                    }
                }
                else
                    speed = 0;
            }
            else if (!ai_step(mo, dx, dy, away))
                speed = 0;
            if (dx != 0 || dy != 0)
            {
                bool random_move = false;
                if (field_is_blocked_for_monster(current_map, mo.xpos + dx, mo.ypos + dy, monster_type) == 1 ||
                    (mo.xpos + dx == char_x && mo.ypos + dy == char_y))
                    random_move = !away;
                if (compare_string_lists(mo.effect, "confused"))
                    random_move = true;
                if (away && field_is_blocked_for_monster(current_map, mo.xpos + dx, mo.ypos + dy, monster_type) == 1)
                {
                    dx = dy = 0;
                    speed = 0;
                }
                if (random_move)
                {
                    int direction = rnd(3), count = 0;
                    bool found = false;
                    dx = dy = 0;
                    while (count < 4 && !found)
                    {
                        switch (direction)
                        {
                        case 0:
                            if (field_is_blocked_for_monster(current_map, mo.xpos, mo.ypos - 1, monster_type) == 0)
                            {
                                dy = -1;
                                found = true;
                            }
                            break;
                        case 1:
                            if (field_is_blocked_for_monster(current_map, mo.xpos + 1, mo.ypos, monster_type) == 0)
                            {
                                dx = 1;
                                found = true;
                            }
                            break;
                        case 2:
                            if (field_is_blocked_for_monster(current_map, mo.xpos, mo.ypos + 1, monster_type) == 0)
                            {
                                dy = 1;
                                found = true;
                            }
                            break;
                        case 3:
                            if (field_is_blocked_for_monster(current_map, mo.xpos - 1, mo.ypos, monster_type) == 0)
                            {
                                dx = -1;
                                found = true;
                            }
                            break;
                        }
                        if (++direction > 3)
                            direction = 0;
                        ++count;
                    }
                    if (!found)
                        speed = 0;
                }
            }
            if (speed > 0 && (dx != 0 || dy != 0))
            {
                mv.steps.emplace_back(dx, dy);
                mo.xpos += dx;
                mo.ypos += dy;
            }
            --speed;
        }
        if (!mv.steps.empty())
            moves.push_back(std::move(mv));
    }
    animate_monster_moves(moves);
}

// ================================================================ monster editor models
namespace
{
std::string custom_name(const pb::mon::Model& m)
{
    const bool de = preferences.language == "Deutsch";
    if (de && !m.game.nameDe.empty())
        return m.game.nameDe;
    if (!m.game.nameEn.empty())
        return m.game.nameEn;
    return m.game.nameDe.empty() ? m.name : m.game.nameDe;
}
}  // namespace

int custom_monster_type(const std::string& model_name)
{
    const int slot = pb::mon::Library::get().find(model_name);
    if (slot < 0)
        return 0;
    for (int i = 1; i < MAX_NUMBER_OF_MONSTER_TYPES; ++i)
        if (monster_type_db[i].custom_slot == slot)
            return i;
    return 0;
}

int register_custom_monster(const pb::mon::Model& model)
{
    if (model.name.empty() || (model.polys.empty() && model.solids.empty()))
        return 0;
    auto& lib      = pb::mon::Library::get();
    const int slot = lib.slotFor(model.name);
    if (slot == pb::mon::Library::kEditorSlot)
        return 0;  // library full
    lib.publish(slot, std::make_shared<const pb::mon::Model>(model));
    int id = custom_monster_type(model.name);
    auto usable = [&](int i) {
        return i > 0 && i < MAX_NUMBER_OF_MONSTER_TYPES &&
               (monster_type_db[i].name.empty() || monster_type_db[i].custom_slot == slot);
    };
    if (!id || (model.game.id > 0 && model.game.id != id && usable(model.game.id)))
        id = usable(model.game.id) ? model.game.id : 0;
    for (int i = 200; !id && i < MAX_NUMBER_OF_MONSTER_TYPES; ++i)
        if (usable(i))
            id = i;
    for (int i = 1; !id && i < 200; ++i)
        if (usable(i))
            id = i;
    if (!id)
        return 0;
    // the old entry of this model (other id) is freed
    for (int i = 1; i < MAX_NUMBER_OF_MONSTER_TYPES; ++i)
        if (i != id && monster_type_db[i].custom_slot == slot)
            reset_monster_type(monster_type_db[i]);
    monster_type_db_struct nm;
    nm.name         = custom_name(model);
    nm.class_       = "custom:" + model.name;
    nm.tile         = model.game.tile;
    nm.attack       = model.game.attack;
    nm.defense      = model.game.defense;
    nm.strength     = model.game.strength;
    nm.hitpoints    = std::max(1, model.game.hitpoints);
    nm.armor        = model.game.armor;
    nm.level        = model.game.level;
    nm.speed        = model.game.speed;
    nm.flying       = model.game.flying ? 1 : 0;
    nm.regeneration = model.game.regeneration;
    nm.custom_slot  = slot;
    nm.behavior     = (int)model.behavior.type;
    nm.aggro        = model.behavior.aggro;
    nm.flee_hp      = model.behavior.fleeHp;
    nm.wander       = model.behavior.wander;
    nm.guard_radius = model.behavior.radius;
    nm.pack_min     = model.behavior.packMin;
    nm.no_random    = model.game.randomSpawn ? 0 : 1;
    monster_type_db[id] = nm;
    return id;
}

void load_custom_monsters()
{
    // models the editor saved where the bundled files are read-only (Android): <writable>/editor/monsters
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        for (auto& e : fs::directory_iterator(P().writeRoot() + "/editor/monsters/", ec))
            if (e.is_regular_file() && e.path().extension() == ".xml")
                if (auto data = pb::readFile(e.path().string()); data && !data->empty())
                    P().setResource("monsters/" + e.path().filename().string(), *data);
    }
    std::vector<std::string> files;
    for (auto& n : P().resourceNames())
        if (n.starts_with("monsters/") && n.ends_with(".xml") && n.find('/', 9) == std::string::npos)
            files.push_back(n);
    std::ranges::sort(files);
    for (auto& f : files)
    {
        auto data = pb::readFile("res:" + f);
        if (!data)
            continue;
        pb::mon::Model m;
        std::string err;
        if (!pb::mon::fromXml(*data, m, &err))
            continue;
        if (m.name.empty())
            m.name = f.substr(9, f.size() - 13);
        register_custom_monster(m);
    }
}

void monster_turn_ends()
{
    for (auto& mo : monster)
    {
        int type = mo.type;
        const auto& mt = monster_type_db[type];
        if (mt.regeneration > 0 && mo.hitpoints < mt.hitpoints)
        {
            int value = std::min(rnd(mt.regeneration - 1) + 1, mt.hitpoints - mo.hitpoints);
            if (mo.xpos >= current_character.xpos - 6 && mo.xpos <= current_character.xpos + 6 &&
                mo.ypos >= current_character.ypos - 6 && mo.ypos <= current_character.ypos + 6)
            {
                message(replace_string(message_list[MESSAGE_MONSTER_REGENERATES], "[value]", str(value)), "", 0xffffff,
                        mt.tile, 3);
                star_circle_animation(4, mo.xpos - current_character.xpos + 6, mo.ypos - current_character.ypos + 6);
            }
            mo.hitpoints = std::min(mo.hitpoints + value, mt.hitpoints);
        }
    }
}

int alert_monster(int x, int y)
{
    int rc = 0;
    for (auto& m : monster)
        if (m.xpos == x && m.ypos == y)
        {
            m.alerted = 1;
            rc = 1;
        }
    return rc;
}

int monster_is_alerted(int x, int y)
{
    int rc = 0;
    for (auto& m : monster)
        if (m.xpos == x && m.ypos == y && m.alerted == 1)
            rc = 1;
    return rc;
}

int monster_adjust_damage(int monster_type, int damage, const std::string& damage_class, const std::string& affects_only)
{
    // faithful to the original: only the "resistance" halving reaches the return value
    int rc = damage;
    const auto& mt = monster_type_db[monster_type];
    if (compare_string_lists(mt.resistance_class, damage_class))
        rc = rc / 2;
    if (compare_string_lists(mt.vulnerable_class, damage_class))
        damage *= 2;
    if (compare_string_lists(mt.immune_class, damage_class))
        damage = 0;
    if (!affects_only.empty() && !compare_string_lists(mt.class_, affects_only))
        damage = 0;
    return rc;
}

}  // namespace ll
