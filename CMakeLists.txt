cmake_minimum_required(VERSION 3.20)
project(hlfindii LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- Library -----------------------------------------------------------------
# Modules are added to this list one at a time as we write them.
add_library(hlfind INTERFACE)
target_include_directories(hlfind INTERFACE src)

# --- Tests -------------------------------------------------------------------
enable_testing()
add_executable(tests
  tests/main.cpp
)
target_include_directories(tests PRIVATE third_party)
target_link_libraries(tests PRIVATE hlfind)
target_compile_options(tests PRIVATE -Wall -Wextra)
add_test(NAME tests COMMAND tests)
