// Lost Labyrinth: Portals - tests for the engine-free code (pb/ platform layer, XML, game data and rules).
// Loads the real Content/ folder through the same resource store the game uses (Content/manifest.txt).
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "game/Game.h"
#include "pb/MonsterBuild.h"
#include "game/MeshExamples.h"
#include "pb/MonsterModel.h"
#include "pb/Platform.h"
#include "pb/Xml.h"

namespace fs = std::filesystem;

namespace
{
int g_failed = 0, g_checks = 0;

void check(bool ok, std::string_view what, std::string_view file = __builtin_FILE(), int line = __builtin_LINE())
{
    ++g_checks;
    if (!ok)
    {
        ++g_failed;
        std::cerr << std::format("FAILED {}:{}: {}\n", file, line, what);
    }
}
#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)

std::vector<std::pair<std::string, std::function<void()>>>& registry()
{
    static std::vector<std::pair<std::string, std::function<void()>>> r;
    return r;
}
struct Register
{
    Register(std::string name, std::function<void()> f) { registry().emplace_back(std::move(name), std::move(f)); }
};
#define TEST(name)                                     \
    static void test_##name();                         \
    static const Register reg_##name{#name, test_##name}; \
    static void test_##name()

std::string readDisk(const fs::path& p)
{
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>{f}, std::istreambuf_iterator<char>{}};
}

// same as MainScene: every file listed in manifest.txt goes into the store (sounds only by name)
std::vector<std::string> loadContent()
{
    const fs::path root = LL_CONTENT_DIR;
    std::unordered_map<std::string, std::string> files;
    std::vector<std::string> names;
    const std::string manifest = readDisk(root / "manifest.txt");
    size_t pos                 = 0;
    while (pos < manifest.size())
    {
        size_t e = manifest.find('\n', pos);
        if (e == std::string::npos)
            e = manifest.size();
        std::string line = manifest.substr(pos, e - pos);
        pos              = e + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line.empty())
            continue;
        names.push_back(line);
        if (!line.ends_with(".ogg"))
            files[line] = readDisk(root / line);
    }
    auto copy = names;
    pb::Platform::get().setResources(std::move(files), std::move(names));
    return copy;
}
}  // namespace

// ---------------------------------------------------------------- pb helpers
TEST(pb_strings)
{
    CHECK(pb::trim("  ab c \t\r\n") == "ab c");
    CHECK(pb::trim(" \t ").empty());
    CHECK(pb::lcase("AbC-ÄX") == "abc-Äx");  // only ASCII is lowered
    CHECK(pb::filePart("maps/sub\\map_start.xml") == "map_start.xml");
    CHECK(pb::filePart("plain.xml") == "plain.xml");
    CHECK(pb::val(" 42") == 42);
    CHECK(pb::val("$ff") == 255);
    CHECK(pb::val("-7") == -7);
    CHECK(pb::str(-12) == "-12");
    CHECK(pb::rgb(1, 2, 3) == 0x030201u);
}

TEST(draw_mode_preference)
{
    for (int m = 0; m < pb::DRAW_MODE_COUNT; ++m)
        CHECK(pb::drawModeFromName(pb::drawModeName(m)) == m);
    CHECK(pb::drawModeFromName("unknown") == pb::DRAW_MODE_SPRITE);  // default
    // saved and loaded through ll::preferences.xml in the writable folder
    ll::preferences.draw_mode = pb::DRAW_MODE_POLYGON;
    ll::save_preferences();
    ll::load_preferences();
    CHECK(ll::preferences.draw_mode == pb::DRAW_MODE_POLYGON);
    CHECK(pb::Platform::get().drawMode() == pb::DRAW_MODE_POLYGON);
    ll::preferences.draw_mode = pb::DRAW_MODE_SPRITE;
    ll::save_preferences();
    ll::load_preferences();
    CHECK(pb::Platform::get().drawMode() == pb::DRAW_MODE_SPRITE);
}

