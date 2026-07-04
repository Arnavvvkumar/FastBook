cmake_minimum_required(VERSION 3.20)
project(FastBook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# FastBook itself is header-only for now (Phase 1), so this is an INTERFACE
# target: it has no .cpp of its own to compile, it just carries the include
# path and compiler-feature requirement to anything that links against it.
add_library(fastbook INTERFACE)
target_include_directories(fastbook INTERFACE ${CMAKE_SOURCE_DIR}/include)
target_compile_features(fastbook INTERFACE cxx_std_20)

# Pull in Catch2 (our test framework) at configure time instead of vendoring
# it or requiring the user to install it system-wide. This is the modern
# CMake-native way to depend on a small library.
include(FetchContent)
FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.7.1
)
FetchContent_MakeAvailable(Catch2)

add_executable(fastbook_replay tools/replay_main.cpp)
target_link_libraries(fastbook_replay PRIVATE fastbook)

add_executable(fastbook_benchmark tools/benchmark_main.cpp)
target_link_libraries(fastbook_benchmark PRIVATE fastbook)

enable_testing()
add_subdirectory(tests)
