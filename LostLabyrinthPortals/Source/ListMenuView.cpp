#include "ListMenuView.h"
#include "SpriteEx.h"

#include <algorithm>

using namespace ax;

namespace
{
// same TTF setup as kFonts in MainScene.cpp (font id -> file / size)
struct ListFont
{
    const char* file;
    float size;
};
const ListFont kListFonts[pb::FONT_COUNT] = {
    {"fonts/DejaVuSans.ttf", 12.f},       // FONT_DEFAULT
    {"fonts/DejaVuSans.ttf", 10.f},       // FONT_SMALL
    {"fonts/DejaVuSans.ttf", 14.f},       // FONT_HARRINGTON
    {"fonts/DejaVuSans.ttf", 12.f},       // FONT_ARIAL_NORMAL
    {"fonts/DejaVuSans.ttf", 12.f},       // FONT_VERDANA
    {"fonts/DejaVuSans-Bold.ttf", 12.f},  // FONT_VERDANA_BOLD
};

constexpr float kTrackW = 14.f;  // scroll bar column on the right (as in the old hand-drawn bar)

Color32 toColor32(uint32_t c)  // PureBasic 0x00BBGGRR
{
    return Color32((uint8_t)(c & 255), (uint8_t)((c >> 8) & 255), (uint8_t)((c >> 16) & 255), 255);
}

void addLabel(Node* row, const std::string& text, int font, uint32_t color, const Vec2& topLeft)
{
    if (text.empty())
        return;
    font    = std::clamp(font, 0, (int)pb::FONT_COUNT - 1);
    auto* l = Label::createWithTTF(text, kListFonts[font].file, kListFonts[font].size);
    if (!l)
        return;
    l->setAnchorPoint(Vec2(0.f, 1.f));
    l->setPosition(topLeft);
    l->setTextColor(toColor32(color));
    row->addChild(l);
}
}  // namespace

ListMenuView* ListMenuView::create(float designHeight, TextureProvider textures)
{
    auto* v = new ListMenuView();
    if (v->initView(designHeight, std::move(textures)))
    {
        v->autorelease();
        return v;
    }
    delete v;
    return nullptr;
}

bool ListMenuView::initView(float designHeight, TextureProvider textures)
{
    if (!Node::init())
        return false;
    _designH  = designHeight;
    _textures = std::move(textures);

    _track = DrawNode::create();
    addChild(_track, 0);

    _list = ui::ListView::create();
    _list->setDirection(ui::ScrollView::Direction::VERTICAL);
    _list->setGravity(ui::ListView::Gravity::LEFT);
    _list->setItemsMargin(0.f);
    _list->setClippingEnabled(true);
    _list->setBounceEnabled(true);
    _list->setInertiaScrollEnabled(true);
    _list->setScrollBarEnabled(true);
    _list->setScrollBarAutoHideEnabled(false);
    _list->setScrollBarWidth(10.f);
    _list->setScrollBarColor(Color32(255, 150, 0, 255));
    _list->setScrollBarOpacity(255);
    _list->setScrollBarPositionFromCornerForVertical(Vec2(kTrackW * 0.5f, 6.f));
    addChild(_list, 1);

    show(false);
    return true;
}

void ListMenuView::show(bool visible)
{
    _list->setVisible(visible);
    _list->setEnabled(visible);
    _list->setTouchEnabled(visible);
    _track->setVisible(visible);
}

void ListMenuView::sync()
{
    const bool wasOpen         = _state.open;
    const uint64_t oldContent  = _state.contentVersion;
    const uint64_t oldScrollTo = _state.scrollVersion;
    if (!pb::Platform::get().takeListMenu(_state))
        return;

    if (!_state.open)
    {
        if (wasOpen)
        {
            show(false);
            _list->removeAllItems();
            _rows.clear();
        }
        return;
    }
    if (!wasOpen || _state.contentVersion != oldContent)
        rebuild(wasOpen);
    show(true);
    applySelection();
    if (!wasOpen || _state.scrollVersion != oldScrollTo)
        scrollIntoView(!wasOpen ? _state.selected : _state.scrollIndex);
}

