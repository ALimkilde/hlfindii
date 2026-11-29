#include "config.hpp"

#include "cluster.hpp"

#define TOML_EXCEPTIONS 1
#include <tomlplusplus/toml.hpp>

#include <cmath>
#include <format>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace hlf {

namespace {

namespace fs = std::filesystem;

[[noreturn]] void fail(const std::string& msg) { throw std::runtime_error("config: " + msg); }

template <class T>
constexpr bool is_list = false;
template <class E>
constexpr bool is_list<std::vector<E>> = true;

// Reads values from one [section], remembering which keys were used so that
// unknown keys can be reported.
class Section {
public:
    Section(const toml::table& root, std::string name) : name_(std::move(name)) {
        const toml::node* n = root.get(name_);
        if (n && !n->is_table()) fail("[" + name_ + "] must be a table");
        table_ = n ? n->as_table() : nullptr;
    }

    template <class T>
    void get(const char* key, T& out) {
        used_.insert(key);
        const toml::node* n = table_ ? table_->get(key) : nullptr;
        if (!n) return;
        if constexpr (is_list<T>) {
            using E = typename T::value_type;
            const char* what = std::is_same_v<E, std::string> ? " must be a list of strings" : " must be a list of numbers";
            const toml::array* arr = n->as_array();
            if (!arr) fail(where(key) + what);
            out.clear();
            for (const auto& item : *arr) {
                auto v = item.value<E>();
                if (!v) fail(where(key) + what);
                out.push_back(*v);
            }
        } else {
            auto v = n->value<T>();
            if (!v) fail(where(key) + " has the wrong type");
            out = *v;
        }
    }

    template <class T>
    void require(const char* key, T& out) {
        if (!table_ || !table_->get(key)) fail(where(key) + " is required");
        get(key, out);
    }

    void check_no_unknown_keys() const {
        if (!table_) return;
        for (const auto& [k, v] : *table_)
            if (!used_.contains(std::string(k.str()))) fail("unknown key " + where(std::string(k.str())));
    }

private:
    std::string where(const std::string& key) const { return name_ + "." + key; }

    std::string name_;
    const toml::table* table_ = nullptr;
    std::set<std::string> used_;
};

Dataset read_dataset(const toml::table& root, const fs::path& base_dir) {
    Section s(root, "dataset");
    std::string name = "denmark", format = "lz4", dir;
    s.get("name", name);
    s.get("format", format);
    s.require("root", dir);
    s.check_no_unknown_keys();

    TileFormat f;
    if (format == "lz4") f = TileFormat::Lz4;
    else if (format == "png") f = TileFormat::Png;
    else fail("dataset.format must be \"lz4\" or \"png\", got \"" + format + "\"");

    fs::path p = dir;
    if (p.is_relative()) p = base_dir / p;
    p = fs::weakly_canonical(p);

    if (name == "denmark") return denmark(p, f);
    if (name == "sweden") return sweden(p, f);
    fail("dataset.name: unknown dataset \"" + name + "\" (known: denmark, sweden)");
}

void validate(const Config& c) {
    const Window& w = c.area.window;
    if (!(w.x_min < w.x_max && w.y_min < w.y_max)) fail("area: need x_min < x_max and y_min < y_max");
    if (!(c.area.block_size_m > 0)) fail("area.block_size_m must be positive");

    const SearchParams& s = c.search;
    if (!(0 < s.min_length_m && s.min_length_m < s.max_length_m))
        fail("search: need 0 < min_length_m < max_length_m");
    const double ratio = s.px_m / c.dataset.px_m;
    if (!(ratio >= 1 && std::abs(ratio - std::round(ratio)) < 1e-9))
        fail(std::format("search.px_m must be a whole multiple of the tile pixel size ({} m)", c.dataset.px_m));

    const LineModelParams& m = c.line_model;
    const size_t n = m.band_from_m.size();
    if (n == 0 || m.band_from_m[0] != 0) fail("line_model.band_from_m must start at 0");
    if (m.sag_ratio.size() != n || m.backup_b0_m.size() != n || m.backup_b1.size() != n)
        fail("line_model: band_from_m, sag_ratio, backup_b0_m and backup_b1 must have the same length");
    for (size_t i = 0; i < n; ++i) {
        if (i > 0 && !(m.band_from_m[i] > m.band_from_m[i - 1])) fail("line_model.band_from_m must be increasing");
        // The prefilter needs the required midpoint drop to grow with L within a band.
        if (!(m.sag_ratio[i] + m.backup_b1[i] > 0)) fail("line_model: need sag_ratio + backup_b1 > 0 in every band");
    }
    if (!(m.walk_shape >= 0 && m.backup_shape >= 0)) fail("line_model: walk_shape and backup_shape must be >= 0");

    if (!(c.cluster.radius_m > 0)) fail("cluster.radius_m must be positive");
    for (const auto& name : c.cluster.keep)
        if (!is_known_metric(name))
            fail("cluster.keep: unknown metric \"" + name + "\" (known: walkable, score, hmean, height, rigging_height)");
}

std::string format_name(TileFormat f) { return f == TileFormat::Lz4 ? "lz4" : "png"; }

std::string number_list(const std::vector<double>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) out += std::format("{}{}", i ? ", " : "", v[i]);
    return out + "]";
}

std::string quoted_list(const std::vector<std::string>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) out += (i ? ", \"" : "\"") + v[i] + "\"";
    return out + "]";
}

}  // namespace

