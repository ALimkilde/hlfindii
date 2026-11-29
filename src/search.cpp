#include "search.hpp"

#include <algorithm>
#include <cmath>

#include "anchors.hpp"
#include "prefilter.hpp"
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
    int ok = 0;   // samples where both falls are safe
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
        // Safe here if a backup fall clears the terrain and a leash fall clears
        // the surface. NaN (no data) compares false: never an obstacle, never safe.
        const double backup_terrain = h_ref - m.depth(Clearance::Backup, d, L) - terrain;
        const double leash_terrain = h_ref - m.depth(Clearance::Leash, d, L) - terrain;
        const double leash_surface = h_ref - m.depth(Clearance::Leash, d, L) - surface;
        if (backup_terrain > 0 && leash_surface > 0) {
            ++ok;
            sum_terrain += leash_terrain;
            sum_surface += leash_surface;
        }
        return true;
    });
    if (blocked) return false;

    line.score = static_cast<double>(ok) / n;
    line.walkable_m = L * ok / n;
    line.hmean_terrain = ok > 0 ? sum_terrain / ok : -1;
    line.hmean_surface = ok > 0 ? sum_surface / ok : -1;
    line.hmean = std::min(line.hmean_terrain, line.hmean_surface);
    return true;
}

bool in_core(const Window& w, double x, double y) {
    return x >= w.x_min && x < w.x_max && y >= w.y_min && y < w.y_max;
}

// All checks for one pixel pair. Returns true and fills `line` if it is a valid line.
bool evaluate_pair(const SearchRasters& s, const Window& core, const SearchParams& sp, const LineModel& model,
                   int r0, int c0, int r1, int c1, Line& line) {
    const GeoRef& g = s.terrain.geo;
    const double L = g.px * std::hypot(r1 - r0, c1 - c0);
    if (L < sp.min_length_m || L > sp.max_length_m) return false;

    const double x0 = g.map_x(c0), y0 = g.map_y(r0);
    const double x1 = g.map_x(c1), y1 = g.map_y(r1);
    if (!in_core(core, (x0 + x1) / 2, (y0 + y1) / 2)) return false;

    const float h0 = s.anchor(r0, c0), h1 = s.anchor(r1, c1);
    if (std::isnan(h0) || std::isnan(h1)) return false;
    const double h_ref = std::min(h0, h1);

    const int rm = static_cast<int>(std::lround((r0 + r1) / 2.0));
    const int cm = static_cast<int>(std::lround((c0 + c1) / 2.0));
    const float mid = s.terrain(rm, cm);
    if (!(h_ref - mid > model.required_mid_drop(L))) return false;   // also rejects NaN

    line = Line{};
    line.x1 = x0, line.y1 = y0, line.x2 = x1, line.y2 = y1;
    line.length = L;
    if (!evaluate_profile(s, model, r0, c0, r1, c1, h_ref, line)) return false;
    if (line.score < sp.min_score) return false;

    line.anchor1 = h0;
    line.anchor2 = h1;
    line.rigging1 = h_ref - s.terrain(r0, c0);
    line.rigging2 = h_ref - s.terrain(r1, c1);
    line.mid_terrain = mid;
    line.height = h_ref - mid;
    return true;
}

}  // namespace

std::vector<Line> search_block_brute_force(const SearchRasters& s, const Window& core, const SearchParams& sp,
                                           const LineModel& model) {
    const int reach = static_cast<int>(sp.max_length_m / s.terrain.geo.px);
    std::vector<Line> lines;
    Line line;
    for (int r0 = 0; r0 < s.terrain.rows; ++r0)
        for (int c0 = 0; c0 < s.terrain.cols; ++c0)
            // Each pair once: the second anchor is south of the first, or east on the same row.
            for (int r1 = r0; r1 < std::min(s.terrain.rows, r0 + reach + 1); ++r1)
                for (int c1 = std::max(0, c0 - reach); c1 < std::min(s.terrain.cols, c0 + reach + 1); ++c1) {
                    if (r1 == r0 && c1 <= c0) continue;
                    if (evaluate_pair(s, core, sp, model, r0, c0, r1, c1, line)) lines.push_back(line);
                }
    return lines;
}

