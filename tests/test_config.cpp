#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "config.hpp"

using namespace hlf;
namespace fs = std::filesystem;

namespace {

const fs::path tmp = fs::temp_directory_path() / "hlfind_test_config";

fs::path write_file(const std::string& name, const std::string& text) {
    fs::create_directories(tmp);
    const fs::path p = tmp / name;
    std::ofstream(p) << text;
    return p;
}

const std::string minimal = R"(
[dataset]
root = "tiles"
[area]
x_min = 530000
y_min = 6170000
x_max = 540000
y_max = 6180000
)";

std::string error_of(const std::string& text) {
    try {
        load_config(write_file("bad.toml", text));
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return "";
}

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("Minimal config uses defaults") {
    const Config c = load_config(write_file("min.toml", minimal));
    CHECK(c.dataset.name == "denmark");
    CHECK(c.dataset.format == TileFormat::Lz4);
    CHECK(c.dataset.root == fs::weakly_canonical(tmp / "tiles"));   // relative to the config file
    CHECK(c.area.window.x_max == 540000);
    CHECK(c.area.block_size_m == 5000);
    CHECK(c.search.px_m == 4);
    CHECK(c.line_model.band_from_m.size() == 6);
    CHECK(c.cluster.keep.size() == 3);
}

TEST_CASE("Values override defaults; integers are accepted for floats") {
    const Config c = load_config(write_file("full.toml", minimal + R"(
[search]
px_m = 2
min_score = 0.75
[cluster]
keep = ["hmean"]
)"));
    CHECK(c.search.px_m == 2);
    CHECK(c.search.min_score == 0.75);
    CHECK(c.cluster.keep == std::vector<std::string>{"hmean"});
}

TEST_CASE("Errors are reported clearly") {
    CHECK(contains(error_of(minimal + "[search]\npx = 4\n"), "unknown key search.px"));
    CHECK(contains(error_of(minimal + "[serch]\n"), "section [serch] not allowed here"));
    CHECK(contains(error_of(minimal + "[search]\npx_m = \"four\"\n"), "search.px_m has the wrong type"));
    CHECK(contains(error_of(minimal + "[search]\npx_m = 3\n"), "whole multiple"));
    CHECK(contains(error_of("[dataset]\nroot = \"x\"\n"), "area.x_min is required"));
    CHECK(contains(error_of("[dataset\n"), "line 1"));
    CHECK(contains(error_of(minimal + "[cluster]\nkeep = [\"hight\"]\n"), "unknown metric \"hight\""));
    CHECK(contains(error_of(minimal + "[line_model]\nsag_ratio = [0.1]\n"), "same length"));
    CHECK(contains(error_of(minimal + "[line_model]\nsag_ratio = 0.1\n"), "list of numbers"));
}

TEST_CASE("write_config round-trips") {
    const Config a = load_config(write_file("a.toml", minimal + R"(
[search]
min_score = 0.6
[line_model]
band_from_m = [0, 100]
sag_ratio = [0.07, 0.06]
backup_b0_m = [5, 10]
backup_b1 = [0.01, 0]
[anchors]
max_tree_fraction = 0.3
[cluster]
keep = ["score", "hmean"]
)"));
    write_config(a, tmp / "resolved.toml");
    const Config b = load_config(tmp / "resolved.toml");

    CHECK(b.dataset.root == a.dataset.root);
    CHECK(b.dataset.format == a.dataset.format);
    CHECK(b.area.window.y_min == a.area.window.y_min);
    CHECK(b.search.min_score == 0.6);
    CHECK(b.line_model.sag_ratio == std::vector<double>{0.07, 0.06});
    CHECK(b.line_model.backup_b1 == a.line_model.backup_b1);
    CHECK(b.line_model.leash_clearance_m == a.line_model.leash_clearance_m);
    CHECK(b.anchors.max_tree_fraction == 0.3);
    CHECK(b.cluster.keep == a.cluster.keep);
}

TEST_CASE("Example config in configs/ loads") {
    const Config c = load_config(fs::path(HLF_SOURCE_DIR) / "configs/benchmark.toml");
    CHECK(c.dataset.root.filename() == "all_denmark_UTM_32N_LZ4");
}

TEST_CASE("apply_overrides") {
    Config c = load_config(write_file("base.toml", minimal));
    apply_overrides(c, "[search]\nmin_score = 0.3\n[cluster]\nenabled = false\n");
    CHECK(c.search.min_score == 0.3);
    CHECK_FALSE(c.cluster.enabled);
    CHECK(c.search.px_m == 4);                 // untouched
    CHECK(c.area.window.x_min == 530000);      // untouched

    const Config before = c;
    CHECK_THROWS_WITH_AS(apply_overrides(c, "[area]\nx_min = 0\n"), doctest::Contains("[area] not allowed"),
                         std::runtime_error);
    CHECK_THROWS_AS(apply_overrides(c, "[search]\nmin_length_m = 900\n"), std::runtime_error);   // invalid
    CHECK(c.search.min_length_m == before.search.min_length_m);   // unchanged after an error
}

TEST_CASE("config_json") {
    const Config c = load_config(write_file("j.toml", minimal));
    const std::string j = config_json(c);
    CHECK(contains(j, "\"search\""));
    CHECK(contains(j, "\"min_score\" : 0.5"));
    CHECK(contains(j, "\"enabled\" : true"));
}
