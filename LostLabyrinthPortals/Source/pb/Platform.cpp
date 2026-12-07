#include "pb/Platform.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>
#include <ranges>
#include <thread>
#include <utility>

namespace fs = std::filesystem;

namespace pb
{

// transparent hash: look up std::string keys with a std::string_view (no temporary string)
struct StringHash
{
    using is_transparent = void;
    size_t operator()(std::string_view s) const noexcept { return std::hash<std::string_view>{}(s); }
};
static std::unordered_map<std::string, std::string, StringHash, std::equal_to<>> g_res;  // filled before the game starts

constexpr std::string_view kResPrefix = "res:";

static const std::string* resLookup(std::string_view path)
{
    if (!path.starts_with(kResPrefix))
        return nullptr;
    auto it = g_res.find(path.substr(kResPrefix.size()));
    return it == g_res.end() ? nullptr : &it->second;
}

void Platform::setResources(std::unordered_map<std::string, std::string>&& files, std::vector<std::string>&& names)
{
    g_res.clear();
    g_res.insert(std::make_move_iterator(files.begin()), std::make_move_iterator(files.end()));
    _resNames = std::move(names);
}

void Platform::setResource(const std::string& relPath, const std::string& data)
{
    g_res.insert_or_assign(relPath, data);
    if (std::ranges::find(_resNames, relPath) == _resNames.end())
        _resNames.push_back(relPath);
}

Platform& Platform::get()
{
    static Platform p;
    return p;
}

// ------------------------------------------------------------------ helpers
int rnd(int maxInclusive)
{
    static thread_local std::mt19937 gen{std::random_device{}()};
    if (maxInclusive <= 0)
        return 0;
    return std::uniform_int_distribution<int>(0, maxInclusive)(gen);
}

std::string lcase(std::string s)
{
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string trim(std::string_view s)
{
    constexpr std::string_view ws = " \t\r\n";
    const size_t a                = s.find_first_not_of(ws);
    if (a == std::string_view::npos)
        return {};
    return std::string{s.substr(a, s.find_last_not_of(ws) - a + 1)};
}

bool fileExists(std::string_view path)
{
    if (path.starts_with(kResPrefix))
        return resLookup(path) ||
               std::ranges::find(Platform::get().resourceNames(), path.substr(kResPrefix.size())) !=
                   Platform::get().resourceNames().end();
    std::error_code ec;
    return fs::is_regular_file(fs::path{path}, ec);
}

long fileSize(std::string_view path)
{
    if (path.starts_with(kResPrefix))
    {
        if (auto* s = resLookup(path))
            return static_cast<long>(s->size());
        return fileExists(path) ? 1 : -1;  // listed but not preloaded (e.g. sound files)
    }
    std::error_code ec;
    const auto sz = fs::file_size(fs::path{path}, ec);
    return ec ? -1 : static_cast<long>(sz);
}

std::optional<std::string> readFile(std::string_view path)
{
    if (path.starts_with(kResPrefix))
    {
        if (auto* s = resLookup(path))
            return *s;
        return std::nullopt;
    }
    std::ifstream f(fs::path{path}, std::ios::binary);
    if (!f)
        return std::nullopt;
    return std::string{std::istreambuf_iterator<char>{f}, std::istreambuf_iterator<char>{}};
}

void makeDirs(const std::string& path)
{
    std::error_code ec;
    fs::create_directories(path, ec);
}

bool writeFile(const std::string& path, std::string_view data)
{
    std::error_code ec;
    fs::path p(path);
    if (p.has_parent_path())
        fs::create_directories(p.parent_path(), ec);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(f);
}

bool removeFile(const std::string& path)
{
    std::error_code ec;
    return fs::remove(path, ec);
}

std::string filePart(std::string_view path)
{
    const size_t p = path.find_last_of("/\\");
    return std::string{p == std::string_view::npos ? path : path.substr(p + 1)};
}

// ------------------------------------------------------------------ image header sizes
static bool imageSize(std::string_view data, int& w, int& h)
{
    auto u = [&](size_t i) -> int { return i < data.size() ? static_cast<unsigned char>(data[i]) : 0; };
    if (data.size() > 24 && data.starts_with("\x89PNG"))
    {
        w = (u(16) << 24) | (u(17) << 16) | (u(18) << 8) | u(19);
        h = (u(20) << 24) | (u(21) << 16) | (u(22) << 8) | u(23);
        return true;
    }
    if (u(0) == 0xFF && u(1) == 0xD8)  // JPEG: walk segments to SOFn
    {
        size_t i = 2;
        while (i + 9 < data.size())
        {
            if (u(i) != 0xFF)
            {
                ++i;
                continue;
            }
            int marker = u(i + 1);
            if (marker == 0xFF)
            {
                ++i;
                continue;
            }
            if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7))
            {
                i += 2;
                continue;
            }
            int len = (u(i + 2) << 8) | u(i + 3);
            if ((marker >= 0xC0 && marker <= 0xCF) && marker != 0xC4 && marker != 0xC8 && marker != 0xCC)
            {
                h = (u(i + 5) << 8) | u(i + 6);
                w = (u(i + 7) << 8) | u(i + 8);
                return true;
            }
            i += 2 + (size_t)len;
        }
    }
    return false;
}

