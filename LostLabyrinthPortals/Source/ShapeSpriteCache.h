// Lost Labyrinth: Portals - Axmol port
// Turns the DrawNode vector graphics (spider, ant lion, scorpion, spider web, body outline) into sprites:
// each distinct picture (graphic + animation frame + resolution) is drawn into a scratch DrawNode once,
// baked into a texture with DrawNodeToSprite and from then on shown as a plain textured quad. The animated
// shapes loop exactly (see kLoopIdle / kLoopRun / webshape::kLoop), so after one loop everything comes from
// this cache and no DrawNode geometry is rebuilt any more.
//
// DrawNodeToSprite works asynchronously (the texture arrives just before the next frame is drawn), so get()
// returns nullptr while a picture is still being baked; the caller then draws the DrawNode live for that
// frame, exactly as before.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>

#include "axmol/axmol.h"

class ShapeSpriteCache
{
public:
    using DrawFn = std::function<void(ax::DrawNode*)>;

    ShapeSpriteCache();
    ~ShapeSpriteCache();

    // Call once per rendered frame before the get() calls of that frame.
    void beginFrame();

    // a finished picture: template sprite + the DrawNode box it shows
    struct Baked
    {
        ax::Sprite* sprite = nullptr;  // template, never shown itself; copy it with apply()
        ax::Vec2 size;                 // DrawNode box (0,0)..size, without the padding
        float pad = 0;                 // transparent margin baked around the box (units)
        float edge = 0;                // extra margin DrawNodeToSprite adds itself (1 unit on AutoPolygon bakes)
        bool polygon = false;          // trimmed mesh (ax::AutoPolygon) instead of a quad
    };

    // AutoPolygon mode (pb::DRAW_MODE_POLYGON): new bakes are trimmed to their outline. Changing it clears the cache.
    void setPolygon(bool on);
    bool polygon() const { return _polygon; }

    // Baked picture for `key` (any value that identifies graphic + frame + resolution, see makeKey), or
    // nullptr if it is not ready yet. In that case a bake is started: `draw` fills a fresh DrawNode in the
    // coordinates of the box (0,0)..size; everything within `pad` units around the box is captured too
    // (legs, threads that stick out). The picture is rendered at `scale` pixels per unit.
    const Baked* get(uint64_t key, const ax::Vec2& size, float pad, float scale, const DrawFn& draw);

    // true while this frame may still start bakes (see kMaxBakesPerFrame); used to bake ahead
    bool canBake() const { return _bakesStarted < maxBakesPerFrame(); }

    // Shows `b` on `dst`: sx / sy = design units per DrawNode unit (like DrawNode::setScale), `anchor` = anchor
    // point of the box without padding (e.g. 0.5,0.5 for the creatures, 0,0 for webs). Position, rotation,
    // opacity and z order of `dst` stay as they are.
    static void apply(ax::Sprite* dst, const Baked& b, float sx, float sy, const ax::Vec2& anchor);

    // Rounds a bake scale to steps of 0.25 (fewer distinct pictures when the window size changes slightly).
    static float quantizeScale(float s);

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

    // most pictures started per frame; the rest waits for the next frames (they are drawn live meanwhile)
    static constexpr int kMaxBakesPerFrame = 12;
    static constexpr int kMaxPolygonBakesPerFrame = 3;  // each one writes and reads back a PNG
    // texture memory kept; the least recently used pictures are dropped beyond that
    static constexpr size_t kBudgetBytes = 128u * 1024u * 1024u;

private:
    struct Entry
    {
        Baked baked;  // baked.sprite retained, nullptr while pending
        bool pending       = true;
        size_t bytes       = 0;
        uint64_t lastUse   = 0;
    };
    void evict();
    void release(Entry& e);
    int maxBakesPerFrame() const { return _polygon ? kMaxPolygonBakesPerFrame : kMaxBakesPerFrame; }
    bool _polygon = false;

    std::unordered_map<uint64_t, Entry> _entries;
    size_t _bytes     = 0;
    uint64_t _frame   = 0;
    int _bakesStarted = 0;
    // generation token: bakes still in flight after clear() / destruction see a different token and are dropped
    std::shared_ptr<uint64_t> _generation;
};
