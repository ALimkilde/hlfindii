#include "prefilter.hpp"

#include <cmath>
#include <deque>
#include <limits>
#include <vector>

namespace hlf {

namespace {

// Sliding-window minimum over n values at in[i * stride], window [i - radius, i + radius].
// NaN must already be replaced by +inf.
void sliding_min(const float* in, float* out, int n, int stride, int radius) {
    std::deque<int> q;   // indices with increasing values
    int next = 0;        // next index to push
    for (int i = 0; i < n; ++i) {
        for (; next < n && next <= i + radius; ++next) {
            while (!q.empty() && in[q.back() * stride] >= in[next * stride]) q.pop_back();
            q.push_back(next);
        }
        while (q.front() < i - radius) q.pop_front();
        out[i * stride] = in[q.front() * stride];
    }
}

}  // namespace

Raster<float> min_filter(const Raster<float>& in, int radius) {
    constexpr float inf = std::numeric_limits<float>::infinity();
    Raster<float> tmp = in, out = in;
    for (float& v : tmp.data)
        if (std::isnan(v)) v = inf;

    for (int r = 0; r < in.rows; ++r)   // along rows
        sliding_min(&tmp(r, 0), &out(r, 0), in.cols, 1, radius);
    tmp = out;
    for (int c = 0; c < in.cols; ++c)   // along columns
        sliding_min(&tmp(0, c), &out(0, c), in.rows, in.cols, radius);

    for (float& v : out.data)
        if (v == inf) v = std::numeric_limits<float>::quiet_NaN();
    return out;
}

AnchorCandidates anchor_candidates(const SearchRasters& s, const SearchParams& sp, const LineModel& model) {
    AnchorCandidates out;
    out.min_length_m = sp.min_length_m;
    out.max_length_m = sp.max_length_m;
    out.mask = Raster<uint8_t>(s.terrain.rows, s.terrain.cols, s.terrain.geo, 0);

    const double step = (sp.max_length_m - sp.min_length_m) / AnchorCandidates::bands;
    for (int k = 0; k < AnchorCandidates::bands; ++k) {
        const double L_lo = sp.min_length_m + k * step, L_hi = L_lo + step;
        const int radius = static_cast<int>(std::ceil(L_hi / 2 / s.terrain.geo.px)) + 1;
        const Raster<float> low = min_filter(s.terrain, radius);
        const double min_drop = model.min_required_mid_drop(L_lo, L_hi);
        const uint8_t bit = static_cast<uint8_t>(1u << k);
        for (size_t i = 0; i < out.mask.data.size(); ++i)
            if (s.anchor.data[i] - low.data[i] > min_drop) out.mask.data[i] |= bit;   // NaN -> not set
    }
    return out;
}

}  // namespace hlf
