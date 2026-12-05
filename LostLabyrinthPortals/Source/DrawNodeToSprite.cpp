/****************************************************************************
 DrawNodeToSprite implementation. See DrawNodeToSprite.h for the public API,
 usage example, and the reasoning behind the async callback.
 ****************************************************************************/

#include "DrawNodeToSprite.h"

#include "axmol/renderer/RenderTexturePass.h"

#include <atomic>
#include <unordered_map>

using namespace ax;

namespace
{
// One pending capture per node at a time; keyed by the node being captured so
// a stray second call while one is already queued can be detected and warned
// about instead of silently clobbering the first request.
std::unordered_map<Node*, CustomEventListener*> s_pending;

// Finishes a capture once its RenderTexture holds the rendered pixels: either
// wraps it directly as a Sprite's texture, or (PolygonOptions::enabled) saves
// it to disk first and builds an ax::AutoPolygon-trimmed sprite from that.
//
// `rtx` is passed as a RefPtr (not a raw pointer) because it came from an
// autoreleased create() call and RenderTexturePass explicitly does not own
// its target; the plain-quad path retains it immediately via
// Sprite::createWithTexture(), but the AutoPolygon path's saveToFile()
// callback can fire frames later, so that path must keep its own reference
// alive until then (captured by value in the inner lambda below).
void finishCapture(const RefPtr<RenderTexture>& rtx, const DrawNodeToSprite::PolygonOptions& polygon,
                    std::function<void(Sprite*)> callback)
{
    if (!polygon.enabled)
    {
        callback(Sprite::createWithTexture(rtx.get()));
        return;
    }

    // saveToFile() prepends FileUtils::getWritablePath() to whatever path we
    // give it, so `relPath` here must stay relative - pass that same prefix
    // ourselves only to pre-create the directory (createDirectories() does
    // not resolve relative paths the way saveToFile() does).
    static std::atomic<uint64_t> s_counter{0};
    std::string relDir  = "DrawNodeToSprite_cache/";
    std::string relPath = relDir + "cap_" + std::to_string(s_counter.fetch_add(1)) + ".png";
    FileUtils::getInstance()->createDirectories(FileUtils::getInstance()->getWritablePath() + relDir);

    // saveToFile() queues a renderer command rather than writing synchronously,
    // so its callback - like everything else here - fires asynchronously.
    rtx->saveToFile(relPath, Image::Format::PNG, /*isRGBA*/ true,
                    [rtx, polygon, callback](RenderTexture* /*savedRtx*/, std::string_view savedPath) {
                        // The callback fires on both success and failure with the same
                        // path, so check the file actually landed on disk.
                        if (!FileUtils::getInstance()->isFileExist(savedPath))
                        {
                            AXLOGW(
                                "DrawNodeToSprite: failed to save the capture to '{}' for AutoPolygon; "
                                "no sprite produced.",
                                savedPath);
                            callback(nullptr);
                            return;
                        }
                        // ax::AutoPolygon asserts a capture is never wholly transparent
                        // and then walks off the image if it is anyway (the assert
                        // compiles out in a release build), which is a real crash this
                        // utility hit on a sprite whose drawn content happened to be
                        // fully transparent (e.g. an id with valid dimensions but no
                        // actual drawn pixels). Check for at least one pixel above the
                        // threshold ourselves first rather than relying on that assert.
                        {
                            Image capturedImg;
                            bool hasOpaquePixel = false;
                            if (capturedImg.initWithImageFile(savedPath))
                            {
                                const uint8_t* data   = capturedImg.getData();
                                const int pixelCount  = capturedImg.getWidth() * capturedImg.getHeight();
                                const uint8_t thresh  = static_cast<uint8_t>(polygon.threshold * 255.f);
                                for (int i = 0; i < pixelCount; ++i)
                                {
                                    if (data[i * 4 + 3] > thresh)
                                    {
                                        hasOpaquePixel = true;
                                        break;
                                    }
                                }
                            }
                            if (!hasOpaquePixel)
                            {
                                AXLOGW(
                                    "DrawNodeToSprite: capture '{}' has no pixel above the AutoPolygon alpha "
                                    "threshold (fully transparent); falling back to a plain quad.",
                                    savedPath);
                                callback(Sprite::createWithTexture(rtx.get()));
                                return;
                            }
                        }
                        PolygonInfo info = AutoPolygon::generatePolygon(savedPath, Rect::zero, polygon.epsilon,
                                                                        polygon.threshold);
                        // Note for future callers of this utility: in one real project, a
                        // Sprite::create(info) built from this exact path created
                        // successfully (non-null, correct texture/content size/vertex
                        // data by direct inspection) but did not visually render on a
                        // Direct3D11 backend. Triangle winding/back-face culling was
                        // tested as the suspect and ruled out (flipping winding made no
                        // difference); the actual cause was not found. Verify this path
                        // actually renders in your own project before relying on it.
                        // AutoPolygon can legitimately trace a shape too small/thin to
                        // reduce to a usable mesh (e.g. a 1px-wide stroke) and hand back
                        // a PolygonInfo with no triangles; Sprite::create(info) still
                        // succeeds in that case, it just renders nothing. Fall back to
                        // a plain quad from the same capture rather than silently
                        // returning an invisible sprite.
                        if (info.triangles.indexCount < 3)
                        {
                            AXLOGW(
                                "DrawNodeToSprite: AutoPolygon produced no usable mesh for '{}' (likely too "
                                "small/thin a shape to trim); falling back to a plain quad.",
                                savedPath);
                            callback(Sprite::createWithTexture(rtx.get()));
                            return;
                        }
                        callback(Sprite::create(info));
                    });
}
}  // namespace