TEST(sprite_filter_preference)
{
    for (int f = pb::SPRITE_FILTER_NORMAL; f <= pb::SPRITE_FILTER_MAX; ++f)
        CHECK(pb::spriteFilterFromName(pb::spriteFilterName(f)) == f);
    CHECK(pb::spriteFilterFromName("unknown") == pb::SPRITE_FILTER_XBRZ2);  // default
    CHECK(pb::nextSpriteFilter(pb::SPRITE_FILTER_XBRZ4, +1) == pb::SPRITE_FILTER_NORMAL);
    CHECK(pb::nextSpriteFilter(pb::SPRITE_FILTER_NORMAL, -1) == pb::SPRITE_FILTER_XBRZ4);
    ll::preferences.sprite_filter = pb::SPRITE_FILTER_NORMAL;  // the old way stays selectable
    ll::save_preferences();
    ll::load_preferences();
    CHECK(ll::preferences.sprite_filter == pb::SPRITE_FILTER_NORMAL);
    CHECK(pb::Platform::get().spriteFilter() == pb::SPRITE_FILTER_NORMAL);
    ll::preferences.sprite_filter = pb::SPRITE_FILTER_XBRZ2;
    ll::save_preferences();
    ll::load_preferences();
    CHECK(pb::Platform::get().spriteFilter() == pb::SPRITE_FILTER_XBRZ2);
    // the sheets know their tile grid, so xBRZ can scale every tile on its own
    const int s = pb::Platform::get().loadSheet("graphics/items.png", 32, 32);
    CHECK(pb::Platform::get().sheet(s).cellW == 32 && pb::Platform::get().sheet(s).cellH == 32);
}

TEST(pb_resources)
{
    CHECK(pb::fileExists("res:data/items.xml"));
    CHECK(pb::fileSize("res:data/items.xml") > 0);
    CHECK(pb::readFile("res:data/items.xml").has_value());
    CHECK(!pb::readFile("res:does/not/exist.xml").has_value());
    CHECK(pb::fileExists("res:sound/ding.ogg"));  // listed, not preloaded
    CHECK(pb::fileSize("res:sound/ding.ogg") == 1);
    pb::Platform::get().setResource("maps/__test.xml", "<map/>");
    CHECK(pb::readFile("res:maps/__test.xml") == std::optional<std::string>{"<map/>"});
}

TEST(pb_files_on_disk)
{
    const auto dir = fs::temp_directory_path() / "ll_tests_files";
    const auto f   = (dir / "a" / "b.txt").string();
    CHECK(pb::writeFile(f, "hello"));
    CHECK(pb::readFile(f) == std::optional<std::string>{"hello"});
    CHECK(pb::fileSize(f) == 5);
    CHECK(pb::removeFile(f));
    CHECK(!pb::fileExists(f));
}

TEST(pb_input_and_lists)
{
    auto& p = pb::Platform::get();
    p.onMouse(10, 20, true);
    CHECK(p.mouseX() == 10 && p.mouseY() == 20 && p.mouseLeft());
    CHECK(p.takeClick());
    CHECK(!p.takeClick());  // only once per press
    p.onMouse(11, 21, true);
    CHECK(!p.takeClick());  // still held
    p.onMouse(11, 21, false);
    p.onKey(pb::K_SPACE, true);
    CHECK(p.keyPushed(pb::K_SPACE) && p.keyPushed(pb::K_ALL));
    p.onKey(pb::K_SPACE, false);
    p.examineKeyboard();
    CHECK(p.keyReleased(pb::K_SPACE));
    p.examineKeyboard();
    CHECK(!p.keyReleased(pb::K_SPACE));
    p.onWheel(3);
    p.onWheel(-1);
    CHECK(p.mouseWheel() == 2 && p.mouseWheel() == 0);
    p.setMusic("sound/a.ogg");
    CHECK(p.takeMusic() == std::optional<std::string>{"sound/a.ogg"});
    CHECK(!p.takeMusic());
}

