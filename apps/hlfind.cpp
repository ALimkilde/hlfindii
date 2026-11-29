// hlfind: search an area for highline spots.
//
//   hlfind <config.toml> [-o <output dir>] [-j <threads>]
//
// Writes <output dir>/lines.csv (clustered lines), <output dir>/raw_lines.csv
// (every valid line) and <output dir>/config.toml (the resolved config).

#include <cstdio>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

#include "config.hpp"
#include "output.hpp"
#include "run.hpp"

namespace {

int usage() {
    std::cerr << "usage: hlfind <config.toml> [-o <output dir>] [-j <threads>]\n";
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    std::filesystem::path config_path, out_dir = "out";
    int threads = static_cast<int>(std::thread::hardware_concurrency());

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if ((arg == "-o" || arg == "-j") && i + 1 < argc) {
            const std::string value = argv[++i];
            if (arg == "-o") out_dir = value;
            else threads = std::stoi(value);
        } else if (!arg.empty() && arg[0] != '-' && config_path.empty()) {
            config_path = arg;
        } else {
            return usage();
        }
    }
    if (config_path.empty()) return usage();

    try {
        const hlf::Config cfg = hlf::load_config(config_path);
        std::filesystem::create_directories(out_dir);
        hlf::write_config(cfg, out_dir / "config.toml");

        const hlf::RunResult r = hlf::run_search(cfg, threads, [](int done, int total) {
            std::fprintf(stderr, "\rblocks %d / %d", done, total);
            if (done == total) std::fprintf(stderr, "\n");
        });

        hlf::write_csv(r.lines, cfg.dataset.crs, out_dir / "lines.csv");
        std::vector<hlf::ClusteredLine> raw;   // raw lines, unclustered (cluster = -1)
        for (const hlf::Line& l : r.raw) raw.push_back({l, -1, {}});
        hlf::write_csv(raw, cfg.dataset.crs, out_dir / "raw_lines.csv");

        const hlf::RunStats& s = r.stats;
        int clusters = 0;
        for (const auto& c : r.lines) clusters = std::max(clusters, c.cluster + 1);
        std::printf("%zu raw lines -> %d spots, %zu lines kept\n", r.raw.size(), clusters, r.lines.size());
        std::printf("%d blocks (%d with data), %d threads\n", s.blocks, s.blocks_with_data, s.threads);
        std::printf("time: %.1f s wall | thread time: load %.1f s, search %.1f s | cluster %.2f s\n", s.wall_s,
                    s.load_s, s.search_s, s.cluster_s);
        std::printf("written to %s\n", out_dir.string().c_str());
    } catch (const std::exception& e) {
        std::cerr << "hlfind: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
