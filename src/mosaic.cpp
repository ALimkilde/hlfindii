#include "mosaic.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "tile_io.hpp"

namespace hlf {

std::vector<TileId> tiles_in(const Dataset& ds, const Window& w) {
    // Nudge the max edge inwards so a window ending exactly on a tile border
    // does not pull in the next tile.
    const double eps = ds.px_m / 2;
    const TileId lo = ds.tile_of(w.x_min, w.y_min);
    const TileId hi = ds.tile_of(w.x_max - eps, w.y_max - eps);

    std::vector<TileId> ids;
    for (int n = lo.north; n <= hi.north; n += ds.id_step())
        for (int e = lo.east; e <= hi.east; e += ds.id_step())
            ids.push_back({n, e});
    return ids;
}

Raster<float> load_window(const Dataset& ds, Layer layer, const Window& w) {
    const double px = ds.px_m;
    const double x0 = std::floor(w.x_min / px) * px;
    const double y0 = std::ceil(w.y_max / px) * px;
    const int cols = static_cast<int>(std::ceil(w.x_max / px) - std::floor(w.x_min / px));
    const int rows = static_cast<int>(std::ceil(w.y_max / px) - std::floor(w.y_min / px));

    Raster<float> out(rows, cols, GeoRef{x0, y0, px}, std::numeric_limits<float>::quiet_NaN());

    for (const TileId id : tiles_in(ds, w)) {
        const auto tile = load_tile(ds, layer, id);
        if (!tile) continue;

        // Position of the tile's pixel (0, 0) in the output raster.
        const int r_off = static_cast<int>(std::lround((y0 - tile->geo.y0) / px));
        const int c_off = static_cast<int>(std::lround((tile->geo.x0 - x0) / px));

        // Overlapping range, in tile pixel coordinates.
        const int r_begin = std::max(0, -r_off), r_end = std::min(tile->rows, rows - r_off);
        const int c_begin = std::max(0, -c_off), c_end = std::min(tile->cols, cols - c_off);
        if (r_begin >= r_end || c_begin >= c_end) continue;

        for (int r = r_begin; r < r_end; ++r)
            std::copy(&(*tile)(r, c_begin), &(*tile)(r, c_begin) + (c_end - c_begin),
                      &out(r + r_off, c_begin + c_off));
    }
    return out;
}

}  // namespace hlf