// ---------------------------------------------------------------- XML
TEST(xml_parse_serialize)
{
    pb::XmlDoc d;
    CHECK(d.parse(R"(<?xml version="1.0"?><root a="1 &amp; 2"><c x="&#x1F600;">t&lt;x</c><c/></root>)"));
    if (!d.root)
        return;
    CHECK(d.root->children.size() == 2);
    pb::XmlDoc d2;
    CHECK(d2.parse(d.serialize()));
    CHECK(d2.serialize() == d.serialize());
    // U+1F600 is 4 bytes in UTF-8
    CHECK(d.serialize().find("\xF0\x9F\x98\x80") != std::string::npos);
    pb::XmlDoc bad;
    CHECK(!bad.parse("<a><b></a>"));  // mismatched closing tag is an error (pugixml)
    CHECK(!bad.root && bad.error.find("line 1") != std::string::npos);
    CHECK(!bad.parse("<a>\n<b x=1/></a>") && bad.error.find("line 2") != std::string::npos);
    CHECK(!bad.parse(""));
}

TEST(xml_encodings)
{
    // ISO-8859-1 (data/*.xml) and windows-1252 are converted to UTF-8
    for (const char* enc : {"ISO-8859-1", "windows-1252"})
    {
        pb::XmlDoc d;
        CHECK(d.parse(std::string("<?xml version=\"1.0\" encoding=\"") + enc + "\"?><r t=\"\xE4\">\xFC<![CDATA[<x>]]></r>"));
        if (!d.root)
            continue;
        CHECK(d.root->attrOr("t") == "\xC3\xA4");
        CHECK(d.root->text == "\xC3\xBC<x>");
    }
    // UTF-8 with BOM, comments, whitespace text between children kept like before
    pb::XmlDoc u;
    CHECK(u.parse("\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"UTF-8\"?><!-- c --><r>a <c/> b</r>"));
    if (u.root)
    {
        CHECK(u.root->name == "r" && u.root->children.size() == 1);
        CHECK(u.root->text == "a  b");
    }
}

// ---------------------------------------------------------------- game data
TEST(game_databases_load)
{
    ll::load_preferences();
    ll::load_message_list();
    ll::load_sound();
    ll::load_sprites();
    ll::load_abilities_db();
    ll::load_monster_db();
    ll::load_power_db();
    ll::load_item_db();
    ll::ability_db_resolve_names();
    ll::item_db_resolve_names();
    CHECK(!ll::message_list[ll::MESSAGE_CHARACTER_INFO].empty());
    CHECK(ll::message_list[ll::MESSAGE_CHARACTER_INFO].find("???") == std::string::npos);
    CHECK(ll::message_list[ll::MESSAGE_SETTINGS_SPRITE_FILTER].find("???") == std::string::npos);
    CHECK(std::ranges::count_if(ll::item_db, [](const auto& i) { return !i.name.empty(); }) > 0);
    CHECK(std::ranges::count_if(ll::monster_type_db, [](const auto& m) { return !m.name.empty(); }) > 0);
    CHECK(std::ranges::count_if(ll::power_db, [](const auto& p) { return !p.name.empty(); }) > 0);
    CHECK(std::ranges::count_if(ll::ability_db, [](const auto& a) { return !a.name.empty(); }) > 0);
}

TEST(game_all_maps_load_and_roundtrip)
{
    int maps = 0;
    for (const auto& name : pb::Platform::get().resourceNames())
    {
        if (!name.starts_with("maps/") || !name.ends_with(".xml") || name == "maps/__test.xml")
            continue;
        ++maps;
        ll::map_struct m;
        ll::load_map(m, ll::res_path(name));
        CHECK(!m.mapfield.empty());
        // save and load again: the tiles must come back unchanged
        const auto tmp = (fs::temp_directory_path() / "ll_tests_roundtrip.xml").string();
        ll::save_map(m, tmp);
        ll::map_struct m2;
        ll::load_map(m2, tmp);
        bool same = m.mapfield.size() == m2.mapfield.size();
        for (size_t i = 0; same && i < m.mapfield.size(); ++i)
            same = m.mapfield[i].tile_type == m2.mapfield[i].tile_type &&
                   m.mapfield[i].portal_mapfile == m2.mapfield[i].portal_mapfile;
        check(same, std::format("map round trip {}", name));
    }
    CHECK(maps >= 3);
}

TEST(game_automap_saved_with_map)
{
    ll::map_struct m;
    ll::load_map(m, ll::res_path("maps/map_start.xml"));
    CHECK(ll::read_map_seen(m, 3, 4) == 0);  // shipped maps have no automap
    ll::set_map_seen(m, 3, 4);
    ll::set_map_seen(m, 49, 49);
    const auto tmp = (fs::temp_directory_path() / "ll_tests_automap.xml").string();
    ll::save_map(m, tmp);
    ll::map_struct m2;
    ll::load_map(m2, tmp);
    CHECK(ll::read_map_seen(m2, 3, 4) == 1);
    CHECK(ll::read_map_seen(m2, 49, 49) == 1);
    CHECK(ll::read_map_seen(m2, 4, 4) == 0);
}

TEST(game_walk_path)
{
    ll::load_map(ll::current_map, ll::res_path("maps/map_start.xml"));
    ll::monster.clear();
    for (auto& f : ll::current_map.mapfield)
        f.seen = 1;
    // start on a free field
    bool placed = false;
    for (int y = 1; y < ll::MAP_DIMENSION_Y - 1 && !placed; ++y)
        for (int x = 1; x < ll::MAP_DIMENSION_X - 1 && !placed; ++x)
            if (ll::field_is_blocked(ll::current_map, x, y) == 0 &&
                ll::read_map_portal_mapfilename(ll::current_map, x, y).empty())
            {
                ll::current_character.xpos = x, ll::current_character.ypos = y;
                placed = true;
            }
    CHECK(placed);
    // some field at least 4 steps away that has a path: every step goes to a neighbour and ends on the target
    bool found = false;
    for (int y = 0; y < ll::MAP_DIMENSION_Y && !found; ++y)
        for (int x = 0; x < ll::MAP_DIMENSION_X && !found; ++x)
        {
            if (std::abs(x - ll::current_character.xpos) + std::abs(y - ll::current_character.ypos) < 4)
                continue;
            const auto path = ll::find_walk_path(x, y);
            if (path.empty())
                continue;
            found = true;
            int cx = ll::current_character.xpos, cy = ll::current_character.ypos;
            bool ok = true;
            for (const auto& [px, py] : path)
            {
                ok = ok && std::abs(px - cx) + std::abs(py - cy) == 1 &&
                     ll::field_is_blocked(ll::current_map, px, py) == 0;
                cx = px, cy = py;
            }
            CHECK(ok);
            CHECK(cx == x && cy == y);
        }
    CHECK(found);
    // unseen fields are not used
    for (auto& f : ll::current_map.mapfield)
        f.seen = 0;
    CHECK(ll::find_walk_path(ll::current_character.xpos + 3, ll::current_character.ypos).empty());
}

TEST(game_message_log_and_slots)
{
    ll::clear_message_log();
    ll::log_message("Hello", "", 0xffffff);
    ll::log_message("Hello", "", 0xffffff);  // the same right away is kept once
    ll::log_message("World", "line 2", 0xff00ff);
    CHECK(ll::save_slot_dir(1) == "savegame");
    CHECK(ll::save_slot_dir(3) == "savegame_3");
    ll::preferences.save_slot = 3;
    ll::save_preferences();
    ll::load_preferences();
    CHECK(ll::preferences.save_slot == 3);
    CHECK(ll::save_dir() == "savegame_3");
    ll::preferences.save_slot = 1;
    ll::save_preferences();
    ll::load_preferences();
    CHECK(ll::save_dir() == "savegame");
    CHECK(ll::message_list[ll::MESSAGE_MENU_SPLASH_SAVE_SLOT].find("???") == std::string::npos);
}

TEST(game_map_zoom)
{
    auto& p = pb::Platform::get();
    p.setMapZoom(1.f);
    CHECK(p.mapZoom() == 1.f);
    int vx = 0, vy = 0;
    ll::map_view_point(100, 300, vx, vy);  // unzoomed: the same point
    CHECK(vx == 100 && vy == 300);
    CHECK(ll::map_view_tiles() == 6);
    p.zoomMap(2.f);  // main thread: wheel / pinch
    CHECK(p.mapZoom() == 2.f);
    ll::map_view_point(208 + 64, 208 - 64, vx, vy);  // zoomed in: half as far from the player's field
    CHECK(vx == 208 + 32 && vy == 208 - 32);
    CHECK(ll::map_view_field(vx) == 7 && ll::map_view_field(vy) == 5);
    p.zoomMap(100.f);
    CHECK(p.mapZoom() == pb::Platform::kMapZoomMax);
    p.zoomMap(0.0001f);
    CHECK(p.mapZoom() == pb::Platform::kMapZoomMin);
    CHECK(ll::map_view_tiles() == 13);  // zoomed out: more fields around the player
    ll::map_view_point(0, 0, vx, vy);
    CHECK(ll::map_view_field(vx) < 0 && ll::map_view_field(-1) == -1 && ll::map_view_field(-32) == -1 &&
          ll::map_view_field(-33) == -2);
    // saved with the preferences (in the game the save hook does this from flip())
    ll::preferences.map_zoom = 1.5f;
    ll::save_preferences();
    p.setMapZoom(1.f);
    ll::load_preferences();
    CHECK(ll::preferences.map_zoom == 1.5f && p.mapZoom() == 1.5f);
    p.setMapZoom(1.f);
    ll::preferences.map_zoom = 1.f;
    ll::save_preferences();
    ll::load_preferences();
    CHECK(p.mapZoom() == 1.f);
    // pinch is a product of ratios and is taken once
    p.onPinch(1.5f);
    p.onPinch(2.f);
    CHECK(p.takePinch() == 3.f && p.takePinch() == 1.f);
}

// ---------------------------------------------------------------- monster editor (pb::mon)
namespace
{
// top view test creature: round body, smaller head in front (+y is up in the image = row 0), 6 legs
pb::mon::Image make_bug_image()
{
    pb::mon::Image img;
    img.w = img.h = 96;
    img.rgba.assign((size_t)img.w * img.h * 4, 0);
    auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b) {
        if (x < 0 || y < 0 || x >= img.w || y >= img.h)
            return;
        auto* px = &img.rgba[((size_t)y * img.w + x) * 4];
        px[0] = r, px[1] = g, px[2] = b, px[3] = 255;
    };
    auto disc = [&](float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b) {
        for (int y = 0; y < img.h; ++y)
            for (int x = 0; x < img.w; ++x)
                if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= rad * rad)
                    put(x, y, r, g, b);
    };
    auto line = [&](float x0, float y0, float x1, float y1, float th) {
        for (int i = 0; i <= 200; ++i)
        {
            const float u = i / 200.f;
            disc(x0 + (x1 - x0) * u, y0 + (y1 - y0) * u, th, 60, 40, 20);
        }
    };
    for (int k = 0; k < 3; ++k)
    {
        const float y = 44.f + k * 10.f;
        line(48, y, 12, y - 14 + k * 14, 2.2f);
        line(48, y, 84, y - 14 + k * 14, 2.2f);
    }
    disc(48, 54, 17, 150, 40, 30);
    disc(48, 30, 9, 90, 20, 20);
    return img;
}
}  // namespace

