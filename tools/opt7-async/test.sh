#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
"${CXX:-c++}" -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections \
  -Iinclude -Iinclude/native -Iinclude/native/windows -Iinclude/native/directx -Iinclude/spirv/include -Iinclude/vulkan/include \
  tools/opt7-async/test.cpp src/spirv/spirv_code_buffer.cpp src/spirv/spirv_compression.cpp src/spirv/spirv_module.cpp src/dxvk/dxvk_descriptor.cpp \
  -Wl,--gc-sections -o "$out/test"
if [[ $# -gt 0 ]]; then "$@" "$out/test"; else "$out/test"; fi
