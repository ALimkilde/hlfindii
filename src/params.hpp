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

// The highline itself: how deep a walker, a leash fall and a backup fall reach
// below the lower anchor. Fitted to hlsimii simulations, one row per rigging
// band (pinktube, nylon, joker, y2k + joker, y2k, long y2k); see
// docs/height_rule.md and hl_model.hpp.
struct LineModelParams {
    std::vector<double> band_from_m = {0, 50, 70, 160, 250, 700};   // band starts at this length
    std::vector<double> sag_ratio = {0.0978, 0.0906, 0.0762, 0.0589, 0.0550, 0.0551};   // walker depth at mid-span / L
    std::vector<double> backup_b0_m = {-0.81, -0.52, 4.82, 7.56, 10.58, 14.85};   // backup fall at mid-span,
    std::vector<double> backup_b1 = {0.0376, 0.0485, 0.0162, 0.0085, 0.0033, -0.0035};   // beyond the leash fall: b0 + b1 L
    double walk_shape = 0.3;          // fullness of the walker profile (0: parabola)
    double backup_shape = 1.5;        // fullness of the backup fall profile
    double leash_clearance_m = 4.4;   // leash fall: feet this far below the walker's ring
    double walk_clearance_m = 1;      // walker on the line: nothing may be closer than this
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
