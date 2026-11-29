#pragma once
// All tunable search parameters, as plain structs with default values.
// Algorithm modules take the struct they need; config.cpp reads/writes them.
// Defaults follow the old HLFinder config.py.

#include <string>
#include <vector>

namespace hlf {

struct SearchParams {
    double px_m = 4;              // search resolution (multiple of the tile pixel size)
    double min_length_m = 60;
    double max_length_m = 500;
    double min_score = 0.5;       // minimum walkable fraction of a line
};

// The highline itself: how much it sags and how much space it needs below it.
// Depths are measured down from the height of the lower anchor. At distance d
// from an anchor the line hangs  sag(d) = 4 * sag_ratio * d * (L - d) / L
// metres down (a parabola with maximum sag_ratio * L at the middle).
// See hl_model.hpp.
struct LineModelParams {
    double sag_ratio = 0.08;
    double mid_clearance_m = 8;       // required drop at the midpoint, beyond the sag
    double walk_clearance_m = 1;      // walker on the line: nothing may be closer than this
    double leash_clearance_m = 5;     // leash fall: surface must be this far below the sagged line
    double backup_clearance_m = 8.5;  // backup fall: terrain must be this far below the sagged line
    double obstacle_free_m = 10;      // obstacles within this distance of an anchor are ignored
};

// Anchors may be placed up a tree: anchor height = terrain + min(fraction * tree, max).
struct AnchorParams {
    double max_tree_anchor_m = 5;
    double max_tree_fraction = 0.5;
};

struct ClusterParams {
    bool enabled = true;          // false: keep every raw line
    double radius_m = 50;
    // Which line to keep per cluster; one line is kept for each metric.
    std::vector<std::string> keep = {"walkable", "rigging_height", "hmean"};
};

}  // namespace hlf
