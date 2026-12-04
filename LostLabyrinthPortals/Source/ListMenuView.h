// Scrollable menu list (ax::ui::ListView) that the game thread describes through pb::Platform::listMenu*().
// Touch drag / inertia, mouse wheel and hover are handled by the ListView on the Axmol thread; hover and clicks
// are reported back to the game thread, which keeps the keyboard handling.
#pragma once

#include <functional>
#include <vector>

#include "axmol/axmol.h"
#include "axmol/ui/axmol-ui.h"
#include "pb/Platform.h"

class ListMenuView : public ax::Node
{
public:
    using TextureProvider = std::function<ax::Texture2D*(int sheet)>;

    // designHeight: height of the 640x480 design resolution (game y runs top-down, Axmol y bottom-up)
    static ListMenuView* create(float designHeight, TextureProvider textures);

    // call once per frame on the Axmol thread
    void sync();

private:
    bool initView(float designHeight, TextureProvider textures);
    void rebuild(bool keepScroll);
    void applySelection();
    void scrollIntoView(int index);
    void show(bool visible);

    ax::ui::ListView* _list = nullptr;
    ax::DrawNode* _track    = nullptr;  // background of the scroll bar
    std::vector<ax::ui::Layout*> _rows;
    TextureProvider _textures;
    float _designH = 480.f;
    pb::ListMenuState _state;
};
