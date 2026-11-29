#include "run.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <exception>
#include <mutex>
#include <thread>

#include "search.hpp"

namespace hlf {

namespace {

using Clock = std::chrono::steady_clock;

double seconds(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

bool has_terrain(const Dataset& ds, const Window& w) {
    for (const TileId id : tiles_in(ds, w))
        if (std::filesystem::exists(ds.tile_path(Layer::Terrain, id))) return true;
    return false;
}

// Clusters a block's lines and keeps what the final clustering needs: the
// best lines of each cluster, and every line that may have a neighbour in
// another block (midpoint within the radius of the block's edge). `cluster`
// gets each kept line's cluster within the block.
std::vector<Line> reduce_block(const std::vector<Line>& lines, const Window& block, const ClusterParams& p,
                               std::vector<int>& cluster) {
    const std::vector<int> c = connected_groups(lines, p.radius_m);
    std::vector<Line> kept;
    for (const ClusteredLine& best : keep_best(lines, c, p)) {
        kept.push_back(best.line);
        cluster.push_back(best.cluster);
    }
    const double r = p.radius_m;
    for (size_t i = 0; i < lines.size(); ++i) {
        const double x = lines[i].mid_x(), y = lines[i].mid_y();
        if (x - block.x_min <= r || block.x_max - x <= r || y - block.y_min <= r || block.y_max - y <= r) {
            kept.push_back(lines[i]);
            cluster.push_back(c[i]);
        }
    }
    return kept;
}

}  // namespace

std::vector<Window> split_into_blocks(const Window& area, double size) {
    std::vector<Window> blocks;
    for (double y = area.y_min; y < area.y_max; y += size)
        for (double x = area.x_min; x < area.x_max; x += size)
            blocks.push_back({x, y, std::min(x + size, area.x_max), std::min(y + size, area.y_max)});
    return blocks;
}

RunResult run_search(const Config& cfg, int threads, const std::function<void(int, int)>& progress) {
    const auto t_start = Clock::now();
    const std::vector<Window> blocks = split_into_blocks(cfg.area.window, cfg.area.block_size_m);
    const LineModel model(cfg.line_model);

    RunResult result;
    result.stats.blocks = static_cast<int>(blocks.size());
    result.stats.threads = threads = std::max(1, std::min(threads, static_cast<int>(blocks.size())));

    std::vector<std::vector<Line>> per_block(blocks.size());   // all lines, or what reduce_block keeps
    std::vector<std::vector<int>> per_block_cluster(blocks.size());
    std::atomic<int> next{0};
    std::mutex mutex;   // guards stats and progress
    int done = 0;

    std::exception_ptr error;   // first error from a worker; rethrown after joining

    auto worker = [&] {
        for (int i = next++; i < static_cast<int>(blocks.size()); i = next++) {
            double load_s = 0, search_s = 0, cluster_s = 0;
            size_t found = 0;
            bool data = false;
            try {
                // A line needs terrain at its midpoint, which lies in the block.
                data = has_terrain(cfg.dataset, blocks[i]);
                if (data) {
                    auto t0 = Clock::now();
                    const SearchRasters s = load_search_rasters(cfg.dataset, blocks[i], cfg.search, cfg.anchors);
                    load_s = seconds(t0);
                    t0 = Clock::now();
                    per_block[i] = search_block(s, blocks[i], cfg.search, model);
                    search_s = seconds(t0);
                    found = per_block[i].size();
                    if (cfg.cluster.enabled) {
                        t0 = Clock::now();
                        per_block[i] = reduce_block(per_block[i], blocks[i], cfg.cluster, per_block_cluster[i]);
                        cluster_s = seconds(t0);
                    }
                }
            } catch (...) {
                std::lock_guard lock(mutex);
                if (!error) error = std::current_exception();
                next = static_cast<int>(blocks.size());   // stop the other workers
                return;
            }
            std::lock_guard lock(mutex);
            result.stats.blocks_with_data += data;
            result.stats.load_s += load_s;
            result.stats.search_s += search_s;
            result.stats.cluster_s += cluster_s;
            result.stats.raw_lines += found;
            ++done;
            if (progress) progress(done, static_cast<int>(blocks.size()));
        }
    };

    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) pool.emplace_back(worker);
    for (auto& t : pool) t.join();
    if (error) std::rethrow_exception(error);

    const auto t0 = Clock::now();
    if (cfg.cluster.enabled) {
        // Lines of one block cluster stay together; joined values are unique over all blocks.
        std::vector<Line> lines;
        std::vector<int> joined;
        for (size_t b = 0; b < blocks.size(); ++b) {
            const int offset = static_cast<int>(joined.size());
            lines.insert(lines.end(), per_block[b].begin(), per_block[b].end());
            for (const int c : per_block_cluster[b]) joined.push_back(offset + c);
        }
        result.lines = keep_best(lines, connected_groups(lines, cfg.cluster.radius_m, joined), cfg.cluster);
    } else {
        for (const auto& block : per_block)
            for (const Line& l : block) result.lines.push_back({l, -1, {}});
    }
    result.stats.cluster_s += seconds(t0);
    result.stats.wall_s = seconds(t_start);
    return result;
}

}  // namespace hlf
