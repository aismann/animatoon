// Lost Labyrinth: Portals - Axmol port
// Animated ant lion (larva) drawn only with ax::DrawNode, same system as SpiderShape:
// top-down in a 32 x 32 box, looking towards +y, MainScene rotates the node for the facing and redraws it
// every frame (pb::Cmd::Creature with id pb::CREATURE_ANTLION).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace antlionshape
{
constexpr float kSize = 32.f;

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
//   CREATURE_IDLE  : breathing abdomen, slowly snapping jaws, head twitches (loops)
//   CREATURE_RUN   : tripod gait, body wiggle, sand puffs (loops)
//   CREATURE_FIGHT : jaws wide open, lunge, snap shut (kPoseFight seconds), then idle
//   CREATURE_DEAD  : hit jolt, legs curl, jaws go limp, ichor, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
// The looping poses repeat exactly after these many seconds (all idle timings divide kLoopIdle), so
// MainScene can bake a fixed set of frames once (DrawNodeToSprite) and replay them as sprites.
constexpr float kLoopIdle = 11.2f;
constexpr float kLoopRun  = 0.25f;
}  // namespace antlionshape
