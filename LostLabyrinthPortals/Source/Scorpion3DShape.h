// Lost Labyrinth: Portals - Axmol port
// 3D scorpion: a real 3D model (segmented body, five tail segments arching over the back with a sting,
// pincers that open and close, eight legs), rendered with the software 3D renderer in Soft3D.h and drawn
// with ax::DrawNode only, like Spider3DShape. In a 32 x 32 box, looking towards +y (z = up), seen by the
// tilted Soft3D camera; the model itself is turned for the facing (pb::Cmd::Creature, pb::CREATURE_SCORPION3D).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace scorpion3dshape
{
constexpr float kSize = 32.f;

enum Variant
{
    VARIANT_BLACK = 0,  // glossy black scorpion with a reddish sting
    VARIANT_SAND,       // pale yellow desert scorpion
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
// variant = look + VARIANT_COUNT * facing (MainScene adds the facing and does not rotate the node)
//   CREATURE_IDLE  : the tail sways, the pincers open and close, it shifts on its legs (loops)
//   CREATURE_RUN   : eight-leg gait, pincers held forward, the tail bobs (loops)
//   CREATURE_FIGHT : pincers snap, the tail strikes forward over the head (kPoseFight seconds)
//   CREATURE_DEAD  : rolls over, the tail goes limp and straight, legs curl, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
constexpr float kLoopIdle  = 6.0f;
constexpr float kLoopRun   = 0.6f;
}  // namespace scorpion3dshape
