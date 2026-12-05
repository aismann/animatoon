/****************************************************************************
 DrawNodeToSprite - a reusable, standalone utility for Axmol 3.0 that bakes
 any node's current visuals (typically an ax::DrawNode full of vector shapes)
 into a GPU texture and hands you back a ready-to-use ax::Sprite.

 Self-contained: copy DrawNodeToSprite.h/.cpp into any Axmol 3.0 project's
 Source/ folder (no other project files required) to reuse it.

 Why you'd want this:
   - Caching: redrawing a complex DrawNode every frame costs CPU time building
     vertex data; a baked Sprite costs one quad to draw instead.
   - Compositing: apply sprite-only features (BlendFunc, shaders, particle/
     sprite-batching, 9-slice, etc.) to vector art that DrawNode alone can't.
   - Thumbnails/snapshots of procedurally drawn content.

 How it works (Axmol 3.0's RHI renderer, not the old cocos2d-x RenderTexture
 API): it renders the node into an ax::RenderTexture via ax::RenderTexturePass
 and an orthographic ax::Camera sized to the node's content, then wraps that
 RenderTexture directly as the new Sprite's texture (RenderTexture *is* a
 Texture2D in Axmol 3.0, so no CPU pixel round-trip is needed). Axmol's
 renderer is a command queue, so this must run at a specific point in the
 frame; the call is therefore asynchronous - you get the Sprite back through
 a callback, fired just before the next frame is drawn (same pattern the
 engine itself uses internally for ax::utils::captureNode).

 Usage:
     auto draw = DrawNode::create();
     draw->drawSolidCircle(Vec2(32, 32), 32.f, Color::red);
     draw->setContentSize(Vec2(64, 64));   // required: DrawNode has no implicit size

     DrawNodeToSprite::create(draw, [this](Sprite* sprite) {
         if (!sprite) return;  // capture failed; see the logged warning
         sprite->setPosition(getContentSize() / 2);
         addChild(sprite);
     });

 Notes:
   - `node->setContentSize(...)` must already describe the area to capture -
     DrawNode (and plain Node) don't compute a bounding box from what you
     drew. Set it to the size of your drawing canvas before calling create().
   - The node's anchor point is respected (same convention as Sprite/Label):
     content at local (0,0) ends up in the capture at
     (contentSize * anchorPoint) from that corner.
   - The node is temporarily repositioned during the capture and restored
     afterwards; it is otherwise left untouched (not destroyed/reparented),
     so you can keep using it, including calling create() again later after
     redrawing it. It IS retained internally for as long as the capture is
     pending - safe to hand this a bare Node::create() result with no other
     owner (e.g. a scratch DrawNode built just for this call); you don't need
     to keep your own reference alive across the callback.
   - Only one capture may be pending per node at a time.

 Optional ax::AutoPolygon support (PolygonOptions::enabled = true): instead of
 a plain textured quad, the capture is trimmed to its actual drawn shape -
 ax::AutoPolygon traces the opaque pixels' outline and builds a tight
 triangle mesh, so transparent padding in the node's content size costs no
 overdraw and the sprite's silhouette can double as e.g. a physics/hit shape.
 AutoPolygon only works from an on-disk 32-bit PNG (there's no in-memory
 entry point for it), so this path additionally saves the capture into
 ax::FileUtils::getWritablePath() + "DrawNodeToSprite_cache/" first; that
 extra disk round-trip is why it's opt-in rather than the default. The
 written PNG is kept (not deleted) because the resulting Sprite's texture is
 loaded through the texture cache by that file path and may need to reload
 it later (e.g. after a context loss).

     DrawNodeToSprite::create(draw, [this](Sprite* sprite) { ... },
                              1.0f, ax::rhi::PixelFormat::RGBA8,
                              {.enabled = true});
 ****************************************************************************/

#pragma once

#include "axmol/axmol.h"

#include <functional>

// Kept outside DrawNodeToSprite (not nested) because a nested struct's
// default member initializers are only usable once the OUTER class is
// itself complete; using one as DrawNodeToSprite::create()'s own default
// argument - while still inside DrawNodeToSprite's own definition - compiles
// under MSVC but is rejected by Clang ("default member initializer ...
// needed within definition of enclosing class ... outside of member
// functions"). A free-standing struct has no such dependency.
struct DrawNodeToSpritePolygonOptions
{
    bool enabled    = false;  // trim to the alpha-channel outline via ax::AutoPolygon instead of a plain quad
    float epsilon   = 2.0f;   // point-reduction tolerance, see ax::AutoPolygon::generateTriangles
    float threshold = 0.05f;  // alpha value above which a pixel counts as opaque/part of the outline
};

class DrawNodeToSprite
{
public:
    using PolygonOptions = DrawNodeToSpritePolygonOptions;

    // Renders `node`'s current visual content to a texture and delivers a new
    // ax::Sprite wrapping it via `callback` (nullptr on failure, with a
    // logged warning explaining why - most commonly a missing content size).
    //
    // `scale` sets the output texture's pixel density relative to the node's
    // content size (e.g. 2.0f for a sharper capture on high-DPI displays).
    // `format` is the GPU pixel format of the resulting texture.
    // `polygon` opts into ax::AutoPolygon trimming - see the file header.
    static void create(ax::Node* node,
                        std::function<void(ax::Sprite* sprite)> callback,
                        float scale                   = 1.0f,
                        ax::rhi::PixelFormat format    = ax::rhi::PixelFormat::RGBA8,
                        const PolygonOptions& polygon  = PolygonOptions());
};
