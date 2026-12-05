#include "pb/Platform.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;

namespace pb
{

static std::unordered_map<std::string, std::string> g_res;  // filled once before the game thread starts

static const std::string* resLookup(const std::string& path)
{
    if (path.compare(0, 4, "res:") != 0)
        return nullptr;
    auto it = g_res.find(path.substr(4));
    return it == g_res.end() ? nullptr : &it->second;
}

void Platform::setResources(std::unordered_map<std::string, std::string>&& files, std::vector<std::string>&& names)
{
    g_res     = std::move(files);
    _resNames = std::move(names);
}

void Platform::setResource(const std::string& relPath, const std::string& data)
{
    g_res[relPath] = data;
    if (std::find(_resNames.begin(), _resNames.end(), relPath) == _resNames.end())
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
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

std::string trim(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool fileExists(const std::string& path)
{
    if (path.compare(0, 4, "res:") == 0)
    {
        if (resLookup(path))
            return true;
        for (auto& n : Platform::get().resourceNames())
            if (n == path.substr(4))
                return true;
        return false;
    }
    std::error_code ec;
    return fs::is_regular_file(path, ec);
}

long fileSize(const std::string& path)
{
    if (path.compare(0, 4, "res:") == 0)
    {
        if (auto* s = resLookup(path))
            return (long)s->size();
        return fileExists(path) ? 1 : -1;  // listed but not preloaded (e.g. sound files)
    }
    std::error_code ec;
    auto sz = fs::file_size(path, ec);
    return ec ? -1 : (long)sz;
}

bool readFile(const std::string& path, std::string& out)
{
    if (path.compare(0, 4, "res:") == 0)
    {
        auto* s = resLookup(path);
        if (!s)
            return false;
        out = *s;
        return true;
    }
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

void makeDirs(const std::string& path)
{
    std::error_code ec;
    fs::create_directories(path, ec);
}

bool writeFile(const std::string& path, const std::string& data)
{
    std::error_code ec;
    fs::path p(path);
    if (p.has_parent_path())
        fs::create_directories(p.parent_path(), ec);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f.write(data.data(), (std::streamsize)data.size());
    return (bool)f;
}

bool removeFile(const std::string& path)
{
    std::error_code ec;
    return fs::remove(path, ec);
}

std::string filePart(const std::string& path)
{
    size_t p = path.find_last_of("/\\");
    return p == std::string::npos ? path : path.substr(p + 1);
}

// ------------------------------------------------------------------ image header sizes
static bool imageSize(const std::string& data, int& w, int& h)
{
    auto u = [&](size_t i) -> int { return i < data.size() ? (unsigned char)data[i] : 0; };
    if (data.size() > 24 && !std::memcmp(data.data(), "\x89PNG", 4))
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
int Platform::loadSheet(const std::string& relPath)
{
    std::lock_guard<std::mutex> lk(_mtx);
    for (size_t i = 0; i < _sheets.size(); ++i)
        if (_sheets[i].path == relPath)
            return (int)i;
    Sheet s;
    s.path = relPath;
    std::string data;
    if (readFile("res:" + relPath, data))
        imageSize(data, s.w, s.h);
    _sheets.push_back(s);
    return (int)_sheets.size() - 1;
}

int Platform::sheetCount() const
{
    std::lock_guard<std::mutex> lk(_mtx);
    return (int)_sheets.size();
}

// ------------------------------------------------------------------ fonts
void Platform::setGlyphWidths(int font, const std::vector<float>& widths, float lineHeight)
{
    _glyph[font] = widths;
    _lineH[font] = lineHeight;
}

float Platform::textWidth(const std::string& s) const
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

float Platform::textHeight(const std::string&) const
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
    c.alpha  = (uint8_t)std::clamp(alpha, 0, 255);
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
    c.alpha = (uint8_t)std::clamp(alpha, 0, 255);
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

void Platform::creature(int id, int variant, int pose, int facing, uint32_t poseStart, float x, float y, float w,
                        float h, int alpha)
{
    Cmd c;
    c.type      = Cmd::Creature;
    c.sheet     = id;
    c.variant   = (uint8_t)std::clamp(variant, 0, 255);
    c.pose      = (uint8_t)std::clamp(pose, 0, 255);
    c.facing    = (uint8_t)(facing & 3);
    c.poseStart = poseStart;
    c.x         = x;
    c.y         = y;
    c.w         = w;
    c.h         = h;
    c.alpha     = (uint8_t)std::clamp(alpha, 0, 255);
    _back.push_back(std::move(c));
}

void Platform::web(uint32_t seed, int style, int tilesW, int tilesH, int hubX, int hubY, float x, float y, float w,
                   float h, int alpha)
{
    Cmd c;
    c.type      = Cmd::Web;
    c.sheet     = style;
    c.poseStart = seed;
    c.sw        = std::clamp(tilesW, 1, 16);
    c.sh        = std::clamp(tilesH, 1, 16);
    c.variant   = (uint8_t)std::clamp(hubX, 0, c.sw - 1);
    c.pose      = (uint8_t)std::clamp(hubY, 0, c.sh - 1);
    c.x         = x;
    c.y         = y;
    c.w         = w;
    c.h         = h;
    c.alpha     = (uint8_t)std::clamp(alpha, 0, 255);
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
    c.alpha = (uint8_t)std::clamp(alpha, 0, 255);
    _back.push_back(std::move(c));
}

void Platform::flip()
{
    std::unique_lock<std::mutex> lk(_mtx);
    checkQuit();
    _front          = _back;  // keep _back: drawing persists until clearScreen()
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
    std::lock_guard<std::mutex> lk(_mtx);
    _screenshot = relPathWritable;
}

// ------------------------------------------------------------------ input
void Platform::examineKeyboard()
{
    std::lock_guard<std::mutex> lk(_mtx);
    checkQuit();
    std::memcpy(_rel, _relAccum, sizeof(_rel));
    std::memset(_relAccum, 0, sizeof(_relAccum));
}

bool Platform::keyPushed(int key) const
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (key == K_ALL)
    {
        for (int i = 1; i < K_ALL; ++i)
            if (_down[i])
                return true;
        return false;
    }
    return key > 0 && key < K_COUNT && _down[key];
}

bool Platform::keyReleased(int key) const
{
    std::lock_guard<std::mutex> lk(_mtx);
    return key > 0 && key < K_COUNT && _rel[key];
}

void Platform::examineMouse() {}

int Platform::mouseWheel()
{
    std::lock_guard<std::mutex> lk(_mtx);
    int w       = _wheelAccum;
    _wheelAccum = 0;
    return w;
}

// ------------------------------------------------------------------ sound
void Platform::playSound(const std::string& resRelPath, float volume)
{
    std::lock_guard<std::mutex> lk(_mtx);
    _sounds.emplace_back(resRelPath, volume);
}

std::vector<std::pair<std::string, float>> Platform::takeSounds()
{
    std::lock_guard<std::mutex> lk(_mtx);
    auto v = std::move(_sounds);
    _sounds.clear();
    return v;
}

void Platform::setMusic(const std::string& resRelPath)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (resRelPath == _music && !_musicChanged)
        return;
    _music        = resRelPath;
    _musicChanged = true;
}

bool Platform::takeMusic(std::string& out)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (!_musicChanged)
        return false;
    _musicChanged = false;
    out           = _music;
    return true;
}

// ------------------------------------------------------------------ main-thread side
bool Platform::takeFrame(std::vector<Cmd>& out, uint32_t& clearColor)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (!_frameReady)
        return false;
    out.swap(_front);
    clearColor  = _frontClear;
    _frameReady = false;
    return true;
}

void Platform::signalFrameDone()
{
    {
        std::lock_guard<std::mutex> lk(_mtx);
        _framesPresented = _framesPublished;
    }
    _cv.notify_all();
}

void Platform::onKey(int key, bool down)
{
    if (key <= 0 || key >= K_ALL)
        return;
    std::lock_guard<std::mutex> lk(_mtx);
    if (!down && _down[key])
    {
        _relAccum[key]   = true;
        _relAccum[K_ALL] = true;
    }
    _down[key] = down;
}

void Platform::onMouse(int x, int y, bool left)
{
    if (left && !_mouseLeft)
        _clicked = true;
    _mouseX    = x;
    _mouseY    = y;
    _mouseLeft = left;
}

void Platform::onWheel(int delta)
{
    std::lock_guard<std::mutex> lk(_mtx);
    _wheelAccum += delta;
}

// ------------------------------------------------------------------ list menu
void Platform::listMenuOpen(const ListMenuSpec& spec)
{
    std::lock_guard<std::mutex> lk(_mtx);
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
    std::lock_guard<std::mutex> lk(_mtx);
    if (_list.selected != index || _list.highlightColor != highlightColor)
    {
        _list.selected       = index;
        _list.highlightColor = highlightColor;
        ++_list.selectVersion;
    }
}

void Platform::listMenuScrollTo(int index)
{
    std::lock_guard<std::mutex> lk(_mtx);
    _list.scrollIndex = index;
    ++_list.scrollVersion;
}

void Platform::listMenuClose()
{
    std::lock_guard<std::mutex> lk(_mtx);
    _list.open = false;
    _list.spec.entries.clear();
    _listHover = -1;
    _listClick = -1;
}

int Platform::listMenuTakeHover()
{
    std::lock_guard<std::mutex> lk(_mtx);
    int h      = _listHover;
    _listHover = -1;
    return h;
}

int Platform::listMenuTakeClick()
{
    std::lock_guard<std::mutex> lk(_mtx);
    int c      = _listClick;
    _listClick = -1;
    return c;
}

bool Platform::takeListMenu(ListMenuState& io)
{
    std::lock_guard<std::mutex> lk(_mtx);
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
    std::lock_guard<std::mutex> lk(_mtx);
    if (_list.open)
        _listHover = index;
}

void Platform::onListMenuClick(int index)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (_list.open)
        _listClick = index;
}

