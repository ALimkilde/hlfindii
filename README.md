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

Writes `lines.csv` (clustered spots), `raw_lines.csv` (every valid line) and
`config.toml` (the resolved config, i.e. every value the run used) to the output
folder. See `configs/benchmark.toml` for the config format and `src/params.hpp`
for all parameters and their defaults.
