#pragma once
// A found highline and its metrics. Heights in metres above sea level unless
// stated otherwise; positions in map coordinates (metres).

namespace hlf {

struct Line {
    double x1 = 0, y1 = 0;       // anchor 1
    double x2 = 0, y2 = 0;       // anchor 2
    double length = 0;

    double anchor1 = 0;          // anchor heights (terrain + allowed tree height)
    double anchor2 = 0;
    double rigging1 = 0;         // lower anchor height above the terrain at anchor 1
    double rigging2 = 0;         //   ... and at anchor 2
    double mid_terrain = 0;      // terrain height at the midpoint
    double height = 0;           // lower anchor height above mid_terrain

    double score = 0;            // fraction of the line where both falls are safe (see search.cpp)
    double walkable_m = 0;       // score * length
    double hmean_terrain = 0;    // mean space below a leash fall down to the terrain, over that part (-1 if none)
    double hmean_surface = 0;    //   ... down to the surface (-1 if none)
    double hmean = 0;            // min of the two

    double mid_x() const { return (x1 + x2) / 2; }
    double mid_y() const { return (y1 + y2) / 2; }
};

}  // namespace hlf
