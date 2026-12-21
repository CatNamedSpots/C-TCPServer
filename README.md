# C17 project template

A small Linux executable and a Unity test runner share a static library.
The example checks whether an integer is even.

## Setup

Install GCC, Make, CMake (3.20 or newer), and Git on Ubuntu or Kubuntu.

```sh
sudo apt update
sudo apt install build-essential cmake git
```

For Clang and clangd, also install `clang` and `clangd`. Use `CC=clang make`
with a fresh build directory to select Clang.

Tests are enabled by default. Each new test-enabled build directory needs
network access to fetch Unity v2.6.1 from GitHub into its own `_deps/`.

## Commands

| Command | Action |
| --- | --- |
| `make` or `make debug` | Build in `build/debug` |
| `make release` | Build in `build/release` |
| `make run` | Build and run the debug executable |
| `make test` | Build and run debug tests with failure output |
| `make sanitize` | Build and run tests with ASan and UBSan in `build/sanitize` |
| `make clean` | Remove the entire `build/` directory |
| `make rebuild` | Clean and build Debug |
| `make help` | List commands |

## Direct CMake builds

```sh
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug --parallel
./build/debug/c_template
ctest --test-dir build/debug --output-on-failure
```
# C-TCPServer
