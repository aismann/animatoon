// Lost Labyrinth: Portals - Axmol port
// Animated spider monster drawn only with ax::DrawNode (no sprite sheet).
// The spider is drawn top-down in a 32 x 32 box (one map tile), looking towards +y (up in DrawNode
// coordinates). MainScene rotates the node for the facing and redraws it every frame (see pb::Cmd::Creature).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace spidershape
{
constexpr float kSize = 32.f;  // native box, same as a map tile

// colour schemes / builds, picked by the game from the monster type (see creature_variant in Monster.cpp)
enum Variant
{
    VARIANT_GIANT = 0,  // Riesenspinne: amber, chevrons
    VARIANT_QUEEN,      // Spinnenkoenigin: black with golden bands, bigger
    VARIANT_TARANTULA,  // Tarantel: hairy, orange striped legs
    VARIANT_WIDOW,      // Schwarze Witwe: black, red hourglass, long thin legs
    VARIANT_COUNT
};

// Draws one frame into `d` (clears it first). pose = pb::CreaturePose, t = seconds since the pose started,
// alpha = overall opacity 0..1.
//   CREATURE_IDLE  : breathing abdomen, slow leg shifting, twitching palps (loops)
//   CREATURE_RUN   : alternating tetrapod gait, body bob (loops)
//   CREATURE_FIGHT : rears up, lunges forward and bites (kPoseFight seconds), then falls back to idle
//   CREATURE_DEAD  : hit jolt, legs curl up, ichor splat, fades out (kPoseDead seconds), then stays invisible
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
// The looping poses repeat exactly after these many seconds (all idle timings divide kLoopIdle), so
// MainScene can bake a fixed set of frames once (DrawNodeToSprite) and replay them as sprites.
constexpr float kLoopIdle = 7.2f;
constexpr float kLoopRun  = 0.27f;

// Creates an empty DrawNode set up for draw(): anchor in the middle, content size kSize x kSize.
ax::DrawNode* create();
}  // namespace spidershape
