#include <doctest/doctest.h>

#include "raster.hpp"

using namespace hlf;

TEST_CASE("GeoRef pixel <-> map") {
    const GeoRef g{535000, 6176000, 2};   // upper-left corner of tile 6175_535

    CHECK(g.map_x(0) == 535001);   // pixel centre
    CHECK(g.map_y(0) == 6175999);
    CHECK(g.map_x(499) == 535999);
    CHECK(g.map_y(499) == 6175001);

    CHECK(g.col_of(535000) == 0);
    CHECK(g.col_of(535001.99) == 0);
    CHECK(g.col_of(535002) == 1);
    CHECK(g.row_of(6176000) == 0);
    CHECK(g.row_of(6175998.01) == 0);
    CHECK(g.row_of(6175998) == 1);
    CHECK(g.col_of(534999) == -1);   // outside

    for (int i : {0, 17, 499}) {
        CHECK(g.col_of(g.map_x(i)) == i);
        CHECK(g.row_of(g.map_y(i)) == i);
    }
}

TEST_CASE("Raster indexing is row-major") {
    Raster<float> r(2, 3, GeoRef{}, 0.0f);
    r(1, 2) = 5;
    CHECK(r.data[1 * 3 + 2] == 5);
    CHECK(r.inside(1, 2));
    CHECK_FALSE(r.inside(2, 0));
    CHECK_FALSE(r.inside(0, -1));
}
