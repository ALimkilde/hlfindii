#pragma once
// Describes a folder of elevation tiles: where they are, how they are named
// and what map area each tile covers. Nothing outside this file should know
// dataset-specific naming conventions.

#include <filesystem>
#include <string>

#include "projection.hpp"
#include "raster.hpp"

namespace hlf {

enum class TileFormat { Lz4, Png };
enum class Layer { Terrain, Surface };   // DTM, DSM

// Tile identifier as it appears in the file name, e.g. DTM_1km_6175_535 -> {6175, 535}.
struct TileId {
    int north = 0;
    int east = 0;
    bool operator==(const TileId&) const = default;
};

struct Dataset {
    std::string name;            // e.g. "denmark"
    std::filesystem::path root;
    TileFormat format = TileFormat::Lz4;

    // File name pattern relative to root, without extension.
    // {layer} -> DTM/DSM, {n} -> TileId::north, {e} -> TileId::east.
    std::string pattern;

    double tile_size_m = 1000;   // side length of one tile
    double px_m = 2;             // pixel size of the stored tiles
    double id_unit_m = 1000;     // TileId value * id_unit_m = south-west corner in metres
    bool has_surface = true;     // whether DSM tiles exist
    TransverseMercator crs;      // map projection of the tiles

    std::filesystem::path tile_path(Layer layer, TileId id) const;

    // Map area of a tile, for a raster of the given pixel size.
    GeoRef tile_georef(TileId id, double px) const;

    // Tile containing a map point.
    TileId tile_of(double x, double y) const;

    // Distance between neighbouring tile ids (DK: 1, Sweden: 25).
    int id_step() const { return static_cast<int>(tile_size_m / id_unit_m); }
};

// Danish DHM: UTM 32N, 1 km tiles named {DTM,DSM}/{DTM,DSM}_1km_<north km>_<east km>.
Dataset denmark(const std::filesystem::path& root, TileFormat format);

// Swedish Lantmäteriet DTM (no DSM): SWEREF99 TM, 2.5 km tiles named
// DTM/<north hm>_<east hm>_25, e.g. 61325_3875_25 has its south-west corner at
// (387500, 6132500).
Dataset sweden(const std::filesystem::path& root, TileFormat format);

}  // namespace hlf