// ------------------------------------------------------------------ sheets
int Platform::loadSheet(const std::string& relPath, int cellW, int cellH)
{
    std::scoped_lock lk(_mtx);
    if (auto it = std::ranges::find(_sheets, relPath, &Sheet::path); it != _sheets.end())
    {
        if (cellW > 0 && cellH > 0)
            it->cellW = cellW, it->cellH = cellH;
        return static_cast<int>(it - _sheets.begin());
    }
    Sheet s{.path = relPath, .cellW = cellW, .cellH = cellH};
    if (auto data = readFile("res:" + relPath))
        imageSize(*data, s.w, s.h);
    _sheets.push_back(std::move(s));
    return static_cast<int>(_sheets.size()) - 1;
}

int Platform::loadSheetFile(const std::string& absPath, int w, int h)
{
    std::scoped_lock lk(_mtx);
    if (auto it = std::ranges::find(_sheets, absPath, &Sheet::path); it != _sheets.end())
    {
        it->w = w, it->h = h, it->keyBlack = false;
        return static_cast<int>(it - _sheets.begin());
    }
    _sheets.push_back(Sheet{.path = absPath, .w = w, .h = h, .keyBlack = false});
    return static_cast<int>(_sheets.size()) - 1;
}

int Platform::sheetCount() const
{
    std::scoped_lock lk(_mtx);
    return (int)_sheets.size();
}

// ------------------------------------------------------------------ fonts
void Platform::setGlyphWidths(int font, const std::vector<float>& widths, float lineHeight)
{
    _glyph[font] = widths;
    _lineH[font] = lineHeight;
}

