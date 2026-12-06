// Lost Labyrinth: Portals - Axmol port
// 3D ant lion: a real 3D model (wide bristly abdomen, small head with huge sickle jaws, six short legs),
// rendered with the software 3D renderer in Soft3D.h and drawn with ax::DrawNode only, like Spider3DShape.
// In a 32 x 32 box, looking towards +y (z = up), seen by the tilted Soft3D camera; the model itself is
// turned for the facing so the light stays fixed (pb::Cmd::Creature with id pb::CREATURE_ANTLION3D).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace antlion3dshape
{
constexpr float kSize = 32.f;

enum Variant
{
    VARIANT_SAND = 0,  // sandy brown with dark spots, dark red jaws
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
// variant = look + VARIANT_COUNT * facing (MainScene adds the facing and does not rotate the node)
//   CREATURE_IDLE  : jaws open and close slowly, the abdomen breathes, now and then it flicks sand (loops)
//   CREATURE_RUN   : scuttles on six legs (tripod gait), the body wobbles (loops)
//   CREATURE_FIGHT : jaws wide open, lunges and snaps them shut (kPoseFight seconds)
//   CREATURE_DEAD  : flips onto its back, legs and jaws curl up, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
constexpr float kLoopIdle  = 6.0f;
constexpr float kLoopRun   = 0.6f;
}  // namespace antlion3dshape
