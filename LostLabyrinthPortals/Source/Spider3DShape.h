// Lost Labyrinth: Portals - Axmol port
// 3D spider: a real 3D model (faceted body, eight jointed legs with procedural gait, fangs, pedipalps),
// rendered with the software 3D renderer in Soft3D.h and drawn with ax::DrawNode only, like CrystalShape.
// In a 32 x 32 box, looking towards +y (z = up), seen by the tilted Soft3D camera; the model itself is
// turned for the facing so the light stays fixed (pb::Cmd::Creature with id pb::CREATURE_SPIDER3D).
#pragma once

#include "axmol/axmol.h"
#include "pb/Platform.h"

namespace spider3dshape
{
constexpr float kSize = 32.f;

// looks
enum Variant
{
    VARIANT_HUNTER = 0,  // brown hunting spider with a pale mark on the abdomen, red eyes
    VARIANT_PALE,        // pale cave spider, bone white with grey legs ("pale" in the monster class)
    VARIANT_GIANT,       // giant spider: big, dark grey-brown, hairy legs with pale bands
    VARIANT_TARANTULA,   // tarantula: thick, hairy, dark brown legs with orange knee bands, matt
    VARIANT_WIDOW,       // black widow: glossy black, round abdomen with a red hourglass, long thin legs
    VARIANT_QUEEN,       // spider queen: violet, huge abdomen, golden crown of spikes on the head
    VARIANT_COUNT
};

// pose = pb::CreaturePose, t = seconds since the pose started, alpha 0..1
// variant = look + VARIANT_COUNT * facing (MainScene adds the facing and does not rotate the node)
//   CREATURE_IDLE  : breathes, sways, pedipalps feel around, now and then a leg twitches (loops)
//   CREATURE_RUN   : alternating four-leg gait, knees lift, the body bobs (loops)
//   CREATURE_FIGHT : rears up, lifts the front legs, lunges and strikes with the fangs (kPoseFight seconds)
//   CREATURE_DEAD  : flips onto its back, the legs curl up, fades out (kPoseDead seconds)
void draw(ax::DrawNode* d, int variant, pb::CreaturePose pose, float t, float alpha = 1.f);

constexpr float kPoseFight = 0.6f;
constexpr float kPoseDead  = 2.4f;
// looping poses repeat exactly after these many seconds (all timings divide them), see SpiderShape.h
constexpr float kLoopIdle = 6.0f;
constexpr float kLoopRun  = 0.6f;
}  // namespace spider3dshape
