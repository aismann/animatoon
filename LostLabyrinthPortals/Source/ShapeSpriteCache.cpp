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

int ShapeSpriteCache::framesPerSheet(const Vec2& cell, float scale) const
{
    if (_polygon)
        return 1;
    const int cols = std::max(1, (int)(kMaxSheetPixels / std::max(cell.x * scale, 1.f)));
    const int rows = std::max(1, (int)(kMaxSheetPixels / std::max(cell.y * scale, 1.f)));
    return std::clamp(cols * rows, 1, kMaxFramesPerSheet);
}

std::optional<ShapeSpriteCache::Frame> ShapeSpriteCache::get(uint64_t seqKey, int frameCount, int frame,
                                                             const Vec2& size, float pad, float scale,
                                                             const DrawFn& draw)
{
    if (frameCount <= 0 || size.x <= 0 || size.y <= 0 || scale <= 0)
        return std::nullopt;
    frame              = std::clamp(frame, 0, frameCount - 1);
    pad                = std::max(pad, 0.f);
    const Vec2 cell    = size + Vec2(2 * pad, 2 * pad);
    const int perSheet = framesPerSheet(cell, scale);
    const int sheets   = (frameCount + perSheet - 1) / perSheet;
    const int index    = frame / perSheet;
    auto sheetKey      = [&](int i) { return makeKey(seqKey, frameCount, perSheet, i); };
    auto start         = [&](int i) {
        const int first = i * perSheet;
        startSheet(sheetKey(i), first, std::min(perSheet, frameCount - first), size, pad, scale, draw);
    };

    auto it = _sheets.find(sheetKey(index));
    if (it == _sheets.end())
    {
        if (canBake())
            start(index);
        return std::nullopt;
    }
    Sheet& s  = it->second;
    s.lastUse = _frame;
    if (s.pending)
        return std::nullopt;

    // bake ahead: the next sheet of the sequence, so the animation doesn't fall back to live drawing
    if (sheets > 1 && canBake())
    {
        const int next = (index + 1) % sheets;
        if (!_sheets.contains(sheetKey(next)))
            start(next);
    }

    Frame f;
    f.sheet       = s.sprite;
    f.size        = s.size;
    f.polygon     = s.polygon;
    f.margin      = s.margin;
    const Vec2 cs = s.sprite->getContentSize();
    if (s.count == 1)
    {
        // a single frame (always so in polygon mode): the whole picture; DrawNodeToSprite adds 1 unit of
        // margin itself on AutoPolygon captures (also when it falls back to a quad), s.margin includes it
        f.rect = Rect(0, 0, cs.x, cs.y);
        return f;
    }
    const int k    = frame - s.first;
    const int col  = k % s.cols, row = k / s.cols;
    const float kx = cs.x / (s.cols * s.cell.x), ky = cs.y / (s.rows * s.cell.y);
    f.rect         = Rect(col * s.cell.x * kx, row * s.cell.y * ky, s.cell.x * kx, s.cell.y * ky);  // y from the top
    return f;
}

void ShapeSpriteCache::startSheet(uint64_t key, int first, int count, const Vec2& size, float pad, float scale,
                                  const DrawFn& draw)
{
    ++_bakesStarted;
    const Vec2 cell = size + Vec2(2 * pad, 2 * pad);
    const int cols  = std::max(1, std::min(count, (int)(kMaxSheetPixels / std::max(cell.x * scale, 1.f))));
    const int rows  = (count + cols - 1) / cols;

    // frame k sits in column k % cols, row k / cols counted from the top (texture rows go top-down)
    auto* holder = Node::create();
    holder->setAnchorPoint(Vec2::zero);
    holder->setContentSize(Vec2(cols * cell.x, rows * cell.y));
    for (int k = 0; k < count; ++k)
    {
        const int col = k % cols, row = k / cols;
        auto* d       = DrawNode::create();
        d->setAnchorPoint(Vec2::zero);
        d->setContentSize(size);
        d->setPosition(col * cell.x + pad, (rows - 1 - row) * cell.y + pad);
        holder->addChild(d);
        draw(d, first + k);
    }

    Sheet& s      = _sheets[key];
    s.pending     = true;
    s.polygon     = _polygon;
    s.lastUse     = _frame;
    s.size        = size;
    s.margin      = pad + (_polygon ? 1.f : 0.f);  // DrawNodeToSprite pads AutoPolygon captures by 1 unit
    s.first       = first;
    s.count       = count;
    s.cols        = cols;
    s.rows        = rows;
    s.cell        = cell;
    const float e = _polygon ? 2.f : 0.f;
    s.bytes = (size_t)std::ceil((cols * cell.x + e) * scale) * (size_t)std::ceil((rows * cell.y + e) * scale) * 4u;
    _bytes += s.bytes;

    std::weak_ptr<uint64_t> token = _generation;
    const uint64_t gen            = *_generation;
    DrawNodeToSprite::create(
        holder,
        [this, key, token, gen](Sprite* sprite) {
            auto alive = token.lock();
            if (!alive || *alive != gen)
                return;  // cache was cleared or destroyed meanwhile
            auto it = _sheets.find(key);
            if (it == _sheets.end())
                return;
            if (!sprite)
            {
                // capture failed (DrawNodeToSprite logged why): forget it, the shapes stay live DrawNodes
                _bytes -= it->second.bytes;
                _sheets.erase(it);
                return;
            }
            sprite->retain();
            it->second.sprite  = sprite;
            it->second.pending = false;
            // AutoPolygon falls back to a plain quad for shapes it can't trim (thin threads, empty frames). A
            // trimmed sprite's texture is the PNG loaded from disk, the quad's is the RenderTexture itself.
            it->second.polygon =
                it->second.polygon && sprite->getTexture() && !sprite->getTexture()->isRenderTarget();
            evict();
        },
        scale, rhi::PixelFormat::RGBA8, DrawNodeToSprite::PolygonOptions{.enabled = _polygon});
}

