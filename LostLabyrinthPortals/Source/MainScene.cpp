#include "MainScene.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

#include "BodyShape.h"
#include "SpiderShape.h"
#include "AntlionShape.h"
#include "ScorpionShape.h"
#include "TigerShape.h"
#include "ZombieShape.h"
#include "CrystalShape.h"
#include "Spider3DShape.h"
#include "Antlion3DShape.h"
#include "Scorpion3DShape.h"
#include "Player3DShape.h"
#include "Ant3DShape.h"
#include "CustomMonsterShape.h"
#include "pb/MonsterModel.h"
#include "WebShape.h"
#include "GameHost.h"
#include "SpriteEx.h"
#include "axmol/audio/AudioEngine.h"

using namespace ax;

namespace
{
constexpr float kW = 640.f, kH = 480.f;

// font id -> TTF file / pixel size / line height (the original used Verdana/Arial; DejaVu Sans ships with the port)
struct FontDef
{
    const char* file;
    float size;
    float line;
};
const FontDef kFonts[pb::FONT_COUNT] = {
    {"fonts/DejaVuSans.ttf", 12.f, 16.f},       // FONT_DEFAULT
    {"fonts/DejaVuSans.ttf", 10.f, 13.f},       // FONT_SMALL
    {"fonts/DejaVuSans.ttf", 14.f, 18.f},       // FONT_HARRINGTON
    {"fonts/DejaVuSans.ttf", 12.f, 16.f},       // FONT_ARIAL_NORMAL
    {"fonts/DejaVuSans.ttf", 12.f, 16.f},       // FONT_VERDANA
    {"fonts/DejaVuSans-Bold.ttf", 12.f, 16.f},  // FONT_VERDANA_BOLD
};

int mapKey(EventKeyboard::KeyCode k)
{
    using K = EventKeyboard::KeyCode;
    switch (k)
    {
    case K::KEY_ESCAPE:
        return pb::K_ESCAPE;
    case K::KEY_ENTER:
    case K::KEY_KP_ENTER:
        return pb::K_RETURN;
    case K::KEY_SPACE:
        return pb::K_SPACE;
    case K::KEY_UP_ARROW:
        return pb::K_UP;
    case K::KEY_DOWN_ARROW:
        return pb::K_DOWN;
    case K::KEY_LEFT_ARROW:
        return pb::K_LEFT;
    case K::KEY_RIGHT_ARROW:
        return pb::K_RIGHT;
    case K::KEY_ALT:
        return pb::K_LEFT_ALT;
    case K::KEY_PG_UP:
        return pb::K_PAGE_UP;
    case K::KEY_PG_DOWN:
        return pb::K_PAGE_DOWN;
    case K::KEY_F1:
        return pb::K_F1;
    case K::KEY_BACKSPACE:
        return pb::K_BACKSPACE;
    case K::KEY_DELETE:
        return pb::K_DELETE;
    case K::KEY_TAB:
        return pb::K_TAB;
    default:
        break;
    }
    int v = (int)k, a = (int)K::KEY_A, z = (int)K::KEY_Z, n0 = (int)K::KEY_0, n9 = (int)K::KEY_9;
    if (v >= a && v <= z)
        return pb::K_A + (v - a);
    if (v >= n0 && v <= n9)
        return pb::K_0 + (v - n0);
    return 0;
}

// RETURN / "done" in the level editor's text box goes back to the game thread
class TextInputDelegate : public ui::EditBoxDelegate
{
public:
    void editBoxReturn(ui::EditBox* box) override
    {
        pb::Platform::get().onTextInputReturn(std::string(box->getText()));
    }
};
TextInputDelegate g_textInputDelegate;

// ---- DrawNode graphics baked to sprites (ShapeSpriteCache / DrawNodeToSprite)
// frames per second of the baked animations; the looping poses get a fixed number of frames per loop
constexpr float kIdleFps  = 15.f;
constexpr int kRunFrames  = 12;  // per gait cycle (0.25 .. 0.27 s)
constexpr float kFightFps = 30.f;
constexpr float kDeadFps  = 20.f;
constexpr float kCreaturePad = 10.f;  // legs / lunge reach out of the 32 x 32 box
constexpr float kWebPad      = 4.f;   // anchor threads end at the box edge, the breeze moves them a bit
constexpr float kShapePad    = 2.f;   // stroke ends
constexpr float kShapeOversample = 2.f;  // static shapes are baked once, so sharper than 1:1 is cheap
// texture memory one web may use for its frames (bigger webs get fewer frames per kLoop)
constexpr size_t kWebBytes = 20u * 1024u * 1024u;
// AutoPolygon mode bakes (and writes a PNG for) every frame separately: far fewer frames there
constexpr float kPolygonFrameRate = 0.35f;
constexpr int kPolygonWebFrames   = 16;

// number of looks of a 3D creature kind (the facing is added to the variant as look + looks * facing,
// the node is not rotated); 0 = drawn looking up and rotated by MainScene
int looks3D(int kind)
{
    switch (kind)
    {
    case pb::CREATURE_CRYSTAL: return crystalshape::VARIANT_COUNT;
    case pb::CREATURE_SPIDER3D: return spider3dshape::VARIANT_COUNT;
    case pb::CREATURE_ANTLION3D: return antlion3dshape::VARIANT_COUNT;
    case pb::CREATURE_SCORPION3D: return scorpion3dshape::VARIANT_COUNT;
    case pb::CREATURE_PLAYER3D: return player3dshape::VARIANT_COUNT;
    case pb::CREATURE_ANT3D: return ant3dshape::VARIANT_COUNT;
    default: return 0;
    }
}

struct CreatureTiming
{
    float fight, dead, idle, run;
};
CreatureTiming creatureTiming(int kind, int variant)
{
    switch (kind)
    {
    case pb::CREATURE_CUSTOM:  // variant = slot (+ 256 * facing for mesh models)
        if (auto m = pb::mon::Library::get().model(variant & 255))
            return {pb::mon::kFightLength, pb::mon::kDeadLength, m->poses[0].length, m->poses[1].length};
        return {pb::mon::kFightLength, pb::mon::kDeadLength, 4.f, 0.5f};
    case pb::CREATURE_ANTLION:
        return {antlionshape::kPoseFight, antlionshape::kPoseDead, antlionshape::kLoopIdle, antlionshape::kLoopRun};
    case pb::CREATURE_SPIDER3D:
        return {spider3dshape::kPoseFight, spider3dshape::kPoseDead, spider3dshape::kLoopIdle, spider3dshape::kLoopRun};
    case pb::CREATURE_ANTLION3D:
        return {antlion3dshape::kPoseFight, antlion3dshape::kPoseDead, antlion3dshape::kLoopIdle,
                antlion3dshape::kLoopRun};
    case pb::CREATURE_SCORPION3D:
        return {scorpion3dshape::kPoseFight, scorpion3dshape::kPoseDead, scorpion3dshape::kLoopIdle,
                scorpion3dshape::kLoopRun};
    case pb::CREATURE_ANT3D:
        return {ant3dshape::kPoseFight, ant3dshape::kPoseDead, ant3dshape::kLoopIdle, ant3dshape::kLoopRun};
    case pb::CREATURE_PLAYER3D:
        return {player3dshape::kPoseFight, player3dshape::kPoseDead, player3dshape::kLoopIdle,
                player3dshape::kLoopRun};
    case pb::CREATURE_CRYSTAL:
        return {crystalshape::kPoseFight, crystalshape::kPoseDead, crystalshape::kLoopIdle, crystalshape::kLoopRun};
    case pb::CREATURE_ZOMBIE:
        return {zombieshape::kPoseFight, zombieshape::kPoseDead, zombieshape::kLoopIdle, zombieshape::kLoopRun};
    case pb::CREATURE_TIGER:
        return {tigershape::kPoseFight, tigershape::kPoseDead, tigershape::kLoopIdle, tigershape::kLoopRun};
    case pb::CREATURE_SCORPION:
        return {scorpionshape::kPoseFight, scorpionshape::kPoseDead, scorpionshape::kLoopIdle,
                scorpionshape::kLoopRun};
    default:
        return {spidershape::kPoseFight, spidershape::kPoseDead, spidershape::kLoopIdle, spidershape::kLoopRun};
    }
}

// baked frames of one creature pose: frame i is drawn at i * step seconds
struct CreatureSeq
{
    pb::CreaturePose pose = pb::CREATURE_IDLE;
    int frames            = 1;
    float step            = 0.1f;
    bool loop             = true;
};
// rate < 1 thins the frames out (AutoPolygon mode bakes every frame separately)
CreatureSeq creatureSeq(int kind, int variant, pb::CreaturePose pose, float rate)
{
    const CreatureTiming tm = creatureTiming(kind, variant);
    switch (pose)
    {
    case pb::CREATURE_RUN:
    {
        const int n = std::max(4, (int)std::lround(kRunFrames * rate));
        return {pb::CREATURE_RUN, n, tm.run / n, true};
    }
    case pb::CREATURE_FIGHT:
    {
        const float fps = kFightFps * rate;
        return {pb::CREATURE_FIGHT, (int)std::ceil(tm.fight * fps), 1.f / fps, false};
    }
    case pb::CREATURE_DEAD:
    {
        const float fps = kDeadFps * rate;
        return {pb::CREATURE_DEAD, (int)std::ceil(tm.dead * fps), 1.f / fps, false};
    }
    default:
    {
        const int n = std::max(1, (int)std::lround(tm.idle * kIdleFps * rate));
        return {pb::CREATURE_IDLE, n, tm.idle / n, true};
    }
    }
}

// the baked frame that shows a creature `t` seconds into `pose`
struct CreatureFrame
{
    CreatureSeq seq;
    int index = 0;
    bool gone = false;  // dead and faded out
};
CreatureFrame creatureFrame(int kind, int variant, pb::CreaturePose pose, float t, float rate)
{
    const CreatureTiming tm = creatureTiming(kind, variant);
    t                       = std::max(t, 0.f);
    if (pose == pb::CREATURE_FIGHT && t >= tm.fight)
    {
        pose = pb::CREATURE_IDLE;  // the shapes go back to idle after the attack
        t -= tm.fight;
    }
    CreatureFrame f;
    f.seq = creatureSeq(kind, variant, pose, rate);
    if (f.seq.loop)
        f.index = std::clamp((int)(std::fmod(t, f.seq.frames * f.seq.step) / f.seq.step), 0, f.seq.frames - 1);
    else
    {
        f.index = (int)(t / f.seq.step);
        f.gone  = f.index >= f.seq.frames;  // only DEAD ends invisible; FIGHT was turned into IDLE above
    }
    return f;
}

void drawCreature(DrawNode* d, int kind, int variant, pb::CreaturePose pose, float t, float alpha, bool mirror = false)
{
    switch (kind)
    {
    case pb::CREATURE_CUSTOM:  // variant = slot (+ 256 * facing for mesh models)
        if (auto m = pb::mon::Library::get().model(variant & 255))
        {
            // the mesh editor preview is turned / tilted freely with the mouse or the fingers
            custommonster::MeshView view;
            const bool editor = (variant & 255) == pb::mon::Library::kEditorSlot;
            if (editor)
                view = {pb::Platform::get().editorYaw(), pb::Platform::get().editorPitch()};
            custommonster::draw(d, *m, pose, t, alpha, mirror, variant >> 8, editor ? &view : nullptr);
        }
        else
            d->clear();
        break;
    case pb::CREATURE_ANTLION:
        antlionshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_SCORPION:
        scorpionshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_TIGER:
        tigershape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_ZOMBIE:
        zombieshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_CRYSTAL:
        crystalshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_SPIDER3D:
        spider3dshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_ANTLION3D:
        antlion3dshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_SCORPION3D:
        scorpion3dshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_PLAYER3D:
        player3dshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_ANT3D:
        ant3dshape::draw(d, variant, pose, t, alpha);
        break;
    case pb::CREATURE_SPIDER:
    default:
        spidershape::draw(d, variant, pose, t, alpha);
        break;
    }
}

void drawShape(int id, DrawNode* d)
{
    switch (id)
    {
    case pb::SHAPE_BODY:
        bodyshape::draw(d);
        break;
    default:
        break;
    }
}

Sprite* createBakedSprite(Node* parent)
{
    auto* s = Sprite::create();
    s->setVisible(false);
    parent->addChild(s);
    return s;
}

Color32 toColor(uint32_t c, uint8_t alpha = 255)
{
    return Color32((uint8_t)(c & 255), (uint8_t)((c >> 8) & 255), (uint8_t)((c >> 16) & 255), alpha);
}
}  // namespace

