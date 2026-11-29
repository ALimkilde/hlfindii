#include "search.hpp"

#include <algorithm>
#include <cmath>

#include "anchors.hpp"
#include "profile.hpp"

namespace hlf {

SearchRasters load_search_rasters(const Dataset& ds, const Window& core, const SearchParams& sp,
                                  const AnchorParams& ap) {
    // Pad and snap outwards to the search grid, so the 2 m rasters divide evenly.
    const double pad = sp.max_length_m / 2, px = sp.px_m;
    const Window w{std::floor((core.x_min - pad) / px) * px, std::floor((core.y_min - pad) / px) * px,
                   std::ceil((core.x_max + pad) / px) * px, std::ceil((core.y_max + pad) / px) * px};
    const int factor = static_cast<int>(std::lround(sp.px_m / ds.px_m));

    SearchRasters s;
    s.terrain = downsample(load_window(ds, Layer::Terrain, w), factor, Reduce::Mean);
    s.surface = ds.has_surface ? downsample(load_window(ds, Layer::Surface, w), factor, Reduce::Max) : s.terrain;
    for (size_t i = 0; i < s.surface.data.size(); ++i)
        if (std::isnan(s.surface.data[i])) s.surface.data[i] = s.terrain.data[i];
    s.anchor = anchor_heights(s.terrain, s.surface, ap);
    return s;
}

namespace {

// Walks the profile of one candidate line. Returns false if something is in
// the walker's way; otherwise fills in the score metrics of `line`.
bool evaluate_profile(const SearchRasters& s, const LineModel& m, int r0, int c0, int r1, int c1,
                      double h_ref, Line& line) {
    const double L = line.length;
    int ok_terrain = 0, ok_surface = 0;
    double sum_terrain = 0, sum_surface = 0;
    bool blocked = false;

    const int n = for_each_sample(r0, c0, r1, c1, L, [&](double d, int r, int c) {
        const float terrain = s.terrain(r, c), surface = s.surface(r, c);

        if (m.checks_obstacles_at(d, L)) {
            const double limit = h_ref - m.depth(Clearance::Walk, d, L);
            if (terrain > limit || surface > limit) {
                blocked = true;
                return false;
            }
        }
        // NaN (no data) compares false everywhere: never an obstacle, never walkable.
        if (h_ref - m.depth(Clearance::Backup, d, L) - terrain > 0) ++ok_terrain;
        const double leash_terrain = h_ref - m.depth(Clearance::Leash, d, L) - terrain;
        if (leash_terrain > 0) sum_terrain += leash_terrain;
        const double leash_surface = h_ref - m.depth(Clearance::Leash, d, L) - surface;
        if (leash_surface > 0) {
            ++ok_surface;
            sum_surface += leash_surface;
        }
        return true;
    });
    if (blocked) return false;

    const int ok = std::min(ok_terrain, ok_surface);
    line.score = static_cast<double>(ok) / n;
    line.walkable_m = L * ok / n;
    line.hmean_terrain = ok_terrain > 0 ? sum_terrain / ok_terrain : -1;
    line.hmean_surface = ok_surface > 0 ? sum_surface / ok_surface : -1;
    line.hmean = std::min(line.hmean_terrain, line.hmean_surface);
    return true;
}

bool in_core(const Window& w, double x, double y) {
    return x >= w.x_min && x < w.x_max && y >= w.y_min && y < w.y_max;
}

}  // namespace

std::vector<Line> search_block(const SearchRasters& s, const Window& core, const SearchParams& sp,
                               const LineModel& model) {
    const GeoRef& g = s.terrain.geo;
    const int reach = static_cast<int>(sp.max_length_m / g.px);
    std::vector<Line> lines;

    for (int r0 = 0; r0 < s.terrain.rows; ++r0)
        for (int c0 = 0; c0 < s.terrain.cols; ++c0) {
            const float h0 = s.anchor(r0, c0);
            if (std::isnan(h0)) continue;

            // Each pair once: the second anchor is south of the first, or east on the same row.
            const int r_end = std::min(s.terrain.rows, r0 + reach + 1);
            for (int r1 = r0; r1 < r_end; ++r1)
                for (int c1 = std::max(0, c0 - reach); c1 < std::min(s.terrain.cols, c0 + reach + 1); ++c1) {
                    if (r1 == r0 && c1 <= c0) continue;

                    const double L = g.px * std::hypot(r1 - r0, c1 - c0);
                    if (L < sp.min_length_m || L > sp.max_length_m) continue;

                    const double x0 = g.map_x(c0), y0 = g.map_y(r0);
                    const double x1 = g.map_x(c1), y1 = g.map_y(r1);
                    if (!in_core(core, (x0 + x1) / 2, (y0 + y1) / 2)) continue;

                    const float h1 = s.anchor(r1, c1);
                    if (std::isnan(h1)) continue;
                    const double h_ref = std::min(h0, h1);

                    const int rm = static_cast<int>(std::lround((r0 + r1) / 2.0));
                    const int cm = static_cast<int>(std::lround((c0 + c1) / 2.0));
                    const float mid = s.terrain(rm, cm);
                    if (!(h_ref - mid > model.required_mid_drop(L))) continue;   // also rejects NaN

                    Line line;
                    line.x1 = x0, line.y1 = y0, line.x2 = x1, line.y2 = y1;
                    line.length = L;
                    if (!evaluate_profile(s, model, r0, c0, r1, c1, h_ref, line)) continue;
                    if (line.score < sp.min_score) continue;

                    line.anchor1 = h0;
                    line.anchor2 = h1;
                    line.rigging1 = h_ref - s.terrain(r0, c0);
                    line.rigging2 = h_ref - s.terrain(r1, c1);
                    line.mid_terrain = mid;
                    line.height = h_ref - mid;
                    lines.push_back(line);
                }
        }
    return lines;
}

}  // namespace hlf