namespace {

toml::table parse_toml(std::string_view text, const std::string& source) {
    try {
        return toml::parse(text, source);
    } catch (const toml::parse_error& e) {
        std::ostringstream msg;
        msg << source << ": " << e.description() << " (line " << e.source().begin.line << ")";
        fail(msg.str());
    }
}

void check_sections(const toml::table& root, const std::set<std::string>& allowed) {
    for (const auto& [k, v] : root)
        if (!allowed.contains(std::string(k.str()))) fail("section [" + std::string(k.str()) + "] not allowed here");
}

// The parameter sections; every key is optional.
void read_params(const toml::table& root, Config& c) {
    Section search(root, "search");
    search.get("px_m", c.search.px_m);
    search.get("min_length_m", c.search.min_length_m);
    search.get("max_length_m", c.search.max_length_m);
    search.get("min_score", c.search.min_score);
    search.check_no_unknown_keys();

    Section lm(root, "line_model");
    lm.get("band_from_m", c.line_model.band_from_m);
    lm.get("sag_ratio", c.line_model.sag_ratio);
    lm.get("backup_b0_m", c.line_model.backup_b0_m);
    lm.get("backup_b1", c.line_model.backup_b1);
    lm.get("walk_shape", c.line_model.walk_shape);
    lm.get("backup_shape", c.line_model.backup_shape);
    lm.get("leash_clearance_m", c.line_model.leash_clearance_m);
    lm.get("walk_clearance_m", c.line_model.walk_clearance_m);
    lm.get("obstacle_free_m", c.line_model.obstacle_free_m);
    lm.check_no_unknown_keys();

    Section anchors(root, "anchors");
    anchors.get("max_tree_anchor_m", c.anchors.max_tree_anchor_m);
    anchors.get("max_tree_fraction", c.anchors.max_tree_fraction);
    anchors.check_no_unknown_keys();

    Section cluster(root, "cluster");
    cluster.get("enabled", c.cluster.enabled);
    cluster.get("radius_m", c.cluster.radius_m);
    cluster.get("keep", c.cluster.keep);
    cluster.check_no_unknown_keys();
}

}  // namespace

Config load_config(const fs::path& path) {
    std::ifstream in(path);
    if (!in) fail("cannot open " + path.string());
    std::stringstream text;
    text << in.rdbuf();
    const toml::table root = parse_toml(text.str(), path.string());

    check_sections(root, {"dataset", "area", "search", "line_model", "anchors", "cluster"});

    Config c;
    c.dataset = read_dataset(root, path.parent_path());

    Section area(root, "area");
    area.require("x_min", c.area.window.x_min);
    area.require("y_min", c.area.window.y_min);
    area.require("x_max", c.area.window.x_max);
    area.require("y_max", c.area.window.y_max);
    area.get("block_size_m", c.area.block_size_m);
    area.check_no_unknown_keys();

    read_params(root, c);
    validate(c);
    return c;
}

void apply_overrides(Config& cfg, std::string_view toml_text) {
    const toml::table root = parse_toml(toml_text, "overrides");
    check_sections(root, {"search", "line_model", "anchors", "cluster"});
    Config c = cfg;
    read_params(root, c);
    validate(c);
    cfg = c;
}

std::string config_json(const Config& cfg) {
    std::ostringstream out;
    out << toml::json_formatter{parse_toml(config_toml(cfg), "config")};
    return out.str();
}

std::string config_toml(const Config& c) {
    std::ostringstream out;

    const Window& w = c.area.window;
    out << "# Resolved hlfind config: every value used by the run.\n\n";
    out << std::format("[dataset]\nname = \"{}\"\nformat = \"{}\"\nroot = '{}'\n\n",
                       c.dataset.name, format_name(c.dataset.format), c.dataset.root.string());
    out << std::format("[area]\nx_min = {}\ny_min = {}\nx_max = {}\ny_max = {}\nblock_size_m = {}\n\n",
                       w.x_min, w.y_min, w.x_max, w.y_max, c.area.block_size_m);
    const SearchParams& s = c.search;
    out << std::format("[search]\npx_m = {}\nmin_length_m = {}\nmax_length_m = {}\nmin_score = {}\n\n",
                       s.px_m, s.min_length_m, s.max_length_m, s.min_score);
    const LineModelParams& m = c.line_model;
    out << std::format(
        "[line_model]\nband_from_m = {}\nsag_ratio = {}\nbackup_b0_m = {}\nbackup_b1 = {}\n"
        "walk_shape = {}\nbackup_shape = {}\nleash_clearance_m = {}\nwalk_clearance_m = {}\n"
        "obstacle_free_m = {}\n\n",
        number_list(m.band_from_m), number_list(m.sag_ratio), number_list(m.backup_b0_m), number_list(m.backup_b1),
        m.walk_shape, m.backup_shape, m.leash_clearance_m, m.walk_clearance_m, m.obstacle_free_m);
    out << std::format("[anchors]\nmax_tree_anchor_m = {}\nmax_tree_fraction = {}\n\n",
                       c.anchors.max_tree_anchor_m, c.anchors.max_tree_fraction);
    out << std::format("[cluster]\nenabled = {}\nradius_m = {}\nkeep = {}\n", c.cluster.enabled, c.cluster.radius_m,
                       quoted_list(c.cluster.keep));
    return out.str();
}

void write_config(const Config& c, const fs::path& path) {
    std::ofstream out(path);
    out << config_toml(c);
    if (!out) fail("cannot write " + path.string());
}

}  // namespace hlf
