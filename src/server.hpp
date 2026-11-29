#pragma once
// Local web server for exploring a database (a run's output folder) in the browser.
//
//   GET  /...                 files from the frontend folder
//   GET  /api/spots           <db>/spots.json
//   GET  /api/marks           the marks file (an empty set if missing)
//   PUT  /api/marks           replace the marks file (the frontend owns its format)
//   GET  /api/profile?x1=&y1=&x2=&y2=
//        -> terrain and surface every native pixel along the line (map coordinates)
//   POST /api/search?south=&west=&north=&east=
//        body: TOML parameter overrides, e.g. "[search]\nmin_score = 0.3"
//        -> searches the lat/lon rectangle with the database's config plus the
//           overrides; returns JSON like spots.json
//
// Only listens on localhost.

#include <filesystem>
#include <memory>
#include <string>

namespace hlf {

struct ServerOptions {
    std::filesystem::path db_dir;          // contains config.toml and spots.json
    std::filesystem::path marks_file;      // your marks; can be shared by several dbs
    std::filesystem::path frontend_dir;
    std::string host = "127.0.0.1";
    int port = 8080;                       // 0: any free port
    int threads = 1;                       // per search request
    double max_search_km2 = 25;            // largest area /api/search accepts
};

class Server {
public:
    explicit Server(ServerOptions opts);   // throws if the database cannot be loaded
    ~Server();

    int bind();      // returns the port; throws if it cannot listen
    void run();      // serves until stop() is called
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace hlf
