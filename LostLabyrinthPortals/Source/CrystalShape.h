// Lost Labyrinth: Portals - Axmol port
// Crystal sentinel: a real 3D monster (triangle meshes with rotation, perspective, flat lighting and depth
// sorting), projected in software and drawn with ax::DrawNode only. So it works with the same system as
// SpiderShape: MainScene bakes the frames (DrawNodeToSprite) or redraws them, all draw modes, all platforms.
// In a 32 x 32 box, looking towards +y (z = up); the camera looks down at the floor tilted (kPitch),
// the model itself is turned for the facing so the light stays fixed (pb::Cmd::Creature, pb::CREATURE_CRYSTAL).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace crystalshape
{
constexpr float kSize = 32.f;

// looks
enum Variant
{
    VARIANT_AMETHYST = 0,  // violet core, pale violet shards
    VARIANT_ICE,           // ice blue core, white-blue shards ("ice" in the monster class)
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
// variant = look + VARIANT_COUNT * facing (MainScene adds the facing and does not rotate the node)
//   CREATURE_IDLE  : the core floats and spins, four shards orbit it at different heights, glow pulses (loops)
//   CREATURE_RUN   : leans forward, shards orbit faster and lower (loops)
//   CREATURE_FIGHT : core tips forward and flashes, the shards shoot forward and come back (kPoseFight seconds)
//   CREATURE_DEAD  : the core bursts into its faces, all pieces fall, bounce and fade (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
// looping poses repeat exactly after these many seconds (all timings divide them), see SpiderShape.h
constexpr float kLoopIdle = 6.0f;
constexpr float kLoopRun  = 0.6f;
}  // namespace crystalshape
