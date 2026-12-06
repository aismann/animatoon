// Lost Labyrinth: Portals - Axmol port
// Body outline of the character info screen, drawn with ax::DrawNode instead of graphics/Body.png.
// The geometry was traced from Body.png (379 x 811 px), so the proportions match the old image exactly:
// a point (x, y) of the image is (x, kBodyHeight - y) here (DrawNode is y-up, origin bottom-left).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace bodyshape
{
constexpr float kBodyWidth  = pb::BODY_SHAPE_W;  // 379, same as Body.png
constexpr float kBodyHeight = pb::BODY_SHAPE_H;  // 811

// Clean: the outline traced from Body.png, Sketch: the same outline as a detailed pencil sketch,
// Unisex: a simple neutral figure (no anatomy details) drawn as a loose pencil sketch
enum class BodyStyle { Clean, Sketch, Unisex };
constexpr BodyStyle kBodyStyle = BodyStyle::Unisex;

// Draws the figure into `d` in image units (0..kBodyWidth x 0..kBodyHeight). Scale the node to place it.
// background = true fills the image rectangle white first, like the old opaque blit of Body.png.
void draw(ax::DrawNode* d, bool background = true);

// Creates a DrawNode with the figure, anchor bottom-left, content size kBodyWidth x kBodyHeight.
ax::DrawNode* create(bool background = true);
}  // namespace bodyshape
