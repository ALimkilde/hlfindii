#pragma once
// Finding highlines in one block of the map.
//
// A line belongs to the block that contains its midpoint, so the rasters for
// a block cover the block plus max_length/2 on every side, and no line is
// found twice by neighbouring blocks.

#include <vector>

#include "dataset.hpp"
#include "hl_model.hpp"
#include "line.hpp"
#include "mosaic.hpp"
#include "params.hpp"
#include "raster.hpp"

namespace hlf {

// The rasters the search works on, all at search resolution and the same size.
struct SearchRasters {
    Raster<float> terrain;   // block mean of DTM
    Raster<float> surface;   // block max of DSM (equal to terrain where there is no DSM)
    Raster<float> anchor;    // where an anchor can sit, see anchors.hpp
};

// Load and prepare the rasters for the block `core` (padding is added here).
SearchRasters load_search_rasters(const Dataset& ds, const Window& core, const SearchParams& sp,
                                  const AnchorParams& ap);

// All valid lines whose midpoint lies in `core` (half-open: [min, max)).
// Uses the prefilter (prefilter.hpp) to search only where lines are possible.
std::vector<Line> search_block(const SearchRasters& s, const Window& core, const SearchParams& sp,
                               const LineModel& model);

// Same result as search_block, by trying every pixel pair. Slow; it is the
// reference that search_block is tested against.
std::vector<Line> search_block_brute_force(const SearchRasters& s, const Window& core, const SearchParams& sp,
                                           const LineModel& model);

}  // namespace hlf
