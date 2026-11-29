#include "raster.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace hlf {

Raster<float> downsample(const Raster<float>& in, int factor, Reduce how) {
    if (factor < 1 || in.rows % factor != 0 || in.cols % factor != 0)
        throw std::invalid_argument("downsample: raster size not divisible by factor");
    if (factor == 1) return in;

    Raster<float> out(in.rows / factor, in.cols / factor, GeoRef{in.geo.x0, in.geo.y0, in.geo.px * factor});
    for (int R = 0; R < out.rows; ++R)
        for (int C = 0; C < out.cols; ++C) {
            float lo = std::numeric_limits<float>::infinity(), hi = -lo;
            double sum = 0;
            int n = 0;
            for (int r = R * factor; r < (R + 1) * factor; ++r)
                for (int c = C * factor; c < (C + 1) * factor; ++c) {
                    const float v = in(r, c);
                    if (std::isnan(v)) continue;
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                    sum += v;
                    ++n;
                }
            float v = std::numeric_limits<float>::quiet_NaN();
            if (n > 0) v = (how == Reduce::Min) ? lo : (how == Reduce::Max) ? hi : static_cast<float>(sum / n);
            out(R, C) = v;
        }
    return out;
}

}  // namespace hlf
