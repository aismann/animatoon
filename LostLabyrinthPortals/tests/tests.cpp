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
