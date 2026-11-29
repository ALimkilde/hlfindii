#pragma once
// Everything that defines one search run, read from a TOML file.
//
// Missing keys keep their defaults (see params.hpp); unknown keys are errors,
// so typos do not pass silently. write_config writes the fully resolved
// config, so each result can be stored next to exactly how it was made.

#include <filesystem>
#include <string>
#include <string_view>

#include "dataset.hpp"
#include "mosaic.hpp"
#include "params.hpp"

namespace hlf {

struct AreaParams {
    Window window;                // required in the file
    double block_size_m = 5000;   // the area is searched in square blocks of this size (memory: ~90 MB per thread at 5 km)
};

struct Config {
    Dataset dataset;
    AreaParams area;
    SearchParams search;
    LineModelParams line_model;
    AnchorParams anchors;
    ClusterParams cluster;
};

// Throws std::runtime_error with a readable message on any problem.
// A relative dataset root is resolved against the config file's folder.
Config load_config(const std::filesystem::path& path);

// Apply parameter overrides given as TOML text (e.g. "[search]\nmin_score = 0.3").
// Only [search], [line_model], [anchors] and [cluster] may be overridden.
// Throws like load_config; cfg is unchanged on error.
void apply_overrides(Config& cfg, std::string_view toml_text);

std::string config_toml(const Config& cfg);   // the resolved config as TOML text
std::string config_json(const Config& cfg);   // the same, as a JSON object
void write_config(const Config& cfg, const std::filesystem::path& path);

}  // namespace hlf
