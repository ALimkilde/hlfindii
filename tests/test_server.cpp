#include <doctest/doctest.h>

#include <httplib/httplib.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <thread>

#include "config.hpp"
#include "output.hpp"
#include "server.hpp"

using namespace hlf;
namespace fs = std::filesystem;

namespace {

// A tiny database: the old benchmark's best spot, so searches have something to find.
fs::path make_db() {
    const fs::path db = fs::temp_directory_path() / "hlfind_test_db";
    fs::remove_all(db);
    fs::create_directories(db / "frontend");
    std::ofstream(db / "frontend" / "index.html") << "<p>hello</p>";

    std::ofstream(db / "in.toml") << "[dataset]\nroot = '" << (fs::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4").string()
                                  << "'\n[area]\nx_min = 532800\ny_min = 6178950\nx_max = 532900\ny_max = 6179050\n";
    const Config cfg = load_config(db / "in.toml");
    write_config(cfg, db / "config.toml");
    write_text(spots_json(cfg, RunResult{}), db / "spots.json");
    return db;
}

struct Running {
    Server server;
    int port;
    std::thread thread;
    explicit Running(const ServerOptions& o) : server(o), port(server.bind()), thread([this] { server.run(); }) {}
    ~Running() {
        server.stop();
        thread.join();
    }
};

}  // namespace

TEST_CASE("Server endpoints") {
    const fs::path db = make_db();
    ServerOptions opts;
    opts.db_dir = db;
    opts.marks_file = db / "marks.json";
    opts.frontend_dir = db / "frontend";
    opts.port = 0;   // any free port
    opts.threads = 2;
    Running s(opts);
    httplib::Client client("127.0.0.1", s.port);

    SUBCASE("static files and spots") {
        auto r = client.Get("/index.html");
        REQUIRE(r);
        CHECK(r->body == "<p>hello</p>");
        r = client.Get("/api/spots");
        REQUIRE(r);
        CHECK(r->status == 200);
        CHECK(r->body.find("\"lines\":[") != std::string::npos);
    }

    SUBCASE("marks round-trip") {
        auto r = client.Get("/api/marks");
        REQUIRE(r);
        CHECK(r->body == R"({"spots":[],"areas":[]})");   // nothing saved yet

        const std::string marks = R"({"spots":[{"note":"nice"}],"areas":[]})";
        r = client.Put("/api/marks", marks, "application/json");
        REQUIRE(r);
        CHECK(r->status == 200);
        CHECK(client.Get("/api/marks")->body == marks);

        r = client.Put("/api/marks", "not json", "application/json");
        CHECK(r->status == 400);
        CHECK(client.Get("/api/marks")->body == marks);   // unchanged
    }

    SUBCASE("profile") {
        if (!fs::exists(fs::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4")) return;
        // The benchmark line found by test_search: 204 m, so ~103 samples at 2 m.
        auto r = client.Get("/api/profile?x1=532742&y1=6179000&x2=532946&y2=6178990");
        REQUIRE(r);
        CHECK(r->status == 200);
        const size_t samples = std::count(r->body.begin(), r->body.end(), ',') / 3 + 1;
        MESSAGE(samples << " samples");
        CHECK(samples > 95);
        CHECK(samples < 110);
        CHECK(r->body.find("\"surface\":[") != std::string::npos);
        CHECK(client.Get("/api/profile?x1=0&y1=0&x2=9000&y2=0")->status == 400);
    }

    SUBCASE("search errors") {
        auto r = client.Post("/api/search?south=55.7&west=9.5&north=55.8&east=9.6", "", "text/plain");
        REQUIRE(r);
        CHECK(r->status == 400);
        CHECK(r->body.find("at most 25 km2") != std::string::npos);   // ~70 km2

        r = client.Post("/api/search?south=55.7", "", "text/plain");
        CHECK(r->status == 400);
        CHECK(r->body.find("missing parameter west") != std::string::npos);

        r = client.Post("/api/search?south=55.7&west=9.5&north=55.701&east=9.501", "[area]\nx_min = 1\n", "text/plain");
        CHECK(r->status == 400);
        CHECK(r->body.find("not allowed") != std::string::npos);
    }

    SUBCASE("search finds the benchmark spot, with and without clustering") {
        if (!fs::exists(fs::path(HLF_DATA_DIR) / "all_denmark_UTM_32N_LZ4")) return;
        // 200 x 200 m around (532850, 6179000): lat/lon from `cs2cs EPSG:25832 EPSG:4326`.
        const std::string q = "/api/search?south=55.75468&west=9.52181&north=55.75646&east=9.52502";
        auto clustered = client.Post(q, "", "text/plain");
        auto raw = client.Post(q, "[cluster]\nenabled = false\n", "text/plain");
        REQUIRE(clustered);
        REQUIRE(raw);
        CHECK(clustered->status == 200);
        CHECK(raw->status == 200);
        auto count = [](const std::string& body) {
            size_t n = 0;
            for (size_t p = body.find("\"x1\":"); p != std::string::npos; p = body.find("\"x1\":", p + 1)) ++n;
            return n;
        };
        MESSAGE(count(clustered->body) << " lines clustered, " << count(raw->body) << " raw");
        CHECK(count(clustered->body) > 0);
        CHECK(count(raw->body) > count(clustered->body));
        CHECK(raw->body.find("\"enabled\" : false") != std::string::npos);   // the config used is reported
    }
}
