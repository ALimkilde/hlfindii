#pragma once
// Map coordinates (transverse Mercator, GRS80) <-> geographic latitude/longitude.
//
// Covers UTM (e.g. ETRS89 / UTM 32N for Denmark) and SWEREF99 TM (Sweden).
// The result is ETRS89/SWEREF99 lat/lon, which equals WGS84 to within ~1 m;
// good enough for putting spots on a web map.

namespace hlf {

struct TransverseMercator {
    double lon0_deg = 9;          // central meridian
    double k0 = 0.9996;           // scale factor on the central meridian
    double false_easting = 500000;
    double false_northing = 0;
};

TransverseMercator utm32n();       // EPSG:25832
TransverseMercator sweref99tm();   // EPSG:3006

struct LatLon {
    double lat = 0;   // degrees north
    double lon = 0;   // degrees east
};

LatLon to_latlon(const TransverseMercator& tm, double easting, double northing);

struct MapPoint {
    double x = 0;   // easting [m]
    double y = 0;   // northing [m]
};

MapPoint from_latlon(const TransverseMercator& tm, LatLon p);

}  // namespace hlf
