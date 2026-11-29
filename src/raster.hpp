#pragma once
// A 2D grid of values placed on the map.
//
// Conventions:
//   - Row 0 is the northern edge; rows grow southwards, columns grow eastwards.
//   - GeoRef (x0, y0) is the map position (easting, northing) of the
//     upper-left corner of pixel (0, 0). Map coordinates are in metres.
//   - Pixel (r, c) covers [x0 + c*px, x0 + (c+1)*px) horizontally;
//     map_x/map_y return the pixel centre.

#include <cassert>
#include <cmath>
#include <vector>

namespace hlf {

struct GeoRef {
    double x0 = 0;   // easting of the upper-left corner [m]
    double y0 = 0;   // northing of the upper-left corner [m]
    double px = 1;   // pixel size [m]

    double map_x(double col) const { return x0 + (col + 0.5) * px; }
    double map_y(double row) const { return y0 - (row + 0.5) * px; }

    // Pixel containing the map point (may be outside the raster).
    int col_of(double x) const { return static_cast<int>(std::floor((x - x0) / px)); }
    int row_of(double y) const { return static_cast<int>(std::floor((y0 - y) / px)); }
};

template <class T>
struct Raster {
    int rows = 0;
    int cols = 0;
    GeoRef geo;
    std::vector<T> data;   // row-major, size rows*cols

    Raster() = default;
    Raster(int rows, int cols, GeoRef geo, T fill = T{})
        : rows(rows), cols(cols), geo(geo), data(static_cast<size_t>(rows) * cols, fill) {}

    T& operator()(int r, int c) {
        assert(inside(r, c));
        return data[static_cast<size_t>(r) * cols + c];
    }
    const T& operator()(int r, int c) const {
        assert(inside(r, c));
        return data[static_cast<size_t>(r) * cols + c];
    }

    bool inside(int r, int c) const { return r >= 0 && r < rows && c >= 0 && c < cols; }
};

enum class Reduce { Min, Max, Mean };

// Combine factor x factor blocks of pixels into one. NaN values are ignored;
// a block that is all NaN gives NaN. Rows and cols must be divisible by factor.
Raster<float> downsample(const Raster<float>& in, int factor, Reduce how);

}  // namespace hlf
