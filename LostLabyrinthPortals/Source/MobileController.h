/****************************************************************************
 MobileController - a reusable, drop-in on-screen control overlay for touch
 platforms, built for Axmol 3.0.

 Self-contained: copy MobileController.h/.cpp into any Axmol project's
 Source/ folder (no other project files required) to reuse it.

 Features:
   - Floating joystick (anchors wherever the finger first touches the zone),
     fixed joystick (always centered at one spot), or classic D-pad (four
     discrete arrow buttons) - selected per stick via StickMode.
   - Any number of named sticks (e.g. a second stick for twin-stick aiming).
   - Any number of configurable round action buttons (id, position, size,
     colors, optional custom icon-drawing callback).
   - Direction queries (Up/Down/Left/Right booleans, arcade-style) AND a
     normalized analog vector per stick (-1..1 on each axis, for games that
     want proportional speed) - both work the same way regardless of which
     StickMode is active.
   - Auto-hides on desktop platforms (win32/mac/linux) and shows on
     Android/iOS/WebAssembly by default; overridable at runtime.
   - Rendered entirely with ax::DrawNode primitives - no textures needed.
   - Touch hit-testing is done in this node's own local space (via
     convertToNodeSpace), so it works correctly wherever/however you
     position, scale or nest this node - just give it a content size that
     covers the area it should occupy.

 Typical usage:
     auto pad = MobileController::create();
     pad->setContentSize(Vec2(960, 720));   // match your design resolution
     pad->addStick({});                      // sensible default: floating, bottom-left
     pad->addButton({.id = ButtonId::Fire, .center = Vec2(820, 160), .radius = 58,
                     .idleColor = Color(1,0.25f,0.25f,0.35f)});
     pad->addButton({.id = ButtonId::Bomb, .center = Vec2(715, 235), .radius = 44,
                     .idleColor = Color(1,0.7f,0,0.35f)});
     addChild(pad, 1000);
     ...
     if (pad->isDirectionActive("move", MobileController::Direction::Up)) ...
     if (pad->isButtonPressed(ButtonId::Fire)) ...
 ****************************************************************************/

#pragma once

#include "axmol/axmol.h"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

class MobileController : public ax::Node
{
public:
    enum class Direction
    {
        Up,
        Down,
        Left,
        Right
    };

    enum class StickMode
    {
        Floating,  // anchors at wherever the finger first touches down inside `zone`
        Fixed,     // always anchored at `center`; finger can touch down anywhere in `zone`
        DPad       // four discrete arrow buttons laid out around `center`
    };

    struct StickConfig
    {
        std::string name = "move";       // identifier used to query this stick back
        StickMode mode    = StickMode::Floating;
        ax::Rect zone;                   // local-space touch activation area;
                                          // {0,0,0,0} = default to the left half of this node's content size
        ax::Vec2 center;                 // hint position (Floating) / fixed anchor (Fixed) / pad center (DPad);
                                          // {0,0} = default to a bottom-left position scaled to content size
        float radius     = 70.f;         // base/hint ring radius (Floating/Fixed), or per-arrow button size (DPad)
        float knobRadius = 26.f;         // Floating/Fixed knob size
        float deadzone   = 14.f;         // local-space units before a direction registers
        ax::Color ringColor = ax::Color(1.f, 1.f, 1.f, 0.20f);
        ax::Color knobColor = ax::Color(1.f, 1.f, 1.f, 0.55f);
    };

    struct ButtonConfig
    {
        int id = 0;               // app-defined id, returned via isButtonPressed()/onButton
        ax::Vec2 center;
        float radius        = 50.f;
        ax::Color idleColor    = ax::Color(1.f, 1.f, 1.f, 0.35f);
        ax::Color pressedColor = ax::Color(1.f, 1.f, 1.f, 0.65f);
        // optional: draw a custom icon/glyph on top of the button circle
        std::function<void(ax::DrawNode*, const ax::Vec2& center, float radius, bool pressed)> customDraw;
    };

    static MobileController* create();
    bool init() override;

    // ---- configuration ----------------------------------------------------
    void addStick(const StickConfig& cfg);
    void addButton(const ButtonConfig& cfg);
    void clear();  // removes all sticks/buttons and releases any active touches

    void setContentSize(const ax::Vec2& size) override;  // re-lays out default positions when changed

    // ---- visibility ---------------------------------------------------------
    // By default, visible/active only on Android, iOS and WebAssembly builds.
    // Call setForceVisible() to override (e.g. to test touch controls on desktop),
    // or useAutoVisibility() to go back to the platform default.
    void setForceVisible(bool visible);
    void useAutoVisibility();
    bool isActive() const;  // currently shown and accepting input

    // ---- queries ------------------------------------------------------------
    bool isDirectionActive(const std::string& stickName, Direction dir) const;
    ax::Vec2 getStickVector(const std::string& stickName) const;  // normalized, length in [0,1]; (0,0) if idle
    bool isButtonPressed(int buttonId) const;

    // ---- optional event hooks (polling via the queries above is also fine) --
    std::function<void(int buttonId, bool pressed)> onButton;
    std::function<void(const std::string& stickName, const ax::Vec2& vector)> onStickChanged;

protected:
    void onEnter() override;
    void onExit() override;
    void update(float delta) override;

private:
    struct StickState
    {
        StickConfig cfg;
        bool on              = false;
        intptr_t pointerId   = -1;
        ax::Vec2 anchor;
        ax::Vec2 current;
        bool dirActive[4]    = {false, false, false, false};  // indexed by Direction
    };
    struct ButtonState
    {
        ButtonConfig cfg;
        bool pressed = false;
    };

    bool onPointerDown(ax::PointerEvent* ev);
    void onPointerMove(ax::PointerEvent* ev);
    void onPointerUp(ax::PointerEvent* ev);
    void onPointerCancel(ax::PointerEvent* ev);
    void releasePointer(intptr_t pointerId);

    void redraw();

    // zone/center default to a position scaled from getContentSize() when left
    // at their zero-valued sentinel, so the same config works at any resolution.
    ax::Rect resolvedZone(const StickState& s) const;
    ax::Vec2 resolvedCenter(const StickState& s) const;

    int findButtonAt(const ax::Vec2& local) const;                 // index into _buttons, or -1
    int findStickZoneAt(const ax::Vec2& local) const;              // index into _sticks, or -1
    int hitTestDPadArrow(const StickState& s, const ax::Vec2& local) const;  // Direction index, or -1

    std::vector<StickState> _sticks;
    std::vector<ButtonState> _buttons;
    std::unordered_map<intptr_t, int> _buttonTouches;  // pointerId -> button index
    std::unordered_map<intptr_t, int> _dpadTouches;    // pointerId -> stick index (DPad mode taps)

    ax::DrawNode* _draw                  = nullptr;
    ax::PointerEventListener* _listener = nullptr;

    enum class Force
    {
        Auto,
        ForceOn,
        ForceOff
    };
    Force _force = Force::Auto;
};
