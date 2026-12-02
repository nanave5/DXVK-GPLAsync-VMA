#!/usr/bin/env bash
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
if [[ $# -lt 2 || $# -gt 3 ]]; then
  echo 'Usage: build.sh OPT4_SOURCE REFERENCE_OPT4.wcp [all|x86|arm64ec]' >&2; exit 2
fi
src=$(realpath "$1"); ref=$(realpath "$2"); mode=${3:-all}
case "$mode" in all|x86|arm64ec) ;; *) exit 2;; esac
[[ -f "$src/meson.build" && -d "$src/src/d3d9" && -f "$ref" ]]
grep -q 'v2.4.1' "$src/meson.build" || { echo 'Expected DXVK 2.4.1'; exit 1; }
grep -Rq 'dxvk.enableVma' "$src/src" || { echo 'Missing Opt4 VMA source'; exit 1; }
grep -Rq 'DxvkBufferUploadBatch' "$src/src" || { echo 'Missing Opt4 batching source'; exit 1; }
grep -Rq 'dxvk.mobileGpuTuning' "$src/src" || { echo 'Missing Opt4 mobile source'; exit 1; }
for t in meson ninja python3 zstd; do command -v "$t" >/dev/null; done
out=$(realpath -m "${OPT5_OUT:-$src/opt6-output}"); mkdir -p "$out"
# Source is changed only by the narrowly scoped, idempotent source transform.
python3 "$here/prepare.py" "$src"
python3 "$here/../opt6-arm/prepare.py" "$src"
# Do not use -march=native, fast-math, AVX or relaxed floating point semantics.
# LTO may be enabled explicitly after checking driver/runtime compatibility.
lto=${OPT5_LTO:-false}; [[ $lto == true || $lto == false ]]
compile() {
  local arch=$1 triple=$2 family=$3 cpu=$4 build="$out/build-$1" cross="$out/$1.ini"
  for bin in clang clang++ ar strip windres; do command -v "$triple-$bin" >/dev/null || { echo "Missing $triple-$bin" >&2; exit 1; }; done
  cat > "$cross" <<EOF
[binaries]
c = '$triple-clang'
cpp = '$triple-clang++'
ar = '$triple-ar'
strip = '$triple-strip'
windres = '$triple-windres'
[properties]
needs_exe_wrapper = true
[host_machine]
system = 'windows'
cpu_family = '$family'
cpu = '$cpu'
endian = 'little'
EOF
  # Reconfigure only clean output directories to prevent mixing toolchains.
  [[ ! -e "$build" ]] || { echo "Remove $build or choose a fresh OPT5_OUT" >&2; exit 1; }
  local -a extra=()
  if [[ $arch == ec ]]; then
    extra+=("-Dcpp_args=-ffp-contract=off")
  fi
  meson setup "$build" "$src" --cross-file "$cross" --buildtype release -Doptimization=3 -Dstrip=true -Db_lto="$lto" "${extra[@]}"
  meson compile -C "$build"
}
compile x86 i686-w64-mingw32 x86 i686
if [[ $mode == all || $mode == x86 ]]; then
  compile x64 x86_64-w64-mingw32 x86_64 x86_64
  python3 "$here/pack.py" X86-X64 "$out/build-x86" "$out/build-x64" "$ref" "$out/DXVK-GPLAsync-2.4.1-1-VMA-Opt6-X86-X64.wcp"
fi
if [[ $mode == all || $mode == arm64ec ]]; then
  compile ec arm64ec-w64-mingw32 aarch64 aarch64
  python3 "$here/pack.py" ARM64EC "$out/build-x86" "$out/build-ec" "$ref" "$out/DXVK-GPLAsync-2.4.1-1-VMA-Opt6-ARM64EC.wcp"
fi
