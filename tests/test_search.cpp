#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <filesystem>

#include "anchors.hpp"
#include "search.hpp"

using namespace hlf;

namespace {

// 400 x 400 m of flat ground (10 m) at 4 m pixels, with two single-pixel
// "towers" of 40 m on row 50, at columns 20 and 45: 100 m apart.
SearchRasters two_towers() {
    SearchRasters s;
    s.terrain = Raster<float>(100, 100, GeoRef{0, 400, 4}, 10.0f);
    s.terrain(50, 20) = 40;
    s.terrain(50, 45) = 40;
    s.surface = s.terrain;
    s.anchor = s.terrain;
    return s;
}

const Window everything{0, 0, 400, 400};
const LineModel model{LineModelParams{}};

}  // namespace

TEST_CASE("Two towers give exactly one line") {
    const auto lines = search_block(two_towers(), everything, SearchParams{}, model);
    REQUIRE(lines.size() == 1);
    const Line& l = lines[0];
    CHECK(l.length == doctest::Approx(100));
    CHECK(l.x1 == 82);    // centre of column 20
    CHECK(l.x2 == 182);
    CHECK(l.y1 == 198);   // centre of row 50
    CHECK(l.height == doctest::Approx(30));
    CHECK(l.rigging1 == 0);
    // 26 samples; the two on the towers fail the fall checks.
    CHECK(l.score == doctest::Approx(24.0 / 26));
    CHECK(l.walkable_m == doctest::Approx(100 * 24.0 / 26));
}

TEST_CASE("A tree in the middle blocks the line") {
    auto s = two_towers();
    s.surface(50, 32) = 35;   // 31 m would still be OK: 40 - (sag 7.6 + walk 1)
    CHECK(search_block(s, everything, SearchParams{}, model).empty());
}

TEST_CASE("A tree next to an anchor is ignored") {
    auto s = two_towers();
    s.surface(50, 22) = 39;   // 8 m from the anchor, inside obstacle_free_m
    CHECK(search_block(s, everything, SearchParams{}, model).size() == 1);
}

TEST_CASE("Too low for the midpoint check") {
    auto s = two_towers();
    // Midpoint is between columns 32 and 33; drop 18 m < required 18.5 m (backup fall at mid-span).
    s.terrain(50, 32) = s.terrain(50, 33) = 22;
    s.surface = s.terrain;
    CHECK(search_block(s, everything, SearchParams{}, model).empty());
}

TEST_CASE("Line belongs to the block containing its midpoint") {
    // Midpoint x = 132. Splitting the area at x = 132 puts it in the right half only.
    const auto s = two_towers();
    CHECK(search_block(s, {0, 0, 132, 400}, SearchParams{}, model).empty());
    CHECK(search_block(s, {132, 0, 400, 400}, SearchParams{}, model).size() == 1);
}

TEST_CASE("Length limits") {
    SearchParams sp;
    sp.max_length_m = 99;
    CHECK(search_block(two_towers(), everything, sp, model).empty());
    sp = SearchParams{};
    sp.min_length_m = 101;
    CHECK(search_block(two_towers(), everything, sp, model).empty());
}

TEST_CASE("Anchors up in trees") {
    auto s = two_towers();
    s.terrain(50, 20) = s.terrain(50, 45) = 30;
    s.surface = s.terrain;
    s.surface(50, 20) = s.surface(50, 45) = 50;   // 20 m trees -> anchors at 30 + 5
    s.anchor = anchor_heights(s.terrain, s.surface, AnchorParams{});
    const auto lines = search_block(s, everything, SearchParams{}, model);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].anchor1 == 35);
    CHECK(lines[0].height == doctest::Approx(25));
    CHECK(lines[0].rigging1 == doctest::Approx(5));
}

TEST_CASE("Finds the old benchmark's first line on real data") {
    const std::filesystem::path root = std::filesystem::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4";
    if (!std::filesystem::exists(root)) {
        MESSAGE("Danish tile data not found, skipping");
        return;
    }
    const Dataset ds = denmark(root, TileFormat::Lz4);

    // Old HLFinder: anchors (532944, 6178996) and (532744, 6178996), 200 m, height 31.9 m, score 0.71.
    const Window core{532800, 6178950, 532900, 6179050};
    const auto t0 = std::chrono::steady_clock::now();
    const auto s = load_search_rasters(ds, core, SearchParams{}, AnchorParams{});
    const auto lines = search_block(s, core, SearchParams{}, model);
    const std::chrono::duration<double> dt = std::chrono::steady_clock::now() - t0;
    MESSAGE(lines.size() << " lines in a 100 x 100 m core, " << s.terrain.rows << "x" << s.terrain.cols
                         << " px, " << dt.count() << " s");

    const Line* best = nullptr;
    for (const Line& l : lines) {
        const bool same = (std::hypot(l.x1 - 532744, l.y1 - 6178996) < 12 && std::hypot(l.x2 - 532944, l.y2 - 6178996) < 12) ||
                          (std::hypot(l.x2 - 532744, l.y2 - 6178996) < 12 && std::hypot(l.x1 - 532944, l.y1 - 6178996) < 12);
        if (same && (!best || l.score > best->score)) best = &l;
    }
    REQUIRE(best != nullptr);
    MESSAGE("closest match: (" << best->x1 << ", " << best->y1 << ") - (" << best->x2 << ", " << best->y2
                               << "), L = " << best->length << ", height = " << best->height
                               << ", score = " << best->score);
    CHECK(best->height == doctest::Approx(31.9).epsilon(0.1));
}
