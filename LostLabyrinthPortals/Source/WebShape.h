// Lost Labyrinth: Portals - Axmol port
// Spider web drawn only with ax::DrawNode (no sprite sheet). A web covers tilesW x tilesH map tiles
// (each tile 32 x 32 units); the shape is generated from a seed, so every web looks different but the
// same seed always gives the same web. MainScene redraws it every frame (it sways a little and dew drops
// glint), see pb::Cmd::Web.
#pragma once

#include <cstdint>

#include "axmol/axmol.h"

namespace webshape
{
constexpr float kTile = 32.f;  // one map tile in DrawNode units
// the animation (breeze, swinging threads, dew glints) repeats exactly every kLoop seconds, so MainScene can
// bake a fixed set of frames once (DrawNodeToSprite) and replay them as sprites
constexpr float kLoop = 16.f;

// web styles; STYLE_RANDOM lets the seed pick one
enum Style
{
    STYLE_RANDOM = -1,  // orb or tattered, from the seed
    STYLE_ORB    = 0,  // round orb web with hub, spokes and capture spiral, anchored at the tile edges
    STYLE_CORNER,      // quarter web: fan of spokes + arcs from the hub (centre) into one quarter of the box
    STYLE_TATTERED,    // old torn orb web: missing threads, dangling broken spokes, dusty grey
    STYLE_COUNT
};

// style that is actually drawn for (style, seed)
int resolveStyle(int style, uint32_t seed);

// Draws one frame into `d` (clears it first). The web fills the box (0,0)..(tilesW*kTile, tilesH*kTile) in
// DrawNode coordinates and is always spun from the centre of the box (hub of the orb webs, tip of the corner fan);
// the game centres the box on the middle of the selected field. t = seconds (animation clock), alpha = opacity 0..1.
// hubDx / hubDy move the hub away from the centre (units: 32 = one tile, +x right, +y down like the map).
// thickness: threads 0 thin, 1 medium (default), 2 thick.
void draw(ax::DrawNode* d, uint32_t seed, int style, int tilesW, int tilesH, float t, float alpha = 1.f,
          float hubDx = 0.f, float hubDy = 0.f, int thickness = 1);

// line width factor of the thickness levels (thin 1, medium, thick)
float thicknessScale(int thickness);

// Creates an empty DrawNode for draw(): anchor bottom left.
ax::DrawNode* create();
}  // namespace webshape
