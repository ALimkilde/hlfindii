#pragma once
// Writing results to disk.

#include <filesystem>
#include <vector>

#include "cluster.hpp"
#include "projection.hpp"

namespace hlf {

// One row per line, with map coordinates and lat/lon (via `crs`) for both
// anchors and the midpoint. best_for is ';'-separated.
void write_csv(const std::vector<ClusteredLine>& lines, const TransverseMercator& crs,
               const std::filesystem::path& path);

}  // namespace hlf
