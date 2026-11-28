#pragma once
// Loading a single elevation tile from disk.
//
// Both formats store uint16 = height in decimetres, 0 = no data. The loaded
// raster holds heights in metres, with NaN where there is no data.

#include <optional>

#include "dataset.hpp"
#include "raster.hpp"

namespace hlf {

// Returns nullopt if the tile does not exist; throws std::runtime_error if it
// exists but cannot be read.
std::optional<Raster<float>> load_tile(const Dataset& ds, Layer layer, TileId id);

}  // namespace hlf
