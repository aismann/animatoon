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

// web styles; STYLE_RANDOM lets the seed pick one
enum Style
{
    STYLE_RANDOM = -1,
    STYLE_ORB    = 0,  // round orb web with hub, spokes and capture spiral, anchored at the tile edges
    STYLE_CORNER,      // quarter web: fan of spokes + arcs from the hub into one quarter (the one with most room)
    STYLE_TATTERED,    // old torn orb web: missing threads, dangling broken spokes, dusty grey
    STYLE_COUNT
};

// style that is actually drawn for (style, seed)
int resolveStyle(int style, uint32_t seed);

// Draws one frame into `d` (clears it first). The web fills the box (0,0)..(tilesW*kTile, tilesH*kTile) in
// DrawNode coordinates and is always spun from the centre of tile (hubX, hubY) (counted from the top left tile):
// the hub of the orb webs, the tip of the corner fan. t = seconds (animation clock), alpha = overall opacity 0..1.
void draw(ax::DrawNode* d, uint32_t seed, int style, int tilesW, int tilesH, int hubX, int hubY, float t,
          float alpha = 1.f);

// Creates an empty DrawNode for draw(): anchor bottom left.
ax::DrawNode* create();
}  // namespace webshape
