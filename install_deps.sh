#!/bin/bash
set -e

echo "=> Requesting sudo to install LLVM 19 and MLIR 19..."
sudo DEBIAN_FRONTEND=noninteractive apt-get update
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y llvm-19-dev libmlir-19-dev mlir-19-tools cmake build-essential clang-19

echo "=> Dependencies installed successfully!"
