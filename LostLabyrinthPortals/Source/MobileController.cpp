/****************************************************************************
 MobileController implementation. See MobileController.h for the public API
 and usage example.
 ****************************************************************************/

#include "MobileController.h"

#include <algorithm>
#include <cmath>

using namespace ax;

namespace
{
// Touch controls default to visible only where there's normally no physical
// keyboard: Android, iOS and WebAssembly (browsers there are touch-first too).
// Desktop builds (win32/mac/linux) default to hidden; see setForceVisible().
#if (AX_TARGET_PLATFORM == AX_PLATFORM_ANDROID) || (AX_TARGET_PLATFORM == AX_PLATFORM_IOS) || \
    (AX_TARGET_PLATFORM == AX_PLATFORM_WASM)
constexpr bool kAutoVisibleDefault = true;
#else
constexpr bool kAutoVisibleDefault = false;
#endif

constexpr int kDirCount = 4;  // Up, Down, Left, Right
}  // namespace

MobileController* MobileController::create()
{
    auto ret = new MobileController();
    if (ret->init())
    {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool MobileController::init()
{
    if (!Node::init())
        return false;

    _draw = DrawNode::create();
    addChild(_draw);

    _listener                 = PointerEventListener::create();
    _listener->onPointerDown   = AX_CALLBACK_1(MobileController::onPointerDown, this);
    _listener->onPointerMove   = AX_CALLBACK_1(MobileController::onPointerMove, this);
    _listener->onPointerUp     = AX_CALLBACK_1(MobileController::onPointerUp, this);
    _listener->onPointerCancel = AX_CALLBACK_1(MobileController::onPointerCancel, this);

    scheduleUpdate();
    return true;
}

void MobileController::onEnter()
{
    Node::onEnter();
    _eventDispatcher->addEventListenerWithSceneGraphPriority(_listener, this);
}

void MobileController::onExit()
{
    _eventDispatcher->removeEventListener(_listener);
    Node::onExit();
}

// ---------------------------------------------------------------------------
// configuration
// ---------------------------------------------------------------------------

void MobileController::addStick(const StickConfig& cfg)
{
    StickState s;
    s.cfg = cfg;
    _sticks.push_back(s);
}

void MobileController::addButton(const ButtonConfig& cfg)
{
    ButtonState b;
    b.cfg = cfg;
    _buttons.push_back(b);
}

void MobileController::clear()
{
    _sticks.clear();
    _buttons.clear();
    _buttonTouches.clear();
    _dpadTouches.clear();
}

void MobileController::setContentSize(const Vec2& size)
{
    Node::setContentSize(size);
    // Resolved zones/centers are computed on demand from getContentSize(), so
    // nothing else to precompute here - this override just documents intent
    // and exists for API discoverability (see resolvedZone/resolvedCenter).
}

// ---------------------------------------------------------------------------
// visibility
// ---------------------------------------------------------------------------

void MobileController::setForceVisible(bool visible)
{
    _force = visible ? Force::ForceOn : Force::ForceOff;
}

void MobileController::useAutoVisibility()
{
    _force = Force::Auto;
}

bool MobileController::isActive() const
{
    if (!isVisible())
        return false;
    switch (_force)
    {
    case Force::ForceOn:  return true;
    case Force::ForceOff: return false;
    default:              return kAutoVisibleDefault;
    }
}

// ---------------------------------------------------------------------------
// layout helpers (resolve zero-valued sentinels against the current content size)
// ---------------------------------------------------------------------------

Rect MobileController::resolvedZone(const StickState& s) const
{
    if (s.cfg.zone.size.x > 0.f && s.cfg.zone.size.y > 0.f)
        return s.cfg.zone;
    Vec2 cs = getContentSize();
    return Rect(0.f, 0.f, cs.x * 0.5f, cs.y);
}

Vec2 MobileController::resolvedCenter(const StickState& s) const
{
    if (s.cfg.center.x != 0.f || s.cfg.center.y != 0.f)
        return s.cfg.center;
    Vec2 cs = getContentSize();
    return Vec2(cs.x * 0.14f, cs.y * 0.21f);
}

// ---------------------------------------------------------------------------
// hit testing
// ---------------------------------------------------------------------------

int MobileController::findButtonAt(const Vec2& local) const
{
    for (size_t i = 0; i < _buttons.size(); ++i)
    {
        const auto& b = _buttons[i].cfg;
        if (local.distance(b.center) <= b.radius)
            return static_cast<int>(i);
    }
    return -1;
}

int MobileController::findStickZoneAt(const Vec2& local) const
{
    for (size_t i = 0; i < _sticks.size(); ++i)
    {
        if (resolvedZone(_sticks[i]).containsPoint(local))
            return static_cast<int>(i);
    }
    return -1;
}

int MobileController::hitTestDPadArrow(const StickState& s, const Vec2& local) const
{
    Vec2 c      = resolvedCenter(s);
    float btn   = s.cfg.radius;
    float gap   = std::max(4.f, btn * 0.1f);

    if (local.x >= c.x - btn * 0.5f && local.x <= c.x + btn * 0.5f && local.y >= c.y + gap &&
        local.y <= c.y + gap + btn)
        return static_cast<int>(Direction::Up);
    if (local.x >= c.x - btn * 0.5f && local.x <= c.x + btn * 0.5f && local.y >= c.y - gap - btn &&
        local.y <= c.y - gap)
        return static_cast<int>(Direction::Down);
    if (local.x >= c.x - gap - btn && local.x <= c.x - gap && local.y >= c.y - btn * 0.5f &&
        local.y <= c.y + btn * 0.5f)
        return static_cast<int>(Direction::Left);
    if (local.x >= c.x + gap && local.x <= c.x + gap + btn && local.y >= c.y - btn * 0.5f &&
        local.y <= c.y + btn * 0.5f)
        return static_cast<int>(Direction::Right);
    return -1;
}

void MobileController::releasePointer(intptr_t pointerId)
{
    _buttonTouches.erase(pointerId);

    auto dit = _dpadTouches.find(pointerId);
    if (dit != _dpadTouches.end())
    {
        // A single touch only ever sets one DPad arrow at a time; clearing it
        // here is safe even with multiple fingers on the same stick, since
        // updateTick() rebuilds dirActive from _dpadTouches every frame anyway.
        _dpadTouches.erase(dit);
    }

    for (auto& s : _sticks)
    {
        if (s.on && s.pointerId == pointerId)
        {
            s.on        = false;
            s.pointerId = -1;
        }
    }
}

// ---------------------------------------------------------------------------
// input
// ---------------------------------------------------------------------------

bool MobileController::onPointerDown(PointerEvent* ev)
{
    if (!isActive())
        return false;

    Vec2 local = convertToNodeSpace(ev->getWorldPoint());
    intptr_t id = ev->getPointerId();

    int bi = findButtonAt(local);
    if (bi >= 0)
    {
        _buttonTouches[id] = bi;
        ev->stopPropagation();  // LLP: don't let the tap also reach the game as a mouse click
        return true;
    }

    int si = findStickZoneAt(local);
    if (si < 0)
        return false;

    StickState& s = _sticks[si];
    if (s.cfg.mode == StickMode::DPad)
    {
        int dir = hitTestDPadArrow(s, local);
        if (dir >= 0)
        {
            _dpadTouches[id] = si * kDirCount + dir;
            ev->stopPropagation();  // LLP: don't let the tap also reach the game as a mouse click
        }
        return dir >= 0;
    }

    if (s.on)
        return false;  // this stick already has an owning touch

    s.on        = true;
    s.pointerId = id;
    s.anchor    = (s.cfg.mode == StickMode::Fixed) ? resolvedCenter(s) : local;
    s.current   = local;
    ev->stopPropagation();  // LLP: don't let the tap also reach the game as a mouse click
    return true;
}

void MobileController::onPointerMove(PointerEvent* ev)
{
    if (!isActive())
        return;

    intptr_t id = ev->getPointerId();
    Vec2 local  = convertToNodeSpace(ev->getWorldPoint());

    for (auto& s : _sticks)
    {
        if (s.on && s.pointerId == id)
        {
            s.current = local;
            return;
        }
    }

    auto dit = _dpadTouches.find(id);
    if (dit != _dpadTouches.end())
    {
        int si  = dit->second / kDirCount;
        int dir = hitTestDPadArrow(_sticks[si], local);
        if (dir >= 0)
            dit->second = si * kDirCount + dir;
        else
            _dpadTouches.erase(dit);
        return;
    }

    auto bit = _buttonTouches.find(id);
    if (bit != _buttonTouches.end())
    {
        int bi = findButtonAt(local);
        if (bi >= 0)
            bit->second = bi;
        else
            _buttonTouches.erase(bit);
    }
}

void MobileController::onPointerUp(PointerEvent* ev)
{
    releasePointer(ev->getPointerId());
}

void MobileController::onPointerCancel(PointerEvent* ev)
{
    releasePointer(ev->getPointerId());
}

// ---------------------------------------------------------------------------
// per-frame update: recompute direction/button state and redraw
// ---------------------------------------------------------------------------

void MobileController::update(float /*delta*/)
{
    if (!isActive())
    {
        _draw->clear();
        return;
    }

    for (auto& s : _sticks)
    {
        bool before[kDirCount];
        std::copy(std::begin(s.dirActive), std::end(s.dirActive), before);

        if (s.cfg.mode == StickMode::DPad)
        {
            std::fill(std::begin(s.dirActive), std::end(s.dirActive), false);
        }
        else if (s.on)
        {
            Vec2 d = s.current - s.anchor;
            s.dirActive[static_cast<int>(Direction::Up)]    = d.y > s.cfg.deadzone;
            s.dirActive[static_cast<int>(Direction::Down)]  = d.y < -s.cfg.deadzone;
            s.dirActive[static_cast<int>(Direction::Left)]  = d.x < -s.cfg.deadzone;
            s.dirActive[static_cast<int>(Direction::Right)] = d.x > s.cfg.deadzone;
        }
        else
        {
            std::fill(std::begin(s.dirActive), std::end(s.dirActive), false);
        }
    }
    // DPad direction flags come from whichever touches currently map onto each stick/arrow
    for (const auto& kv : _dpadTouches)
    {
        int si  = kv.second / kDirCount;
        int dir = kv.second % kDirCount;
        _sticks[si].dirActive[dir] = true;
    }

    if (onStickChanged)
    {
        for (const auto& s : _sticks)
            onStickChanged(s.cfg.name, getStickVector(s.cfg.name));
    }

    if (onButton)
    {
        for (size_t i = 0; i < _buttons.size(); ++i)
        {
            bool now = isButtonPressed(_buttons[i].cfg.id);
            if (now != _buttons[i].pressed)
            {
                _buttons[i].pressed = now;
                onButton(_buttons[i].cfg.id, now);
            }
        }
    }

    redraw();
}

void MobileController::redraw()
{
    _draw->clear();

    for (const auto& s : _sticks)
    {
        Vec2 center = resolvedCenter(s);
        if (s.cfg.mode == StickMode::DPad)
        {
            float btn = s.cfg.radius;
            float gap = std::max(4.f, btn * 0.1f);
            auto arrowRect = [&](Direction dir, float x0, float y0, float x1, float y1) {
                bool on = s.dirActive[static_cast<int>(dir)];
                _draw->drawSolidRect(Vec2(x0, y0), Vec2(x1, y1), on ? s.cfg.knobColor : s.cfg.ringColor);
            };
            arrowRect(Direction::Up, center.x - btn * 0.5f, center.y + gap, center.x + btn * 0.5f,
                      center.y + gap + btn);
            arrowRect(Direction::Down, center.x - btn * 0.5f, center.y - gap - btn, center.x + btn * 0.5f,
                      center.y - gap);
            arrowRect(Direction::Left, center.x - gap - btn, center.y - btn * 0.5f, center.x - gap,
                      center.y + btn * 0.5f);
            arrowRect(Direction::Right, center.x + gap, center.y - btn * 0.5f, center.x + gap + btn,
                      center.y + btn * 0.5f);
        }
        else if (s.on)
        {
            Vec2 d       = s.current - s.anchor;
            float len    = d.length();
            Vec2 clamped = (len > s.cfg.radius && len > 0.0001f) ? d * (s.cfg.radius / len) : d;
            _draw->drawCircle(s.anchor, s.cfg.radius, s.cfg.ringColor, 2.0f);
            _draw->drawSolidCircle(s.anchor + clamped, s.cfg.knobRadius, s.cfg.knobColor);
        }
        else
        {
            _draw->drawCircle(center, s.cfg.radius, s.cfg.ringColor, 2.0f);
            _draw->drawSolidCircle(center, s.cfg.knobRadius, s.cfg.ringColor);
        }
    }

    for (const auto& b : _buttons)
    {
        bool pressed = isButtonPressed(b.cfg.id);
        Color c      = pressed ? b.cfg.pressedColor : b.cfg.idleColor;
        _draw->drawSolidCircle(b.cfg.center, b.cfg.radius, c);
        if (b.cfg.customDraw)
            b.cfg.customDraw(_draw, b.cfg.center, b.cfg.radius, pressed);
    }
}

// ---------------------------------------------------------------------------
// queries
// ---------------------------------------------------------------------------

bool MobileController::isDirectionActive(const std::string& stickName, Direction dir) const
{
    if (!isActive())
        return false;
    for (const auto& s : _sticks)
        if (s.cfg.name == stickName)
            return s.dirActive[static_cast<int>(dir)];
    return false;
}

Vec2 MobileController::getStickVector(const std::string& stickName) const
{
    if (!isActive())
        return Vec2::zero;

    for (const auto& s : _sticks)
    {
        if (s.cfg.name != stickName)
            continue;

        if (s.cfg.mode == StickMode::DPad)
        {
            Vec2 v;
            if (s.dirActive[static_cast<int>(Direction::Up)]) v.y += 1.f;
            if (s.dirActive[static_cast<int>(Direction::Down)]) v.y -= 1.f;
            if (s.dirActive[static_cast<int>(Direction::Left)]) v.x -= 1.f;
            if (s.dirActive[static_cast<int>(Direction::Right)]) v.x += 1.f;
            float len = v.length();
            return len > 0.0001f ? v * (1.0f / len) : Vec2::zero;
        }

        if (!s.on)
            return Vec2::zero;
        Vec2 d    = s.current - s.anchor;
        float len = d.length();
        if (len < s.cfg.deadzone || s.cfg.radius <= 0.f)
            return Vec2::zero;
        float clampedLen = std::min(len, s.cfg.radius);
        return (d * (1.0f / len)) * (clampedLen / s.cfg.radius);
    }
    return Vec2::zero;
}

bool MobileController::isButtonPressed(int buttonId) const
{
    if (!isActive())
        return false;
    for (const auto& kv : _buttonTouches)
        if (_buttons[kv.second].cfg.id == buttonId)
            return true;
    return false;
}
