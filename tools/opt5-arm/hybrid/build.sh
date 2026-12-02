#!/usr/bin/env bash
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
out=${1:-"$here/out"}; mkdir -p "$out"
# A native ARM64 Windows helper, not a DXVK replacement. Wine must support ARM64 PE.
aarch64-w64-mingw32-clang++ -std=c++17 -O3 -static "$here/worker.cpp" -o "$out/dxvk-hybrid-worker-arm64.exe"
echo "Prototype: $out/dxvk-hybrid-worker-arm64.exe"
