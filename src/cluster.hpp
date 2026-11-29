#pragma once
// Grouping near-duplicate lines and keeping the best ones.
//
// The search finds many almost identical lines for one spot (anchors a few
// pixels apart). Two lines are neighbours when both ends are within
// radius_m of each other (trying both anchor orders). A cluster is a
// connected group of neighbours (DBSCAN with min_samples = 1). From each
// cluster, the best line for each metric in ClusterParams::keep is kept.

#include <string>
#include <vector>

#include "line.hpp"
#include "params.hpp"

namespace hlf {

struct ClusteredLine {
    Line line;
    int cluster = 0;                     // 0, 1, 2, ... in order of first appearance
    std::vector<std::string> best_for;   // metrics this line is the best of its cluster for
};

// Known metric names: "walkable", "score", "hmean", "height", "rigging_height".
bool is_known_metric(const std::string& name);

// Larger is better. "rigging_height": the line whose easier anchor is lowest to rig,
// i.e. -min(rigging1, rigging2).
double metric_value(const Line& l, const std::string& name);

// Max distance between corresponding ends, for the better of the two anchor orders.
double line_distance(const Line& a, const Line& b);

std::vector<ClusteredLine> cluster_lines(const std::vector<Line>& lines, const ClusterParams& p);

}  // namespace hlf
