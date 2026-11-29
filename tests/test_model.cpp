// Small building blocks of the search: line model, downsampling, anchors, profile sampling.
#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <vector>

#include "anchors.hpp"
#include "hl_model.hpp"
#include "profile.hpp"
#include "raster.hpp"

using namespace hlf;

TEST_CASE("LineModel with default parameters") {
    const LineModel m{LineModelParams{}};
    CHECK(m.sag(0, 100) == 0);
    CHECK(m.sag(100, 100) == 0);
    CHECK(m.sag(50, 100) == doctest::Approx(8));          // 0.08 * L at the middle
    CHECK(m.sag(20, 100) == doctest::Approx(m.sag(80, 100)));
    CHECK(m.required_mid_drop(60) == doctest::Approx(12.8));   // old hlheight(60)
    CHECK(m.depth(Clearance::Backup, 50, 100) == doctest::Approx(16.5));
    CHECK(m.depth(Clearance::Walk, 0, 100) == doctest::Approx(1));
    CHECK_FALSE(m.checks_obstacles_at(10, 100));
    CHECK(m.checks_obstacles_at(11, 100));
    CHECK_FALSE(m.checks_obstacles_at(90, 100));
}

TEST_CASE("downsample") {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    Raster<float> r(2, 4, GeoRef{100, 200, 2});
    r.data = {1, 2, 5, nan,
              3, 4, nan, nan};
    const auto mean = downsample(r, 2, Reduce::Mean);
    CHECK(mean.rows == 1);
    CHECK(mean.cols == 2);
    CHECK(mean.geo.px == 4);
    CHECK(mean.geo.x0 == 100);
    CHECK(mean(0, 0) == 2.5);
    CHECK(mean(0, 1) == 5);   // NaN ignored
    CHECK(downsample(r, 2, Reduce::Max)(0, 0) == 4);
    CHECK(downsample(r, 2, Reduce::Min)(0, 0) == 1);

    r.data = {1, 2, nan, nan, 3, 4, nan, nan};
    CHECK(std::isnan(downsample(r, 2, Reduce::Mean)(0, 1)));   // all NaN
    CHECK_THROWS(downsample(r, 3, Reduce::Mean));
}

TEST_CASE("anchor_heights") {
    Raster<float> terrain(1, 4, GeoRef{}), surface(1, 4, GeoRef{});
    terrain.data = {10, 10, 10, 10};
    surface.data = {10, 14, 30, 5};   // no tree, 4 m tree, 20 m tree, surface below terrain
    const auto a = anchor_heights(terrain, surface, AnchorParams{});   // 0.5 * tree, max 5 m
    CHECK(a.data == std::vector<float>{10, 12, 15, 10});
}

TEST_CASE("for_each_sample") {
    std::vector<int> cols;
    std::vector<double> ds;
    const int n = for_each_sample(5, 0, 5, 4, 16.0, [&](double d, int r, int c) {
        CHECK(r == 5);
        cols.push_back(c);
        ds.push_back(d);
        return true;
    });
    CHECK(n == 5);
    CHECK(cols == std::vector<int>{0, 1, 2, 3, 4});
    CHECK(ds.front() == 0);
    CHECK(ds.back() == 16);

    // Early stop.
    CHECK(for_each_sample(0, 0, 0, 10, 40.0, [](double d, int, int) { return d < 10; }) == 4);
}
