#include "tile_io.hpp"

#include <lz4frame.h>
#include <png.h>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace hlf {

namespace {

namespace fs = std::filesystem;

struct RawTile {
    int rows = 0;
    int cols = 0;
    std::vector<uint16_t> values;   // row-major, little-endian host order
};

[[noreturn]] void fail(const fs::path& p, const std::string& msg) {
    throw std::runtime_error(p.string() + ": " + msg);
}

// --- LZ4: <name>.bin.lz4 (LZ4 frame of raw uint16) + <name>.hdr (ENVI header) ---

std::map<std::string, std::string> read_envi_header(const fs::path& p) {
    std::ifstream in(p);
    if (!in) fail(p, "cannot open header");
    std::map<std::string, std::string> kv;
    for (std::string line; std::getline(in, line);) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        auto trim = [](std::string s) {
            const auto b = s.find_first_not_of(" \t\r");
            const auto e = s.find_last_not_of(" \t\r");
            return b == std::string::npos ? std::string{} : s.substr(b, e - b + 1);
        };
        kv[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return kv;
}

RawTile read_lz4(const fs::path& p) {
    // "X.bin.lz4" -> "X.hdr"
    const fs::path hdr = p.parent_path() / (p.stem().stem().string() + ".hdr");
    auto kv = read_envi_header(hdr);
    if (kv["data type"] != "12") fail(hdr, "expected data type 12 (uint16)");
    if (kv["byte order"] != "0") fail(hdr, "expected byte order 0 (little-endian)");

    RawTile t;
    t.cols = std::stoi(kv.at("samples"));
    t.rows = std::stoi(kv.at("lines"));
    t.values.resize(static_cast<size_t>(t.rows) * t.cols);

    std::ifstream in(p, std::ios::binary);
    if (!in) fail(p, "cannot open");
    const std::vector<char> src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

    LZ4F_dctx* ctx = nullptr;
    if (LZ4F_isError(LZ4F_createDecompressionContext(&ctx, LZ4F_VERSION))) fail(p, "lz4 context");

    char* dst = reinterpret_cast<char*>(t.values.data());
    const size_t dst_total = t.values.size() * sizeof(uint16_t);
    size_t src_pos = 0, dst_pos = 0, ret = 1;
    while (ret != 0 && src_pos < src.size() && dst_pos < dst_total) {
        size_t dst_size = dst_total - dst_pos;
        size_t src_size = src.size() - src_pos;
        ret = LZ4F_decompress(ctx, dst + dst_pos, &dst_size, src.data() + src_pos, &src_size, nullptr);
        if (LZ4F_isError(ret)) {
            LZ4F_freeDecompressionContext(ctx);
            fail(p, LZ4F_getErrorName(ret));
        }
        src_pos += src_size;
        dst_pos += dst_size;
    }
    LZ4F_freeDecompressionContext(ctx);
    if (dst_pos != dst_total) fail(p, "decompressed size does not match header");
    return t;
}

// --- PNG: 16-bit grayscale ---

// Kept free of objects with destructors, because libpng reports errors via longjmp.
bool read_png_pixels(png_structp png, png_infop info, RawTile& t, std::string& err) {
    if (setjmp(png_jmpbuf(png))) {
        err = "libpng error";
        return false;
    }
    png_read_info(png, info);
    if (png_get_bit_depth(png, info) != 16 || png_get_color_type(png, info) != PNG_COLOR_TYPE_GRAY) {
        err = "expected 16-bit grayscale";
        return false;
    }
    png_set_swap(png);   // PNG stores 16-bit big-endian
    t.cols = static_cast<int>(png_get_image_width(png, info));
    t.rows = static_cast<int>(png_get_image_height(png, info));
    t.values.resize(static_cast<size_t>(t.rows) * t.cols);
    for (int r = 0; r < t.rows; ++r)
        png_read_row(png, reinterpret_cast<png_bytep>(&t.values[static_cast<size_t>(r) * t.cols]), nullptr);
    return true;
}

RawTile read_png(const fs::path& p) {
    FILE* f = std::fopen(p.c_str(), "rb");
    if (!f) fail(p, "cannot open");
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    png_infop info = png ? png_create_info_struct(png) : nullptr;

    RawTile t;
    std::string err = "cannot create libpng reader";
    bool ok = false;
    if (png && info) {
        png_init_io(png, f);
        ok = read_png_pixels(png, info, t, err);
    }
    png_destroy_read_struct(&png, &info, nullptr);
    std::fclose(f);
    if (!ok) fail(p, err);
    return t;
}

}  // namespace

std::optional<Raster<float>> load_tile(const Dataset& ds, Layer layer, TileId id) {
    if (layer == Layer::Surface && !ds.has_surface) return std::nullopt;

    const fs::path p = ds.tile_path(layer, id);
    if (!fs::exists(p)) return std::nullopt;

    const RawTile t = (ds.format == TileFormat::Lz4) ? read_lz4(p) : read_png(p);
    if (t.rows != t.cols) fail(p, "tile is not square");
    if (t.cols * ds.px_m != ds.tile_size_m) fail(p, "pixel size does not match dataset");

    Raster<float> out(t.rows, t.cols, ds.tile_georef(id, ds.px_m));
    constexpr float nan = std::numeric_limits<float>::quiet_NaN();
    for (size_t i = 0; i < t.values.size(); ++i)
        out.data[i] = (t.values[i] == 0) ? nan : t.values[i] / 10.0f;
    return out;
}

}  // namespace hlf
