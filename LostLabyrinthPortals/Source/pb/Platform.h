// Lost Labyrinth: Portals - Axmol port
// Thin "PureBasic-like" platform layer: the original game logic runs on its own
// thread with blocking loops (FlipBuffers / Delay / ExamineKeyboard); this layer
// hands finished frames over to the Axmol render thread and feeds input back.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace pb
{

// thrown inside the game thread when the window is closed
struct QuitException
{};

// ---------------------------------------------------------------- colours
// PureBasic packs colours as 0x00BBGGRR
constexpr uint32_t rgb(int r, int g, int b)
{
    return static_cast<uint32_t>(r & 255) | static_cast<uint32_t>(g & 255) << 8 | static_cast<uint32_t>(b & 255) << 16;
}
static_assert(rgb(0x12, 0x34, 0x56) == 0x563412);

// ---------------------------------------------------------------- fonts
enum Font
{
    FONT_DEFAULT = 0,
    FONT_SMALL,
    FONT_HARRINGTON,
    FONT_ARIAL_NORMAL,
    FONT_VERDANA,
    FONT_VERDANA_BOLD,
    FONT_COUNT
};

// ---------------------------------------------------------------- keys
// subset of PureBasic keycodes that the game uses; values are our own indices
enum Key
{
    K_NONE = 0,
    K_ESCAPE,
    K_RETURN,
    K_SPACE,
    K_UP,
    K_DOWN,
    K_LEFT,
    K_RIGHT,
    K_LEFT_ALT,
    K_PAGE_UP,
    K_PAGE_DOWN,
    K_F1,
    K_BACKSPACE,
    K_DELETE,
    K_TAB,
    K_0,
    K_A     = K_0 + 10,  // K_A .. K_Z follow
    K_Z     = K_A + 25,
    K_ALL   = 200,  // pseudo key: "any key"
    K_COUNT = 201
};
// key of a letter: letterKey('X') == K_X
constexpr int letterKey(char c)
{
    return K_A + (c - 'A');
}
static_assert(letterKey('A') == K_A && letterKey('Z') == K_Z);

// ---------------------------------------------------------------- draw commands
// pose of an animated DrawNode monster (Cmd::Creature)
enum class CreaturePose : uint8_t
{
    CREATURE_IDLE = 0,
    CREATURE_RUN,
    CREATURE_FIGHT,
    CREATURE_DEAD
};
using enum CreaturePose;

struct Cmd
{
    enum class Type : uint8_t
    {
        Blit,
        Box,
        Line,
        Text,
        Shape,    // vector graphic drawn by MainScene with an ax::DrawNode, id in `sheet` (see ShapeId)
        Creature,  // animated DrawNode monster, kind in `sheet` (CreatureId), animated by MainScene every frame
        MapZoom,   // the commands after it belong to the map view (opaque = on) and are zoomed by MainScene, see mapZoomGroup
        Web        // spider web (DrawNode, see WebShape.h): style in `sheet`, seed in `poseStart`, size in tiles in sw x sh,
                   // thread thickness (0..2) in `variant`
    };
    using enum Type;  // Cmd::Blit etc. still work, but Type no longer converts to int by accident
    Type type     = Box;
    bool opaque   = false;  // blit: ignore alpha channel of the image; creature: draw live (never baked)
    uint8_t alpha = 255;
    uint8_t font  = 0;
    int sheet     = -1;
    int sx = 0, sy = 0, sw = 0, sh = 0;  // source rect (blit)
    float x = 0, y = 0, w = 0, h = 0;    // destination
    uint32_t color = 0, bg = 0;
    std::string text;
    // Creature: look (variant of the kind), pose (CreaturePose), facing (0 up, 1 right, 2 down, 3 left) and
    // the elapsedMs() time the pose started; MainScene animates from that time on its own clock
    uint8_t variant = 0, facing = 2;
    CreaturePose pose = CREATURE_IDLE;
    uint32_t poseStart = 0;
};

// animated monsters for Cmd::Creature (drawn with DrawNode only)
enum CreatureId
{
    CREATURE_SPIDER = 0,  // see SpiderShape.h
    CREATURE_ANTLION,     // see AntlionShape.h
    CREATURE_SCORPION,    // see ScorpionShape.h
    CREATURE_TIGER,       // see TigerShape.h
    CREATURE_ZOMBIE,      // see ZombieShape.h
    CREATURE_CUSTOM,      // made in the monster editor: variant = slot in pb::mon::Library, see CustomMonsterShape.h
    CREATURE_CRYSTAL,     // 3D mesh crystal sentinel, see CrystalShape.h
    CREATURE_SPIDER3D,    // 3D mesh spider, see Spider3DShape.h
    CREATURE_ANTLION3D,   // 3D mesh ant lion, see Antlion3DShape.h
    CREATURE_SCORPION3D,  // 3D mesh scorpion, see Scorpion3DShape.h
    CREATURE_PLAYER3D,    // 3D player character, see Player3DShape.h
    CREATURE_ANT3D,       // 3D giant ant / ant queen, see Ant3DShape.h
    CREATURE_COUNT
};

// vector graphics for Cmd::Shape (MainScene keeps one DrawNode per id)
enum ShapeId
{
    SHAPE_BODY = 0,  // body outline of the character info screen (was graphics/Body.png), see BodyShape.h
    SHAPE_COUNT
};
// How MainScene shows the DrawNode graphics (creatures, webs, shapes); settings menu and F2 switch it.
enum DrawMode
{
    DRAW_MODE_DRAWNODE = 0,  // redrawn live as ax::DrawNode every frame (the old way)
    DRAW_MODE_SPRITE,        // baked once per frame/size with DrawNodeToSprite, shown as plain sprites (default)
    DRAW_MODE_POLYGON,       // like SPRITE, but trimmed to the outline with ax::AutoPolygon (writes PNGs, slow to bake)
    DRAW_MODE_COUNT
};
constexpr std::string_view drawModeName(int mode)
{
    return mode == DRAW_MODE_DRAWNODE ? "DrawNode" : mode == DRAW_MODE_POLYGON ? "SpritePolygon" : "Sprite";
}
constexpr int drawModeFromName(std::string_view name)
{
    return name == "DrawNode" ? DRAW_MODE_DRAWNODE : name == "SpritePolygon" ? DRAW_MODE_POLYGON : DRAW_MODE_SPRITE;
}

// How MainScene shows the image sheets (PNG sprites); settings menu switches it. The value is the xBRZ factor.
enum SpriteFilter
{
    SPRITE_FILTER_NORMAL = 1,  // the old way: the PNG as it is (nearest-neighbour when enlarged)
    SPRITE_FILTER_XBRZ2  = 2,  // upscaled once with xBRZ 2x before it goes into the texture cache (SpriteEx), default
    SPRITE_FILTER_XBRZ3  = 3,
    SPRITE_FILTER_XBRZ4  = 4,
    SPRITE_FILTER_MAX    = SPRITE_FILTER_XBRZ4
};
constexpr std::string_view spriteFilterName(int filter)
{
    return filter == SPRITE_FILTER_XBRZ2   ? "xBRZ 2x"
           : filter == SPRITE_FILTER_XBRZ3 ? "xBRZ 3x"
           : filter == SPRITE_FILTER_XBRZ4 ? "xBRZ 4x"
                                           : "Normal";
}
constexpr int spriteFilterFromName(std::string_view name)
{
    return name == "Normal"    ? SPRITE_FILTER_NORMAL
           : name == "xBRZ 3x" ? SPRITE_FILTER_XBRZ3
           : name == "xBRZ 4x" ? SPRITE_FILTER_XBRZ4
                               : SPRITE_FILTER_XBRZ2;
}
// next filter in the settings list (Normal -> 2x -> 3x -> 4x -> Normal), dir = +1 / -1
constexpr int nextSpriteFilter(int filter, int dir)
{
    const int n = SPRITE_FILTER_MAX;  // values 1..n
    return ((filter - 1 + dir) % n + n) % n + 1;
}

// native size of SHAPE_BODY in its own units = pixel size of the old Body.png
constexpr float BODY_SHAPE_W = 379.f, BODY_SHAPE_H = 811.f;

struct Sheet
{
    std::string path;  // relative to the resource root (or absolute, see loadSheetFile)
    int w = 0, h = 0;
    bool keyBlack = true;  // pure black = transparent (PureBasic colour key); off for editor images
    int cellW = 0, cellH = 0;  // grid of tiles / frames (0 = one picture); xBRZ scales every cell on its own
};

// decodes PNG / JPG bytes into RGBA (set by MainScene with ax::Image; the game thread uses it in the monster editor)
using ImageDecoder = std::function<bool(const std::string& bytes, int& w, int& h, std::vector<uint8_t>& rgba)>;

// ---------------------------------------------------------------- list menu (ax::ui::ListView overlay)
// The game thread describes a scrollable menu list, the Axmol thread shows it as ui::ListView (touch drag,
// mouse wheel, hover; see ListMenuView) and reports hover / clicks back. Coordinates are game coordinates.
struct ListMenuEntry
{
    int sheet = -1;  // icon: sheet id + source rect (sheet < 0: no icon)
    int sx = 0, sy = 0, sw = 0, sh = 0;
    std::string title, subtitle;
    uint32_t titleColor = 0xffffff, subtitleColor = 0xffffff;
    uint8_t titleFont = 0, subtitleFont = 0;
};

struct ListMenuSpec
{
    float x = 0, y = 0, w = 0, h = 0;  // whole list incl. scroll bar, top-left origin
    float rowHeight = 32;
    float textX     = 36;  // text column, relative to the row
    std::vector<ListMenuEntry> entries;
};

// ---------------------------------------------------------------- text input (ax::ui::EditBox overlay)
// The game thread asks for a line of text (level editor: names, file names, numbers); MainScene shows an
// ui::EditBox at the given rect (game coordinates) and opens the keyboard (native on Android / Windows).
struct TextInputState
{
    bool open       = false;
    uint64_t version = 0;  // changes when a new input is opened
    float x = 0, y = 0, w = 0, h = 0;
    std::string text;  // initial text
    bool numeric = false;
};

struct ListMenuState
{
    bool open               = false;
    uint64_t contentVersion = 0, selectVersion = 0, scrollVersion = 0;
    int selected            = 0;
    uint32_t highlightColor = 0;
    int scrollIndex         = 0;
    ListMenuSpec spec;
};

// ---------------------------------------------------------------- state shared by both threads
class Platform
{
public:
    static Platform& get();

    // ---- setup (main thread, before the game thread starts)
    void setResourceRoot(const std::string& root) { _resRoot = root; }
    void setWritableRoot(const std::string& root) { _writeRoot = root; }
    const std::string& resRoot() const { return _resRoot; }
    const std::string& writeRoot() const { return _writeRoot; }
    void setGlyphWidths(int font, const std::vector<float>& widths, float lineHeight);

    // ---- bundled game data (preloaded on the main thread via Axmol's FileUtils, so it also works from an Android
    // APK). Paths of the form "res:<relative path>" are served from this store by readFile()/fileSize()/fileExists().
    void setResources(std::unordered_map<std::string, std::string>&& files, std::vector<std::string>&& names);
    const std::vector<std::string>& resourceNames() const { return _resNames; }
    // game thread: replace / add one bundled file in the store (level editor saves maps); adds it to resourceNames()
    void setResource(const std::string& relPath, const std::string& data);
    // folder the bundled files come from on disk ("" or not writable on Android: inside the APK). On Windows the
    // build's Content folder links to the project's Content folder, so the level editor saves maps right there.
    void setResourceDiskRoot(const std::string& dir) { _resDiskRoot = dir; }
    const std::string& resourceDiskRoot() const { return _resDiskRoot; }

    // ---- sheets (images)
    // dedups, reads image size from header; cellW/cellH = tile grid of the sheet (0 = one picture)
    int loadSheet(const std::string& relPath, int cellW = 0, int cellH = 0);
    // an image file on disk (absolute path) with a known size, shown as it is (no black colour key)
    int loadSheetFile(const std::string& absPath, int w, int h);
    // ---- image decoding (PNG / JPG -> RGBA), see ImageDecoder
    void setImageDecoder(ImageDecoder d) { _imageDecoder = std::move(d); }
    bool decodeImage(const std::string& bytes, int& w, int& h, std::vector<uint8_t>& rgba) const
    {
        return _imageDecoder && _imageDecoder(bytes, w, h, rgba);
    }
    const Sheet& sheet(int id) const { return _sheets[id]; }
    int sheetCount() const;

    // ---- game thread: drawing
    void clearScreen(uint32_t color = 0);
    void blit(int sheet,
              int sx,
              int sy,
              int sw,
              int sh,
              float x,
              float y,
              int alpha   = 255,
              bool opaque = false,
              float dw    = 0,
              float dh    = 0);
    void blitFull(int sheet, float x, float y, int alpha = 255, bool opaque = false);
    void box(float x, float y, float w, float h, uint32_t color, int alpha = 255);
    void line(float x1, float y1, float x2, float y2, uint32_t color);
    void shape(int id, float x, float y, float w, float h);  // vector graphic (ShapeId) into the rect x,y,w,h
    // animated DrawNode monster (CreatureId) into the tile rect x,y,w,h, see Cmd::Creature
    // live = always drawn as DrawNode, never baked (monster editor preview, changes all the time)
    void creature(int id, int variant, CreaturePose pose, int facing, uint32_t poseStart, float x, float y, float w, float h,
                  int alpha = 255, bool live = false);
    // spider web over tilesW x tilesH map tiles into the rect x,y,w,h (style: webshape::Style, -1 = from the seed),
    // see Cmd::Web
    // the web is spun from the centre of the rect
    // thickness of the threads: 0 thin, 1 medium, 2 thick
    void web(uint32_t seed, int style, int tilesW, int tilesH, float x, float y, float w, float h, int alpha = 255,
             int thickness = 1);
    void text(float x, float y, const std::string& s, uint32_t fg, uint32_t bg = 0, int alpha = 255);
    void setFont(int font) { _font = font; }
    float textWidth(std::string_view s) const;
    float textHeight(std::string_view s = {}) const;
    void flip();           // publish frame, wait until it has been presented
    void delayMs(int ms);  // interruptible sleep
    void requestScreenshot(const std::string& relPathWritable);

    // ---- game thread: list menu (ui::ListView overlay)
    void listMenuOpen(const ListMenuSpec& spec);  // show / replace content (scroll position is kept)
    void listMenuSelect(int index, uint32_t highlightColor);
    void listMenuScrollTo(int index);  // scroll just enough to show the entry (keyboard navigation)
    void listMenuClose();
    int listMenuTakeHover();  // entry the mouse entered since the last call, -1 = none
    int listMenuTakeClick();  // entry clicked / tapped since the last call, -1 = none

    // ---- game thread: text input (ui::EditBox overlay)
    void textInputOpen(const std::string& text, float x, float y, float w, float h, bool numeric = false);
    void textInputClose();
    std::string textInputText();               // what is in the box right now
    std::optional<std::string> textInputTakeReturn();  // the text, once after RETURN / "done" on the keyboard

    // ---- game thread: input
    void examineKeyboard();
    bool keyPushed(int key) const;
    bool keyReleased(int key) const;  // released since last examineKeyboard(); K_ALL = any key
    int mouseX() const { return _mouseX.load(std::memory_order_relaxed); }
    int mouseY() const { return _mouseY.load(std::memory_order_relaxed); }
    bool mouseLeft() const { return _mouseLeft.load(std::memory_order_relaxed); }
    bool takeClick() { return _clicked.exchange(false); }  // left button went down since last call
    void examineMouse();
    int mouseWheel();
    uint32_t elapsedMs() const;

    // ---- sound (game thread posts, main thread plays)
    void playSound(const std::string& resRelPath, float volume);
    std::vector<std::pair<std::string, float>> takeSounds();
    void setMusic(const std::string& resRelPath);  // looping background music, "" = stop
    std::optional<std::string> takeMusic();        // main thread: the new music if it changed ("" = stop)

    // ---- main thread: renderer side
    // swaps a new frame into `io` and returns its clear colour, nullopt if nothing new. Pass the same vector every
    // time: the platform gets the old buffer back and reuses its memory for the next frame (no allocations per frame)
    std::optional<uint32_t> takeFrame(std::vector<Cmd>& io);
    void onKey(int key, bool down);
    void onMouse(int x, int y, bool left);
    void onWheel(int delta);
    void requestQuit();
    bool quitting() const { return _quit; }
    // on-screen controller buttons (settings switch); written by the game thread, read by MainScene
    void setControllerVisible(bool v) { _controllerVisible = v; }
    bool controllerVisible() const { return _controllerVisible; }
    // drawing mode of the DrawNode graphics (pb::DrawMode). The game thread sets it from the preferences; the F2 key
    // (main thread) cycles it and the game thread then saves it through the hook (called from flip()).
    void setDrawMode(int mode) { _drawMode = std::clamp(mode, 0, DRAW_MODE_COUNT - 1); }
    int drawMode() const { return _drawMode; }
    void cycleDrawModeFromKey()
    {
        _drawMode    = (_drawMode + 1) % DRAW_MODE_COUNT;
        _drawModeKey = true;
    }
    void setDrawModeSaveHook(std::function<void(int)> hook) { _drawModeSaveHook = std::move(hook); }
    // filter for the image sheets (pb::SpriteFilter), set by the game thread from the preferences, read by MainScene
    void setSpriteFilter(int filter)
    {
        _spriteFilter = std::clamp(filter, (int)SPRITE_FILTER_NORMAL, (int)SPRITE_FILTER_MAX);
    }
    int spriteFilter() const { return _spriteFilter; }

    // ---- zoom of the map view in the game (mouse wheel / two-finger pinch on the map screen)
    // Commands between mapZoomGroup(true) and mapZoomGroup(false) are the map: MainScene scales them around the
    // player's field (kMapZoomCenter) and keeps them under everything else (the panels cover what reaches out).
    // The game thread sets the saved value and asks for wheel / pinch zoom while it shows the map (per frame, see
    // requestMapZoomInput); MainScene then zooms on the main thread and the game saves it through the hook.
    static constexpr float kMapZoomMin = 0.5f, kMapZoomMax = 2.5f;
    static constexpr float kMapZoomCenter = 6 * 32 + 16;  // centre of the player's field (x and y), map is 416 x 416
    static constexpr float kMapViewSize   = 13 * 32;
    void setMapZoom(float z);
    float mapZoom() const { return _mapZoom; }
    void mapZoomGroup(bool on);                                // game thread: following commands are (not) the map
    void requestMapZoomInput() { _mapZoomInputNext = true; }  // game thread: this frame shows the map
    bool mapZoomInput() const { return _mapZoomInput; }       // main thread: wheel / pinch zoom the map
    void zoomMap(float factor);                               // main thread
    void setMapZoomSaveHook(std::function<void(float)> hook) { _mapZoomSaveHook = std::move(hook); }
    // ---- two-finger pinch (main thread adds, game thread takes: product of the distance ratios since the last call)
    void onPinch(float ratio);
    float takePinch();
    void setTouchCount(int n) { _touchCount = n; }  // fingers / buttons down on the game area (main thread)
    int touchCount() const { return _touchCount; }
    // ---- view of the mesh editor preview (Library::kEditorSlot): turn around the up axis and camera tilt (radians)
    void setEditorMeshView(float yaw, float pitch)
    {
        _editorYaw   = yaw;
        _editorPitch = pitch;
    }
    float editorYaw() const { return _editorYaw; }
    float editorPitch() const { return _editorPitch; }

    std::optional<std::string> takeScreenshotRequest();
    void signalFrameDone();
    bool takeListMenu(ListMenuState& io);  // true if open/content/selection changed (spec copied on content change)
    void onListMenuHover(int index);
    void onListMenuClick(int index);
    bool takeTextInput(TextInputState& io);  // true if opened / closed / reopened
    void onTextInputChanged(const std::string& text);
    void onTextInputReturn(const std::string& text);

private:
    Platform() = default;
    void checkQuit() const
    {
        if (_quit)
            throw QuitException{};
    }

    std::string _resRoot, _writeRoot, _resDiskRoot;
    std::vector<std::string> _resNames;

    mutable std::mutex _mtx;
    std::condition_variable _cv;
    std::atomic<bool> _quit{false};
    std::atomic<bool> _controllerVisible{false};
    std::atomic<int> _drawMode{DRAW_MODE_SPRITE};
    std::atomic<bool> _drawModeKey{false};
    std::function<void(int)> _drawModeSaveHook;  // game thread only
    std::atomic<int> _spriteFilter{SPRITE_FILTER_XBRZ2};
    std::atomic<float> _mapZoom{1.f};
    std::atomic<float> _mapZoomRaw{1.f};  // unrounded value while zooming
    std::atomic<bool> _mapZoomInput{false}, _mapZoomInputNext{false}, _mapZoomChanged{false};
    std::function<void(float)> _mapZoomSaveHook;  // game thread only
    float _pinchAccum = 1.f;                        // under _mtx
    std::atomic<int> _touchCount{0};
    std::atomic<float> _editorYaw{3.14159265f}, _editorPitch{0.62f};

    std::vector<Sheet> _sheets;
    ImageDecoder _imageDecoder;  // set once before the game thread starts

    // double buffer
    std::vector<Cmd> _back, _front;
    uint32_t _backClear = 0, _frontClear = 0;
    bool _frameReady          = false;
    uint64_t _framesPresented = 0, _framesPublished = 0;

    int _font = 0;
    std::array<std::vector<float>, FONT_COUNT> _glyph;
    std::array<float, FONT_COUNT> _lineH{};

    // input
    using KeyStates = std::array<bool, K_COUNT>;
    KeyStates _down{}, _relAccum{}, _rel{};
    std::atomic<int> _mouseX{0}, _mouseY{0};  // written by the Axmol thread, read by the game thread
    std::atomic<bool> _mouseLeft{false};
    std::atomic<bool> _clicked{false};
    int _wheelAccum          = 0;

    std::vector<std::pair<std::string, float>> _sounds;
    std::string _music;
    bool _musicChanged = false;
    ListMenuState _list;
    int _listHover = -1, _listClick = -1;
    TextInputState _textIn;
    std::string _textCurrent;
    bool _textReturned = false;
    std::string _screenshot;
};

// ---------------------------------------------------------------- small helpers (PureBasic parity)
int rnd(int maxInclusive);  // Random(n): 0..n inclusive

std::string lcase(std::string s);
std::string trim(std::string_view s);
bool fileExists(std::string_view path);
long fileSize(std::string_view path);
std::optional<std::string> readFile(std::string_view path);  // "res:" paths come from the preloaded store
bool writeFile(const std::string& path, std::string_view data);
void makeDirs(const std::string& path);
bool removeFile(const std::string& path);
std::string filePart(std::string_view path);  // GetFilePart, accepts both separators

}  // namespace pb
