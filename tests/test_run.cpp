#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <tuple>

#include "output.hpp"
#include "run.hpp"

using namespace hlf;
namespace fs = std::filesystem;

namespace {

auto key(const Line& l) { return std::tuple(l.x1, l.y1, l.x2, l.y2); }

std::vector<std::tuple<double, double, double, double>> sorted_keys(const std::vector<ClusteredLine>& lines) {
    std::vector<std::tuple<double, double, double, double>> k;
    for (const ClusteredLine& l : lines) k.push_back(key(l.line));
    std::sort(k.begin(), k.end());
    return k;
}

}  // namespace

TEST_CASE("split_into_blocks") {
    const auto b = split_into_blocks({0, 0, 2500, 1000}, 1000);
    REQUIRE(b.size() == 3);
    CHECK(b[0].x_min == 0);
    CHECK(b[1].x_min == 1000);
    CHECK(b[2].x_max == 2500);   // cut off at the area
    CHECK(b[2].y_max == 1000);
    CHECK(split_into_blocks({0, 0, 1000, 1000}, 5000).size() == 1);
}

TEST_CASE("Block size and thread count do not change the result") {
    const fs::path root = fs::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4";
    if (!fs::exists(root)) {
        MESSAGE("Danish tile data not found, skipping");
        return;
    }
    Config cfg;
    cfg.dataset = denmark(root, TileFormat::Lz4);
    cfg.area.window = {532500, 6178500, 533500, 6179500};   // 1 km around the old benchmark's best spot

    cfg.area.block_size_m = 1000;
    const RunResult one = run_search(cfg, 1);

    cfg.area.block_size_m = 250;   // 16 blocks; many lines cross block borders
    const RunResult many = run_search(cfg, 4);

    MESSAGE(one.stats.raw_lines << " raw lines, " << one.lines.size() << " kept");
    CHECK(one.stats.raw_lines > 0);
    CHECK(many.stats.blocks == 16);
    CHECK(many.stats.raw_lines == one.stats.raw_lines);
    CHECK(sorted_keys(one.lines) == sorted_keys(many.lines));   // clusters across block borders are joined
}

TEST_CASE("Missing data is skipped without searching") {
    Config cfg;
    cfg.dataset = denmark("/nonexistent", TileFormat::Lz4);
    cfg.area.window = {0, 0, 10000, 10000};
    const RunResult r = run_search(cfg, 2);
    CHECK(r.stats.blocks == 4);
    CHECK(r.stats.blocks_with_data == 0);
    CHECK(r.stats.raw_lines == 0);
    CHECK(r.lines.empty());
}

TEST_CASE("write_csv") {
    Line l;
    l.x1 = 535000, l.y1 = 6175000, l.x2 = 535100, l.y2 = 6175000;
    l.length = 100;
    l.score = 0.75;
    const fs::path p = fs::temp_directory_path() / "hlfind_test_lines.csv";
    write_csv({{l, 3, {"walkable", "hmean"}}}, utm32n(), p);

    std::ifstream in(p);
    std::string header, row;
    std::getline(in, header);
    std::getline(in, row);
    fs::remove(p);

    CHECK(header.starts_with("cluster,best_for,x1,y1,x2,y2,lat1,lon1"));
    CHECK(std::count(header.begin(), header.end(), ',') == std::count(row.begin(), row.end(), ','));
    CHECK(row.starts_with("3,walkable;hmean,535000.0,6175000.0,535100.0,6175000.0,55.71"));
    CHECK(row.find(",0.750,") != std::string::npos);
}
