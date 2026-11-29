#pragma once
// Where an anchor can sit.
//
// Trees are what sticks up above the terrain: tree = max(surface, terrain) - terrain.
// An anchor can be placed up a tree:
//   anchor = terrain + min(max_tree_fraction * tree, max_tree_anchor_m)

#include "params.hpp"
#include "raster.hpp"

namespace hlf {

// terrain and surface must have the same size. NaN terrain gives NaN; NaN
// surface counts as "no tree".
Raster<float> anchor_heights(const Raster<float>& terrain, const Raster<float>& surface, const AnchorParams& p);

}  // namespace hlf
