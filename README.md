# nanomatch

A high-performance limit order book matching engine built in C++20 on Linux, designed as both an educational project and a portfolio piece for systems-level C++ roles.

## Prerequisites

- **Compiler**: GCC 13+ or Clang 17+ with C++20 support
- **CMake**: 3.16 or later
- **Internet access** during first build (fetches GoogleTest and Google Benchmark via CMake FetchContent)

## Building

All commands are run from the `matchbook/` directory:

```bash
cd matchbook
```

### Release build

Optimised with `-O3 -march=native -flto -fno-exceptions -fno-rtti`:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

### Debug build (ASan + UBSan)

Includes AddressSanitizer and UndefinedBehaviorSanitizer for catching memory and correctness bugs:

```bash
cmake -B build_debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build_debug -j$(nproc)
```

## Running tests

```bash
cd build        # or build_debug
ctest --output-on-failure
```

## Running benchmarks

```bash
./build/matchbook_bench
```

## Project structure

```
matchbook/
├── CMakeLists.txt
├── .clang-format
├── src/
│   ├── core/           # Order, PriceLevel, OrderBook, MatchingEngine
│   ├── memory/         # Pool allocator
│   ├── transport/      # SPSC queue, message types
│   ├── gateway/        # Protocol parsing, network IO
│   └── bench/          # Benchmarking harness
├── include/matchbook/  # Public headers
├── test/               # GoogleTest suites
├── bench/              # Google Benchmark files
├── tools/              # Utility scripts (replay, data generation)
└── docs/               # Design docs, performance logs
```
