#include "cluster.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <unordered_map>

namespace hlf {

bool is_known_metric(const std::string& name) {
    return name == "walkable" || name == "score" || name == "hmean" || name == "height" || name == "rigging_height";
}

double metric_value(const Line& l, const std::string& name) {
    if (name == "walkable") return l.walkable_m;
    if (name == "score") return l.score;
    if (name == "hmean") return l.hmean;
    if (name == "height") return l.height;
    if (name == "rigging_height") return -std::min(l.rigging1, l.rigging2);
    throw std::invalid_argument("unknown cluster metric \"" + name + "\"");
}

double line_distance(const Line& a, const Line& b) {
    auto d = [](double x1, double y1, double x2, double y2) { return std::hypot(x1 - x2, y1 - y2); };
    const double same = std::max(d(a.x1, a.y1, b.x1, b.y1), d(a.x2, a.y2, b.x2, b.y2));
    const double swapped = std::max(d(a.x1, a.y1, b.x2, b.y2), d(a.x2, a.y2, b.x1, b.y1));
    return std::min(same, swapped);
}

namespace {

struct UnionFind {
    std::vector<int> parent;
    explicit UnionFind(int n) : parent(n) { std::iota(parent.begin(), parent.end(), 0); }
    int find(int i) {
        while (parent[i] != i) i = parent[i] = parent[parent[i]];
        return i;
    }
    void join(int a, int b) { parent[find(a)] = find(b); }
};

}  // namespace

std::vector<ClusteredLine> cluster_lines(const std::vector<Line>& lines, const ClusterParams& p) {
    for (const auto& name : p.keep)
        if (!is_known_metric(name)) throw std::invalid_argument("unknown cluster metric \"" + name + "\"");

    const int n = static_cast<int>(lines.size());
    const double r = p.radius_m;

    // Neighbours have midpoints within r, so only lines in neighbouring grid cells need comparing.
    auto cell_of = [r](double v) { return static_cast<int64_t>(std::floor(v / r)); };
    auto key = [](int64_t cx, int64_t cy) { return (cx << 32) ^ (cy & 0xffffffff); };
    std::unordered_map<int64_t, std::vector<int>> grid;
    for (int i = 0; i < n; ++i) grid[key(cell_of(lines[i].mid_x()), cell_of(lines[i].mid_y()))].push_back(i);

    UnionFind uf(n);
    for (int i = 0; i < n; ++i) {
        const int64_t cx = cell_of(lines[i].mid_x()), cy = cell_of(lines[i].mid_y());
        for (int64_t dx = -1; dx <= 1; ++dx)
            for (int64_t dy = -1; dy <= 1; ++dy) {
                const auto it = grid.find(key(cx + dx, cy + dy));
                if (it == grid.end()) continue;
                for (const int j : it->second)
                    if (j > i && line_distance(lines[i], lines[j]) <= r) uf.join(i, j);
            }
    }

    // Number clusters in order of first appearance and collect their members.
    std::vector<int> cluster_of_root(n, -1);
    std::vector<std::vector<int>> members;
    for (int i = 0; i < n; ++i) {
        int& c = cluster_of_root[uf.find(i)];
        if (c < 0) {
            c = static_cast<int>(members.size());
            members.emplace_back();
        }
        members[c].push_back(i);
    }

    std::vector<ClusteredLine> out;
    for (int c = 0; c < static_cast<int>(members.size()); ++c) {
        std::vector<int> kept;   // indices into `lines`, parallel to the new entries of `out`
        const size_t first = out.size();
        for (const auto& name : p.keep) {
            const int best = *std::max_element(members[c].begin(), members[c].end(), [&](int a, int b) {
                return metric_value(lines[a], name) < metric_value(lines[b], name);
            });
            const auto it = std::find(kept.begin(), kept.end(), best);
            if (it != kept.end()) {   // already kept for another metric
                out[first + (it - kept.begin())].best_for.push_back(name);
            } else {
                kept.push_back(best);
                out.push_back({lines[best], c, {name}});
            }
        }
    }
    return out;
}

}  // namespace hlf
