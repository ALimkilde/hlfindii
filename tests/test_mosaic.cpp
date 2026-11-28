#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <filesystem>

#include "mosaic.hpp"
#include "tile_io.hpp"

using namespace hlf;

namespace {

const std::filesystem::path data_dir = HLF_DATA_DIR;
const Dataset dk_lz4 = denmark(data_dir / "all_denmark_UTM_32N_LZ4", TileFormat::Lz4);
const Dataset dk_png = denmark(data_dir / "all_denmark_UTM_32N_UINT16_PNG", TileFormat::Png);

bool have_data() {
    const bool ok = std::filesystem::exists(dk_lz4.root) && std::filesystem::exists(dk_png.root);
    if (!ok) MESSAGE("Danish tile data not found under " << data_dir << ", skipping");
    return ok;
}

// Value of the map point (x, y) read directly from its tile.
float value_from_tile(const Dataset& ds, double x, double y) {
    const auto t = load_tile(ds, Layer::Terrain, ds.tile_of(x, y));
    return (*t)(t->geo.row_of(y), t->geo.col_of(x));
}

}  // namespace

TEST_CASE("tiles_in") {
    const Dataset ds = denmark("/data", TileFormat::Lz4);

    // Exactly one tile: borders do not pull in neighbours.
    auto ids = tiles_in(ds, {535000, 6175000, 536000, 6176000});
    REQUIRE(ids.size() == 1);
    CHECK(ids[0] == TileId{6175, 535});

    // Crossing a tile corner: 2x2 tiles.
    CHECK(tiles_in(ds, {535900, 6175900, 536100, 6176100}).size() == 4);

    // 10 x 10 km.
    CHECK(tiles_in(ds, {530000, 6170000, 540000, 6180000}).size() == 100);
}

TEST_CASE("Window across a tile corner matches the individual tiles") {
    if (!have_data()) return;

    // 200 m x 200 m centred on the corner shared by tiles 6175_535, 6175_536, 6176_535, 6176_536.
    const Window w{535900, 6175900, 536100, 6176100};
    const Raster<float> m = load_window(dk_lz4, Layer::Terrain, w);

    CHECK(m.rows == 100);
    CHECK(m.cols == 100);
    CHECK(m.geo.x0 == 535900);
    CHECK(m.geo.y0 == 6176100);

    for (int r : {0, 49, 50, 99})
        for (int c : {0, 49, 50, 99}) {
            CAPTURE(r);
            CAPTURE(c);
            const double x = m.geo.map_x(c), y = m.geo.map_y(r);
            CHECK(m(r, c) == value_from_tile(dk_lz4, x, y));
        }

    // Same result from PNG tiles.
    CHECK(load_window(dk_png, Layer::Terrain, w).data == m.data);
}

TEST_CASE("Window equal to one tile reproduces the tile") {
    if (!have_data()) return;
    const auto tile = load_tile(dk_lz4, Layer::Surface, {6175, 535});
    const auto m = load_window(dk_lz4, Layer::Surface, {535000, 6175000, 536000, 6176000});
    CHECK(m.rows == tile->rows);
    CHECK(m.geo.x0 == tile->geo.x0);
    CHECK(m.geo.y0 == tile->geo.y0);
    CHECK(m.data == tile->data);
}

TEST_CASE("Unaligned window snaps outwards to whole pixels") {
    if (!have_data()) return;
    const auto m = load_window(dk_lz4, Layer::Terrain, {535001, 6175001, 535009, 6175009});
    CHECK(m.geo.x0 == 535000);
    CHECK(m.geo.y0 == 6175010);
    CHECK(m.cols == 5);
    CHECK(m.rows == 5);
}

TEST_CASE("Area without tiles is NaN") {
    const auto m = load_window(dk_lz4, Layer::Terrain, {0, 0, 100, 100});
    CHECK(m.rows == 50);
    CHECK(std::isnan(m.data.front()));
    CHECK(std::isnan(m.data.back()));
}

// Timing of a large window, run with: ./build/tests --no-skip -tc="*benchmark*"
TEST_CASE("Load 10x10 km benchmark window" * doctest::skip()) {
    if (!have_data()) return;
    const Window w{530000, 6170000, 540000, 6180000};
    for (const Dataset* ds : {&dk_lz4, &dk_png}) {
        const auto t0 = std::chrono::steady_clock::now();
        const auto dtm = load_window(*ds, Layer::Terrain, w);
        const auto dsm = load_window(*ds, Layer::Surface, w);
        const std::chrono::duration<double> dt = std::chrono::steady_clock::now() - t0;
        MESSAGE((ds->format == TileFormat::Lz4 ? "LZ4" : "PNG") << ": DTM+DSM " << dtm.rows << "x"
                << dtm.cols << " px in " << dt.count() << " s");
    }
}
