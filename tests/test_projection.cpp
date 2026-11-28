// Reference values from PROJ: `cs2cs -f "%.9f" EPSG:25832 EPSG:4326` (and EPSG:3006).
#include <doctest/doctest.h>

#include <cmath>

#include "projection.hpp"

using namespace hlf;

namespace {

void check(const TransverseMercator& tm, double e, double n, double lat, double lon) {
    CAPTURE(e);
    CAPTURE(n);
    const LatLon p = to_latlon(tm, e, n);
    // 1e-8 degrees is about 1 mm.
    CHECK(std::abs(p.lat - lat) < 1e-8);
    CHECK(std::abs(p.lon - lon) < 1e-8);
}

}  // namespace

TEST_CASE("UTM 32N -> lat/lon matches PROJ") {
    const auto tm = utm32n();
    check(tm, 535000, 6175000, 55.719481775, 9.557161204);    // benchmark area
    check(tm, 500000, 6200000, 55.945375003, 9.000000000);    // on the central meridian
    check(tm, 440000, 6040000, 54.504051106, 8.073419296);    // south-west DK
    check(tm, 870000, 6120000, 55.088326655, 14.800260342);   // Bornholm, ~6 deg from meridian
    check(tm, 899000, 6409000, 57.645864430, 15.690871606);   // far north-east
}

TEST_CASE("SWEREF99 TM -> lat/lon matches PROJ") {
    const auto tm = sweref99tm();
    check(tm, 387500, 6132500, 55.325989287, 13.226818728);   // Skåne
    check(tm, 500000, 6200000, 55.945375003, 15.000000000);
}