void ShapeSpriteCache::apply(Sprite* dst, const Frame& f, float sx, float sy, const Vec2& anchor)
{
    Sprite* tpl = f.sheet;
    if (f.polygon)
    {
        if (dst->getTexture() != tpl->getTexture())
        {
            // trimmed mesh: the display sprite takes over the triangles (a sprite once switched to POLYGON stays
            // one, so MainScene uses fresh display sprites per drawing mode)
            dst->setTexture(tpl->getTexture());
            dst->setPolygonInfo(tpl->getPolygonInfo());
            dst->setContentSize(tpl->getContentSize());
            dst->setBlendFunc(tpl->getBlendFunc());
        }
    }
    else
    {
        if (dst->getTexture() != tpl->getTexture())
        {
            dst->setTexture(tpl->getTexture());
            dst->setFlippedX(tpl->isFlippedX());
            dst->setFlippedY(tpl->isFlippedY());
            dst->setBlendFunc(tpl->getBlendFunc());
        }
        if (!dst->getTextureRect().equals(f.rect))
            dst->setTextureRect(f.rect);
    }
    const Vec2 units = f.size + Vec2(2 * f.margin, 2 * f.margin);  // what the frame shows, in DrawNode units
    const Vec2 shown = f.polygon ? tpl->getContentSize() : Vec2(f.rect.size.width, f.rect.size.height);
    if (shown.x <= 0 || shown.y <= 0)
        return;
    dst->setScale(sx * units.x / shown.x, sy * units.y / shown.y);
    dst->setAnchorPoint(
        Vec2((f.margin + anchor.x * f.size.x) / units.x, (f.margin + anchor.y * f.size.y) / units.y));
}

void ShapeSpriteCache::clear()
{
    for (auto& [key, s] : _sheets)
        release(s);
    _sheets.clear();
    _bytes = 0;
    if (_generation)
        ++*_generation;
}

void ShapeSpriteCache::evict()
{
    if (_bytes <= kBudgetBytes && _sheets.size() <= kMaxSheets)
        return;
    // oldest first; sheets used in this or the last frame stay (they are on screen)
    std::vector<std::pair<uint64_t, uint64_t>> order;  // lastUse, key
    order.reserve(_sheets.size());
    for (const auto& [key, s] : _sheets)
        if (!s.pending && s.lastUse + 1 < _frame)
            order.emplace_back(s.lastUse, key);
    std::ranges::sort(order);
    for (const auto& [lastUse, key] : order)
    {
        if (_bytes <= kBudgetBytes * 3 / 4 && _sheets.size() <= kMaxSheets * 3 / 4)
            break;
        auto it = _sheets.find(key);
        _bytes -= it->second.bytes;
        release(it->second);
        _sheets.erase(it);
    }
}

void ShapeSpriteCache::setPolygon(bool on)
{
    if (on == _polygon)
        return;
    clear();
    _polygon = on;
}

void ShapeSpriteCache::release(Sheet& s)
{
    if (!s.sprite)
        return;
    // AutoPolygon sprites load their PNG through the texture cache, which would keep it forever
    if (s.polygon && s.sprite->getTexture())
        Director::getInstance()->getTextureCache()->removeTexture(s.sprite->getTexture());
    s.sprite->release();
    s.sprite = nullptr;
}

float ShapeSpriteCache::quantizeScale(float s)
{
    return std::clamp(std::round(s * 4.f) / 4.f, 0.25f, 6.f);
}
