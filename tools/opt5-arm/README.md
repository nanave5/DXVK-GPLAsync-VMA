# Opt5 — DXVK GPLAsync 2.4.1-1 + VMA

Apply this additive patch at the root of your existing Opt4 Git repository. It does not replace the VMA/GPLAsync changes or import another fork. The build must point to the actual DXVK source tree, with Opt1–4 and original VMA already applied; a binary WCP alone is insufficient.

## Build

Opt5/Opt6 are integrated into the source. See `../opt6-arm/README.md`.
Run `bash tools/opt5-arm/build.sh . all` with LLVM-MinGW UCRT and dependencies.
The WCP is generated directly from the repository, without a reference WCP.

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
