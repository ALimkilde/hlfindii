#pragma once
// Running a complete search from a Config: split the area into blocks,
// search the blocks in parallel, then cluster all lines together.

#include <functional>
#include <vector>

#include "cluster.hpp"
#include "config.hpp"
#include "line.hpp"
#include "mosaic.hpp"

namespace hlf {

// Square blocks of `size` covering the window, row by row from the south-west.
// Edge blocks are cut off at the window.
std::vector<Window> split_into_blocks(const Window& area, double size);

struct RunStats {
    int blocks = 0;             // blocks in the area
    int blocks_with_data = 0;   // blocks that had at least one terrain tile
    int threads = 0;
    double load_s = 0;          // summed over threads: loading, downsampling, anchors
    double search_s = 0;        // summed over threads: prefilter and pair search
    double cluster_s = 0;
    double wall_s = 0;          // elapsed time of the whole run
};

struct RunResult {
    std::vector<Line> raw;              // every valid line, in block order
    std::vector<ClusteredLine> lines;   // after clustering (all raw lines, cluster -1, if disabled)
    RunStats stats;
};

// progress(done, total) is called after each block, from worker threads (one at a time).
RunResult run_search(const Config& cfg, int threads, const std::function<void(int, int)>& progress = {});

}  // namespace hlf
