#include "anchors.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hlf {

Raster<float> anchor_heights(const Raster<float>& terrain, const Raster<float>& surface, const AnchorParams& p) {
    if (terrain.rows != surface.rows || terrain.cols != surface.cols)
        throw std::invalid_argument("anchor_heights: terrain and surface differ in size");

    Raster<float> out = terrain;
    for (size_t i = 0; i < out.data.size(); ++i) {
        const float t = terrain.data[i], s = surface.data[i];
        if (std::isnan(t) || std::isnan(s)) continue;
        const double tree = std::max(0.0f, s - t);
        out.data[i] = t + static_cast<float>(std::min(p.max_tree_fraction * tree, p.max_tree_anchor_m));
    }
    return out;
}

}  // namespace hlf
