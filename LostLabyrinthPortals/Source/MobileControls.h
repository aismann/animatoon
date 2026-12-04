// On-screen touch controls for mobile builds. Mirrors the keyboard input the desktop build
// uses by driving the same pb::Platform::onKey() calls, so the game thread sees no difference
// between a key press and a tap on one of these buttons.
#pragma once

#include "axmol/axmol.h"

#if (AX_TARGET_PLATFORM == AX_PLATFORM_ANDROID) || (AX_TARGET_PLATFORM == AX_PLATFORM_IOS)
#define LLP_HAS_TOUCH_CONTROLS 1
#else
#define LLP_HAS_TOUCH_CONTROLS 0
#endif

#if LLP_HAS_TOUCH_CONTROLS

#include <unordered_map>
#include <vector>

// A small HUD overlay: a 4-way d-pad (movement / menu-cursor) plus the fixed action keys the
// game uses (C U P I E, Escape, Enter, Space, A). Added on top of MainScene's content on
// Android/iOS only; MainScene forwards pointer events to it before treating them as mouse input.
class MobileControls : public ax::Node
{
public:
    static MobileControls* create();
    bool init() override;

    // Each returns true if the touch landed on (or was already held on) a button, in which
    // case the caller should not also forward it to the game's mouse handling.
    bool onPointerDown(ax::PointerEvent* ev);
    bool onPointerMove(ax::PointerEvent* ev);
    bool onPointerUp(ax::PointerEvent* ev);

private:
    struct Button
    {
        int key = 0;
        ax::Vec2 center;
        float radius = 0;
        bool pressed = false;
    };

    void addButton(int key, const char* label, ax::Vec2 center, float radius);
    int hitTest(const ax::Vec2& p) const;
    void setPressed(int index, bool down);
    void redraw();

    std::vector<Button> _buttons;
    std::unordered_map<intptr_t, int> _activePointers;  // pointerId -> button index
    ax::DrawNode* _draw = nullptr;
};

#endif  // LLP_HAS_TOUCH_CONTROLS