std::vector<Line> search_block(const SearchRasters& s, const Window& core, const SearchParams& sp,
                               const LineModel& model) {
    const GeoRef& g = s.terrain.geo;
    const AnchorCandidates cand = anchor_candidates(s, sp, model);

    // Midpoint pixels can only be in the core (+1 px for rounding).
    const int mr_begin = std::max(0, g.row_of(core.y_max) - 1), mr_end = std::min(s.terrain.rows - 1, g.row_of(core.y_min) + 1);
    const int mc_begin = std::max(0, g.col_of(core.x_min) - 1), mc_end = std::min(s.terrain.cols - 1, g.col_of(core.x_max) + 1);

    std::vector<Line> lines;
    Line line;
    const double step = (sp.max_length_m - sp.min_length_m) / AnchorCandidates::bands;

    for (int k = 0; k < AnchorCandidates::bands; ++k) {
        const uint8_t bit = static_cast<uint8_t>(1u << k);
        const double L_lo = sp.min_length_m + k * step, L_hi = L_lo + step;
        const double drop = model.min_required_mid_drop(L_lo, L_hi);
        // Distance anchor -> midpoint pixel, in pixels, with 1 px margin for rounding.
        const double m_lo = L_lo / g.px / 2 - 1, m_hi = L_hi / g.px / 2 + 1;

        for (int r0 = 0; r0 < s.terrain.rows; ++r0)
            for (int c0 = 0; c0 < s.terrain.cols; ++c0) {
                if (!(cand.mask(r0, c0) & bit)) continue;
                const float threshold = s.anchor(r0, c0) - static_cast<float>(drop);   // terrain(mid) must be below

                // Visits midpoint pixel m: the second anchors with that midpoint are 2m - p0 - {0,1}^2.
                auto visit = [&](int rm, int cm) {
                    if (!(s.terrain(rm, cm) < threshold)) return;   // also skips NaN
                    for (int a = 0; a <= 1; ++a)
                        for (int b = 0; b <= 1; ++b) {
                            const int r1 = 2 * rm - r0 - a, c1 = 2 * cm - c0 - b;
                            if (!s.terrain.inside(r1, c1)) continue;
                            if (r1 < r0 || (r1 == r0 && c1 <= c0)) continue;   // each pair once
                            if (!(cand.mask(r1, c1) & bit)) continue;
                            const double L = g.px * std::hypot(r1 - r0, c1 - c0);
                            if (cand.band_bit(L) != bit) continue;             // each pair in its own band
                            if (evaluate_pair(s, core, sp, model, r0, c0, r1, c1, line)) lines.push_back(line);
                        }
                };

                for (int rm = std::max(mr_begin, r0 - 1); rm <= std::min(mr_end, r0 + static_cast<int>(m_hi)); ++rm) {
                    const int dr = rm - r0;
                    const int w_hi = static_cast<int>(std::sqrt(std::max(0.0, m_hi * m_hi - dr * dr)));
                    const int w_lo = static_cast<int>(std::sqrt(std::max(0.0, m_lo * m_lo - dr * dr)));
                    auto scan = [&](int from, int to) {   // midpoint columns [from, to]
                        for (int cm = std::max(from, mc_begin); cm <= std::min(to, mc_end); ++cm) visit(rm, cm);
                    };
                    if (w_lo == 0) {
                        scan(c0 - w_hi, c0 + w_hi);
                    } else {   // left and right part of the annulus
                        scan(c0 - w_hi, c0 - w_lo);
                        scan(c0 + w_lo, c0 + w_hi);
                    }
                }
            }
    }
    return lines;
}

}  // namespace hlf
