// Lost Labyrinth: Portals - Axmol port
// 3D ant: a real 3D model (head with mandibles and bent antennae, thorax, waist, big gaster, six long legs;
// the queen with four wings), rendered with the software 3D renderer in Soft3D.h and drawn with ax::DrawNode
// only, like Spider3DShape. In a 32 x 32 box, looking towards +y (z = up), seen by the tilted Soft3D camera;
// the model itself is turned for the facing (pb::Cmd::Creature with id pb::CREATURE_ANT3D).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace ant3dshape
{
constexpr float kSize = 32.f;

enum Variant
{
    VARIANT_WORKER = 0,  // red-brown giant ant
    VARIANT_QUEEN,       // ant queen: bigger, dark with a golden sheen, huge gaster, four wings ("queen" in the class)
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
// variant = look + VARIANT_COUNT * facing (MainScene adds the facing and does not rotate the node)
//   CREATURE_IDLE  : feels around with the antennae, turns the head, the gaster pulses; the queen's wings quiver
//   CREATURE_RUN   : tripod gait on six legs, antennae forward (loops)
//   CREATURE_FIGHT : rears up, mandibles open wide and snap, lunges; the gaster curls forward (kPoseFight s)
//   CREATURE_DEAD  : flips onto its back, legs and antennae curl, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
constexpr float kLoopIdle  = 6.0f;
constexpr float kLoopRun   = 0.6f;
}  // namespace ant3dshape