MainScene::~MainScene() {}

bool MainScene::init()
{
    if (!Scene::init())
        return false;

    _background = LayerColor::create(Color32(0, 0, 0, 255), kW, kH);
    addChild(_background, -1);
    _layer = Node::create();
    addChild(_layer, 0);
    // vector graphics, built once and only positioned / scaled per frame
    _shapes[pb::SHAPE_BODY] = bodyshape::create();
    for (size_t i = 0; i < _shapes.size(); ++i)
        if (auto* s = _shapes[i])
        {
            s->setVisible(false);
            _layer->addChild(s);
            _shapeSprites[i] = createBakedSprite(_layer);
        }
    updateBakeScale();
    _drawModeLabel = Label::createWithTTF("", "fonts/DejaVuSans.ttf", 14.f);
    _drawModeLabel->setAnchorPoint(Vec2(0, 1));
    _drawModeLabel->setPosition(Vec2(6, kH - 6));
    _drawModeLabel->setTextColor(Color32(255, 255, 160, 255));
    _drawModeLabel->enableOutline(Color32(0, 0, 0, 255), 1);
    _drawModeLabel->setVisible(false);
    addChild(_drawModeLabel, 1000);

    measureFonts();

    // scrollable menu lists of the game (ability selection) as ui::ListView above the game frame
    _listMenu = ListMenuView::create(kH, [this](int sheet) -> Texture2D* { return sheetTexture(sheet); });
    addChild(_listMenu, 10);

    // PNG / JPG decoding for the monster editor (runs on the game thread; ax::Image only decodes on the CPU)
    pb::Platform::get().setImageDecoder([](const std::string& bytes, int& w, int& h, std::vector<uint8_t>& rgba) {
        auto* img = new Image();
        bool ok   = !bytes.empty() && img->initWithImageData((const uint8_t*)bytes.data(), (ssize_t)bytes.size());
        if (ok)
        {
            w                = img->getWidth();
            h                = img->getHeight();
            const auto fmt   = img->getPixelFormat();
            const uint8_t* s = img->getData();
            const size_t n   = (size_t)w * h;
            rgba.assign(n * 4, 255);
            if (fmt == rhi::PixelFormat::RGBA8 || fmt == rhi::PixelFormat::BGRA8)
            {
                std::memcpy(rgba.data(), s, n * 4);
                if (fmt == rhi::PixelFormat::BGRA8)
                    for (size_t i = 0; i < n; ++i)
                        std::swap(rgba[i * 4], rgba[i * 4 + 2]);
                if (img->hasPremultipliedAlpha())  // back to straight alpha
                    for (size_t i = 0; i < n; ++i)
                        if (const uint8_t a = rgba[i * 4 + 3]; a > 0 && a < 255)
                            for (int c = 0; c < 3; ++c)
                                rgba[i * 4 + c] = (uint8_t)std::min(255, rgba[i * 4 + c] * 255 / a);
            }
            else if (fmt == rhi::PixelFormat::RGB8)
                for (size_t i = 0; i < n; ++i)
                    rgba[i * 4] = s[i * 3], rgba[i * 4 + 1] = s[i * 3 + 1], rgba[i * 4 + 2] = s[i * 3 + 2];
            else if (fmt == rhi::PixelFormat::R8)
                for (size_t i = 0; i < n; ++i)
                    rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = s[i];
            else if (fmt == rhi::PixelFormat::RG8)
                for (size_t i = 0; i < n; ++i)
                    rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = s[i * 2], rgba[i * 4 + 3] = s[i * 2 + 1];
            else
                ok = false;  // compressed GPU formats etc.
        }
        img->release();
        return ok;
    });

    _white = _director->getTextureCache()->addImage("white.png");
    if (_white)
        _white->setAliasTexParameters();

    _keyboard               = EventListenerKeyboard::create();
    _keyboard->onKeyPressed = [this](KeyboardEvent* ev) {
        if (ev->getKeyCode() == EventKeyboard::KeyCode::KEY_ALT)
            _altDown = true;
        if (ev->getKeyCode() == EventKeyboard::KeyCode::KEY_F2)
            pb::Platform::get().cycleDrawModeFromKey();  // DrawNode -> Sprite -> SpritePolygon, saved by the game
        if (_altDown && ev->getKeyCode() == EventKeyboard::KeyCode::KEY_ENTER)
        {
            // ALT-ENTER: fullscreen toggle of the host window is not wired up in the port (windowed only)
        }
        if (int k = mapKey(ev->getKeyCode()))
        {
            pb::Platform::get().onKey(k, true);
            if (_kbDown.insert(k).second && _keyMarks.count(k))
                redrawKeyboardHighlight();
        }
    };
    _keyboard->onKeyReleased = [this](KeyboardEvent* ev) {
        if (ev->getKeyCode() == EventKeyboard::KeyCode::KEY_ALT)
            _altDown = false;
        if (int k = mapKey(ev->getKeyCode()))
        {
            pb::Platform::get().onKey(k, false);
            if (_kbDown.erase(k) && _keyMarks.count(k))
                redrawKeyboardHighlight();
        }
    };
    _eventDispatcher->addEventListenerWithFixedPriority(_keyboard, 11);

    _pointer   = PointerEventListener::create();
    auto track = [](PointerEvent* ev, bool down, bool move) {
        // world point = 640x480 design space with y up (same space MobileController uses);
        // getPoint() is raw screen space (y down, device pixels), which inverted y and broke scaling
        auto loc  = ev->getWorldPoint();
        auto& p   = pb::Platform::get();
        bool left = move ? ev->isPrimaryPressed() : down;
        p.onMouse((int)loc.x, (int)(kH - loc.y), left);
    };
    // Taps on the on-screen controller are consumed by it (stopPropagation) and never get here.
    // A finger that went down on the controller and then slides onto the map must not show up
    // as a mouse click either, so pressed moves/ups are only forwarded for pointers we saw go down.
    // Two fingers on the game area = pinch: zooms the map view on the map screen, or goes to the game
    // (Platform::takePinch, mesh editor). While two fingers are down the mouse button is up and does not move.
    _pointer->onPointerDown = [this, track](PointerEvent* ev) {
        _gamePointers.insert(ev->getPointerId());
        _pointerPos[ev->getPointerId()] = ev->getWorldPoint();
        _pinchDist                      = 0.f;
        auto& p                         = pb::Platform::get();
        p.setTouchCount((int)_gamePointers.size());
        if (_gamePointers.size() >= 2)
        {
            auto loc = ev->getWorldPoint();
            p.onMouse((int)loc.x, (int)(kH - loc.y), false);  // the first finger's press ends here
            return true;
        }
        track(ev, true, false);
        return true;
    };
    _pointer->onPointerMove = [this, track](PointerEvent* ev) {
        if (ev->isPrimaryPressed() && _gamePointers.count(ev->getPointerId()) == 0)
            return;
        if (auto it = _pointerPos.find(ev->getPointerId()); it != _pointerPos.end())
            it->second = ev->getWorldPoint();
        if (_gamePointers.size() >= 2)
        {
            pinchMoved();
            return;
        }
        track(ev, false, true);
    };
    _pointer->onPointerUp = [this, track](PointerEvent* ev) {
        _pointerPos.erase(ev->getPointerId());
        if (_gamePointers.erase(ev->getPointerId()) == 0)
            return;
        _pinchDist     = 0.f;
        const size_t n = _gamePointers.size();
        pb::Platform::get().setTouchCount((int)n);
        if (n >= 1)
            return;  // the pinch ends: the finger that stays does not press the button again
        track(ev, false, false);
    };
    _pointer->onPointerScroll = [](PointerEvent* ev) {
        float s = ev->getScrollY();
        auto& p = pb::Platform::get();
        if (s != 0)
        {
            if (p.mapZoomInput())
                p.zoomMap(s > 0 ? 1.125f : 1.f / 1.125f);
            else
                p.onWheel(s > 0 ? 1 : -1);
        }
        ev->stopPropagation();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(_pointer, this);

    setupController();

    scheduleUpdate();
    return true;
}

void MainScene::setupController()
{
    _pad = MobileController::create();
    _pad->setContentSize(Vec2(kW, kH));  // 640x480 design resolution
    _pad->setForceVisible(false);        // switched on/off from the settings, see update(); works with mouse too
                                         // and mirrors the keyboard (see redrawKeyboardHighlight)
    addChild(_pad, 1000);
    _kbHighlight = DrawNode::create();
    addChild(_kbHighlight, 1001);
    _padLabels = Node::create();
    addChild(_padLabels, 1002);

    // movement / menu cursor: d-pad bottom-left, sends the arrow keys
    MobileController::StickConfig dpad;
    dpad.name       = "move";
    dpad.mode       = MobileController::StickMode::DPad;
    dpad.center     = Vec2(80, 110);
    dpad.radius     = 40.f;
    // zone starts above the message bar (bottom 64 px): a click/tap on the item icon / message there picks up
    dpad.zone       = Rect(0, 64, 170, 156);
    dpad.ringColor  = Color(1.f, 1.f, 1.f, 0.22f);
    dpad.knobColor  = Color(1.f, 1.f, 1.f, 0.55f);
    _pad->addStick(dpad);
    {
        // same arrow geometry as MobileController::redraw() for StickMode::DPad
        const Vec2 c    = dpad.center;
        const float btn = dpad.radius, gap = std::max(4.f, btn * 0.1f);
        _keyMarks[pb::K_UP]    = {c, 0, Rect(c.x - btn * 0.5f, c.y + gap, btn, btn)};
        _keyMarks[pb::K_DOWN]  = {c, 0, Rect(c.x - btn * 0.5f, c.y - gap - btn, btn, btn)};
        _keyMarks[pb::K_LEFT]  = {c, 0, Rect(c.x - gap - btn, c.y - btn * 0.5f, btn, btn)};
        _keyMarks[pb::K_RIGHT] = {c, 0, Rect(c.x + gap, c.y - btn * 0.5f, btn, btn)};
    }

    auto letter = [](char c) { return pb::K_A + (c - 'A'); };
    auto addKey = [this](int key, const char* label, Vec2 center, float radius) {
        MobileController::ButtonConfig b;
        b.id           = key;
        b.center       = center;
        b.radius       = radius;
        b.idleColor    = Color(1.f, 1.f, 1.f, 0.22f);
        b.pressedColor = Color(1.f, 1.f, 1.f, 0.55f);
        b.customDraw   = [](DrawNode* d, const Vec2& c, float r, bool) {
            d->drawCircle(c, r, Color(1.f, 1.f, 1.f, 0.55f), 1.5f);
        };
        _pad->addButton(b);
        _keyMarks[key] = {center, radius, Rect()};

        auto* l = Label::createWithTTF(label, "fonts/DejaVuSans.ttf", 15.f);
        if (l)
        {
            l->setAnchorPoint(Vec2(0.5f, 0.5f));
            l->setPosition(center);
            l->setTextColor(Color32(255, 255, 255, 220));
            _padLabels->addChild(l);
        }
    };

    // game actions, bottom-right: Character / Use power / Pickup / Inventory / End turn
    addKey(letter('C'), "C", Vec2(380, 70), 26);
    addKey(letter('U'), "U", Vec2(434, 70), 26);
    addKey(letter('P'), "P", Vec2(488, 70), 26);
    addKey(letter('I'), "I", Vec2(542, 70), 26);
    addKey(letter('E'), "E", Vec2(596, 70), 26);
    // Escape / confirm in the top corners
    addKey(pb::K_ESCAPE, "Esc", Vec2(34, 454), 24);
    addKey(pb::K_RETURN, "OK", Vec2(606, 454), 26);
    // Space / A: needed in the item pickup grid
 //   addKey(pb::K_SPACE, "Spc", Vec2(224, 70), 24);
 //   addKey(letter('A'), "A", Vec2(286, 70), 22);

    // buttons -> same key events as the Windows keyboard
    _pad->onButton = [](int key, bool down) { pb::Platform::get().onKey(key, down); };

    // d-pad -> arrow keys, only on changes
    _pad->onStickChanged = [this](const std::string& name, const Vec2&) {
        if (name != "move")
            return;
        using D                 = MobileController::Direction;
        static const D dirs[4]  = {D::Up, D::Down, D::Left, D::Right};
        static const int keys[4] = {pb::K_UP, pb::K_DOWN, pb::K_LEFT, pb::K_RIGHT};
        for (int i = 0; i < 4; ++i)
        {
            bool on = _pad->isDirectionActive("move", dirs[i]);
            if (on != _padDir[i])
            {
                _padDir[i] = on;
                pb::Platform::get().onKey(keys[i], on);
            }
        }
    };
}

void MainScene::redrawKeyboardHighlight()
{
    _kbHighlight->clear();
    if (!_pad->isActive())
        return;
    const Color lit(1.f, 0.8f, 0.2f, 0.55f);
    for (int k : _kbDown)
    {
        auto it = _keyMarks.find(k);
        if (it == _keyMarks.end())
            continue;
        const auto& m = it->second;
        if (m.radius > 0)
            _kbHighlight->drawSolidCircle(m.center, m.radius, lit);
        else
            _kbHighlight->drawSolidRect(m.rect.origin, m.rect.origin + m.rect.size, lit);
    }
}

void MainScene::measureFonts()
{
    auto& plat = pb::Platform::get();
    for (int f = 0; f < pb::FONT_COUNT; ++f)
    {
        // identical configs share the measurement
        int same = -1;
        for (int g = 0; g < f; ++g)
            if (std::string(kFonts[g].file) == kFonts[f].file && kFonts[g].size == kFonts[f].size)
                same = g;
        std::vector<float> widths(256, 7.f);
        if (same >= 0)
        {
            // reuse is handled below by copying
        }
        auto* label = Label::createWithTTF("||", kFonts[f].file, kFonts[f].size);
        if (!label)
            continue;
        float bars = label->getContentSize().width;
        for (int c = 32; c < 256; ++c)
        {
            if (c >= 127 && c < 160)
                continue;
            // Latin-1 code point -> UTF-8
            std::string ch;
            if (c < 128)
                ch = std::string(1, (char)c);
            else
            {
                ch += (char)(0xC0 | (c >> 6));
                ch += (char)(0x80 | (c & 0x3F));
            }
            label->setString("|" + ch + "|");
            widths[c] = std::max(1.f, label->getContentSize().width - bars);
        }
        plat.setGlyphWidths(f, widths, kFonts[f].line);
    }
}

Sprite* MainScene::nextSprite()
{
    if (_spriteUsed == _sprites.size())
    {
        // SpriteEx: shows xBRZ textures in their original size (rects stay in PNG pixels), others like a Sprite
        Sprite* s = SpriteEx::create();
        s->setAnchorPoint(Vec2::zero);
        _layer->addChild(s);
        _sprites.push_back(s);
    }
    auto* s = _sprites[_spriteUsed++];
    s->setVisible(true);
    s->setLocalZOrder(nextZ());
    return s;
}

Label* MainScene::nextLabel(int font)
{
    auto& pool = _labels[font];
    if (_labelUsed[font] == pool.size())
    {
        auto* l = Label::createWithTTF("", kFonts[font].file, kFonts[font].size);
        l->setAnchorPoint(Vec2(0.f, 1.f));
        _layer->addChild(l);
        pool.push_back(l);
    }
    auto* l = pool[_labelUsed[font]++];
    l->setVisible(true);
    l->setLocalZOrder(nextZ());
    return l;
}

// PureBasic treats pure black as transparent for DisplayTransparentSprite() on images without an alpha
// channel (colour key). Bake that into an alpha channel so the same blit code works in Axmol.
ax::Texture2D* MainScene::loadSheetTexture(const std::string& relPath, bool keyBlackPixels, int filter, int cellW,
                                           int cellH)
{
    auto* cache = _director->getTextureCache();
    bool isPng  = relPath.size() > 4 && relPath.compare(relPath.size() - 4, 4, ".png") == 0;
    // editor images (no colour key) change on disk and are shown 1:1, so they never go through xBRZ
    const bool xbrz = filter >= SpriteEx::kMinScale && keyBlackPixels;
    if (!isPng || !keyBlackPixels)
        return xbrz ? SpriteEx::getXbrzTexture(relPath, filter, cellW, cellH) : cache->addImage(relPath);
    std::string full    = FileUtils::getInstance()->fullPathForFilename(relPath);
    auto* img           = new Image();
    Texture2D* result   = nullptr;
    // the light overlays (graphics/light1..7.png) are RGB masks too: pure black = lit area (transparent),
    // (5,5,5) = darkness. They need the colour key as well, otherwise the whole map is covered and a torch
    // never makes anything brighter.
    const bool keyBlack = true;
    if (keyBlack && img->initWithImageFile(full))
    {
        const auto fmt = img->getPixelFormat();
        if (fmt == rhi::PixelFormat::RGB8 || fmt == rhi::PixelFormat::RGBA8)
        {
            const int w = img->getWidth(), h = img->getHeight();
            const int bpp = fmt == rhi::PixelFormat::RGB8 ? 3 : 4;
            std::vector<uint8_t> rgba((size_t)w * h * 4);
            const uint8_t* src = img->getData();
            for (size_t i = 0, n = (size_t)w * h; i < n; ++i)
            {
                uint8_t r = src[i * bpp], g = src[i * bpp + 1], b = src[i * bpp + 2];
                uint8_t a       = bpp == 4 ? src[i * bpp + 3] : 255;
                rgba[i * 4]     = r;
                rgba[i * 4 + 1] = g;
                rgba[i * 4 + 2] = b;
                rgba[i * 4 + 3] = (r | g | b) == 0 ? 0 : a;
            }
            auto* conv = new Image();
            if (conv->initWithRawData(rgba.data(), (ssize_t)rgba.size(), w, h, 8))
                result = xbrz ? SpriteEx::getXbrzTexture(conv, relPath + "#key", filter, cellW, cellH)
                              : cache->addImage(conv, relPath);
            conv->release();
        }
    }
    img->release();
    return result ? result : cache->addImage(relPath);
}

ax::Texture2D* MainScene::sheetTexture(int sheet)
{
    auto& plat = pb::Platform::get();
    if (sheet < 0 || sheet >= plat.sheetCount())
        return nullptr;
    // settings switched the sprite filter: load the sheets again (the old textures stay in the TextureCache)
    if (const int filter = plat.spriteFilter(); filter != _spriteFilter)
    {
        _spriteFilter = filter;
        std::ranges::fill(_textures, nullptr);
    }
    if ((int)_textures.size() <= sheet)
        _textures.resize((size_t)sheet + 1, nullptr);
    if (!_textures[(size_t)sheet])
    {
        const auto& sh = plat.sheet(sheet);
        auto* t        = loadSheetTexture(sh.path, sh.keyBlack, _spriteFilter, sh.cellW, sh.cellH);
        if (t)
            t->setAliasTexParameters();
        _textures[(size_t)sheet] = t;
    }
    return _textures[(size_t)sheet];
}

float MainScene::updateBakeScale()
{
    // SHOW_ALL: the 640 x 480 design area is scaled up uniformly to fit the window / screen
    float s = 1.f;
    if (auto* rv = _director->getRenderView())
    {
        const Vec2 fs = rv->getWindowSize();
        if (fs.x > 0 && fs.y > 0)
            s = std::min(fs.x / kW, fs.y / kH);
    }
    s = ShapeSpriteCache::quantizeScale(std::clamp(s, 1.f, 3.f));  // above 3x the GPU memory grows too fast
    if (s != _bakeScale)
    {
        _baked.clear();  // pictures of the old size would look blurry or waste memory
        _bakeScale = s;
    }
    return s;
}

void MainScene::applyDrawMode(int mode)
{
    const bool first = _drawMode < 0;
    _drawMode        = mode;
    _baked.clear();
    _baked.setPolygon(mode == pb::DRAW_MODE_POLYGON);
    // a sprite that once showed an AutoPolygon mesh stays in polygon mode, so every display sprite starts fresh
    auto renew = [this](Sprite*& s) {
        if (!s)
            return;
        auto* n = createBakedSprite(_layer);
        n->setLocalZOrder(s->getLocalZOrder());
        n->setPosition(s->getPosition());
        n->setRotation(s->getRotation());
        s->removeFromParent();
        s = n;
    };
    for (auto& c : _creatures)
        renew(c.sprite);
    for (auto& w : _webs)
        renew(w.sprite);
    for (auto& s : _shapeSprites)
        renew(s);
    if (first || !_drawModeLabel)
        return;
    _drawModeLabel->setString("Draw mode (F2): " + std::string(pb::drawModeName(mode)));
    _drawModeLabel->stopAllActions();
    _drawModeLabel->setOpacity(255);
    _drawModeLabel->setVisible(true);
    _drawModeLabel->runAction(Sequence::create(DelayTime::create(1.5f), FadeOut::create(0.5f), Hide::create(), nullptr));
}

int MainScene::nextZ()
{
    // map commands stay under the rest (panels, frame, texts) also when they come later (player, effects)
    return (_inMap ? 0 : kUiZBand) + _z++;
}

const pb::Cmd& MainScene::zoomCmd(const pb::Cmd& c, pb::Cmd& out) const
{
    constexpr float cen = pb::Platform::kMapZoomCenter;
    const float z       = _mapZoomNow;
    auto px             = [&](float v) { return cen + (v - cen) * z; };
    out                 = c;
    out.x               = px(c.x);
    out.y               = px(c.y);
    switch (c.type)
    {
    case pb::Cmd::Line:  // w / h are the end point
        out.w = px(c.w);
        out.h = px(c.h);
        break;
    case pb::Cmd::Blit:
        out.w = (c.w > 0 ? c.w : (float)c.sw) * z;
        out.h = (c.h > 0 ? c.h : (float)c.sh) * z;
        break;
    case pb::Cmd::Text:  // texts keep their font size
        break;
    default:
        out.w = c.w * z;
        out.h = c.h * z;
        break;
    }
    return out;
}

void MainScene::pinchMoved()
{
    if (_gamePointers.size() < 2)
        return;
    auto a = _gamePointers.begin();
    auto b = std::next(a);
    auto pa = _pointerPos.find(*a), pb2 = _pointerPos.find(*b);
    if (pa == _pointerPos.end() || pb2 == _pointerPos.end())
        return;
    const float d = pa->second.distance(pb2->second);
    if (d < 1.f)
        return;
    if (_pinchDist > 0.f)
    {
        const float ratio = d / _pinchDist;
        auto& p           = pb::Platform::get();
        if (p.mapZoomInput())
            p.zoomMap(ratio);
        else
            p.onPinch(ratio);
    }
    _pinchDist = d;
}

void MainScene::animateCreatures()
{
    if (_creatureUsed == 0)
        return;
    const uint32_t now    = pb::Platform::get().elapsedMs();
    const bool useSprites = _drawMode != pb::DRAW_MODE_DRAWNODE;
    const float rate      = _baked.polygon() ? kPolygonFrameRate : 1.f;
    for (size_t i = 0; i < _creatureUsed; ++i)
    {
        auto& c               = _creatures[i];
        const float t         = (now >= c.poseStart ? now - c.poseStart : 0u) / 1000.f;
        const CreatureFrame f = creatureFrame(c.kind, c.variant, c.pose, t, rate);
        if (f.gone)
        {
            c.node->setVisible(false);
            c.sprite->setVisible(false);
            continue;
        }
        const float sx    = c.w / spidershape::kSize, sy = c.h / spidershape::kSize;
        const float scale = ShapeSpriteCache::quantizeScale(_bakeScale * std::max(sx, sy));
        std::optional<ShapeSpriteCache::Frame> baked;
        if (useSprites && !c.live)
        {
            // one sequence = one pose of one look at one resolution; its frames are baked together into sheets
            const int kind = c.kind, variant = c.variant;
            const bool mirror           = c.mirror;
            const pb::CreaturePose pose = f.seq.pose;
            const float step            = f.seq.step;
            // editor monsters change while they are edited: their revision is part of the key
            const uint64_t key =
                kind == pb::CREATURE_CUSTOM
                    ? ShapeSpriteCache::makeKey(4, variant, (int64_t)pb::mon::Library::get().revision(variant & 255), mirror ? 1 : 0,
                                                (int)pose, (int)(scale * 4.f))
                    : ShapeSpriteCache::makeKey(1, kind, variant, (int)pose, (int)(scale * 4.f));
            baked = _baked.get(key, f.seq.frames, f.index, Vec2(spidershape::kSize, spidershape::kSize), kCreaturePad,
                               scale, [=](DrawNode* d, int frame) {
                                   drawCreature(d, kind, variant, pose, frame * step, 1.f, mirror);
                               });
        }
        if (baked)
        {
            ShapeSpriteCache::apply(c.sprite, *baked, sx, sy, Vec2(0.5f, 0.5f));
            c.sprite->setOpacity((uint8_t)std::lround(std::clamp(c.alpha, 0.f, 1.f) * 255.f));
            c.sprite->setVisible(true);
            if (c.node->isVisible())
            {
                c.node->setVisible(false);
                c.node->clear();
            }
        }
        else  // DrawNode mode, or not baked yet: draw live, as smooth as before
        {
            drawCreature(c.node, c.kind, c.variant, c.pose, t, c.alpha, c.mirror);
            c.node->setVisible(true);
            c.sprite->setVisible(false);
        }
    }
}

void MainScene::animateWebs()
{
    if (_webUsed == 0)
        return;
    const float t         = pb::Platform::get().elapsedMs() / 1000.f;
    const bool useSprites = _drawMode != pb::DRAW_MODE_DRAWNODE;
    for (size_t i = 0; i < _webUsed; ++i)
    {
        auto& w = _webs[i];
        std::optional<ShapeSpriteCache::Frame> baked;
        if (useSprites)
        {
            const int tw = std::clamp(w.tilesW, 1, 16), th = std::clamp(w.tilesH, 1, 16);
            const Vec2 size(tw * webshape::kTile, th * webshape::kTile);
            const float scale      = ShapeSpriteCache::quantizeScale(_bakeScale * std::max(w.sx, w.sy));
            const float frameBytes = (size.x + 2 * kWebPad) * scale * (size.y + 2 * kWebPad) * scale * 4.f;
            const int frames       = _baked.polygon()
                                         ? kPolygonWebFrames
                                         : std::clamp((int)(kWebBytes / std::max(frameBytes, 1.f)), 32, 192);
            const float u          = std::fmod(t, webshape::kLoop) / webshape::kLoop;
            const int index        = std::clamp((int)(u * frames), 0, frames - 1);
            const uint32_t seed    = w.seed;
            const int style        = w.style;
            const int thick        = w.thickness;
            baked = _baked.get(ShapeSpriteCache::makeKey(2, seed, style, tw, th, thick, (int)(scale * 4.f)), frames,
                               index, size, kWebPad, scale, [=](DrawNode* d, int frame) {
                                   webshape::draw(d, seed, style, tw, th, frame * webshape::kLoop / frames, 1.f, 0.f,
                                                  0.f, thick);
                               });
        }
        if (baked)
        {
            ShapeSpriteCache::apply(w.sprite, *baked, w.sx, w.sy, Vec2::zero);
            w.sprite->setOpacity((uint8_t)std::lround(std::clamp(w.alpha, 0.f, 1.f) * 255.f));
            w.sprite->setVisible(true);
            if (w.node->isVisible())
            {
                w.node->setVisible(false);
                w.node->clear();
            }
        }
        else
        {
            webshape::draw(w.node, w.seed, w.style, w.tilesW, w.tilesH, t, w.alpha, 0.f, 0.f, w.thickness);
            w.node->setVisible(true);
            w.sprite->setVisible(false);
        }
    }
}

void MainScene::refreshShapes()
{
    for (size_t id = 0; id < _shapes.size(); ++id)
    {
        auto* node = _shapes[id];
        auto* spr  = _shapeSprites[id];
        if (!node || !spr)
            continue;
        const Vec2 ds   = _shapeDrawSize[id];
        const Vec2 size = node->getContentSize();
        if (ds.x <= 0 || ds.y <= 0 || size.x <= 0 || size.y <= 0)
        {
            node->setVisible(false);
            spr->setVisible(false);
            continue;
        }
        const float sx = ds.x / size.x, sy = ds.y / size.y;
        const float scale =
            ShapeSpriteCache::quantizeScale(_bakeScale * std::max(sx, sy) * kShapeOversample);
        const int sid = (int)id;
        std::optional<ShapeSpriteCache::Frame> baked;
        if (_drawMode != pb::DRAW_MODE_DRAWNODE)
            baked = _baked.get(ShapeSpriteCache::makeKey(3, sid, (int)(scale * 4.f)), 1, 0, size, kShapePad, scale,
                               [sid](DrawNode* d, int) { drawShape(sid, d); });
        if (baked)
        {
            ShapeSpriteCache::apply(spr, *baked, sx, sy, Vec2::zero);
            spr->setVisible(true);
            node->setVisible(false);
        }
        else
        {
            node->setVisible(true);
            spr->setVisible(false);
        }
    }
}

void MainScene::present(const std::vector<pb::Cmd>& cmds, uint32_t clearColor)
{
    auto& plat = pb::Platform::get();
    _background->setColor(Color32(clearColor & 255, (clearColor >> 8) & 255, (clearColor >> 16) & 255));
    _spriteUsed = 0;
    _labelUsed.fill(0);
    _z             = 0;
    _inMap         = false;
    _mapZoomUsed   = false;
    _mapZoomNow    = plat.mapZoom();
    _creatureUsed  = 0;
    _webUsed       = 0;
    _shapeDrawSize.fill(Vec2::zero);  // refreshShapes() hides the shapes this frame doesn't draw
    int sheetCount = plat.sheetCount();
    if ((int)_textures.size() < sheetCount)
        _textures.resize((size_t)sheetCount, nullptr);

    pb::Cmd zoomed;  // copy of a map command, scaled around the player's field
    for (const auto& orig : cmds)
    {
        if (orig.type == pb::Cmd::MapZoom)
        {
            _inMap = orig.opaque;
            _mapZoomUsed |= _inMap;
            continue;
        }
        const pb::Cmd& c = _inMap && _mapZoomNow != 1.f ? zoomCmd(orig, zoomed) : orig;
        switch (c.type)
        {
        case pb::Cmd::MapZoom:
            break;
        case pb::Cmd::Blit:
        {
            if (c.sheet < 0 || c.sheet >= sheetCount)
                break;
            auto* tex = sheetTexture(c.sheet);
            if (!tex)
                break;
            auto* s = nextSprite();
            s->setTexture(tex);
            s->setTextureRect(Rect((float)c.sx, (float)c.sy, (float)c.sw, (float)c.sh));
            s->setBlendFunc(c.opaque ? BlendFunc::DISABLE
                                     : (tex->hasPremultipliedAlpha() ? BlendFunc::ALPHA_PREMULTIPLIED
                                                                     : BlendFunc::ALPHA_NON_PREMULTIPLIED));
            float dw = c.w > 0 ? c.w : (float)c.sw, dh = c.h > 0 ? c.h : (float)c.sh;
            s->setScale(dw / c.sw, dh / c.sh);
            s->setColor(Color32::white);
            s->setOpacity(c.alpha);
            s->setPosition(Vec2(c.x, kH - c.y - dh));
            break;
        }
        case pb::Cmd::Box:
        case pb::Cmd::Line:
        {
            float x = c.x, y = c.y, w = c.w, h = c.h;
            if (c.type == pb::Cmd::Line)
            {
                // axis-aligned 1px line from (x,y) to (w,h)
                float x2 = c.w, y2 = c.h;
                x = std::min(c.x, x2);
                y = std::min(c.y, y2);
                w = std::max(1.f, std::abs(x2 - c.x));
                h = std::max(1.f, std::abs(y2 - c.y));
                if (c.x == x2)
                    w = 1;
                if (c.y == y2)
                    h = 1;
            }
            if (w <= 0 || h <= 0)
                break;
            auto* s = nextSprite();
            s->setTexture(_white);
            s->setTextureRect(Rect(0, 0, 1, 1));
            s->setBlendFunc(c.alpha == 255 ? BlendFunc::DISABLE : BlendFunc::ALPHA_NON_PREMULTIPLIED);
            s->setScale(w, h);
            s->setColor(Color32(c.color & 255, (c.color >> 8) & 255, (c.color >> 16) & 255));
            s->setOpacity(c.alpha);
            s->setPosition(Vec2(x, kH - y - h));
            break;
        }
        case pb::Cmd::Shape:
        {
            if (c.sheet < 0 || c.sheet >= pb::SHAPE_COUNT || !_shapes[(size_t)c.sheet])
                break;
            auto* s          = _shapes[(size_t)c.sheet];
            auto* spr        = _shapeSprites[(size_t)c.sheet];
            const Vec2 size  = s->getContentSize();
            if (size.x <= 0 || size.y <= 0 || c.w <= 0 || c.h <= 0)
                break;
            _shapeDrawSize[(size_t)c.sheet] = Vec2(c.w, c.h);  // live DrawNode or baked sprite: refreshShapes()
            const int z = nextZ();
            s->setLocalZOrder(z);
            s->setScale(c.w / size.x, c.h / size.y);
            s->setPosition(Vec2(c.x, kH - c.y - c.h));
            spr->setLocalZOrder(z);
            spr->setPosition(s->getPosition());
            break;
        }
        case pb::Cmd::Creature:
        {
            if (c.sheet < 0 || c.sheet >= pb::CREATURE_COUNT || c.w <= 0 || c.h <= 0)
                break;
            if (_creatureUsed == _creatures.size())
            {
                CreatureSlot slot;
                slot.node = spidershape::create();  // empty 32x32 DrawNode, used for every creature kind
                slot.node->setVisible(false);
                _layer->addChild(slot.node);
                slot.sprite = createBakedSprite(_layer);
                _creatures.push_back(slot);
            }
            auto& slot     = _creatures[_creatureUsed++];
            slot.kind      = c.sheet;
            slot.variant   = c.variant;
            slot.pose      = c.pose;
            slot.poseStart = c.poseStart;
            slot.alpha     = c.alpha / 255.f;
            slot.w         = c.w;
            slot.h         = c.h;
            slot.mirror    = false;
            slot.live      = c.opaque;
            // animateCreatures() shows either the baked frame (sprite) or the live DrawNode
            const int z    = nextZ();
            float rotation = 90.f * (c.facing & 3);  // drawn looking up, rotation is clockwise
            if (c.sheet == pb::CREATURE_CUSTOM)
            {
                if (auto m = pb::mon::Library::get().model(c.variant); m && m->view == pb::mon::View::Side)
                {
                    rotation    = 0.f;  // side view: looks right, walks left mirrored
                    slot.mirror = (c.facing & 3) == 3;
                }
                else if (m && m->view == pb::mon::View::Mesh)
                {
                    rotation     = 0.f;  // 3D mesh: the shape turns the model, the light stays (see CREATURE_CRYSTAL)
                    slot.variant = c.variant + 256 * (c.facing & 3);
                }
            }
            if (const int looks = looks3D(c.sheet); looks > 0)
            {
                // 3D mesh: the shape turns the model itself, so the light stays where it is (upper left)
                rotation     = 0.f;
                slot.variant = c.variant + looks * (c.facing & 3);
            }
            const Vec2 pos(c.x + c.w * 0.5f, kH - c.y - c.h * 0.5f);
            auto* n = slot.node;
            n->setLocalZOrder(z);
            n->setScale(c.w / spidershape::kSize, c.h / spidershape::kSize);
            n->setRotation(rotation);
            n->setPosition(pos);
            slot.sprite->setLocalZOrder(z);
            slot.sprite->setRotation(rotation);
            slot.sprite->setPosition(pos);
            break;
        }
        case pb::Cmd::Web:
        {
            if (c.w <= 0 || c.h <= 0 || c.sw <= 0 || c.sh <= 0)
                break;
            if (_webUsed == _webs.size())
            {
                WebSlot slot;
                slot.node = webshape::create();
                slot.node->setVisible(false);
                _layer->addChild(slot.node);
                slot.sprite = createBakedSprite(_layer);
                _webs.push_back(slot);
            }
            auto& slot  = _webs[_webUsed++];
            slot.seed   = c.poseStart;
            slot.style  = c.sheet;
            slot.tilesW = c.sw;
            slot.tilesH = c.sh;
            slot.thickness = c.variant;
            slot.alpha  = c.alpha / 255.f;
            slot.sx     = c.w / (c.sw * webshape::kTile);
            slot.sy     = c.h / (c.sh * webshape::kTile);
            // drawn in tile units (32 per tile) with its origin bottom left; animateWebs() shows sprite or DrawNode
            const int z = nextZ();
            const Vec2 pos(c.x, kH - c.y - c.h);
            auto* n = slot.node;
            n->setLocalZOrder(z);
            n->setScale(slot.sx, slot.sy);
            n->setPosition(pos);
            slot.sprite->setLocalZOrder(z);
            slot.sprite->setPosition(pos);
            break;
        }
        case pb::Cmd::Text:
        {
            auto* l = nextLabel(c.font);
            if (l->getString() != c.text)
                l->setString(c.text);
            l->setTextColor(toColor(c.color, c.alpha));
            l->setPosition(Vec2(c.x, kH - c.y));
            break;
        }
        }
    }
    for (size_t i = _spriteUsed; i < _sprites.size(); ++i)
        _sprites[i]->setVisible(false);
    // a zoomed map reaches out of its 416 x 416 square: cover the right panel and the bottom line again,
    // between the map (lower z band) and everything else
    if (!_mapMask)
    {
        _mapMask = DrawNode::create();
        const float m = pb::Platform::kMapViewSize;
        _mapMask->drawSolidRect(Vec2(m, 0), Vec2(kW, kH), Color(0, 0, 0, 1));
        _mapMask->drawSolidRect(Vec2(0, 0), Vec2(m, kH - m), Color(0, 0, 0, 1));
        _layer->addChild(_mapMask, kUiZBand - 1);
    }
    _mapMask->setVisible(_mapZoomUsed && _mapZoomNow != 1.f);
    for (size_t i = _creatureUsed; i < _creatures.size(); ++i)
    {
        _creatures[i].node->setVisible(false);
        _creatures[i].node->clear();
        _creatures[i].sprite->setVisible(false);
    }
    for (size_t i = _webUsed; i < _webs.size(); ++i)
    {
        _webs[i].node->setVisible(false);
        _webs[i].node->clear();
        _webs[i].sprite->setVisible(false);
    }
    for (int f = 0; f < pb::FONT_COUNT; ++f)
        for (size_t i = _labelUsed[f]; i < _labels[f].size(); ++i)
            _labels[f][i]->setVisible(false);
}

void MainScene::update(float)
{
    auto& plat = pb::Platform::get();
    if (_padLabels)
    {
        // the old controller buttons are switched on/off in the game's settings (default off)
        const bool want = plat.controllerVisible();
        if (want != _pad->isActive())
        {
            _pad->setForceVisible(want);
            redrawKeyboardHighlight();  // clears the keyboard highlight when hidden
            static const int dirKeys[4] = {pb::K_UP, pb::K_DOWN, pb::K_LEFT, pb::K_RIGHT};
            for (int i = 0; i < 4; ++i)
                if (_padDir[i])
                {
                    _padDir[i] = false;  // don't leave an arrow key stuck down
                    plat.onKey(dirKeys[i], false);
                }
        }
        _padLabels->setVisible(_pad->isActive());  // labels follow the controller's visibility
    }
    if (!_started)
    {
        _started = true;
        // Read all bundled game data through FileUtils (works from an Android APK too) and hand it to the game thread.
        std::unordered_map<std::string, std::string> files;
        std::vector<std::string> names;
        std::string manifest = FileUtils::getInstance()->getStringFromFile("manifest.txt");
        size_t pos           = 0;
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
            bool isOgg = line.size() > 4 && line.compare(line.size() - 4, 4, ".ogg") == 0;
            if (!isOgg)
                files[line] = FileUtils::getInstance()->getStringFromFile(line);
        }
        pb::Platform::get().setResources(std::move(files), std::move(names));
        // folder of the bundled files on disk, so the level editor can save maps there (Windows: the build's
        // Content folder links to the project's Content folder). Inside an Android APK it stays empty.
        std::string manifestPath = FileUtils::getInstance()->fullPathForFilename("manifest.txt");
        size_t slash             = manifestPath.find_last_of("/\\");
        if (slash != std::string::npos && !manifestPath.empty() && manifestPath[0] != '@' &&
            manifestPath.compare(0, 7, "assets/") != 0)
            pb::Platform::get().setResourceDiskRoot(manifestPath.substr(0, slash + 1));
        std::string root     = ".";
        std::string writable = FileUtils::getInstance()->getWritablePath() + "LostLabyrinthPortals";
        GameHost::start(root.c_str(), writable.c_str());
    }
    for (auto& s : plat.takeSounds())
    {
        std::string path = FileUtils::getInstance()->fullPathForFilename(s.first);
        if (!path.empty())
            AudioEngine::play2d(path, false, s.second);
    }
    if (auto music = plat.takeMusic())
    {
        if (_musicId != AudioEngine::INVALID_AUDIO_ID && _musicId != -1)
            AudioEngine::stop(_musicId);
        _musicId = -1;
        if (!music->empty())
        {
            std::string path = FileUtils::getInstance()->fullPathForFilename(*music);
            if (!path.empty())
                _musicId = AudioEngine::play2d(path, true, 0.4f);
        }
    }
    updateBakeScale();
    if (plat.drawMode() != _drawMode)
        applyDrawMode(plat.drawMode());
    _baked.beginFrame();
    if (auto clear = plat.takeFrame(_frame))
        present(_frame, *clear);
    animateWebs();       // breeze + dew, also while the game thread waits for input
    animateCreatures();  // runs every frame, also while the game thread waits for input
    refreshShapes();     // body outline: baked sprite as soon as it is ready
    if (_listMenu)
        _listMenu->sync();
    syncTextInput();
    plat.signalFrameDone();
    if (plat.quitting())
    {
        GameHost::stop();
        _director->end();
    }
}

