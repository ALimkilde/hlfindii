#include <doctest/doctest.h>

#include <filesystem>
#include <random>
#include <set>

#include "cluster.hpp"
#include "search.hpp"

using namespace hlf;

namespace {

Line make(double x1, double y1, double x2, double y2, double walkable = 0, double hmean = 0) {
    Line l;
    l.x1 = x1, l.y1 = y1, l.x2 = x2, l.y2 = y2;
    l.walkable_m = walkable;
    l.hmean = hmean;
    return l;
}

ClusterParams keep(std::vector<std::string> metrics) {
    ClusterParams p;
    p.keep = std::move(metrics);
    return p;
}

}  // namespace

TEST_CASE("line_distance tries both anchor orders") {
    const Line a = make(0, 0, 100, 0);
    CHECK(line_distance(a, make(0, 10, 100, 0)) == 10);
    CHECK(line_distance(a, make(100, 0, 0, 10)) == 10);   // same line, anchors swapped
    CHECK(line_distance(a, make(0, 0, 100, 30)) == 30);   // only the second end moved
}

TEST_CASE("Near-duplicates form one cluster, distant lines their own") {
    const std::vector<Line> lines = {
        make(0, 0, 200, 0, 150),
        make(4, 4, 204, 0, 160),       // near the first
        make(200, 4, 0, 4, 140),       // same spot, anchors swapped
        make(1000, 0, 1200, 0, 100),   // elsewhere
    };
    const auto out = cluster_lines(lines, keep({"walkable"}));
    REQUIRE(out.size() == 2);
    CHECK(out[0].cluster == 0);
    CHECK(out[0].line.walkable_m == 160);   // best of the first three
    CHECK(out[1].cluster == 1);
    CHECK(out[1].line.x1 == 1000);
}

TEST_CASE("Only one end close is not enough") {
    const auto out = cluster_lines({make(0, 0, 200, 0), make(0, 0, 0, 200)}, keep({"walkable"}));
    CHECK(out.size() == 2);
}

TEST_CASE("Clusters chain through neighbours") {
    // Each line is 40 m from the next; the first and last are 120 m apart.
    const auto out = cluster_lines({make(0, 0, 200, 0), make(40, 0, 240, 0), make(80, 0, 280, 0), make(120, 0, 320, 0)},
                                   keep({"walkable"}));
    CHECK(out.size() == 1);
}

TEST_CASE("One line per metric, merged when the same line wins several") {
    const std::vector<Line> lines = {
        make(0, 0, 200, 0, 150, 5),
        make(4, 0, 204, 0, 100, 9),
    };
    auto out = cluster_lines(lines, keep({"walkable", "hmean"}));
    REQUIRE(out.size() == 2);
    CHECK(out[0].best_for == std::vector<std::string>{"walkable"});
    CHECK(out[1].best_for == std::vector<std::string>{"hmean"});

    out = cluster_lines(lines, keep({"walkable", "score", "hmean"}));   // scores tie: smallest x1 wins
    REQUIRE(out.size() == 2);
    CHECK(out[0].best_for == std::vector<std::string>{"walkable", "score"});
    out = cluster_lines({lines[1], lines[0]}, keep({"score"}));          // whatever the order
    REQUIRE(out.size() == 1);
    CHECK(out[0].line.x1 == 0);
}

TEST_CASE("Unknown metric is an error") {
    CHECK_THROWS_AS(cluster_lines({make(0, 0, 100, 0)}, keep({"bogus"})), std::invalid_argument);
}

TEST_CASE("Clustering the real benchmark spot") {
    const std::filesystem::path root = std::filesystem::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4";
    if (!std::filesystem::exists(root)) {
        MESSAGE("Danish tile data not found, skipping");
        return;
    }
    const Dataset ds = denmark(root, TileFormat::Lz4);
    const Window core{532800, 6178950, 532900, 6179050};
    const auto s = load_search_rasters(ds, core, SearchParams{}, AnchorParams{});
    const auto lines = search_block(s, core, SearchParams{}, LineModel{LineModelParams{}});
    const auto out = cluster_lines(lines, ClusterParams{});

    std::set<int> clusters;
    for (const auto& c : out) clusters.insert(c.cluster);
    MESSAGE(lines.size() << " lines -> " << clusters.size() << " clusters, " << out.size() << " kept");
    CHECK(clusters.size() < lines.size() / 5);
}

TEST_CASE("connected_groups matches pairwise clustering on dense lines") {
    // Lines scattered at random (singletons and chains) plus a dense spot, in both anchor orders.
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> pos(0, 3000), jitter(-30, 30);
    std::vector<Line> lines;
    for (int i = 0; i < 2000; ++i) {
        const bool dense = i % 4 == 0;
        const double x = dense ? 1500 + jitter(rng) : pos(rng), y = dense ? 1500 + jitter(rng) : pos(rng);
        Line l = make(x, y, x + 250 + jitter(rng), y + jitter(rng));
        if (i % 2) {
            std::swap(l.x1, l.x2);
            std::swap(l.y1, l.y2);
        }
        lines.push_back(l);
    }
    const double r = 50;
    const std::vector<int> fast = connected_groups(lines, r);

    // Reference: flood fill over all pairs.
    std::vector<int> ref(lines.size(), -1);
    int next = 0;
    for (size_t s = 0; s < lines.size(); ++s) {
        if (ref[s] >= 0) continue;
        std::vector<size_t> todo{s};
        ref[s] = next;
        while (!todo.empty()) {
            const size_t i = todo.back();
            todo.pop_back();
            for (size_t j = 0; j < lines.size(); ++j)
                if (ref[j] < 0 && line_distance(lines[i], lines[j]) <= r) ref[j] = next, todo.push_back(j);
        }
        ++next;
    }
    CHECK(fast == ref);   // both number clusters in order of first appearance
    MESSAGE(lines.size() << " lines, " << next << " clusters");
    CHECK(next > 100);   // a mix, not one big cluster

    // Lines already known to belong together are joined even when far apart.
    const std::vector<Line> two = {make(0, 0, 100, 0), make(5000, 0, 5100, 0)};
    CHECK(connected_groups(two, r) == std::vector<int>{0, 1});
    CHECK(connected_groups(two, r, {3, 3}) == std::vector<int>{0, 0});
}
