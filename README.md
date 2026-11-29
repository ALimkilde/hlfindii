# hlfindii
Second iteration of a code to find highline spots from topography

## Build

```
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Requires CMake ≥ 3.20, a C++20 compiler and liblz4 (`apt install liblz4-dev`).

## Run

```
./build/hlfind configs/benchmark.toml -o out/benchmark [-j threads]
```

Writes `lines.csv` (clustered spots; every valid line with `[cluster] enabled = false`),
`spots.json` (the same, for the frontend) and `config.toml` (the resolved config, i.e. every value the run used) to the output
folder. See `configs/benchmark.toml` for the config format and `src/params.hpp`
for all parameters and their defaults.

## Explore in the browser

```
./build/hlfind configs/zealand.toml -o db/zealand
./build/hlfind serve db/zealand          # then open http://localhost:8080
```

`serve` shows a run's output folder on an OpenStreetMap map (only on localhost).
Your spot marks (status, rating 1-10, note) and rejected areas are saved in
`db/marks.json`, next to the db folder, so all runs in `db/` share them
(`--marks <file>` to use another file). "Search area" re-runs the search on a rectangle
(≤ 25 km²) with changed parameters, e.g. without clustering, and shows the
result as a temporary overlay.
