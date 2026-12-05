// Lost Labyrinth: Portals - Axmol port
// Animated zombie drawn only with ax::DrawNode, same system as SpiderShape:
// top-down in a 32 x 32 box, looking towards +y, MainScene rotates the node for the facing and bakes /
// redraws it (pb::Cmd::Creature with id pb::CREATURE_ZOMBIE).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace zombieshape
{
constexpr float kSize = 32.f;

// looks
enum Variant
{
    VARIANT_GREEN = 0,  // rotten green skin, torn blue-grey shirt
    VARIANT_PALE,       // grey-white skin, torn brown shirt
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
//   CREATURE_IDLE  : sways, head lolls, arms stretched forward bob, twitches, flies circle the head (loops)
//   CREATURE_RUN   : shambling walk, one foot drags, arms swing stiffly (loops)
//   CREATURE_FIGHT : lurches forward, grabs with both hands and bites (kPoseFight seconds), then idle
//   CREATURE_DEAD  : hit jolt, collapses flat, arms splay, dark pool, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
// The looping poses repeat exactly after these many seconds (all idle timings divide kLoopIdle), so
// MainScene can bake a fixed set of frames once (DrawNodeToSprite) and replay them as sprites.
constexpr float kLoopIdle = 6.0f;
constexpr float kLoopRun  = 0.54f;
}  // namespace zombieshape
