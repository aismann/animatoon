// Lost Labyrinth: Portals - Axmol port
// 3D player character: a real 3D model (adventurer with boots, tunic, belt, cape, hair, sword and round
// shield), rendered with the software 3D renderer in Soft3D.h and drawn with ax::DrawNode only, like the 3D
// monsters. In a 32 x 32 box, looking towards +y (z = up), seen by the tilted Soft3D camera; the model itself
// is turned for the facing (pb::Cmd::Creature with id pb::CREATURE_PLAYER3D). Unisex on purpose.
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace player3dshape
{
constexpr float kSize = 32.f;

enum Variant
{
    VARIANT_ADVENTURER = 0,  // green tunic, red cape, brown leather
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
// variant = look + VARIANT_COUNT * facing (MainScene adds the facing and does not rotate the node)
//   CREATURE_IDLE  : breathes, shifts the weight, looks around now and then (loops)
//   CREATURE_RUN   : walks: legs and arms swing against each other, the cape flutters (loops)
//   CREATURE_FIGHT : raises the sword and strikes down in front (kPoseFight seconds)
//   CREATURE_DEAD  : falls backwards and stays lying, fading half out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
constexpr float kLoopIdle  = 6.0f;
constexpr float kLoopRun   = 0.6f;
}  // namespace player3dshape
