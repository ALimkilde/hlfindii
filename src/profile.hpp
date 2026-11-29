#pragma once
// Sampling a raster along a straight line between two pixels.

#include <cmath>

namespace hlf {

// Calls f(d, r, c) for evenly spaced samples from (r0, c0) to (r1, c1), both
// included, about one sample per pixel. d runs from 0 to length_m; (r, c) is
// the nearest pixel. f returns false to stop early. Returns the number of
// samples visited.
template <class F>
int for_each_sample(int r0, int c0, int r1, int c1, double length_m, F&& f) {
    const int dr = r1 - r0, dc = c1 - c0;
    const int n = static_cast<int>(std::hypot(dr, dc)) + 1;
    for (int i = 0; i < n; ++i) {
        const double t = (n == 1) ? 0.0 : static_cast<double>(i) / (n - 1);
        const int r = static_cast<int>(std::lround(r0 + t * dr));
        const int c = static_cast<int>(std::lround(c0 + t * dc));
        if (!f(t * length_m, r, c)) return i + 1;
    }
    return n;
}

}  // namespace hlf
