// Reference values from PROJ: `cs2cs -f "%.9f" EPSG:25832 EPSG:4326` (and EPSG:3006).
#include <doctest/doctest.h>

#include <cmath>
#include <initializer_list>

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

TEST_CASE("lat/lon -> map coordinates matches PROJ") {
    auto check_fwd = [](const TransverseMercator& tm, double lat, double lon, double e, double n) {
        CAPTURE(lat);
        CAPTURE(lon);
        const MapPoint p = from_latlon(tm, {lat, lon});
        CHECK(std::abs(p.x - e) < 0.001);
        CHECK(std::abs(p.y - n) < 0.001);
    };
    check_fwd(utm32n(), 55.719481775, 9.557161204, 535000, 6175000);
    check_fwd(utm32n(), 54.504051106, 8.073419296, 440000, 6040000);
    check_fwd(utm32n(), 55.088326655, 14.800260342, 870000, 6120000);   // Bornholm
    check_fwd(utm32n(), 57.645864430, 15.690871606, 899000, 6409000);
    check_fwd(utm32n(), 55.5, 11.75, 673695.2875, 6153869.5811);         // Zealand
    check_fwd(sweref99tm(), 55.325989287, 13.226818728, 387500, 6132500);
}

TEST_CASE("from_latlon and to_latlon round-trip") {
    const auto tm = utm32n();
    for (double e : {450000.0, 600000.0, 880000.0})
        for (double n : {6050000.0, 6250000.0, 6400000.0}) {
            const MapPoint p = from_latlon(tm, to_latlon(tm, e, n));
            CHECK(std::abs(p.x - e) < 0.001);
            CHECK(std::abs(p.y - n) < 0.001);
        }
}
