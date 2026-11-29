#pragma once
// The highline model: how far below the anchors the line, a walker on it, or
// a fall from it reaches, along the line.
//
// Everything the search knows about "what a highline needs" goes through this
// class, so trying a different model only means changing this file.
//
// All depths are measured downwards from the reference height, which is the
// height of the lower anchor. d is the distance from an anchor along the line,
// L is the line length, both in metres.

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

    // How far the line hangs below the reference height.
    double sag(double d, double L) const { return 4 * p_.sag_ratio * d * (L - d) / L; }

    // How far below the reference height the terrain at the midpoint must be.
    // (Old HLFinder: hlheight(L) = 0.08 L + 8.)
    double required_mid_drop(double L) const { return sag(L / 2, L) + p_.mid_clearance_m; }

    // How far below the reference height the given space must be clear.
    double depth(Clearance k, double d, double L) const { return sag(d, L) + clearance(k); }

    // Obstacles close to the anchors are ignored (you can often rig past them).
    bool checks_obstacles_at(double d, double L) const {
        return d > p_.obstacle_free_m && d < L - p_.obstacle_free_m;
    }

private:
    double clearance(Clearance k) const {
        switch (k) {
            case Clearance::Walk: return p_.walk_clearance_m;
            case Clearance::Leash: return p_.leash_clearance_m;
            case Clearance::Backup: return p_.backup_clearance_m;
        }
        return 0;
    }

    LineModelParams p_;
};

}  // namespace hlf
