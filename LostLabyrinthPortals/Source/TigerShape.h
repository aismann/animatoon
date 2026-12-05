// Lost Labyrinth: Portals - Axmol port
// Animated tiger drawn only with ax::DrawNode, same system as SpiderShape:
// top-down in a 32 x 32 box, looking towards +y, MainScene rotates the node for the facing and bakes /
// redraws it (pb::Cmd::Creature with id pb::CREATURE_TIGER).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace tigershape
{
constexpr float kSize = 32.f;

// looks
enum Variant
{
    VARIANT_TIGER = 0,  // orange with black stripes
    VARIANT_WHITE,      // white tiger, dark grey stripes, blue eyes
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
//   CREATURE_IDLE  : breathing flanks, swaying tail, ear flicks, looks around, blinks (loops)
//   CREATURE_RUN   : gallop (body stretches and bunches), tail streams behind (loops)
//   CREATURE_FIGHT : crouches, pounces with raised claws and open jaws (kPoseFight seconds), then idle
//   CREATURE_DEAD  : hit jolt, slumps onto its side, legs splay, blood pool, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
// The looping poses repeat exactly after these many seconds (all idle timings divide kLoopIdle), so
// MainScene can bake a fixed set of frames once (DrawNodeToSprite) and replay them as sprites.
constexpr float kLoopIdle = 8.0f;
constexpr float kLoopRun  = 0.27f;
}  // namespace tigershape
