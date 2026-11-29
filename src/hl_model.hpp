#pragma once
// The highline model: how far below the anchors the line, a walker on it, or
// a fall from it reaches, along the line.
//
// Everything the search knows about "what a highline needs" goes through this
// class, so trying a different model only means changing this file.
//
// All depths are measured downwards from the reference height, which is the
// height of the lower anchor. d is the distance from an anchor along the line,
// L is the line length, both in metres. With g = 4 u (1 - u), u = d / L:
//
//     sag    = sag_ratio L f(g, walk_shape)              the walker's ring
//     leash  = sag + leash_clearance_m                   feet in a leash fall
//     backup = leash + (b0 + b1 L) f(g, backup_shape)    feet in a backup fall
//
// f(g, k) = g (1 + k) / (1 + k g) is 0 at the anchors and 1 at mid-span; k > 0
// makes it fuller than a parabola. sag_ratio, b0 and b1 come from the rigging
// band of L. See docs/height_rule.md.

#include <algorithm>
#include <cstddef>

#include "params.hpp"

namespace hlf {

enum class Clearance {
    Walk,     // the walker: nothing may stick up into this
    Leash,    // a leash fall: the surface (trees, buildings) must be below this
    Backup,   // a backup fall: the terrain must be below this
};

class LineModel {
public:
    explicit LineModel(const LineModelParams& p) : p_(p) {}

    // How far the walker's leash ring hangs below the reference height.
    double sag(double d, double L) const {
        return p_.sag_ratio[band(L)] * L * shape(d, L, p_.walk_shape);
    }

    // How far below the reference height the given space must be clear.
    double depth(Clearance k, double d, double L) const {
        const double leash = sag(d, L) + p_.leash_clearance_m;
        switch (k) {
            case Clearance::Walk: return sag(d, L) + p_.walk_clearance_m;
            case Clearance::Leash: return leash;
            case Clearance::Backup: {
                const size_t b = band(L);
                return leash + (p_.backup_b0_m[b] + p_.backup_b1[b] * L) * shape(d, L, p_.backup_shape);
            }
        }
        return 0;
    }

    // How far below the reference height the terrain at the midpoint must be:
    // a backup fall from the middle must clear it.
    double required_mid_drop(double L) const { return depth(Clearance::Backup, L / 2, L); }

    // Lower bound of required_mid_drop over lengths in [L_lo, L_hi]. It grows
    // with L within a band (validated in config.cpp) but may drop where a band
    // starts, so the minimum is at L_lo or at a band start inside the range.
    double min_required_mid_drop(double L_lo, double L_hi) const {
        double m = required_mid_drop(L_lo);
        for (double from : p_.band_from_m)
            if (from > L_lo && from <= L_hi) m = std::min(m, required_mid_drop(from));
        return m;
    }

    // Obstacles close to the anchors are ignored (you can often rig past them).
    bool checks_obstacles_at(double d, double L) const {
        return d > p_.obstacle_free_m && d < L - p_.obstacle_free_m;
    }

private:
    // Index of the rigging band that L falls in (band_from_m is increasing, starts at 0).
    size_t band(double L) const {
        size_t b = 0;
        while (b + 1 < p_.band_from_m.size() && L >= p_.band_from_m[b + 1]) ++b;
        return b;
    }

    static double shape(double d, double L, double k) {
        const double g = 4 * d * (L - d) / (L * L);
        return g * (1 + k) / (1 + k * g);
    }

    LineModelParams p_;
};

}  // namespace hlf