void ListMenuView::rebuild(bool keepScroll)
{
    const auto& s = _state.spec;
    keepScroll    = keepScroll && _rows.size() == s.entries.size();
    const Vec2 oldPos = _list->getInnerContainerPosition();

    _list->removeAllItems();
    _rows.clear();
    _list->setContentSize(Vec2(s.w, s.h));
    _list->setAnchorPoint(Vec2::zero);
    _list->setPosition(Vec2(s.x, _designH - s.y - s.h));

    const float rowW = std::max(1.f, s.w - kTrackW);
    for (size_t i = 0; i < s.entries.size(); ++i)
    {
        const auto& e = s.entries[i];
        auto* row     = ui::Layout::create();
        row->setContentSize(Vec2(rowW, s.rowHeight));
        row->setTouchEnabled(true);  // needed for click + hover
        if (e.sheet >= 0 && _textures)
        {
            if (auto* tex = _textures(e.sheet))
            {
                Sprite* icon =
                    SpriteEx::createWithTexture(tex, Rect((float)e.sx, (float)e.sy, (float)e.sw, (float)e.sh));
                if (icon)
                {
                    icon->setAnchorPoint(Vec2::zero);
                    icon->setPosition(Vec2(0.f, std::max(0.f, (s.rowHeight - e.sh) * 0.5f)));
                    row->addChild(icon);
                }
            }
        }
        // separator between entries: dark line at the bottom, light line at the top (bevel look, brown/orange
        // like the frame); drawn above the selection background
        if (auto* sep = DrawNode::create())
        {
            if (i + 1 < s.entries.size())
                sep->drawSolidRect(Vec2(0, 0), Vec2(rowW, 1), Color(125 / 255.f, 75 / 255.f, 0.f, 1.f));
            if (i > 0)
                sep->drawSolidRect(Vec2(0, s.rowHeight - 1), Vec2(rowW, s.rowHeight),
                                   Color(1.f, 150 / 255.f, 0.f, 0.45f));
            row->addChild(sep, 1);
        }
        addLabel(row, e.title, e.titleFont, e.titleColor, Vec2(s.textX, s.rowHeight));
        addLabel(row, e.subtitle, e.subtitleFont, e.subtitleColor, Vec2(s.textX, s.rowHeight - 16.f));

        const int index = (int)i;
        // mouse: hovering selects the entry (like the old screen), touch: the first tap selects.
        // MOVE is reported too, not only ENTER: the row under the mouse stops propagation, so the row the
        // mouse left upwards/downwards often never gets its EXIT and would then not fire ENTER again.
        row->addHoverEventListener([index](Object*, ui::Widget::HoverEventType t) {
            if (t != ui::Widget::HoverEventType::EXIT)
                pb::Platform::get().onListMenuHover(index);
        });
        // a tap/click that was not a drag; the game confirms when the entry was already selected
        row->addClickEventListener([index](Object*) { pb::Platform::get().onListMenuClick(index); });
        _list->pushBackCustomItem(row);
        _rows.push_back(row);
    }
    _list->doLayout();
    if (keepScroll)
        _list->setInnerContainerPosition(oldPos);
    else
        _list->jumpToTop();

    // scroll bar track (dark box with brown border), only when the list actually scrolls
    _track->clear();
    if (_list->getInnerContainerSize().y > s.h)
    {
        const Vec2 o(s.x + s.w - kTrackW, _designH - s.y - s.h);
        _track->drawSolidRect(o, o + Vec2(kTrackW, s.h), Color(125 / 255.f, 75 / 255.f, 0.f, 1.f));
        _track->drawSolidRect(o + Vec2(1, 1), o + Vec2(kTrackW - 1, s.h - 1), Color(0.f, 0.f, 0.f, 1.f));
    }
}

void ListMenuView::applySelection()
{
    for (int i = 0; i < (int)_rows.size(); ++i)
    {
        auto* row = _rows[(size_t)i];
        if (i == _state.selected)
        {
            row->setBackGroundColorType(ui::Layout::BackGroundColorType::SOLID);
            row->setBackGroundColor(toColor32(_state.highlightColor));
            row->setBackGroundColorOpacity(255);
        }
        else
            row->setBackGroundColorType(ui::Layout::BackGroundColorType::NONE);
    }
}

// keyboard / d-pad navigation: move the inner container just enough to show the row
void ListMenuView::scrollIntoView(int index)
{
    if (index < 0 || index >= (int)_rows.size())
        return;
    const float viewH  = _list->getContentSize().y;
    const float innerH = _list->getInnerContainerSize().y;
    if (innerH <= viewH)
        return;
    const Rect bb       = _rows[(size_t)index]->getBoundingBox();  // inner container coordinates
    Vec2 pos            = _list->getInnerContainerPosition();
    const float visBottom = -pos.y, visTop = -pos.y + viewH;
    if (bb.getMaxY() > visTop)
        pos.y = viewH - bb.getMaxY();
    else if (bb.getMinY() < visBottom)
        pos.y = -bb.getMinY();
    else
        return;
    pos.y = std::clamp(pos.y, viewH - innerH, 0.f);
    _list->stopOverallScroll();
    _list->setInnerContainerPosition(pos);
}
