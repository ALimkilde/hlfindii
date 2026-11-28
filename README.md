# hlfindii
Second iteration of a code to find highline spots from topography

## Build

```
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Requires CMake ≥ 3.20, a C++20 compiler and liblz4 (`apt install liblz4-dev`).