// ------------------------------------------------------------------ text input
void Platform::textInputOpen(const std::string& text, float x, float y, float w, float h, bool numeric)
{
    std::lock_guard<std::mutex> lk(_mtx);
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
    std::lock_guard<std::mutex> lk(_mtx);
    _textIn.open  = false;
    _textReturned = false;
}

std::string Platform::textInputText()
{
    std::lock_guard<std::mutex> lk(_mtx);
    return _textCurrent;
}

bool Platform::textInputTakeReturn(std::string& out)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (!_textReturned)
        return false;
    _textReturned = false;
    out           = _textCurrent;
    return true;
}

bool Platform::takeTextInput(TextInputState& io)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (io.open == _textIn.open && io.version == _textIn.version)
        return false;
    io = _textIn;
    return true;
}

void Platform::onTextInputChanged(const std::string& text)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (_textIn.open)
        _textCurrent = text;
}

void Platform::onTextInputReturn(const std::string& text)
{
    std::lock_guard<std::mutex> lk(_mtx);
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

bool Platform::takeScreenshotRequest(std::string& out)
{
    std::lock_guard<std::mutex> lk(_mtx);
    if (_screenshot.empty())
        return false;
    out = std::move(_screenshot);
    _screenshot.clear();
    return true;
}

}  // namespace pb
