#pragma once
// Running a complete search from a Config: split the area into blocks,
// search and cluster the blocks in parallel, then join the clusters that
// cross block borders.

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
    size_t raw_lines = 0;       // valid lines found, before clustering
    int blocks = 0;             // blocks in the area
    int blocks_with_data = 0;   // blocks that had at least one terrain tile
    int threads = 0;
    double load_s = 0;          // summed over threads: loading, downsampling, anchors
    double search_s = 0;        // summed over threads: prefilter and pair search
    double cluster_s = 0;       // summed over threads: clustering blocks, plus joining them
    double wall_s = 0;          // elapsed time of the whole run
};

struct RunResult {
    std::vector<ClusteredLine> lines;   // after clustering (all raw lines, cluster -1, if disabled)
    RunStats stats;
};

// progress(done, total) is called after each block, from worker threads (one at a time).
RunResult run_search(const Config& cfg, int threads, const std::function<void(int, int)>& progress = {});

}  // namespace hlf
