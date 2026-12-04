#include "MobileControls.h"

#if LLP_HAS_TOUCH_CONTROLS

#include "pb/Platform.h"

using namespace ax;

namespace
{
const Color kFill(1.f, 1.f, 1.f, 0.22f);
const Color kFillPressed(1.f, 1.f, 1.f, 0.55f);
const Color kOutline(1.f, 1.f, 1.f, 0.55f);

int keyForLetter(char c)
{
    return pb::K_A + (c - 'A');
}
}  // namespace

MobileControls* MobileControls::create()
{
    MobileControls* ret = new MobileControls();
    if (ret->init())
        ret->autorelease();
    else
        AX_SAFE_DELETE(ret);
    return ret;
}

bool MobileControls::init()
{
    if (!Node::init())
        return false;

    _draw = DrawNode::create();
    addChild(_draw);

    // movement / menu-cursor d-pad, bottom-left
    addButton(pb::K_UP, "\xE2\x96\xB2", Vec2(80, 152), 32);     // U+25B2 BLACK UP-POINTING TRIANGLE
    addButton(pb::K_DOWN, "\xE2\x96\xBC", Vec2(80, 68), 32);    // U+25BC BLACK DOWN-POINTING TRIANGLE
    addButton(pb::K_LEFT, "\xE2\x97\x80", Vec2(38, 110), 32);   // U+25C0 BLACK LEFT-POINTING TRIANGLE
    addButton(pb::K_RIGHT, "\xE2\x96\xB6", Vec2(122, 110), 32);  // U+25B6 BLACK RIGHT-POINTING TRIANGLE

    // primary game actions, bottom-right: Character / Use power / Pickup / Inventory / End turn
    addButton(keyForLetter('C'), "C", Vec2(380, 70), 30);
    addButton(keyForLetter('U'), "U", Vec2(434, 70), 30);
    addButton(keyForLetter('P'), "P", Vec2(488, 70), 30);
    addButton(keyForLetter('I'), "I", Vec2(542, 70), 30);
    addButton(keyForLetter('E'), "E", Vec2(596, 70), 30);

    // Escape / confirm: used often enough (pause, dialogs) to earn the top corners, clear of the
    // centred title/HUD text.
    addButton(pb::K_ESCAPE, "Esc", Vec2(34, 454), 24);
    addButton(pb::K_RETURN, "OK", Vec2(606, 454), 26);

    // Space / A: only needed inside the item-pickup grid; tucked into the gap between the d-pad
    // and the action cluster so they don't sit over any screen's title or HUD text.
 //   addButton(pb::K_SPACE, "Spc", Vec2(224, 70), 26);
 //   addButton(keyForLetter('A'), "A", Vec2(286, 70), 24);

    redraw();
    return true;
}

void MobileControls::addButton(int key, const char* label, Vec2 center, float radius)
{
    Button b;
    b.key    = key;
    b.center = center;
    b.radius = radius;
    _buttons.push_back(b);

    auto* l = Label::createWithTTF(label, "fonts/DejaVuSans.ttf", 15.f);
    l->setAnchorPoint(Vec2(0.5f, 0.5f));
    l->setPosition(center);
    l->setTextColor(Color32(255, 255, 255, 220));
    addChild(l);
}

void MobileControls::redraw()
{
    _draw->clear();
    for (auto& b : _buttons)
    {
        _draw->drawSolidCircle(b.center, b.radius, b.pressed ? kFillPressed : kFill);
        _draw->drawCircle(b.center, b.radius, kOutline, 1.5f);
    }
}

int MobileControls::hitTest(const Vec2& p) const
{
    for (size_t i = 0; i < _buttons.size(); ++i)
    {
        float dx = p.x - _buttons[i].center.x, dy = p.y - _buttons[i].center.y;
        if (dx * dx + dy * dy <= _buttons[i].radius * _buttons[i].radius)
            return (int)i;
    }
    return -1;
}

void MobileControls::setPressed(int index, bool down)
{
    if (index < 0)
        return;
    auto& b = _buttons[(size_t)index];
    if (b.pressed == down)
        return;
    b.pressed = down;
    pb::Platform::get().onKey(b.key, down);
    redraw();
}

bool MobileControls::onPointerDown(PointerEvent* ev)
{
    int idx = hitTest(ev->getPoint());
    if (idx < 0)
        return false;
    _activePointers[ev->getPointerId()] = idx;
    setPressed(idx, true);
    return true;
}

bool MobileControls::onPointerMove(PointerEvent* ev)
{
    auto it   = _activePointers.find(ev->getPointerId());
    int  hit  = hitTest(ev->getPoint());
    if (it == _activePointers.end())
    {
        // the touch didn't start on a control; let it slide onto one (virtual-pad drag feel)
        if (hit < 0)
            return false;
        _activePointers[ev->getPointerId()] = hit;
        setPressed(hit, true);
        return true;
    }
    if (hit != it->second)
    {
        setPressed(it->second, false);
        if (hit >= 0)
        {
            it->second = hit;
            setPressed(hit, true);
        }
        else
        {
            _activePointers.erase(it);
        }
    }
    return true;
}

bool MobileControls::onPointerUp(PointerEvent* ev)
{
    auto it = _activePointers.find(ev->getPointerId());
    if (it == _activePointers.end())
        return false;
    setPressed(it->second, false);
    _activePointers.erase(it);
    return true;
}

#endif  // LLP_HAS_TOUCH_CONTROLS