void DrawNodeToSprite::create(Node* node,
                              std::function<void(Sprite*)> callback,
                              float scale,
                              rhi::PixelFormat format,
                              const PolygonOptions& polygon)
{
    if (!node || !callback)
        return;

    if (s_pending.find(node) != s_pending.end())
    {
        AXLOGW("DrawNodeToSprite: a capture for this node is already pending; ignoring the new request.");
        return;
    }

    auto director = Director::getInstance();

    // The capture is deferred to a future frame (see below), but a bare
    // Node::create() result is autoreleased with nothing else retaining it;
    // without this, the autorelease pool can free `node` before the deferred
    // job runs, leaving it a dangling pointer (this was an actual crash: a
    // local `auto temp = DrawNode::create();` handed straight to create()
    // with no other owner). Retain it here for the lifetime of the pending
    // job, regardless of what the caller does with its own reference.
    RefPtr<Node> keepAlive(node);

    // Axmol's renderer is a command queue tied to the frame lifecycle, so the
    // capture must happen at a well-defined point in it. Deferring to
    // EVENT_BEFORE_DRAW (fired right before the next frame's normal scene
    // draw) matches how the engine's own ax::utils::captureNode does this,
    // and keeps this render pass cleanly separate from the main scene's.
    auto job = [node, keepAlive, scale, format, callback, polygon]() {
        auto director2 = Director::getInstance();
        auto it        = s_pending.find(node);
        if (it != s_pending.end())
        {
            director2->getEventDispatcher()->removeEventListener(it->second);
            s_pending.erase(it);
        }

        const Vec2& size = node->getContentSize();
        if (size.x <= 0.f || size.y <= 0.f)
        {
            AXLOGW(
                "DrawNodeToSprite: node has no content size set (it is {},{}). Call "
                "node->setContentSize(...) to the area you want captured before calling create().",
                size.x, size.y);
            callback(nullptr);
            return;
        }

        // ax::AutoPolygon's marching-squares contour tracer assumes the shape
        // it traces never touches the capture's outer edge; a shape that does
        // (e.g. a tiny sprite whose only opaque pixels sit right in a corner)
        // makes it compute a degenerate square value there and crash. Render
        // AutoPolygon captures with a 1px fully-transparent margin so the
        // traced content can never reach the edge; the plain-quad path has no
        // such tracer, so it stays exactly size*scale.
        const float pad        = polygon.enabled ? 1.0f : 0.0f;
        const Vec2 captureSize = size + Vec2(pad * 2.f, pad * 2.f);

        RefPtr<RenderTexture> rtx(RenderTexture::createForCanvas(captureSize * scale, format, rhi::PixelFormat::D24S8));
        if (!rtx)
        {
            AXLOGW("DrawNodeToSprite: failed to create the offscreen RenderTexture.");
            callback(nullptr);
            return;
        }

        // Match ax::utils::captureNode's convention: content at local (0,0)
        // lands at (contentSize * anchorPoint) in the capture, same as how
        // any Node's own position/anchor relate to its content size (shifted
        // by `pad` so it never sits flush against the capture's edge).
        Vec2 savedPos = node->getPosition();
        Vec2 anchor   = node->isIgnoreAnchorPointForPosition() ? Vec2::zero : node->getAnchorPoint();
        node->setPosition(pad + size.x * anchor.x, pad + size.y * anchor.y);

        RefPtr<RenderTexturePass> pass(RenderTexturePass::obtain(rtx), tlx::adopt_object);
        auto camera = Camera::create();
        camera->configureOrthographicView(captureSize, -1024.f, 1024.f);

        pass->begin(camera);
        pass->clearAll();
        SceneRenderState renderState(director2->getRenderer(), camera);
        node->visit(renderState, Mat4::identity, Node::FLAGS_TRANSFORM_DIRTY);
        pass->end();

        node->setPosition(savedPos);

        // Queue this before render() so a PolygonOptions::enabled save-to-file
        // command (itself renderer-queued) flushes in the same pass.
        finishCapture(rtx, polygon, callback);

        director2->getRenderer()->render();
        director2->setNextDeltaTimeZero(true);
    };

    auto listener = director->getEventDispatcher()->addCustomEventListener(Director::EVENT_BEFORE_DRAW,
                                                                            [job](CustomEvent* /*event*/) { job(); });
    s_pending[node] = listener;
}