float Platform::textWidth(std::string_view s) const
{
    const auto& g = _glyph[_font];
    float w       = 0;
    for (size_t i = 0; i < s.size();)
    {
        unsigned char c = (unsigned char)s[i];
        unsigned cp     = c;
        size_t len      = 1;
        if (c >= 0xF0 && i + 3 < s.size())
            cp = ((c & 7) << 18) | ((s[i + 1] & 0x3F) << 12) | ((s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F), len = 4;
        else if (c >= 0xE0 && i + 2 < s.size())
            cp = ((c & 15) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F), len = 3;
        else if (c >= 0xC0 && i + 1 < s.size())
            cp = ((c & 31) << 6) | (s[i + 1] & 0x3F), len = 2;
        w += (cp < g.size()) ? g[cp] : 8.0f;
        i += len;
    }
    return w;
}

float Platform::textHeight(std::string_view) const
{
    return _lineH[_font] > 0 ? _lineH[_font] : 16.0f;
}

// ------------------------------------------------------------------ drawing (game thread)
void Platform::clearScreen(uint32_t color)
{
    _back.clear();
    _backClear = color;
}

void Platform::blit(int sheet,
                    int sx,
                    int sy,
                    int sw,
                    int sh,
                    float x,
                    float y,
                    int alpha,
                    bool opaque,
                    float dw,
                    float dh)
{
    Cmd c;
    c.type   = Cmd::Blit;
    c.sheet  = sheet;
    c.sx     = sx;
    c.sy     = sy;
    c.sw     = sw;
    c.sh     = sh;
    c.x      = x;
    c.y      = y;
    c.alpha  = static_cast<uint8_t>(std::clamp(alpha, 0, 255));
    c.opaque = opaque;
    c.w      = dw;
    c.h      = dh;
    _back.push_back(std::move(c));
}

void Platform::blitFull(int sheet, float x, float y, int alpha, bool opaque)
{
    const Sheet& s = _sheets[sheet];
    blit(sheet, 0, 0, s.w, s.h, x, y, alpha, opaque);
}

void Platform::box(float x, float y, float w, float h, uint32_t color, int alpha)
{
    Cmd c;
    c.type  = Cmd::Box;
    c.x     = x;
    c.y     = y;
    c.w     = w;
    c.h     = h;
    c.color = color;
    c.alpha = static_cast<uint8_t>(std::clamp(alpha, 0, 255));
    _back.push_back(std::move(c));
}

void Platform::line(float x1, float y1, float x2, float y2, uint32_t color)
{
    Cmd c;
    c.type  = Cmd::Line;
    c.x     = x1;
    c.y     = y1;
    c.w     = x2;
    c.h     = y2;
    c.color = color;
    _back.push_back(std::move(c));
}

void Platform::shape(int id, float x, float y, float w, float h)
{
    Cmd c;
    c.type  = Cmd::Shape;
    c.sheet = id;
    c.x     = x;
    c.y     = y;
    c.w     = w;
    c.h     = h;
    _back.push_back(std::move(c));
}

void Platform::creature(int id, int variant, CreaturePose pose, int facing, uint32_t poseStart, float x, float y, float w,
                        float h, int alpha, bool live)
{
    Cmd c;
    c.type      = Cmd::Creature;
    c.opaque    = live;
    c.sheet     = id;
    c.variant   = static_cast<uint8_t>(std::clamp(variant, 0, 255));
    c.pose      = pose;
    c.facing    = (uint8_t)(facing & 3);
    c.poseStart = poseStart;
    c.x         = x;
    c.y         = y;
    c.w         = w;
    c.h         = h;
    c.alpha     = static_cast<uint8_t>(std::clamp(alpha, 0, 255));
    _back.push_back(std::move(c));
}

void Platform::web(uint32_t seed, int style, int tilesW, int tilesH, float x, float y, float w, float h, int alpha,
                   int thickness)
{
    Cmd c;
    c.type      = Cmd::Web;
    c.sheet     = style;
    c.poseStart = seed;
    c.sw        = std::clamp(tilesW, 1, 16);
    c.sh        = std::clamp(tilesH, 1, 16);
    c.variant   = static_cast<uint8_t>(std::clamp(thickness, 0, 2));
    c.x         = x;
    c.y         = y;
    c.w         = w;
    c.h         = h;
    c.alpha     = static_cast<uint8_t>(std::clamp(alpha, 0, 255));
    _back.push_back(std::move(c));
}

void Platform::text(float x, float y, const std::string& s, uint32_t fg, uint32_t bg, int alpha)
{
    if (s.empty())
        return;
    if (bg != 0)
        box(x, y, textWidth(s), textHeight(), bg);
    Cmd c;
    c.type  = Cmd::Text;
    c.x     = x;
    c.y     = y;
    c.text  = s;
    c.color = fg;
    c.font  = (uint8_t)_font;
    c.alpha = static_cast<uint8_t>(std::clamp(alpha, 0, 255));
    _back.push_back(std::move(c));
}

void Platform::flip()
{
    // F2 changed the drawing mode on the main thread: let the game save it (game thread, outside the lock)
    if (_drawModeKey.exchange(false) && _drawModeSaveHook)
        _drawModeSaveHook(_drawMode);
    // wheel / pinch zoomed the map: save it; the frame decides whether wheel / pinch zoom the map from now on
    if (_mapZoomChanged.exchange(false) && _mapZoomSaveHook)
        _mapZoomSaveHook(_mapZoom);
    _mapZoomInput = _mapZoomInputNext.exchange(false);
    std::unique_lock lk(_mtx);
    checkQuit();
    _front          = _back;  // keep _back: drawing persists until clearScreen(); copy reuses _front's memory
    _frontClear     = _backClear;
    _frameReady     = true;
    uint64_t target = ++_framesPublished;
    _cv.wait(lk, [&] { return _framesPresented >= target || _quit; });
    checkQuit();
}

void Platform::delayMs(int ms)
{
    auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end)
    {
        checkQuit();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    checkQuit();
}

uint32_t Platform::elapsedMs() const
{
    static auto t0 = std::chrono::steady_clock::now();
    return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
        .count();
}

void Platform::requestScreenshot(const std::string& relPathWritable)
{
    std::scoped_lock lk(_mtx);
    _screenshot = relPathWritable;
}

// ------------------------------------------------------------------ input
void Platform::examineKeyboard()
{
    std::scoped_lock lk(_mtx);
    checkQuit();
    _rel = std::exchange(_relAccum, KeyStates{});
}

bool Platform::keyPushed(int key) const
{
    std::scoped_lock lk(_mtx);
    if (key == K_ALL)
        return std::ranges::any_of(_down.begin() + 1, _down.begin() + K_ALL, std::identity{});
    return key > 0 && key < K_COUNT && _down[key];
}

bool Platform::keyReleased(int key) const
{
    std::scoped_lock lk(_mtx);
    return key > 0 && key < K_COUNT && _rel[key];
}

void Platform::examineMouse() {}

int Platform::mouseWheel()
{
    std::scoped_lock lk(_mtx);
    return std::exchange(_wheelAccum, 0);
}

// ------------------------------------------------------------------ sound
void Platform::playSound(const std::string& resRelPath, float volume)
{
    std::scoped_lock lk(_mtx);
    _sounds.emplace_back(resRelPath, volume);
}

std::vector<std::pair<std::string, float>> Platform::takeSounds()
{
    std::scoped_lock lk(_mtx);
    return std::exchange(_sounds, {});
}

void Platform::setMusic(const std::string& resRelPath)
{
    std::scoped_lock lk(_mtx);
    if (resRelPath == _music && !_musicChanged)
        return;
    _music        = resRelPath;
    _musicChanged = true;
}

std::optional<std::string> Platform::takeMusic()
{
    std::scoped_lock lk(_mtx);
    if (!std::exchange(_musicChanged, false))
        return std::nullopt;
    return _music;
}

// ------------------------------------------------------------------ main-thread side
std::optional<uint32_t> Platform::takeFrame(std::vector<Cmd>& io)
{
    std::scoped_lock lk(_mtx);
    if (!_frameReady)
        return std::nullopt;
    io.swap(_front);
    _frameReady = false;
    return _frontClear;
}

void Platform::signalFrameDone()
{
    {
        std::scoped_lock lk(_mtx);
        _framesPresented = _framesPublished;
    }
    _cv.notify_all();
}

void Platform::onKey(int key, bool down)
{
    if (key <= 0 || key >= K_ALL)
        return;
    std::scoped_lock lk(_mtx);
    if (!down && _down[key])
    {
        _relAccum[key]   = true;
        _relAccum[K_ALL] = true;
    }
    _down[key] = down;
}

void Platform::onMouse(int x, int y, bool left)
{
    _mouseX.store(x, std::memory_order_relaxed);
    _mouseY.store(y, std::memory_order_relaxed);
    if (!_mouseLeft.exchange(left) && left)
        _clicked = true;  // release: position above is visible once the click is seen
}

void Platform::onWheel(int delta)
{
    std::scoped_lock lk(_mtx);
    _wheelAccum += delta;
}

void Platform::setMapZoom(float z)
{
    if (!(z > 0.f))
        z = 1.f;
    z           = std::clamp(z, kMapZoomMin, kMapZoomMax);
    _mapZoom    = z;
    _mapZoomRaw = z;
}

void Platform::mapZoomGroup(bool on)
{
    Cmd c;
    c.type   = Cmd::MapZoom;
    c.opaque = on;
    _back.push_back(std::move(c));
}

void Platform::zoomMap(float factor)
{
    if (!(factor > 0.f))
        return;
    const float raw = std::clamp(_mapZoomRaw * factor, kMapZoomMin, kMapZoomMax);
    _mapZoomRaw     = raw;
    // steps of 1/16: the baked creature frames are keyed by size, and the preferences are not saved for every tiny change
    const float z = std::round(raw * 16.f) / 16.f;
    if (z != _mapZoom)
    {
        _mapZoom        = z;
        _mapZoomChanged = true;
    }
}

void Platform::onPinch(float ratio)
{
    if (!(ratio > 0.f))
        return;
    std::scoped_lock lk(_mtx);
    _pinchAccum = std::clamp(_pinchAccum * ratio, 0.1f, 10.f);
}

float Platform::takePinch()
{
    std::scoped_lock lk(_mtx);
    return std::exchange(_pinchAccum, 1.f);
}

// ------------------------------------------------------------------ list menu
void Platform::listMenuOpen(const ListMenuSpec& spec)
{
    std::scoped_lock lk(_mtx);
    if (!_list.open)
    {
        _listHover = -1;
        _listClick = -1;
    }
    _list.open = true;
    _list.spec = spec;
    ++_list.contentVersion;
}

void Platform::listMenuSelect(int index, uint32_t highlightColor)
{
    std::scoped_lock lk(_mtx);
    if (_list.selected != index || _list.highlightColor != highlightColor)
    {
        _list.selected       = index;
        _list.highlightColor = highlightColor;
        ++_list.selectVersion;
    }
}

void Platform::listMenuScrollTo(int index)
{
    std::scoped_lock lk(_mtx);
    _list.scrollIndex = index;
    ++_list.scrollVersion;
}

void Platform::listMenuClose()
{
    std::scoped_lock lk(_mtx);
    _list.open = false;
    _list.spec.entries.clear();
    _listHover = -1;
    _listClick = -1;
}

int Platform::listMenuTakeHover()
{
    std::scoped_lock lk(_mtx);
    return std::exchange(_listHover, -1);
}

int Platform::listMenuTakeClick()
{
    std::scoped_lock lk(_mtx);
    return std::exchange(_listClick, -1);
}

bool Platform::takeListMenu(ListMenuState& io)
{
    std::scoped_lock lk(_mtx);
    if (io.open == _list.open && io.contentVersion == _list.contentVersion &&
        io.selectVersion == _list.selectVersion && io.scrollVersion == _list.scrollVersion)
        return false;
    if (io.contentVersion != _list.contentVersion)
        io.spec = _list.spec;
    io.open           = _list.open;
    io.contentVersion = _list.contentVersion;
    io.selectVersion  = _list.selectVersion;
    io.scrollVersion  = _list.scrollVersion;
    io.selected       = _list.selected;
    io.highlightColor = _list.highlightColor;
    io.scrollIndex    = _list.scrollIndex;
    return true;
}

void Platform::onListMenuHover(int index)
{
    std::scoped_lock lk(_mtx);
    if (_list.open)
        _listHover = index;
}

void Platform::onListMenuClick(int index)
{
    std::scoped_lock lk(_mtx);
    if (_list.open)
        _listClick = index;
}

// ------------------------------------------------------------------ text input
void Platform::textInputOpen(const std::string& text, float x, float y, float w, float h, bool numeric)
{
    std::scoped_lock lk(_mtx);
    _textIn.open    = true;
    _textIn.text    = text;
    _textIn.x       = x;
    _textIn.y       = y;
    _textIn.w       = w;
    _textIn.h       = h;
    _textIn.numeric = numeric;
    ++_textIn.version;
    _textCurrent  = text;
    _textReturned = false;
}

void Platform::textInputClose()
{
    std::scoped_lock lk(_mtx);
    _textIn.open  = false;
    _textReturned = false;
}

std::string Platform::textInputText()
{
    std::scoped_lock lk(_mtx);
    return _textCurrent;
}

std::optional<std::string> Platform::textInputTakeReturn()
{
    std::scoped_lock lk(_mtx);
    if (!std::exchange(_textReturned, false))
        return std::nullopt;
    return _textCurrent;
}

bool Platform::takeTextInput(TextInputState& io)
{
    std::scoped_lock lk(_mtx);
    if (io.open == _textIn.open && io.version == _textIn.version)
        return false;
    io = _textIn;
    return true;
}

void Platform::onTextInputChanged(const std::string& text)
{
    std::scoped_lock lk(_mtx);
    if (_textIn.open)
        _textCurrent = text;
}

void Platform::onTextInputReturn(const std::string& text)
{
    std::scoped_lock lk(_mtx);
    if (!_textIn.open)
        return;
    _textCurrent  = text;
    _textReturned = true;
}

void Platform::requestQuit()
{
    _quit = true;
    _cv.notify_all();
}

std::optional<std::string> Platform::takeScreenshotRequest()
{
    std::scoped_lock lk(_mtx);
    if (_screenshot.empty())
        return std::nullopt;
    return std::exchange(_screenshot, {});
}

}  // namespace pb
