cmake_minimum_required(VERSION 3.20)
project(hlfindii LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Folder containing the tile datasets (all_denmark_UTM_32N_LZ4, ...). Used by tests.
set(HLF_DATA_DIR "${CMAKE_SOURCE_DIR}/.." CACHE PATH "Folder with the tile datasets")

find_package(PkgConfig REQUIRED)
pkg_check_modules(LZ4 REQUIRED IMPORTED_TARGET liblz4)
find_package(PNG REQUIRED)
find_package(Threads REQUIRED)

# --- Library -----------------------------------------------------------------
add_library(hlfind
  src/raster.cpp
  src/dataset.cpp
  src/tile_io.cpp
  src/mosaic.cpp
  src/projection.cpp
  src/config.cpp
  src/anchors.cpp
  src/search.cpp
  src/prefilter.cpp
  src/cluster.cpp
  src/output.cpp
  src/run.cpp
  src/profile.cpp
  src/server.cpp
)
target_include_directories(hlfind PUBLIC src)
target_include_directories(hlfind PRIVATE third_party)
target_link_libraries(hlfind PRIVATE PkgConfig::LZ4 PNG::PNG PUBLIC Threads::Threads)
target_compile_options(hlfind PRIVATE -Wall -Wextra)

# --- Command line tool -------------------------------------------------------
add_executable(hlfind_cli apps/hlfind.cpp)
set_target_properties(hlfind_cli PROPERTIES OUTPUT_NAME hlfind)
target_link_libraries(hlfind_cli PRIVATE hlfind)
target_compile_options(hlfind_cli PRIVATE -Wall -Wextra)
target_compile_definitions(hlfind_cli PRIVATE HLF_FRONTEND_DIR="${CMAKE_SOURCE_DIR}/frontend")

# --- Tests -------------------------------------------------------------------
enable_testing()
add_executable(tests
  tests/main.cpp
  tests/test_raster.cpp
  tests/test_dataset.cpp
  tests/test_tile_io.cpp
  tests/test_mosaic.cpp
  tests/test_projection.cpp
  tests/test_config.cpp
  tests/test_model.cpp
  tests/test_search.cpp
  tests/test_prefilter.cpp
  tests/test_cluster.cpp
  tests/test_run.cpp
  tests/test_server.cpp
)
target_include_directories(tests PRIVATE third_party)
target_link_libraries(tests PRIVATE hlfind)
target_compile_definitions(tests PRIVATE HLF_DATA_DIR="${HLF_DATA_DIR}" HLF_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_compile_options(tests PRIVATE -Wall -Wextra)
add_test(NAME tests COMMAND tests)
