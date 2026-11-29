#include "server.hpp"

#include <httplib/httplib.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <mutex>
#include <sstream>
#include <stdexcept>

#include "config.hpp"
#include "output.hpp"
#include "profile.hpp"
#include "projection.hpp"
#include "run.hpp"

namespace hlf {

namespace {

namespace fs = std::filesystem;

std::string read_file(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + p.string());
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

std::string json_string(const std::string& s) {
    std::string out = "\"";
    for (const char ch : s) {
        if (ch == '"' || ch == '\\') out += '\\', out += ch;
        else if (ch == '\n') out += "\\n";
        else if (static_cast<unsigned char>(ch) < 0x20) out += ' ';
        else out += ch;
    }
    return out + "\"";
}

void send_error(httplib::Response& res, int status, const std::string& msg) {
    res.status = status;
    res.set_content("{\"error\":" + json_string(msg) + "}", "application/json");
}

double number_param(const httplib::Request& req, const char* name) {
    if (!req.has_param(name)) throw std::runtime_error(std::string("missing parameter ") + name);
    try {
        return std::stod(req.get_param_value(name));
    } catch (const std::exception&) {
        throw std::runtime_error(std::string("parameter ") + name + " is not a number");
    }
}

// Bounding box in map coordinates of a lat/lon rectangle.
Window window_of(const TransverseMercator& crs, double south, double west, double north, double east) {
    Window w{1e300, 1e300, -1e300, -1e300};
    for (const double lat : {south, north})
        for (const double lon : {west, east}) {
            const MapPoint p = from_latlon(crs, {lat, lon});
            w.x_min = std::min(w.x_min, p.x), w.x_max = std::max(w.x_max, p.x);
            w.y_min = std::min(w.y_min, p.y), w.y_max = std::max(w.y_max, p.y);
        }
    return w;
}

std::string profile_json(const Profile& p) {
    auto array = [](const auto& v) {
        std::string out = "[";
        for (size_t i = 0; i < v.size(); ++i)
            out += (i ? "," : "") + (std::isnan(v[i]) ? std::string("null") : std::format("{:.2f}", v[i]));
        return out + "]";
    };
    return "{\"d\":" + array(p.d) + ",\"terrain\":" + array(p.terrain) + ",\"surface\":" + array(p.surface) + "}";
}

}  // namespace

struct Server::Impl {
    ServerOptions opts;
    Config base;          // the database's config
    httplib::Server http;
    std::mutex marks_mutex;
    int port = 0;
};

Server::Server(ServerOptions opts) : impl_(std::make_unique<Impl>()) {
    Impl& s = *impl_;
    s.opts = std::move(opts);
    s.base = load_config(s.opts.db_dir / "config.toml");
    if (!fs::exists(s.opts.db_dir / "spots.json"))
        throw std::runtime_error((s.opts.db_dir / "spots.json").string() + " not found");
    if (!s.http.set_mount_point("/", s.opts.frontend_dir.string()))
        throw std::runtime_error("frontend folder not found: " + s.opts.frontend_dir.string());

    s.http.Get("/api/spots", [&s](const httplib::Request&, httplib::Response& res) {
        try {
            res.set_content(read_file(s.opts.db_dir / "spots.json"), "application/json");
        } catch (const std::exception& e) {
            send_error(res, 500, e.what());
        }
    });

    s.http.Get("/api/marks", [&s](const httplib::Request&, httplib::Response& res) {
        std::lock_guard lock(s.marks_mutex);
        const fs::path p = s.opts.db_dir / "marks.json";
        res.set_content(fs::exists(p) ? read_file(p) : R"({"spots":[],"areas":[]})", "application/json");
    });

    s.http.Put("/api/marks", [&s](const httplib::Request& req, httplib::Response& res) {
        const auto start = req.body.find_first_not_of(" \t\r\n");
        if (start == std::string::npos || req.body[start] != '{') return send_error(res, 400, "expected a JSON object");
        if (req.body.size() > 20'000'000) return send_error(res, 413, "marks too large");

        std::lock_guard lock(s.marks_mutex);
        const fs::path p = s.opts.db_dir / "marks.json", tmp = s.opts.db_dir / "marks.json.tmp";
        try {
            write_text(req.body, tmp);
            fs::rename(tmp, p);   // atomic: never a half-written marks.json
            res.set_content("{}", "application/json");
        } catch (const std::exception& e) {
            send_error(res, 500, e.what());
        }
    });

    s.http.Get("/api/profile", [&s](const httplib::Request& req, httplib::Response& res) {
        try {
            const double x1 = number_param(req, "x1"), y1 = number_param(req, "y1");
            const double x2 = number_param(req, "x2"), y2 = number_param(req, "y2");
            if (std::hypot(x2 - x1, y2 - y1) > 5000) return send_error(res, 400, "line longer than 5 km");
            res.set_content(profile_json(sample_profile(s.base.dataset, x1, y1, x2, y2)), "application/json");
        } catch (const std::exception& e) {
            send_error(res, 400, e.what());
        }
    });

    s.http.Post("/api/search", [&s](const httplib::Request& req, httplib::Response& res) {
        try {
            Config c = s.base;
            apply_overrides(c, req.body);
            const double south = number_param(req, "south"), west = number_param(req, "west");
            const double north = number_param(req, "north"), east = number_param(req, "east");
            const Window w = window_of(c.dataset.crs, south, west, north, east);
            const double km2 = (w.x_max - w.x_min) * (w.y_max - w.y_min) / 1e6;
            if (!(km2 > 0)) return send_error(res, 400, "empty area");
            if (km2 > s.opts.max_search_km2)
                return send_error(res, 400, std::format("area is {:.1f} km2; at most {} km2 allowed", km2, s.opts.max_search_km2));

            c.area.window = w;
            c.area.block_size_m = 1000;   // small blocks: more threads busy on a small area
            const RunResult r = run_search(c, s.opts.threads);
            res.set_content(spots_json(c, r), "application/json");
        } catch (const std::exception& e) {
            send_error(res, 400, e.what());
        }
    });
}

Server::~Server() = default;

int Server::bind() {
    Impl& s = *impl_;
    s.port = (s.opts.port == 0) ? s.http.bind_to_any_port(s.opts.host) : s.opts.port;
    if (s.opts.port != 0 && !s.http.bind_to_port(s.opts.host, s.opts.port)) s.port = -1;
    if (s.port <= 0) throw std::runtime_error(std::format("cannot listen on {}:{}", s.opts.host, s.opts.port));
    return s.port;
}

void Server::run() { impl_->http.listen_after_bind(); }

void Server::stop() { impl_->http.stop(); }

}  // namespace hlf
