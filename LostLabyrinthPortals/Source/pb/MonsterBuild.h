// Lost Labyrinth: Portals - turns an image into a monster model (no Axmol in here)
//
// buildFromImage():
//   1. orientation (flip / quarter turns), scale down to the working resolution (TraceParams::detail)
//   2. transparency: alpha channel, or the background colour of the corners flood-filled from the border
//   3. colours: k-means into TraceParams::colors clusters, specks merged into their neighbours
//   4. AutoRig ("the small AI"): distance transform -> thick core = body; what sticks out are appendages.
//      Their position / direction / shape relative to the body decides head, tail, legs (side + gait order),
//      wings, arms, antennae; long bodies without legs become worm segments, round ones a blob.
//      Every appendage overlaps the body a little, so no gap opens when it turns.
//   5. contours per colour and part (crack following, holes only where the background shows through),
//      Douglas-Peucker + Chaikin, ear clipping (Model::triangulate)
//   6. generateAnimations(): idle / run / fight / dead from the parts' roles and the body type
//   7. suggestBehavior() / suggestStats(): behaviour AI and monster stats that fit the shape
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "pb/MonsterModel.h"

namespace pb::mon
{

struct Image
{
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // w * h * 4, rows top to bottom
};

struct BuildInfo
{
    int colors = 0, parts = 0, polys = 0, triangles = 0;
    int workW = 0, workH = 0;
    std::string bodyType;
    std::vector<std::string> notes;  // what AutoRig found (English, for the editor's status line)
};

// Replaces polygons, parts, animations and bodyType of `m` (keeps name, image, game stats, behaviour,
// trace params). Returns false if the image has no visible pixels.
bool buildFromImage(const Image& img, Model& m, BuildInfo* info = nullptr);

// Fresh idle / run / fight / dead tracks for the parts' roles (replaces all tracks).
void generateAnimations(Model& m);

// Behaviour AI / stats that suit the shape (body type, legs, wings, size).
BehaviorCfg suggestBehavior(const Model& m);
void suggestStats(Model& m);

// Model area covered by polygons, 0..1 of the 32 x 32 box (approx.).
float coverage(const Model& m);

}  // namespace pb::mon
