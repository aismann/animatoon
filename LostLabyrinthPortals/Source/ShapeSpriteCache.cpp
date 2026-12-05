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
    if (_bakesStarted >= kMaxBakesPerFrame || size.x <= 0 || size.y <= 0 || scale <= 0)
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
    e.bytes       = (size_t)std::ceil((size.x + 2 * pad) * scale) * (size_t)std::ceil((size.y + 2 * pad) * scale) * 4u;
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
            evict();
        },
        scale);
    return nullptr;
}

void ShapeSpriteCache::apply(Sprite* dst, const Baked& b, float sx, float sy, const Vec2& anchor)
{
    Sprite* tpl = b.sprite;
    if (dst->getTexture() != tpl->getTexture())
    {
        dst->setTexture(tpl->getTexture());
        dst->setTextureRect(tpl->getTextureRect());
        dst->setFlippedX(tpl->isFlippedX());
        dst->setFlippedY(tpl->isFlippedY());
        dst->setBlendFunc(tpl->getBlendFunc());
    }
    const Vec2 units = b.size + Vec2(2 * b.pad, 2 * b.pad);  // what the texture shows, in DrawNode units
    const Vec2 cs    = tpl->getContentSize();                // texture size in points (may include the scale)
    if (cs.x <= 0 || cs.y <= 0)
        return;
    dst->setScale(sx * units.x / cs.x, sy * units.y / cs.y);
    dst->setAnchorPoint(Vec2((b.pad + anchor.x * b.size.x) / units.x, (b.pad + anchor.y * b.size.y) / units.y));
}

float ShapeSpriteCache::quantizeScale(float s)
{
    return std::clamp(std::round(s * 4.f) / 4.f, 0.25f, 6.f);
}

void ShapeSpriteCache::clear()
{
    for (auto& [key, e] : _entries)
        if (e.baked.sprite)
            e.baked.sprite->release();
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
        it->second.baked.sprite->release();
        _entries.erase(it);
    }
}
