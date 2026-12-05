// Lost Labyrinth: Portals - Axmol port
// Turns the DrawNode vector graphics (spider, ant lion, scorpion, spider web, body outline) into sprites.
// The frames of one animation (graphic + pose + resolution) are drawn side by side into a sheet of DrawNodes
// and baked with ONE DrawNodeToSprite call into one texture; the display sprites then show sub-rectangles
// of it. The animated shapes loop exactly (see kLoopIdle / kLoopRun / webshape::kLoop), so after the first
// pass everything comes from this cache and no DrawNode geometry is rebuilt any more.
//
// One texture per sheet (not per frame) matters: every RenderTexture holds GPU descriptors, and hundreds of
// them overflow Axmol's D3D12 descriptor heaps (its heap growth then crashes, see DescriptorHeapAllocator).
//
// DrawNodeToSprite works asynchronously (the texture arrives just before the next frame is drawn), so get()
// returns nothing while a sheet is still being baked; the caller then draws the DrawNode live for that frame.
//
// AutoPolygon mode (pb::DRAW_MODE_POLYGON) can't share a texture between frames (the traced mesh covers the
// whole image), so there every frame is its own bake; the callers use fewer frames in that mode.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>

#include "axmol/axmol.h"

class ShapeSpriteCache
{
public:
    // draws frame `frame` (0..frameCount-1) of the sequence into `d`, in the coordinates of the box (0,0)..size
    using DrawFn = std::function<void(ax::DrawNode* d, int frame)>;

    // one baked frame
    struct Frame
    {
        ax::Sprite* sheet = nullptr;  // template sprite of the sheet texture, never shown itself; use apply()
        ax::Rect rect;                // the frame inside sheet, in sheet->getContentSize() coordinates
        ax::Vec2 size;                // DrawNode box (0,0)..size, without the margin
        float margin = 0;             // transparent margin around the box in the picture (units)
        bool polygon = false;         // trimmed AutoPolygon mesh (whole sheet = this frame)
    };

    ShapeSpriteCache();
    ~ShapeSpriteCache();

    // Call once per rendered frame before the get() calls of that frame.
    void beginFrame();

    // Frame `frame` of the sequence `seqKey` (any value that identifies graphic + pose + resolution, see makeKey)
    // with `frameCount` frames, or nothing if its sheet is not baked yet (then that sheet is started). Everything
    // within `pad` units around the box is captured too (legs, threads that stick out); `scale` = pixels per unit.
    // Once the frame's sheet is ready, the next sheet of the sequence is baked ahead.
    std::optional<Frame> get(uint64_t seqKey, int frameCount, int frame, const ax::Vec2& size, float pad, float scale,
                             const DrawFn& draw);

    // Shows `f` on `dst`: sx / sy = design units per DrawNode unit (like DrawNode::setScale), `anchor` = anchor
    // point of the box without margin (e.g. 0.5,0.5 for the creatures, 0,0 for webs). Position, rotation,
    // opacity and z order of `dst` stay as they are.
    static void apply(ax::Sprite* dst, const Frame& f, float sx, float sy, const ax::Vec2& anchor);

    // Rounds a bake scale to steps of 0.25 (fewer distinct pictures when the window size changes slightly).
    static float quantizeScale(float s);

    // AutoPolygon mode: new bakes are trimmed to their outline, one bake per frame. Changing it clears the cache.
    void setPolygon(bool on);
    bool polygon() const { return _polygon; }

    // Drops every baked picture (e.g. after the window size changed).
    void clear();

    // FNV-1a over a few ints, for building keys.
    template <typename... T>
    static uint64_t makeKey(T... parts)
    {
        uint64_t h = 1469598103934665603ull;
        ((h = (h ^ (uint64_t)(int64_t)parts) * 1099511628211ull), ...);
        return h;
    }

    static constexpr float kMaxSheetPixels        = 2048.f;  // sheet edge (safe texture size on phones too)
    static constexpr int kMaxFramesPerSheet       = 48;      // spreads the bake work of long animations
    static constexpr int kMaxBakesPerFrame        = 2;       // sheets started per frame (sprite mode)
    static constexpr int kMaxPolygonBakesPerFrame = 3;       // frames started per frame (polygon: PNG round trip)
    static constexpr size_t kBudgetBytes          = 128u * 1024u * 1024u;  // texture memory kept (LRU beyond)
    static constexpr size_t kMaxSheets            = 256;     // textures kept (GPU descriptors), LRU beyond

private:
    struct Sheet
    {
        ax::Sprite* sprite = nullptr;  // retained, nullptr while pending
        bool pending       = true;
        bool polygon       = false;
        size_t bytes       = 0;
        uint64_t lastUse   = 0;
        ax::Vec2 size;  // DrawNode box of one frame
        float margin = 0;
        int first = 0, count = 1;  // frames first .. first+count-1 of the sequence are on this sheet
        int cols = 1, rows = 1;
        ax::Vec2 cell;  // one frame incl. margin, in units
    };

    bool canBake() const { return _bakesStarted < (_polygon ? kMaxPolygonBakesPerFrame : kMaxBakesPerFrame); }
    int framesPerSheet(const ax::Vec2& cell, float scale) const;
    void startSheet(uint64_t key, int first, int count, const ax::Vec2& size, float pad, float scale,
                    const DrawFn& draw);
    void evict();
    void release(Sheet& s);

    std::unordered_map<uint64_t, Sheet> _sheets;
    size_t _bytes     = 0;
    uint64_t _frame   = 0;
    int _bakesStarted = 0;
    bool _polygon     = false;
    // generation token: bakes still in flight after clear() / destruction see a different token and are dropped
    std::shared_ptr<uint64_t> _generation;
};
