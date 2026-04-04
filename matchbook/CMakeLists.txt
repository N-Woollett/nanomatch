cmake_minimum_required(VERSION 3.16)
project(matchbook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Common warning flags
set(MATCHBOOK_WARNINGS -Wall -Wextra -Wpedantic)

# Release flags: aggressive optimisation, no exceptions/rtti
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -flto -fno-exceptions -fno-rtti" CACHE STRING "" FORCE)

# Debug flags: sanitizers enabled
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer" CACHE STRING "" FORCE)
set(CMAKE_EXE_LINKER_FLAGS_DEBUG "-fsanitize=address,undefined" CACHE STRING "" FORCE)

# ---- Library target ----
add_library(matchbook_lib INTERFACE)
target_include_directories(matchbook_lib INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_options(matchbook_lib INTERFACE ${MATCHBOOK_WARNINGS})

# ---- Fetch GoogleTest and Google Benchmark ----
include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)

FetchContent_Declare(
    googlebenchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG        v1.8.3
)

# Prevent benchmark from building its own tests
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
# Prevent googletest from installing
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest googlebenchmark)

# ---- Test executable ----
enable_testing()

add_executable(matchbook_test
    test/sanity_test.cpp
    test/types_test.cpp
    test/pool_test.cpp
    test/price_level_test.cpp
    test/order_book_test.cpp
    test/matching_engine_test.cpp
)
target_link_libraries(matchbook_test PRIVATE matchbook_lib GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(matchbook_test)

# ---- Benchmark executable ----
add_executable(matchbook_bench
    bench/noop_bench.cpp
)
target_link_libraries(matchbook_bench PRIVATE matchbook_lib benchmark::benchmark_main)