TEST(monster_triangulate_with_hole)
{
    using pb::mon::Pt;
    const std::vector<Pt> outer{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    const std::vector<std::vector<Pt>> holes{{{3, 3}, {3, 7}, {7, 7}, {7, 3}}};
    std::vector<Pt> pts;
    std::vector<uint16_t> tris;
    pb::mon::triangulate(outer, holes, pts, tris);
    CHECK(tris.size() % 3 == 0 && !tris.empty());
    float area = 0;
    for (size_t i = 0; i + 2 < tris.size(); i += 3)
    {
        const Pt a = pts[tris[i]], b = pts[tris[i + 1]], c = pts[tris[i + 2]];
        area += std::abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * 0.5f;
    }
    check(std::abs(area - 84.f) < 0.01f, std::format("triangle area {} (want 84)", area));
}

TEST(monster_build_from_image)
{
    pb::mon::Model m;
    m.name = "test_bug";
    pb::mon::BuildInfo info;
    CHECK(pb::mon::buildFromImage(make_bug_image(), m, &info));
    CHECK(!m.polys.empty());
    CHECK(m.parts.size() >= 4);  // body + head + legs
    CHECK(info.bodyType == "insect");
    int legs = 0, heads = 0;
    for (auto& p : m.parts)
    {
        legs += p.role == pb::mon::Role::Leg;
        heads += p.role == pb::mon::Role::Head;
    }
    check(legs >= 4, std::format("legs found: {}", legs));
    CHECK(heads == 1);
    for (auto& p : m.polys)
    {
        CHECK(!p.tris.empty());
        CHECK(p.part >= 0 && p.part < (int)m.parts.size());
        for (auto& q : p.outer)
            CHECK(std::abs(q.x) <= pb::mon::kBox * 0.5f + 1 && std::abs(q.y) <= pb::mon::kBox * 0.5f + 1);  // centred box
    }
    const float cov = pb::mon::coverage(m);
    CHECK(cov > 0.1f && cov < 1.f);
    // no pixels -> no model
    pb::mon::Image empty;
    empty.w = empty.h = 8;
    empty.rgba.assign(8 * 8 * 4, 0);
    pb::mon::Model m2;
    CHECK(!pb::mon::buildFromImage(empty, m2));
}

TEST(monster_animations_loop)
{
    pb::mon::Model m;
    m.name = "test_bug";
    CHECK(pb::mon::buildFromImage(make_bug_image(), m));
    pb::mon::generateAnimations(m);
    for (int pose = 0; pose < pb::mon::kPoses; ++pose)
        check(!m.poses[(size_t)pose].tracks.empty(), std::format("pose {} has tracks", pose));
    std::vector<pb::mon::PartXf> a, b;
    for (int pose : {0, 1})  // idle and run must repeat exactly (frames are baked as loops)
    {
        CHECK(pb::mon::poseLoops(pose));
        const float len = m.poses[(size_t)pose].length;
        pb::mon::evaluate(m, pose, 0.f, a);
        pb::mon::evaluate(m, pose, len, b);
        bool same = a.size() == b.size() && a.size() == m.parts.size();
        for (size_t i = 0; same && i < a.size(); ++i)
            same = std::abs(a[i].tx - b[i].tx) < 1e-3f && std::abs(a[i].ty - b[i].ty) < 1e-3f &&
                   std::abs(a[i].a - b[i].a) < 1e-3f && std::abs(a[i].b - b[i].b) < 1e-3f;
        check(same, std::format("pose {} loops", pose));
    }
    // the dead pose ends faded or lying still: alpha never above 1
    pb::mon::evaluate(m, 3, m.poses[3].length, a);
    for (auto& x : a)
        CHECK(x.alpha >= 0.f && x.alpha <= 1.f);
}

TEST(monster_model_xml_roundtrip)
{
    pb::mon::Model m;
    m.name = "test_bug";
    CHECK(pb::mon::buildFromImage(make_bug_image(), m));
    m.behavior      = pb::mon::suggestBehavior(m);
    m.game.nameEn   = "Test bug";
    m.game.nameDe   = "Testkäfer";
    m.game.hitpoints = 17;
    const std::string xml = pb::mon::toXml(m);
    pb::mon::Model r;
    std::string err;
    CHECK(pb::mon::fromXml(xml, r, &err));
    check(err.empty(), err);
    CHECK(r.name == m.name && r.game.nameDe == m.game.nameDe && r.game.hitpoints == 17);
    CHECK(r.behavior.type == m.behavior.type);
    CHECK(r.parts.size() == m.parts.size() && r.polys.size() == m.polys.size());
    for (size_t i = 0; i < r.polys.size() && i < m.polys.size(); ++i)
    {
        CHECK(r.polys[i].color == m.polys[i].color && r.polys[i].part == m.polys[i].part);
        CHECK(r.polys[i].outer.size() == m.polys[i].outer.size());
        CHECK(!r.polys[i].tris.empty());
    }
    for (size_t p = 0; p < r.poses.size(); ++p)
        CHECK(r.poses[p].tracks.size() == m.poses[p].tracks.size());
    CHECK(pb::mon::toXml(r) == xml);
    CHECK(!pb::mon::fromXml("<nope/>", r, &err));
}

TEST(monster_register_in_game)  // after game_databases_load
{
    CHECK(ll::custom_monster_type("beispiel_spinne") > 0);  // Content/monsters, loaded by load_monster_db
    pb::mon::Model m;
    m.name = "test_bug";
    CHECK(pb::mon::buildFromImage(make_bug_image(), m));
    m.game.nameEn = "Test bug";
    m.behavior.type = pb::mon::Behavior::Ambush;
    const int id = ll::register_custom_monster(m);
    CHECK(id >= 200 && id < ll::MAX_NUMBER_OF_MONSTER_TYPES);
    CHECK(ll::custom_monster_type("test_bug") == id);
    const auto& mt = ll::monster_type_db[id];
    CHECK(mt.class_ == "custom:test_bug" && mt.custom_slot >= 0);
    CHECK(mt.behavior == (int)pb::mon::Behavior::Ambush && mt.no_random == 1);
    CHECK(pb::mon::Library::get().model(mt.custom_slot) != nullptr);
    // registering again keeps the id, a wanted free id moves it
    CHECK(ll::register_custom_monster(m) == id);
    m.game.id = id + 1;
    const int id2 = ll::register_custom_monster(m);
    CHECK(id2 == id + 1 && ll::monster_type_db[id].name.empty());
    CHECK(ll::custom_monster_type("test_bug") == id2);
    ll::reset_monster_type(ll::monster_type_db[id2]);
}

TEST(monster_mesh_model)  // mesh editor: solids, 3D channels, xml, the example files
{
    pb::mon::Model m;
    m.name = "test_mesh";
    m.view = pb::mon::View::Mesh;
    m.ensureRoot();
    pb::mon::Part body;
    body.name   = "body";
    body.role   = pb::mon::Role::Body;
    body.pivotZ = 6;
    m.parts.push_back(body);
    pb::mon::Solid s;
    s.prim  = pb::mon::Prim::Cylinder;
    s.part  = 1;
    s.x     = 1, s.y = -2, s.z = 6;
    s.sx    = 8, s.sy = 6, s.sz = 10;
    s.rx    = 15, s.rz = 90;
    s.taper = 0.5f, s.detail = 12;
    s.color = 0xff336699u;
    m.solids.push_back(s);
    s.prim   = pb::mon::Prim::Pyramid;
    s.detail = 99;  // clamped to 16
    m.solids.push_back(s);
    pb::mon::Track tr;
    tr.part = 1;
    tr.ch   = pb::mon::Channel::RotX;
    tr.amp  = 20;
    m.poses[1].tracks.push_back(tr);
    tr.ch  = pb::mon::Channel::Z;
    tr.amp = 1.5f;
    m.poses[0].tracks.push_back(tr);
    m.shine = 0.6f;
    m.ensureRoot();
    m.fixPoseLengths();
    CHECK(m.solids[1].detail == 16);
    const std::string xml = pb::mon::toXml(m);
    pb::mon::Model r;
    std::string err;
    CHECK(pb::mon::fromXml(xml, r, &err));
    check(err.empty(), err);
    CHECK(r.view == pb::mon::View::Mesh && r.solids.size() == 2 && std::abs(r.shine - 0.6f) < 1e-4f);
    CHECK(r.solids[0].prim == pb::mon::Prim::Cylinder && r.solids[1].prim == pb::mon::Prim::Pyramid);
    CHECK(std::abs(r.solids[0].rx - 15.f) < 1e-4f && std::abs(r.solids[0].taper - 0.5f) < 1e-4f);
    CHECK(r.solids[0].color == 0xff336699u && r.solids[0].part == 1 && r.parts[1].pivotZ == 6.f);
    CHECK(r.poses[1].tracks.size() == 1 && r.poses[1].tracks[0].ch == pb::mon::Channel::RotX);
    CHECK(r.poses[0].tracks.size() == 1 && r.poses[0].tracks[0].ch == pb::mon::Channel::Z);
    CHECK(pb::mon::toXml(r) == xml);
    // the examples from the mesh editor are loaded with the other monsters
    for (const char* name : {"beispiel_golem", "beispiel_auge"})
    {
        const int id = ll::custom_monster_type(name);
        check(id > 0, name);
        if (id <= 0)
            continue;
        check(id == (std::string_view(name) == "beispiel_golem" ? 210 : 211), name);  // fixed ids, map_valley2.xml
        const auto model = pb::mon::Library::get().model(ll::monster_type_db[id].custom_slot);
        CHECK(model && model->view == pb::mon::View::Mesh && !model->solids.empty());
    }
}

TEST(game_models_3d_switch)  // settings "3D models": spiders, ant lion, scorpion get their 3D shapes
{
    int widow = 0, antlion = 0;
    for (int i = 1; i < ll::MAX_NUMBER_OF_MONSTER_TYPES; ++i)
    {
        if (!widow && ll::monster_type_db[i].tile == 32)
            widow = i;
        if (!antlion && pb::lcase(ll::monster_type_db[i].class_).find("antlion") != std::string::npos)
            antlion = i;
    }
    CHECK(widow > 0 && antlion > 0);
    const int saved = ll::preferences.models_3d;
    ll::preferences.models_3d = 0;
    CHECK(ll::creature_kind(widow) == pb::CREATURE_SPIDER && ll::creature_variant(widow) == 3);
    CHECK(ll::creature_kind(antlion) == pb::CREATURE_ANTLION);
    ll::preferences.models_3d = 1;
    CHECK(ll::creature_kind(widow) == pb::CREATURE_SPIDER3D && ll::creature_variant(widow) == 4);
    CHECK(ll::creature_kind(antlion) == pb::CREATURE_ANTLION3D);
    // giant ant (type 68, sprite) becomes the 3D ant; the ant queen (type 78) is always 3D
    CHECK(ll::creature_kind(68) == pb::CREATURE_ANT3D && ll::creature_variant(68) == 0);
    CHECK(ll::creature_kind(78) == pb::CREATURE_ANT3D && ll::creature_variant(78) == 1);
    ll::preferences.models_3d = 0;
    CHECK(ll::creature_kind(68) < 0 && ll::creature_variant(68) < 0);
    CHECK(ll::creature_kind(78) == pb::CREATURE_ANT3D && ll::creature_variant(78) == 1);
    ll::preferences.models_3d = saved;
}

TEST(mesh_editor_examples)  // every example of the mesh editor is a valid mesh model and survives the xml
{
    CHECK(ll::meshex::count() >= 16);
    for (int i = 0; i < ll::meshex::count(); ++i)
    {
        const pb::mon::Model m = ll::meshex::make(i);
        const std::string what = ll::meshex::nameEn(i);
        check(m.view == pb::mon::View::Mesh && !m.solids.empty() && !m.name.empty(), what);
        check(!ll::meshex::nameDe(i).empty() && !m.game.nameDe.empty(), what);
        for (const auto& so : m.solids)
            check(so.part >= 0 && so.part < (int)m.parts.size(), what);
        for (const auto& pa : m.poses)
            for (const auto& tr : pa.tracks)
                check(tr.part >= 0 && tr.part < (int)m.parts.size(), what);
        pb::mon::Model r;
        std::string err;
        check(pb::mon::fromXml(pb::mon::toXml(m), r, &err) && r.solids.size() == m.solids.size(), what + " " + err);
    }
    CHECK(ll::meshex::make(-1).solids.empty() && ll::meshex::make(ll::meshex::count()).solids.empty());
}

TEST(game_string_lists)
{
    CHECK(ll::compare_string_lists("slowed|poisoned", "poisoned"));
    CHECK(!ll::compare_string_lists("slowed", "poisoned"));
    CHECK(ll::replace_string("a [v] b [v]", "[v]", "7") == "a 7 b 7");
    CHECK(ll::replace_string("A [V]", "[v]", "1", true) == "A 1");
    CHECK(ll::compare_string_lists(ll::add_string_list("a", "b"), "b"));
}

int main()
{
    const auto writable = fs::temp_directory_path() / "ll_tests_writable";
    fs::create_directories(writable / "config");
    fs::create_directories(writable / "savegame");
    pb::Platform::get().setWritableRoot(writable.string());
    pb::Platform::get().setResourceRoot(".");
    loadContent();

    for (const auto& [name, fn] : registry())
    {
        const int before = g_failed;
        try
        {
            fn();
        }
        catch (const pb::QuitException&)
        {
            check(false, "error_message() was called (see stderr)");
        }
        catch (const std::exception& e)
        {
            check(false, std::format("exception: {}", e.what()));
        }
        std::cout << std::format("{:<36} {}\n", name, g_failed == before ? "ok" : "FAILED");
    }
    std::cout << std::format("{} checks, {} failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}
