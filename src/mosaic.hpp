#pragma once
// Assembling one raster for an arbitrary map window from the tiles that cover it.
// The window can be any size: a single tile plus padding, or a large region.

#include <vector>

#include "dataset.hpp"
#include "raster.hpp"

namespace hlf {

// Map rectangle in metres.
struct Window {
    double x_min = 0, y_min = 0;
    double x_max = 0, y_max = 0;
};

// Ids of all tiles that overlap the window (whether or not they exist on disk).
std::vector<TileId> tiles_in(const Dataset& ds, const Window& w);

// Raster covering the window at the dataset's native pixel size. The window is
// expanded outwards to whole pixels. Areas without tile data are NaN.
Raster<float> load_window(const Dataset& ds, Layer layer, const Window& w);

}  // namespace hlf
