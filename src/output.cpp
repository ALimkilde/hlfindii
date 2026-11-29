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

std::string lines_json(const std::vector<ClusteredLine>& lines, const TransverseMercator& crs) {
    std::string out = "[";
    for (size_t i = 0; i < lines.size(); ++i) {
        const ClusteredLine& c = lines[i];
        const Line& l = c.line;
        std::string best;
        for (const auto& name : c.best_for) best += (best.empty() ? "\"" : ",\"") + name + "\"";

        const LatLon a = to_latlon(crs, l.x1, l.y1), b = to_latlon(crs, l.x2, l.y2);
        const LatLon m = to_latlon(crs, l.mid_x(), l.mid_y());

        out += i ? ",\n" : "\n";
        out += std::format(
            "{{\"cluster\":{},\"best_for\":[{}],\"x1\":{:.1f},\"y1\":{:.1f},\"x2\":{:.1f},\"y2\":{:.1f},"
            "\"lat1\":{:.7f},\"lon1\":{:.7f},\"lat2\":{:.7f},\"lon2\":{:.7f},\"mid_lat\":{:.7f},\"mid_lon\":{:.7f},",
            c.cluster, best, l.x1, l.y1, l.x2, l.y2, a.lat, a.lon, b.lat, b.lon, m.lat, m.lon);
        out += std::format(
            "\"length\":{:.1f},\"height\":{:.2f},\"anchor1\":{:.2f},\"anchor2\":{:.2f},\"rigging1\":{:.2f},"
            "\"rigging2\":{:.2f},\"mid_terrain\":{:.2f},\"score\":{:.3f},\"walkable_m\":{:.1f},"
            "\"hmean_terrain\":{:.2f},\"hmean_surface\":{:.2f},\"hmean\":{:.2f}}}",
            l.length, l.height, l.anchor1, l.anchor2, l.rigging1, l.rigging2, l.mid_terrain, l.score, l.walkable_m,
            l.hmean_terrain, l.hmean_surface, l.hmean);
    }
    return out + "\n]";
}

std::string spots_json(const Config& cfg, const RunResult& r) {
    const RunStats& s = r.stats;
    return std::format(
        "{{\"config\":{},\n\"stats\":{{\"raw_lines\":{},\"blocks\":{},\"blocks_with_data\":{},\"threads\":{},"
        "\"wall_s\":{:.2f}}},\n\"lines\":{}}}\n",
        config_json(cfg), r.raw.size(), s.blocks, s.blocks_with_data, s.threads, s.wall_s,
        lines_json(r.lines, cfg.dataset.crs));
}

void write_text(const std::string& text, const std::filesystem::path& path) {
    std::ofstream out(path);
    out << text;
    if (!out) throw std::runtime_error("cannot write " + path.string());
}

}  // namespace hlf
