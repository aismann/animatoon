// Lost Labyrinth: Portals - Axmol port
// Animated scorpion drawn only with ax::DrawNode, same system as SpiderShape:
// top-down in a 32 x 32 box, looking towards +y, MainScene rotates the node for the facing and redraws it
// every frame (pb::Cmd::Creature with id pb::CREATURE_SCORPION).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace scorpionshape
{
constexpr float kSize = 32.f;

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
//   CREATURE_IDLE  : tail sways over the back, pincers open and close, breathing (loops)
//   CREATURE_RUN   : 8-leg gait, tail bobbing, pincers held forward (loops)
//   CREATURE_FIGHT : pincers grab, tail strikes forward over the head (kPoseFight seconds), then idle
//   CREATURE_DEAD  : hit jolt, legs curl, tail goes limp and straight, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
// The looping poses repeat exactly after these many seconds (all idle timings divide kLoopIdle), so
// MainScene can bake a fixed set of frames once (DrawNodeToSprite) and replay them as sprites.
constexpr float kLoopIdle = 10.8f;
constexpr float kLoopRun  = 0.26f;
}  // namespace scorpionshape
