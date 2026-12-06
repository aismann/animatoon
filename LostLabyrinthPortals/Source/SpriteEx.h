/****************************************************************************
 SpriteEx - ax::Sprite whose textures are upscaled with xBRZ before they go
 into the TextureCache.

 xBRZ sources: Source/xbrz/ (copy of D:\_git\_myAmolHubs\externals\xBRZ\src,
 xBRZ 1.9, GPL-3.0 - see Source/xbrz/License.txt).

 How it works
 ------------
 - SpriteEx::create("monster.png") loads the PNG into an ax::Image, runs
   xbrz::scale() on the pixels (factor 2..6, default 2) and adds the result
   to the TextureCache under the key "<full path>@xbrz<N>". The next sprite
   with the same file and factor reuses that cached texture, so xBRZ runs
   once per image.
 - The sprite keeps the ORIGINAL size: a 32x32 PNG scaled with factor 3
   gives a 96x96 texture, but the sprite is still 32x32 points. Rects
   (create(file, rect), setTextureRect, sprite frames on that texture) are
   given in original pixels as before. So SpriteEx is a drop-in replacement
   for Sprite; it only looks sharper when it is drawn enlarged.
 - Textures that were not made by SpriteEx (setTexture(Texture2D*), sprite
   frames of normal sheets) are shown 1:1 like a plain Sprite.

 Example
 -------
     auto* s = ax::SpriteEx::create("graphics/monster.png");      // factor 2
     auto* b = ax::SpriteEx::create("graphics/boss.png", 4);      // factor 4
     auto* t = ax::SpriteEx::getXbrzTexture("graphics/sheet.png"); // texture only
     auto* f = ax::SpriteEx::createWithTexture(t, ax::Rect(0, 0, 32, 32));

     // an image you prepared yourself (e.g. colour-keyed), cached under key:
     auto* k = ax::SpriteEx::getXbrzTexture(image, "graphics/sheet.png#keyed", 3);
 ****************************************************************************/
#pragma once

#include "axmol/axmol.h"
#include "xbrz/xbrz_config.h"

namespace ax
{

class SpriteEx : public Sprite
{
public:
    static constexpr int kMinScale = 2;
    static constexpr int kMaxScale = 6;  // xbrz::SCALE_FACTOR_MAX

    // scale <= 0 means "use getDefaultScale()"; scale 1 means "no xBRZ" (behaves like Sprite)
    static SpriteEx* create();
    static SpriteEx* create(std::string_view filename, int scale = 0);
    static SpriteEx* create(std::string_view filename, const Rect& rectInOriginalPixels, int scale = 0);
    static SpriteEx* createWithTexture(Texture2D* texture);
    static SpriteEx* createWithTexture(Texture2D* texture, const Rect& rect, bool rotated = false);
    static SpriteEx* createWithSpriteFrame(SpriteFrame* spriteFrame);
    static SpriteEx* createWithSpriteFrameName(std::string_view spriteFrameName);

    // Returns the xBRZ-scaled texture of a file (loads, scales and caches it on first use).
    // Returns the normal texture when scale is 1 or the image format can't be scaled.
    // cellW/cellH > 0: the image is a sheet of cells (tiles, animation frames) and every cell is scaled on its
    // own, so xBRZ doesn't blend the edge of one tile into its neighbour.
    static Texture2D* getXbrzTexture(std::string_view filename, int scale = 0, int cellW = 0, int cellH = 0);
    // Same for an image you already have; key is the TextureCache key (the "@xbrzN" suffix is added).
    static Texture2D* getXbrzTexture(Image* image, std::string_view key, int scale = 0, int cellW = 0, int cellH = 0);

    // Factor a texture was scaled with: 1 for normal textures.
    static int getXbrzScale(const Texture2D* texture);

    static void setDefaultScale(int scale);  // clamped to 1..6, default 2
    static int getDefaultScale();

    // xBRZ tuning (colour tolerance etc.); affects textures created afterwards
    static void setScalerConfig(const xbrz::ScalerCfg& cfg);
    static const xbrz::ScalerCfg& getScalerConfig();

    // Drops the xBRZ textures no sprite uses any more (from the registry and the TextureCache).
    static void removeUnusedXbrzTextures();

    // Factor of the texture this sprite shows right now
    int getXbrzScale() const { return _xbrzScale; }

    // ---- Sprite overrides ----
    using Sprite::initWithFile;
    using Sprite::initWithTexture;
    using Sprite::setTexture;

    bool initWithFile(std::string_view filename) override;
    bool initWithFile(std::string_view filename, const Rect& rect) override;
    bool initWithTexture(Texture2D* texture) override;
    void setTexture(std::string_view filename) override;
    void setTexture(Texture2D* texture) override;

    SpriteEx() = default;
    ~SpriteEx() override = default;

protected:
    using Sprite::setTextureCoords;
    // rects stay in original pixels; only the texture coordinates are mapped onto the scaled texture
    void setTextureCoords(const Rect& rectInPoints, V3F_T2F_C4B_Quad* outQuad) override;

    int requestedScale() const;

    int _requestedScale = 0;  // 0 = default
    int _xbrzScale      = 1;
};

}  // namespace ax
