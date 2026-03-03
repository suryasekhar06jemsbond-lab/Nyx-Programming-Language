#!/bin/bash
set -e

echo "=> Bootstrapping Nyx-Prime Genesis Compiler"

# Set CC and CXX to clang and clang++ 19 if installed, else fallback to defaults
if command -v clang-19 &> /dev/null; then
    export CC=clang-19
    export CXX=clang++-19
else
    echo "Warning: clang-19 not found, falling back to default compiler."
fi

mkdir -p build
cd build || exit 1

# Configure and build
cmake ..
cmake --build . -j$(nproc)

echo "=> Build successful!"
echo "=> Running Hello Universe Validation..."

# Create dummy hello_universe if not exists
if [ ! -f ../tests/hello_universe.nx ]; then
    mkdir -p ../tests
    echo "let speed = 10[m/s]" > ../tests/hello_universe.nx
    echo "print(speed)" >> ../tests/hello_universe.nx
fi

# Run the compiler on the test file
./nyxc ../tests/hello_universe.nx
