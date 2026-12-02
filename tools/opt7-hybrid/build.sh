#!/usr/bin/env bash
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
[[ $# == 2 ]] || { echo 'Usage: build.sh ARM64EC_D3D9_DLL OUTPUT_DIR' >&2; exit 2; }
backend=$(realpath "$1"); out=$(realpath -m "$2"); mkdir -p "$out"
[[ $(python3 "$here/../opt5-arm/pack.py" inspect "$backend") == arm64ec ]] || { echo 'ARM64EC DXVK required; no fallback' >&2; exit 1; }
for t in i686-w64-mingw32-clang++ arm64ec-w64-mingw32-clang++; do command -v "$t" >/dev/null; done
# Test frontend and backend must be siblings. Never install as a production WCP.
i686-w64-mingw32-clang++ -std=c++17 -O2 -static -shared -Wl,--kill-at -D_WIN32_WINNT=0x0a00 "$here/frontend.cpp" -luser32 -o "$out/d3d9.dll"
arm64ec-w64-mingw32-clang++ -std=c++17 -O2 -static -D_WIN32_WINNT=0x0a00 "$here/worker.cpp" -luser32 -o "$out/dxvk-opt7-worker.exe"
i686-w64-mingw32-clang++ -std=c++17 -O2 -static -D_WIN32_WINNT=0x0a00 "$here/smoke.cpp" -luser32 -o "$out/opt7-test.exe"
cp "$backend" "$out/dxvk-opt7-arm64ec.dll"
[[ $(python3 "$here/../opt5-arm/pack.py" inspect "$out/d3d9.dll") == x86 ]]
cp "$here/README.md" "$out/README.md"
cp "$here/../../LICENSE" "$out/LICENSE-DXVK.txt"
cp "$here/../../include/vma/LICENSE.txt" "$out/LICENSE-VMA.txt"
echo "Opt7 Stage4 experimental rendering bridge (NOT WCP): $out"
