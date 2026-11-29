#pragma once
// Writing results to disk.

#include <filesystem>
#include <string>
#include <vector>

#include "cluster.hpp"
#include "config.hpp"
#include "projection.hpp"
#include "run.hpp"

namespace hlf {

// One row per line, with map coordinates and lat/lon (via `crs`) for both
// anchors and the midpoint. best_for is ';'-separated.
void write_csv(const std::vector<ClusteredLine>& lines, const TransverseMercator& crs,
               const std::filesystem::path& path);

// The lines as a JSON array of objects with the same fields as the CSV
// (best_for as a list of strings).
std::string lines_json(const std::vector<ClusteredLine>& lines, const TransverseMercator& crs);

// spots.json for the frontend: {"config": {...}, "stats": {...}, "lines": [...]}.
std::string spots_json(const Config& cfg, const RunResult& result);
void write_text(const std::string& text, const std::filesystem::path& path);

}  // namespace hlf
