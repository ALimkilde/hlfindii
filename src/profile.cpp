#include "profile.hpp"

#include <algorithm>

#include "mosaic.hpp"

namespace hlf {

Profile sample_profile(const Dataset& ds, double x1, double y1, double x2, double y2) {
    const double pad = ds.px_m;
    const Window w{std::min(x1, x2) - pad, std::min(y1, y2) - pad, std::max(x1, x2) + pad, std::max(y1, y2) + pad};
    const Raster<float> terrain = load_window(ds, Layer::Terrain, w);
    const Raster<float> surface = ds.has_surface ? load_window(ds, Layer::Surface, w) : terrain;

    const GeoRef& g = terrain.geo;
    Profile p;
    for_each_sample(g.row_of(y1), g.col_of(x1), g.row_of(y2), g.col_of(x2), std::hypot(x2 - x1, y2 - y1),
                    [&](double d, int r, int c) {
                        p.d.push_back(d);
                        p.terrain.push_back(terrain(r, c));
                        p.surface.push_back(surface(r, c));
                        return true;
                    });
    return p;
}

}  // namespace hlf
