// Lost Labyrinth: Portals - Axmol port
// See ShapeSpriteCache.h.
#include "ShapeSpriteCache.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "DrawNodeToSprite.h"

using namespace ax;

ShapeSpriteCache::ShapeSpriteCache() : _generation(std::make_shared<uint64_t>(0)) {}

ShapeSpriteCache::~ShapeSpriteCache()
{
    clear();
    _generation.reset();  // bakes still in flight see the expired token and drop their result
}

void ShapeSpriteCache::beginFrame()
{
    ++_frame;
    _bakesStarted = 0;
}

const ShapeSpriteCache::Baked* ShapeSpriteCache::get(uint64_t key, const Vec2& size, float pad, float scale,
                                                     const DrawFn& draw)
{
    if (auto it = _entries.find(key); it != _entries.end())
    {
        it->second.lastUse = _frame;
        return it->second.pending ? nullptr : &it->second.baked;
    }
    if (_bakesStarted >= maxBakesPerFrame() || size.x <= 0 || size.y <= 0 || scale <= 0)
        return nullptr;
    ++_bakesStarted;

    // the shape draws into (0,0)..size; a container with the padding around it is what gets captured
    pad          = std::max(pad, 0.f);
    auto* holder = Node::create();
    holder->setAnchorPoint(Vec2::zero);
    holder->setContentSize(size + Vec2(2 * pad, 2 * pad));
    auto* node = DrawNode::create();
    node->setAnchorPoint(Vec2::zero);
    node->setContentSize(size);
    node->setPosition(pad, pad);
    holder->addChild(node);
    draw(node);

    Entry& e      = _entries[key];
    e.pending     = true;
    e.lastUse     = _frame;
    e.baked.size  = size;
    e.baked.pad   = pad;
    e.baked.polygon = _polygon;
    e.baked.edge    = _polygon ? 1.f : 0.f;  // DrawNodeToSprite pads AutoPolygon captures by 1 unit
    const float m = pad + e.baked.edge;
    e.bytes       = (size_t)std::ceil((size.x + 2 * m) * scale) * (size_t)std::ceil((size.y + 2 * m) * scale) * 4u;
    _bytes += e.bytes;

    std::weak_ptr<uint64_t> token = _generation;
    const uint64_t gen            = *_generation;
    DrawNodeToSprite::create(
        holder,
        [this, key, token, gen](Sprite* sprite) {
            auto alive = token.lock();
            if (!alive || *alive != gen)
                return;  // cache was cleared or destroyed meanwhile
            auto it = _entries.find(key);
            if (it == _entries.end())
                return;
            if (!sprite)
            {
                // capture failed (DrawNodeToSprite logged why): forget it, the shape stays a live DrawNode
                _bytes -= it->second.bytes;
                _entries.erase(it);
                return;
            }
            sprite->retain();
            it->second.baked.sprite = sprite;
            it->second.pending      = false;
            // AutoPolygon falls back to a plain quad for shapes it can't trim (thin threads, empty frames); that
            // quad still shows the padded capture, so `edge` stays. A trimmed sprite's texture is the PNG loaded
            // from disk, the quad's is the RenderTexture itself.
            it->second.baked.polygon =
                it->second.baked.polygon && sprite->getTexture() && !sprite->getTexture()->isRenderTarget();
            evict();
        },
        scale, rhi::PixelFormat::RGBA8, DrawNodeToSprite::PolygonOptions{.enabled = _polygon});
    return nullptr;
}

void ShapeSpriteCache::apply(Sprite* dst, const Baked& b, float sx, float sy, const Vec2& anchor)
{
    Sprite* tpl = b.sprite;
    if (dst->getTexture() != tpl->getTexture())
    {
        dst->setTexture(tpl->getTexture());
        if (b.polygon)
        {
            // trimmed mesh: the display sprite takes over the triangles (it must be a fresh sprite per drawing
            // mode, a sprite once switched to POLYGON stays one; MainScene recreates them on a mode change)
            dst->setPolygonInfo(tpl->getPolygonInfo());
            dst->setContentSize(tpl->getContentSize());
        }
        else
        {
            dst->setTextureRect(tpl->getTextureRect());
            dst->setFlippedX(tpl->isFlippedX());
            dst->setFlippedY(tpl->isFlippedY());
        }
        dst->setBlendFunc(tpl->getBlendFunc());
    }
    const float m    = b.pad + b.edge;
    const Vec2 units = b.size + Vec2(2 * m, 2 * m);  // what the texture shows, in DrawNode units
    const Vec2 cs    = tpl->getContentSize();                // texture size in points (may include the scale)
    if (cs.x <= 0 || cs.y <= 0)
        return;
    dst->setScale(sx * units.x / cs.x, sy * units.y / cs.y);
    dst->setAnchorPoint(Vec2((m + anchor.x * b.size.x) / units.x, (m + anchor.y * b.size.y) / units.y));
}

void ShapeSpriteCache::setPolygon(bool on)
{
    if (on == _polygon)
        return;
    clear();
    _polygon = on;
}

void ShapeSpriteCache::release(Entry& e)
{
    if (!e.baked.sprite)
        return;
    // AutoPolygon sprites load their PNG through the texture cache, which would keep it forever
    if (e.baked.polygon && e.baked.sprite->getTexture())
        Director::getInstance()->getTextureCache()->removeTexture(e.baked.sprite->getTexture());
    e.baked.sprite->release();
    e.baked.sprite = nullptr;
}

float ShapeSpriteCache::quantizeScale(float s)
{
    return std::clamp(std::round(s * 4.f) / 4.f, 0.25f, 6.f);
}

void ShapeSpriteCache::clear()
{
    for (auto& [key, e] : _entries)
        release(e);
    _entries.clear();
    _bytes = 0;
    if (_generation)
        ++*_generation;
}

void ShapeSpriteCache::evict()
{
    if (_bytes <= kBudgetBytes)
        return;
    // oldest first; pictures used in this or the last frame stay (they are on screen)
    std::vector<std::pair<uint64_t, uint64_t>> order;  // lastUse, key
    order.reserve(_entries.size());
    for (const auto& [key, e] : _entries)
        if (!e.pending && e.lastUse + 1 < _frame)
            order.emplace_back(e.lastUse, key);
    std::ranges::sort(order);
    for (const auto& [lastUse, key] : order)
    {
        if (_bytes <= kBudgetBytes * 3 / 4)
            break;
        auto it = _entries.find(key);
        _bytes -= it->second.bytes;
        release(it->second);
        _entries.erase(it);
    }
}
