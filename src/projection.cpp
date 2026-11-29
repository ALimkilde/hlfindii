#include "projection.hpp"

#include <cmath>
#include <numbers>

namespace hlf {

TransverseMercator utm32n() { return {9, 0.9996, 500000, 0}; }
TransverseMercator sweref99tm() { return {15, 0.9996, 500000, 0}; }

// Krüger's series to third order in n, as given at
// https://en.wikipedia.org/wiki/Universal_Transverse_Mercator_coordinate_system
namespace {

constexpr double a = 6378137.0;            // GRS80 semi-major axis [m]
constexpr double f = 1 / 298.257222101;    // GRS80 flattening
constexpr double n = f / (2 - f);
constexpr double n2 = n * n, n3 = n2 * n;
constexpr double A = a / (1 + n) * (1 + n2 / 4 + n2 * n2 / 64);
constexpr double deg = 180 / std::numbers::pi;

}  // namespace

MapPoint from_latlon(const TransverseMercator& tm, LatLon p) {
    constexpr double alpha[3] = {n / 2 - 2 * n2 / 3 + 5 * n3 / 16,
                                 13 * n2 / 48 - 3 * n3 / 5,
                                 61 * n3 / 240};
    const double lat = p.lat / deg, dlon = (p.lon - tm.lon0_deg) / deg;
    const double k = 2 * std::sqrt(n) / (1 + n);
    const double t = std::sinh(std::atanh(std::sin(lat)) - k * std::atanh(k * std::sin(lat)));
    const double xi_p = std::atan(t / std::cos(dlon));
    const double eta_p = std::atanh(std::sin(dlon) / std::sqrt(1 + t * t));

    double xi = xi_p, eta = eta_p;
    for (int j = 1; j <= 3; ++j) {
        xi += alpha[j - 1] * std::sin(2 * j * xi_p) * std::cosh(2 * j * eta_p);
        eta += alpha[j - 1] * std::cos(2 * j * xi_p) * std::sinh(2 * j * eta_p);
    }
    return {tm.false_easting + tm.k0 * A * eta, tm.false_northing + tm.k0 * A * xi};
}

LatLon to_latlon(const TransverseMercator& tm, double easting, double northing) {
    constexpr double beta[3] = {n / 2 - 2 * n2 / 3 + 37 * n3 / 96,
                                n2 / 48 + n3 / 15,
                                17 * n3 / 480};
    constexpr double delta[3] = {2 * n - 2 * n2 / 3 - 2 * n3,
                                 7 * n2 / 3 - 8 * n3 / 5,
                                 56 * n3 / 15};

    const double xi = (northing - tm.false_northing) / (tm.k0 * A);
    const double eta = (easting - tm.false_easting) / (tm.k0 * A);

    double xi_p = xi, eta_p = eta;
    for (int j = 1; j <= 3; ++j) {
        xi_p -= beta[j - 1] * std::sin(2 * j * xi) * std::cosh(2 * j * eta);
        eta_p -= beta[j - 1] * std::cos(2 * j * xi) * std::sinh(2 * j * eta);
    }

    const double chi = std::asin(std::sin(xi_p) / std::cosh(eta_p));   // conformal latitude
    double lat = chi;
    for (int j = 1; j <= 3; ++j) lat += delta[j - 1] * std::sin(2 * j * chi);

    const double dlon = std::atan2(std::sinh(eta_p), std::cos(xi_p));
    return {lat * deg, tm.lon0_deg + dlon * deg};
}

}  // namespace hlf