void MainScene::syncTextInput()
{
    auto& plat = pb::Platform::get();
    if (plat.takeTextInput(_textIn))
    {
        if (_edit)
        {
            _edit->removeFromParent();
            _edit = nullptr;
        }
        if (_textIn.open)
        {
            auto* bg = ui::Scale9Sprite::create("white.png");
            _edit    = ui::EditBox::create(Size(_textIn.w, _textIn.h), bg);
            if (_edit)
            {
                _edit->setAnchorPoint(Vec2(0.f, 0.f));
                _edit->setPosition(Vec2(_textIn.x, kH - _textIn.y - _textIn.h));
                _edit->setFontSize((int)(_textIn.h * 0.55f));
                _edit->setFontColor(Color32(0, 0, 0, 255));
                _edit->setInputMode(ui::EditBox::InputMode::SINGLE_LINE);
                _edit->setReturnType(ui::EditBox::KeyboardReturnType::DONE);
                _edit->setMaxLength(200);
                _edit->setText(_textIn.text);
                _edit->setDelegate(&g_textInputDelegate);
                addChild(_edit, 20);
                _editOpenKeyboard = true;
            }
        }
        return;
    }
    if (!_edit)
        return;
    if (_editOpenKeyboard)
    {
        _editOpenKeyboard = false;
        _edit->openKeyboard();
    }
    plat.onTextInputChanged(std::string(_edit->getText()));
}
