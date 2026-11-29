// Tests against the real Danish tiles. Reference values were computed with
// PIL from the PNG tiles (raw uint16 = decimetres). Skipped if the data is missing.
#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>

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

double sum_dm(const Raster<float>& r) {   // sum in decimetres, to compare with integers
    double s = 0;
    for (float v : r.data) s += std::round(v * 10.0);
    return s;
}

}  // namespace

TEST_CASE("Missing tile returns nullopt") {
    CHECK_FALSE(load_tile(dk_lz4, Layer::Terrain, {1, 1}).has_value());
    CHECK_FALSE(load_tile(dk_png, Layer::Terrain, {1, 1}).has_value());
}

TEST_CASE("Load DTM/DSM 6175_535, LZ4 and PNG agree with reference") {
    if (!have_data()) return;

    for (const Dataset* ds : {&dk_lz4, &dk_png}) {
        CAPTURE(ds->root);
        const auto dtm = load_tile(*ds, Layer::Terrain, {6175, 535});
        const auto dsm = load_tile(*ds, Layer::Surface, {6175, 535});
        REQUIRE(dtm.has_value());
        REQUIRE(dsm.has_value());

        CHECK(dtm->rows == 500);
        CHECK(dtm->cols == 500);
        CHECK(dtm->geo.px == 2);
        CHECK(dtm->geo.x0 == 535000);
        CHECK(dtm->geo.y0 == 6176000);

        CHECK(sum_dm(*dtm) == 169859935);
        CHECK((*dtm)(0, 0) == doctest::Approx(77.4));
        CHECK((*dtm)(0, 499) == doctest::Approx(77.5));
        CHECK((*dtm)(499, 0) == doctest::Approx(61.5));
        CHECK((*dtm)(123, 456) == doctest::Approx(70.9));

        CHECK(sum_dm(*dsm) == 177424239);
        CHECK((*dsm)(0, 499) == doctest::Approx(82.9));
        CHECK((*dsm)(499, 0) == doctest::Approx(80.4));
    }

    const auto a = load_tile(dk_lz4, Layer::Surface, {6175, 535});
    const auto b = load_tile(dk_png, Layer::Surface, {6175, 535});
    CHECK(a->data == b->data);   // bit-identical
}

TEST_CASE("No-data tile becomes NaN") {
    if (!have_data()) return;
    const auto t = load_tile(dk_lz4, Layer::Terrain, {6049, 684});   // all zeros on disk
    REQUIRE(t.has_value());
    CHECK(std::isnan(t->data.front()));
    CHECK(std::isnan(t->data.back()));
}

TEST_CASE("Swedish tile naming and georef") {
    const Dataset se = sweden(data_dir / "southern_sweden_LZ4", TileFormat::Lz4);
    const TileId id = se.tile_of(388000, 6134000);
    CHECK(id == TileId{61325, 3875});
    CHECK(se.tile_path(Layer::Terrain, id) == se.root / "DTM/61325_3875_25.bin.lz4");
    const GeoRef g = se.tile_georef(id, 2);
    CHECK(g.x0 == 387500);   // upper-left corner, as in the tile's .hdr
    CHECK(g.y0 == 6135000);

    if (!std::filesystem::exists(se.root)) return;
    const auto t = load_tile(se, Layer::Terrain, id);
    REQUIRE(t.has_value());
    CHECK(t->cols == 1250);
    CHECK(t->rows == 1250);
    CHECK_FALSE(load_tile(se, Layer::Surface, id).has_value());   // no DSM
}
