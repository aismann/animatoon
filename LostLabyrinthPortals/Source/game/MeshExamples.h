// Lost Labyrinth: Portals - example models of the mesh editor (3D monsters from solids, pb::mon::Model with
// View::Mesh). Besides the stone golem and the floating eye these rebuild the built-in 3D shapes (player,
// spiders, ant lion, scorpion, crystal) from boxes, spheres, cylinders and pyramids with parts and
// animations, so they can be loaded, changed and saved as own monsters. Pure game code (no Axmol), also
// used by the tests.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>

#include "pb/MonsterModel.h"

namespace ll::meshex
{
// helpers for building models in code
uint32_t argb(int r, int g, int b);
int addPart(pb::mon::Model& m, const std::string& name, pb::mon::Role role, int parent, float px, float py, float pz,
            int side = 0);
void addSolid(pb::mon::Model& m, pb::mon::Prim prim, int part, float x, float y, float z, float sx, float sy,
              float sz, uint32_t color, float taper = 1.f, int detail = 8);
void wave(pb::mon::Model& m, int pose, int part, pb::mon::Channel ch, float amp, int cycles, float phase = 0.f);
void keys(pb::mon::Model& m, int pose, int part, pb::mon::Channel ch, std::initializer_list<pb::mon::Key> ks);
void grow(pb::mon::Model& m, float f);  // scales the whole model (solids, pivots, moving tracks)

// the examples: count(), their names (English / German) and the model itself (name = file name suggestion)
int count();
std::string nameEn(int i);
std::string nameDe(int i);
pb::mon::Model make(int i);
}  // namespace ll::meshex
