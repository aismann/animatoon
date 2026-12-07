// Lost Labyrinth: Portals - Axmol port
// Draws a monster made in the monster editor (pb::mon::Model, see pb/MonsterModel.h) with ax::DrawNode only:
// dark outline strokes first, then every polygon as triangles (plus a stroke in its own colour that closes the
// hairline gaps between neighbouring polygons). Same box as the other creatures: 32 x 32, MainScene turns
// (top view) or mirrors (side view) it for the facing and bakes the frames like the spider (pb::CREATURE_CUSTOM).
#pragma once

#include "axmol/axmol.h"
#include "pb/MonsterModel.h"
#include "pb/Platform.h"

namespace custommonster
{
constexpr float kSize = pb::mon::kBox;

// free view of a mesh model (mesh editor preview): yaw turns around the up axis, pitch tilts the camera (radians)
struct MeshView
{
    float yaw   = 0.f;
    float pitch = 0.62f;
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1, mirror = flipped left/right
// Mesh models (View::Mesh, mesh editor) are rendered in 3D (Soft3D.h); `facing` (0 up .. 3 left) turns the model.
void draw(ax::DrawNode* d, const pb::mon::Model& m, pb::CreaturePose pose, float t, float alpha = 1.f,
          bool mirror = false, int facing = 0, const MeshView* view = nullptr);
}  // namespace custommonster
