#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <limits>
#include <random>
#include <tuple>

#include "prefilter.hpp"
#include "search.hpp"

using namespace hlf;

namespace {

const LineModel model{LineModelParams{}};

auto key(const Line& l) { return std::tuple(l.x1, l.y1, l.x2, l.y2); }

void check_same_lines(std::vector<Line> a, std::vector<Line> b) {
    auto by_key = [](const Line& p, const Line& q) { return key(p) < key(q); };
    std::sort(a.begin(), a.end(), by_key);
    std::sort(b.begin(), b.end(), by_key);
    REQUIRE(a.size() == b.size());
    for (size_t i = 0; i < a.size(); ++i) {
        CHECK(key(a[i]) == key(b[i]));
        CHECK(a[i].score == b[i].score);
    }
}

double seconds_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

}  // namespace

TEST_CASE("min_filter matches a naive minimum") {
    std::mt19937 rng(1);
    std::uniform_real_distribution<float> u(0, 100);
    Raster<float> r(23, 17, GeoRef{});
    for (float& v : r.data) v = u(rng);
    r(3, 4) = std::numeric_limits<float>::quiet_NaN();

    for (int radius : {0, 1, 3, 30}) {
        const auto m = min_filter(r, radius);
        for (int i = 0; i < r.rows; ++i)
            for (int j = 0; j < r.cols; ++j) {
                float lo = std::numeric_limits<float>::infinity();
                for (int a = std::max(0, i - radius); a <= std::min(r.rows - 1, i + radius); ++a)
                    for (int b = std::max(0, j - radius); b <= std::min(r.cols - 1, j + radius); ++b)
                        if (!std::isnan(r(a, b))) lo = std::min(lo, r(a, b));
                if (std::isinf(lo)) CHECK(std::isnan(m(i, j)));   // all NaN
                else CHECK(m(i, j) == lo);
            }
    }
}

TEST_CASE("Prefiltered search equals brute force on random terrain") {
    // Rough random terrain so that many pairs get far into the checks.
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(0, 60);
    SearchRasters s;
    s.terrain = Raster<float>(60, 60, GeoRef{0, 240, 4});
    for (float& v : s.terrain.data) v = u(rng) * u(rng) / 60;
    s.surface = s.terrain;
    s.anchor = s.terrain;
    const Window all{0, 0, 240, 240};
    SearchParams sp;
    sp.min_score = 0;
    sp.max_length_m = 200;

    const auto mask = anchor_candidates(s, sp, model);
    const auto brute = search_block_brute_force(s, all, sp, model);
    const auto fast = search_block(s, all, sp, model);
    MESSAGE(brute.size() << " lines; " << std::count_if(mask.mask.data.begin(), mask.mask.data.end(), [](uint8_t m) { return m != 0; }) << " of "
                         << mask.mask.data.size() << " pixels are candidates");
    CHECK(brute.size() > 0);
    check_same_lines(brute, fast);
}

TEST_CASE("Prefiltered search equals brute force on real data") {
    const std::filesystem::path root = std::filesystem::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4";
    if (!std::filesystem::exists(root)) {
        MESSAGE("Danish tile data not found, skipping");
        return;
    }
    const Dataset ds = denmark(root, TileFormat::Lz4);
    const Window core{532800, 6178950, 532900, 6179050};   // around the old benchmark's first line
    const auto s = load_search_rasters(ds, core, SearchParams{}, AnchorParams{});

    auto t0 = std::chrono::steady_clock::now();
    const auto brute = search_block_brute_force(s, core, SearchParams{}, model);
    const double t_brute = seconds_since(t0);

    t0 = std::chrono::steady_clock::now();
    const auto mask = anchor_candidates(s, SearchParams{}, model);
    const auto fast = search_block(s, core, SearchParams{}, model);
    const double t_fast = seconds_since(t0);

    MESSAGE(brute.size() << " lines. brute force " << t_brute << " s, prefiltered " << t_fast << " s; "
                         << std::count_if(mask.mask.data.begin(), mask.mask.data.end(), [](uint8_t m) { return m != 0; }) << " of " << mask.mask.data.size()
                         << " pixels are candidates");
    check_same_lines(brute, fast);
}

// Run with: ./build/tests --no-skip -tc="*benchmark area*"   (HLF_BENCH_KM sets the size, default 10)
TEST_CASE("Prefiltered search of the benchmark area" * doctest::skip()) {
    const Dataset ds = denmark(std::filesystem::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4", TileFormat::Lz4);
    const char* km_env = std::getenv("HLF_BENCH_KM");
    const double km = km_env ? std::atof(km_env) : 10;
    const Window core{530000, 6170000, 530000 + km * 1000, 6170000 + km * 1000};
    auto t0 = std::chrono::steady_clock::now();
    const auto s = load_search_rasters(ds, core, SearchParams{}, AnchorParams{});
    const double t_load = seconds_since(t0);
    t0 = std::chrono::steady_clock::now();
    const auto mask = anchor_candidates(s, SearchParams{}, model);
    const double t_mask = seconds_since(t0);
    t0 = std::chrono::steady_clock::now();
    const auto lines = search_block(s, core, SearchParams{}, model);
    MESSAGE(lines.size() << " lines. load " << t_load << " s, prefilter " << t_mask << " s, search "
                         << seconds_since(t0) << " s; " << std::count_if(mask.mask.data.begin(), mask.mask.data.end(), [](uint8_t m) { return m != 0; })
                         << " of " << mask.mask.data.size() << " pixels are candidates");
}
