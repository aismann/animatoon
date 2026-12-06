#include "SpriteEx.h"

#include <algorithm>
#include <format>
#include <thread>
#include <unordered_map>
#include <vector>

#include "xbrz/xbrz.h"

namespace ax
{

namespace
{
int g_defaultScale = 2;
xbrz::ScalerCfg g_cfg;

// Every texture SpriteEx made, with its factor. The registry holds a reference, so a pointer in here can never be
// reused by a different texture (removeUnusedXbrzTextures() lets go of the ones nobody else holds).
struct XbrzEntry
{
    RefPtr<Texture2D> texture;
    int scale = 1;
    std::string key;
};
std::unordered_map<const Texture2D*, XbrzEntry>& registry()
{
    static std::unordered_map<const Texture2D*, XbrzEntry> r;
    return r;
}

int clampScale(int s)
{
    return std::clamp(s, 1, SpriteEx::kMaxScale);
}

int resolveScale(int s)
{
    return s <= 0 ? g_defaultScale : clampScale(s);
}

// Axmol RGBA8 in memory = R,G,B,A  -> as little-endian uint32: 0xAABBGGRR
// xBRZ argb                                                   : 0xAARRGGBB
// so only red and blue swap places (same operation both ways).
inline uint32_t swapRB(uint32_t p)
{
    return (p & 0xFF00FF00u) | ((p >> 16) & 0xFFu) | ((p & 0xFFu) << 16);
}

// Converts the image to straight (not premultiplied) xBRZ argb pixels. False for formats xBRZ can't take.
bool toArgb(Image* img, std::vector<uint32_t>& out)
{
    const int w = img->getWidth(), h = img->getHeight();
    if (w <= 0 || h <= 0 || img->isCompressed())
        return false;
    const auto fmt = img->getPixelFormat();
    int bpp        = 0;
    if (fmt == rhi::PixelFormat::RGBA8)
        bpp = 4;
    else if (fmt == rhi::PixelFormat::RGB8)
        bpp = 3;
    else
        return false;

    const size_t n = (size_t)w * h;
    if ((size_t)img->getDataSize() < n * bpp)
        return false;
    out.resize(n);
    const uint8_t* src = img->getData();
    const bool premul  = bpp == 4 && img->hasPremultipliedAlpha();
    for (size_t i = 0; i < n; ++i, src += bpp)
    {
        uint32_t r = src[0], g = src[1], b = src[2];
        const uint32_t a = bpp == 4 ? src[3] : 255u;
        if (premul && a != 0 && a != 255)
        {
            // xBRZ blends colours weighted by alpha itself; premultiplied input would count alpha twice
            r = std::min(255u, (r * 255u + a / 2) / a);
            g = std::min(255u, (g * 255u + a / 2) / a);
            b = std::min(255u, (b * 255u + a / 2) / a);
        }
        out[i] = (a << 24) | (r << 16) | (g << 8) | b;
    }
    return true;
}

// xbrz::scale on several threads; slices of source rows don't overlap (allowed by xBRZ, see xbrz.h)
void scaleParallel(int factor, const std::vector<uint32_t>& src, std::vector<uint32_t>& trg, int w, int h)
{
    trg.resize(src.size() * factor * factor);
    const unsigned hw   = std::max(1u, std::thread::hardware_concurrency());
    const int minRows   = 16;  // xbrz.h: avoid tiny slices
    const int sliceCnt  = std::clamp(h / minRows, 1, (int)std::min(hw, 16u));
    const int rowsSlice = (h + sliceCnt - 1) / sliceCnt;
    if (sliceCnt == 1 || (size_t)w * h < 64 * 64)
    {
        xbrz::scale(factor, src.data(), trg.data(), w, h, xbrz::ColorFormat::argb, g_cfg);
        return;
    }
    std::vector<std::thread> threads;
    threads.reserve(sliceCnt - 1);
    for (int s = 1; s < sliceCnt; ++s)
    {
        const int y0 = s * rowsSlice, y1 = std::min(h, y0 + rowsSlice);
        if (y0 >= y1)
            break;
        threads.emplace_back([&, y0, y1] {
            xbrz::scale(factor, src.data(), trg.data(), w, h, xbrz::ColorFormat::argb, g_cfg, y0, y1);
        });
    }
    xbrz::scale(factor, src.data(), trg.data(), w, h, xbrz::ColorFormat::argb, g_cfg, 0, std::min(h, rowsSlice));
    for (auto& t : threads)
        t.join();
}

Texture2D* registerTexture(Texture2D* tex, int scale, std::string_view key)
{
    if (tex && scale > 1)
    {
        auto& e = registry()[tex];
        e.texture = tex;
        e.scale   = scale;
        e.key     = key;
    }
    return tex;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// static helpers

void SpriteEx::setDefaultScale(int scale)
{
    g_defaultScale = clampScale(scale);
}

int SpriteEx::getDefaultScale()
{
    return g_defaultScale;
}

void SpriteEx::setScalerConfig(const xbrz::ScalerCfg& cfg)
{
    g_cfg = cfg;
}

const xbrz::ScalerCfg& SpriteEx::getScalerConfig()
{
    return g_cfg;
}

int SpriteEx::getXbrzScale(const Texture2D* texture)
{
    if (!texture)
        return 1;
    auto& r = registry();
    auto it = r.find(texture);
    return it == r.end() ? 1 : it->second.scale;
}

Texture2D* SpriteEx::getXbrzTexture(Image* image, std::string_view key, int scale)
{
    auto* cache = Director::getInstance()->getTextureCache();
    scale       = resolveScale(scale);
    if (!image || !image->getData())
        return nullptr;
    if (scale < kMinScale)
        return cache->addImage(image, key);

    const std::string xkey = std::format("{}@xbrz{}", key, scale);
    if (auto* cached = cache->getTextureForKey(xkey))
        return registerTexture(cached, scale, xkey);

    std::vector<uint32_t> src, trg;
    if (!toArgb(image, src))
    {
        AXLOGW("SpriteEx: {} has a pixel format xBRZ can't scale, using it unscaled", key);
        return cache->addImage(image, key);
    }
    const int w = image->getWidth(), h = image->getHeight();
    scaleParallel(scale, src, trg, w, h);

    // back to Axmol RGBA8; premultiplied again if the source was (Axmol premultiplies PNGs on load by default)
    const bool premul = image->hasPremultipliedAlpha();
    for (auto& p : trg)
    {
        p = swapRB(p);
        if (premul)
        {
            const uint32_t a = p >> 24;
            if (a != 255)
            {
                const uint32_t r = ((p & 0xFFu) * a + 127) / 255;
                const uint32_t g = (((p >> 8) & 0xFFu) * a + 127) / 255;
                const uint32_t b = (((p >> 16) & 0xFFu) * a + 127) / 255;
                p                = (a << 24) | (b << 16) | (g << 8) | r;
            }
        }
    }

    auto* scaled = new Image();
    Texture2D* tex = nullptr;
    if (scaled->initWithRawData(reinterpret_cast<const uint8_t*>(trg.data()), (ssize_t)(trg.size() * 4), w * scale,
                                h * scale, 8, premul))
        tex = cache->addImage(scaled, xkey);
    scaled->release();
    return tex ? registerTexture(tex, scale, xkey) : cache->addImage(image, key);
}

Texture2D* SpriteEx::getXbrzTexture(std::string_view filename, int scale)
{
    auto* cache = Director::getInstance()->getTextureCache();
    scale       = resolveScale(scale);
    if (filename.empty())
        return nullptr;
    if (scale < kMinScale)
        return cache->addImage(filename);

    const std::string full = FileUtils::getInstance()->fullPathForFilename(filename);
    if (full.empty())
        return nullptr;
    if (auto* cached = cache->getTextureForKey(std::format("{}@xbrz{}", full, scale)))
        return registerTexture(cached, scale, std::format("{}@xbrz{}", full, scale));

    auto* img      = new Image();
    Texture2D* tex = nullptr;
    if (img->initWithImageFile(full))
        tex = getXbrzTexture(img, full, scale);
    img->release();
    return tex ? tex : cache->addImage(filename);
}

void SpriteEx::removeUnusedXbrzTextures()
{
    auto* cache = Director::getInstance()->getTextureCache();
    auto& r     = registry();
    for (auto it = r.begin(); it != r.end();)
    {
        // references: registry + TextureCache = 2 -> no sprite uses it
        if (it->second.texture->getReferenceCount() <= 2)
        {
            const std::string key = it->second.key;
            it                    = r.erase(it);
            cache->removeTextureForKey(key);
        }
        else
            ++it;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// creation

SpriteEx* SpriteEx::create()
{
    auto* s = new SpriteEx();
    if (s->init())
    {
        s->autorelease();
        return s;
    }
    delete s;
    return nullptr;
}

SpriteEx* SpriteEx::create(std::string_view filename, int scale)
{
    auto* s            = new SpriteEx();
    s->_requestedScale = scale;
    if (s->initWithFile(filename))
    {
        s->autorelease();
        return s;
    }
    delete s;
    return nullptr;
}

SpriteEx* SpriteEx::create(std::string_view filename, const Rect& rectInOriginalPixels, int scale)
{
    auto* s            = new SpriteEx();
    s->_requestedScale = scale;
    if (s->initWithFile(filename, rectInOriginalPixels))
    {
        s->autorelease();
        return s;
    }
    delete s;
    return nullptr;
}

SpriteEx* SpriteEx::createWithTexture(Texture2D* texture)
{
    auto* s = new SpriteEx();
    if (s->initWithTexture(texture))
    {
        s->autorelease();
        return s;
    }
    delete s;
    return nullptr;
}

SpriteEx* SpriteEx::createWithTexture(Texture2D* texture, const Rect& rect, bool rotated)
{
    auto* s = new SpriteEx();
    if (s->initWithTexture(texture, rect, rotated))
    {
        s->autorelease();
        return s;
    }
    delete s;
    return nullptr;
}

SpriteEx* SpriteEx::createWithSpriteFrame(SpriteFrame* spriteFrame)
{
    auto* s = new SpriteEx();
    if (spriteFrame && s->initWithSpriteFrame(spriteFrame))
    {
        s->autorelease();
        return s;
    }
    delete s;
    return nullptr;
}

SpriteEx* SpriteEx::createWithSpriteFrameName(std::string_view spriteFrameName)
{
    auto* s = new SpriteEx();
    if (s->initWithSpriteFrameName(spriteFrameName))
    {
        s->autorelease();
        return s;
    }
    delete s;
    return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// overrides

int SpriteEx::requestedScale() const
{
    return resolveScale(_requestedScale);
}

bool SpriteEx::initWithFile(std::string_view filename)
{
    if (filename.empty())
        return false;
    _fileName = filename;
    auto* tex = getXbrzTexture(filename, requestedScale());
    return tex && initWithTexture(tex);
}

bool SpriteEx::initWithFile(std::string_view filename, const Rect& rect)
{
    if (filename.empty())
        return false;
    _fileName = filename;
    auto* tex = getXbrzTexture(filename, requestedScale());
    return tex && Sprite::initWithTexture(tex, rect, false);
}

bool SpriteEx::initWithTexture(Texture2D* texture)
{
    // full texture, but in original size: a scaled texture is factor times bigger than its picture
    Rect rect = Rect::zero;
    if (texture)
        rect.size = texture->getContentSize() / (float)getXbrzScale(texture);
    return Sprite::initWithTexture(texture, rect, false);
}

void SpriteEx::setTexture(std::string_view filename)
{
    if (_renderMode == RenderMode::POLYGON)
        _polyInfo.setFilename(""sv);
    _renderMode = RenderMode::QUAD;

    auto* tex = getXbrzTexture(filename, requestedScale());
    setTexture(tex);
    _unflippedOffsetPositionFromCenter = Vec2::zero;
    Rect rect                          = Rect::zero;
    if (tex)
        rect.size = tex->getContentSize() / (float)_xbrzScale;
    setTextureRect(rect);
}

void SpriteEx::setTexture(Texture2D* texture)
{
    // Sprite::initWithTexture() calls this before setTextureRect(), so the factor is known for the coordinates
    _xbrzScale = getXbrzScale(texture);
    Sprite::setTexture(texture);
}

void SpriteEx::setTextureCoords(const Rect& rectInPoints, V3F_T2F_C4B_Quad* outQuad)
{
    // batch-node sprites sample the batch node's texture, which carries its own factor
    const Texture2D* tex = (_renderMode == RenderMode::QUAD_BATCHNODE && _textureAtlas) ? _textureAtlas->getTexture()
                                                                                         : _texture;
    const float f        = (float)getXbrzScale(tex);
    if (f == 1.f)
    {
        Sprite::setTextureCoords(rectInPoints, outQuad);
        return;
    }
    const Rect scaled(rectInPoints.origin.x * f, rectInPoints.origin.y * f, rectInPoints.size.width * f,
                      rectInPoints.size.height * f);
    Sprite::setTextureCoords(scaled, outQuad);
}

}  // namespace ax
