#include "output.hpp"

#include <format>
#include <fstream>
#include <stdexcept>

namespace hlf {

void write_csv(const std::vector<ClusteredLine>& lines, const TransverseMercator& crs,
               const std::filesystem::path& path) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write " + path.string());

    out << "cluster,best_for,"
           "x1,y1,x2,y2,lat1,lon1,lat2,lon2,mid_lat,mid_lon,"
           "length,height,anchor1,anchor2,rigging1,rigging2,mid_terrain,"
           "score,walkable_m,hmean_terrain,hmean_surface,hmean\n";

    for (const ClusteredLine& c : lines) {
        const Line& l = c.line;
        std::string best;
        for (const auto& name : c.best_for) best += (best.empty() ? "" : ";") + name;

        const LatLon a = to_latlon(crs, l.x1, l.y1), b = to_latlon(crs, l.x2, l.y2);
        const LatLon m = to_latlon(crs, l.mid_x(), l.mid_y());

        out << std::format("{},{},{:.1f},{:.1f},{:.1f},{:.1f},{:.7f},{:.7f},{:.7f},{:.7f},{:.7f},{:.7f},", c.cluster,
                           best, l.x1, l.y1, l.x2, l.y2, a.lat, a.lon, b.lat, b.lon, m.lat, m.lon);
        out << std::format("{:.1f},{:.2f},{:.2f},{:.2f},{:.2f},{:.2f},{:.2f},", l.length, l.height, l.anchor1,
                           l.anchor2, l.rigging1, l.rigging2, l.mid_terrain);
        out << std::format("{:.3f},{:.1f},{:.2f},{:.2f},{:.2f}\n", l.score, l.walkable_m, l.hmean_terrain,
                           l.hmean_surface, l.hmean);
    }
    if (!out) throw std::runtime_error("error writing " + path.string());
}

}  // namespace hlf
