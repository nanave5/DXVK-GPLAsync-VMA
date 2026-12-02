# Opt5 — DXVK GPLAsync 2.4.1-1 + VMA

Apply this additive patch at the root of your existing Opt4 Git repository. It does not replace the VMA/GPLAsync changes or import another fork. The build must point to the actual DXVK source tree, with Opt1–4 and original VMA already applied; a binary WCP alone is insufficient.

## Build (Linux or Linux CI)

Install Meson, Ninja, Python 3, glslangValidator, zstd and Git. Install an ARM64EC-capable LLVM-MinGW UCRT toolchain with i686, x86_64, arm64ec, aarch64 targets; put its bin directory first on PATH. Use the existing DXVK dependencies/submodules from your repo (`git submodule update --init --recursive`).

```sh
bash tools/opt5-arm/build.sh . /path/to/DXVK-GPLAsync-2.4.1-1-VMA-Opt4.wcp all
```

If source is under `dxvk/`, use `dxvk` rather than `.`. The script checks for Opt4 markers, applies the ARM-specific util_bit.h changes (popcount and NEON comparison) with exact context checks, then compiles all DLLs from the same tree. x86 SSE remains intact; compiler O3 is explicit, LTO optional via `OPT5_LTO=true`, default off. Do not change floating-point semantics. Native compilation already covers VMA, shader translation, descriptor logic, pipeline cache, async worker code in the 64-bit ARM64EC DLLs; no need to split those components. GPU driver shader compilation is a distinct operation.

Outputs (on successful compilation and architecture check): `opt5-output/DXVK-GPLAsync-2.4.1-1-VMA-Opt5-X86-X64.wcp` and `opt5-output/DXVK-GPLAsync-2.4.1-1-VMA-Opt5-ARM64EC.wcp`. Both have x86 DLLs in syswow64. The ARM64EC WCP requires a compatible Wine/Proton + FEX setup; an ordinary x64 Wine cannot load it safely. Reference Opt4 WCP supplies only metadata and license text; no DLLs are reused. Source modifications and build errors are not hidden. Use a fresh `OPT5_OUT` to rebuild. The check inspects PE headers and CHPE metadata, not runtime compatibility.

## Experimental 32-bit bridge

`hybrid/worker.cpp` is a separate native ARM64 process with a bounded versioned binary protocol and batch key comparison. It is a transport proof of concept; it does NOT translate DirectX calls, use Vulkan/VMA, or accelerate a game. A real hybrid requires an x86 frontend that serializes commands and handles, and an ARM64 backend owning Vulkan resources, synchronization and WSI. Do not transmit pointers or Vulkan handles directly between processes. Prefer native Wine WoW64 Vulkan as baseline; add a real bridge only with measured evidence that crossing the boundary saves CPU time.

```sh
bash tools/opt5-arm/hybrid/build.sh /tmp/opt5-hybrid
# On a compatible ARM64 Wine runtime:
python3 tools/opt5-arm/hybrid/test.py wine /tmp/opt5-hybrid/dxvk-hybrid-worker-arm64.exe
# Host-side protocol test (not ARM64 validation):
c++ -O3 -std=c++17 tools/opt5-arm/hybrid/worker.cpp -o /tmp/opt5-worker
python3 tools/opt5-arm/hybrid/test.py /tmp/opt5-worker
```

## Runtime validation

1. Retain Opt4 as baseline. Test x86 D3D9 and x64 D3D11 separately. Compare cold/warm shader cache, frame times, RSS, artifacting and crashes with identical Wine, FEX and Vulkan driver versions.
2. For ARM64EC, confirm the game loads the new DLLs, check PE/CHPE and native execution via runtime profiling; inspect DXVK logs for VMA enabled, GPLAsync settings, device/driver. Architecture is not proven by a version name alone.
3. If x86 compiler output or ARM64EC ABI is incompatible, do not package mislabeled DLLs. The script stops instead of substituting old binaries. No ARM64 performance claim until tested on device.

References: https://wiki.fex-emu.com/index.php/Development:ARM64EC ; https://github.com/mstorsjo/llvm-mingw ; https://github.com/doitsujin/dxvk/tree/v2.4.1
