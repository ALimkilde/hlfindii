#include <doctest/doctest.h>

#include "dataset.hpp"

using namespace hlf;

TEST_CASE("Denmark tile naming and placement") {
    const Dataset lz4 = denmark("/data", TileFormat::Lz4);
    const Dataset png = denmark("/data", TileFormat::Png);

    CHECK(lz4.tile_path(Layer::Terrain, {6175, 535}) == "/data/DTM/DTM_1km_6175_535.bin.lz4");
    CHECK(png.tile_path(Layer::Surface, {6175, 535}) == "/data/DSM/DSM_1km_6175_535.png");

    // Tile 6175_535 spans N 6175000-6176000, E 535000-536000 (matches the .hdr map info).
    const GeoRef g = lz4.tile_georef({6175, 535}, 2);
    CHECK(g.x0 == 535000);
    CHECK(g.y0 == 6176000);

    CHECK(lz4.tile_of(535000, 6175000) == TileId{6175, 535});
    CHECK(lz4.tile_of(535999.9, 6175999.9) == TileId{6175, 535});
    CHECK(lz4.tile_of(536000, 6176000) == TileId{6176, 536});
    CHECK(lz4.id_step() == 1);
}

TEST_CASE("Pattern supports other naming schemes") {
    // Swedish-style naming: 2.5 km tiles, ids in units of 100 m.
    Dataset se;
    se.root = "/se";
    se.format = TileFormat::Lz4;
    se.pattern = "{layer}/{n}_{e}_25";
    se.tile_size_m = 2500;
    se.id_unit_m = 100;

    CHECK(se.tile_path(Layer::Terrain, {61325, 3875}) == "/se/DTM/61325_3875_25.bin.lz4");
    CHECK(se.id_step() == 25);
    CHECK(se.tile_of(387600, 6132600) == TileId{61325, 3875});
    CHECK(se.tile_georef({61325, 3875}, 2).y0 == 6135000);
}
