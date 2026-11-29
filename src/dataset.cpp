#include "dataset.hpp"

#include <cmath>

namespace hlf {

namespace {

void replace_all(std::string& s, const std::string& from, const std::string& to) {
    for (size_t pos = s.find(from); pos != std::string::npos; pos = s.find(from, pos + to.size()))
        s.replace(pos, from.size(), to);
}

}  // namespace

std::filesystem::path Dataset::tile_path(Layer layer, TileId id) const {
    std::string name = pattern;
    replace_all(name, "{layer}", layer == Layer::Terrain ? "DTM" : "DSM");
    replace_all(name, "{n}", std::to_string(id.north));
    replace_all(name, "{e}", std::to_string(id.east));
    name += (format == TileFormat::Lz4) ? ".bin.lz4" : ".png";
    return root / name;
}

GeoRef Dataset::tile_georef(TileId id, double px) const {
    return {id.east * id_unit_m, id.north * id_unit_m + tile_size_m, px};
}

TileId Dataset::tile_of(double x, double y) const {
    const int n = static_cast<int>(std::floor(y / tile_size_m)) * id_step();
    const int e = static_cast<int>(std::floor(x / tile_size_m)) * id_step();
    return {n, e};
}

Dataset denmark(const std::filesystem::path& root, TileFormat format) {
    Dataset d;
    d.name = "denmark";
    d.root = root;
    d.format = format;
    d.pattern = "{layer}/{layer}_1km_{n}_{e}";
    d.tile_size_m = 1000;
    d.px_m = 2;
    d.id_unit_m = 1000;
    d.has_surface = true;
    d.crs = utm32n();
    return d;
}

Dataset sweden(const std::filesystem::path& root, TileFormat format) {
    Dataset d;
    d.name = "sweden";
    d.root = root;
    d.format = format;
    d.pattern = "{layer}/{n}_{e}_25";
    d.tile_size_m = 2500;
    d.px_m = 2;
    d.id_unit_m = 100;
    d.has_surface = false;
    d.crs = sweref99tm();
    return d;
}

}  // namespace hlf
