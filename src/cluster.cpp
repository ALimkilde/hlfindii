#include "cluster.hpp"

#include <algorithm>
#include <array>
#include <tuple>
#include <cmath>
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

std::vector<int> connected_groups(const std::vector<Line>& lines, double r, const std::vector<int>& joined) {
    const int n = static_cast<int>(lines.size());
    UnionFind uf(n);
    if (!joined.empty()) {
        std::unordered_map<int, int> first;   // joined value -> first line with it
        for (int i = 0; i < n; ++i)
            if (joined[i] >= 0)
                if (auto [it, added] = first.emplace(joined[i], i); !added) uf.join(i, it->second);
    }

    // Cells of side r/2 in (x1, y1, x2, y2), with the ends in a fixed order.
    // Lines in one cell are neighbours (ends within r/2 * sqrt 2), so dense
    // spots need no pairwise comparisons inside a cell.
    using Key = std::array<int, 4>;
    struct KeyHash {
        size_t operator()(const Key& k) const {
            size_t h = 0;
            for (int v : k) h = h * 1000003 ^ std::hash<int>()(v);
            return h;
        }
    };
    const double s = r / 2;
    auto cell = [s](double v) { return static_cast<int>(std::floor(v / s)); };
    std::unordered_map<Key, std::vector<int>, KeyHash> cells;
    for (int i = 0; i < n; ++i) {
        const Line& l = lines[i];
        const bool swap = std::tie(l.x1, l.y1) > std::tie(l.x2, l.y2);
        const Key k = swap ? Key{cell(l.x2), cell(l.y2), cell(l.x1), cell(l.y1)}
                           : Key{cell(l.x1), cell(l.y1), cell(l.x2), cell(l.y2)};
        cells[k].push_back(i);
    }
    for (const auto& [k, members] : cells)
        for (const int i : members) uf.join(i, members[0]);

    // Neighbours in other cells: the ends are within r, so each cell index
    // differs by at most 2, in the same end order or swapped.
    for (const auto& [k, members] : cells) {
        for (const Key& base : {k, Key{k[2], k[3], k[0], k[1]}}) {
            for (int o = 0; o < 625; ++o) {
                const Key nk{base[0] + o % 5 - 2, base[1] + o / 5 % 5 - 2, base[2] + o / 25 % 5 - 2, base[3] + o / 125 - 2};
                if (!(k < nk)) continue;   // each pair of cells once
                const auto it = cells.find(nk);
                if (it == cells.end() || uf.find(members[0]) == uf.find(it->second[0])) continue;
                [&] {
                    for (const int i : members)
                        for (const int j : it->second)
                            if (line_distance(lines[i], lines[j]) <= r) return uf.join(i, j);
                }();
            }
        }
    }

    std::vector<int> number(n, -1), out(n);
    int next = 0;
    for (int i = 0; i < n; ++i) {
        int& c = number[uf.find(i)];
        if (c < 0) c = next++;
        out[i] = c;
    }
    return out;
}

std::vector<ClusteredLine> keep_best(const std::vector<Line>& lines, const std::vector<int>& cluster, const ClusterParams& p) {
    for (const auto& name : p.keep)
        if (!is_known_metric(name)) throw std::invalid_argument("unknown cluster metric \"" + name + "\"");

    std::vector<std::vector<int>> members;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if (cluster[i] >= static_cast<int>(members.size())) members.resize(cluster[i] + 1);
        members[cluster[i]].push_back(i);
    }

    std::vector<ClusteredLine> out;
    for (int c = 0; c < static_cast<int>(members.size()); ++c) {
        std::vector<int> kept;   // indices into `lines`, parallel to the new entries of `out`
        const size_t first = out.size();
        for (const auto& name : p.keep) {
            // On a tie, the line with the smallest coordinates: the same whatever the order of the lines.
            const int best = *std::max_element(members[c].begin(), members[c].end(), [&](int a, int b) {
                const Line &la = lines[a], &lb = lines[b];
                return std::tuple(metric_value(la, name), -la.x1, -la.y1, -la.x2, -la.y2) <
                       std::tuple(metric_value(lb, name), -lb.x1, -lb.y1, -lb.x2, -lb.y2);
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

std::vector<ClusteredLine> cluster_lines(const std::vector<Line>& lines, const ClusterParams& p) {
    return keep_best(lines, connected_groups(lines, p.radius_m), p);
}

}  // namespace hlf
