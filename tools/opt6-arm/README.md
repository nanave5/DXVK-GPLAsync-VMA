# Opt6 — ARM64EC + NEON
Apply after Opt5, on the same Opt4/GPLAsync/VMA source repository. No third-party fork code imported. The actual modified Opt4 source tree was unavailable when this patch was produced. The script validates all Opt6 source anchors before writing; do not bypass failures. Review `git diff` after building. Opt5's preparatory source changes run first and are separate.

Linux CI build (requires the ARM64EC-capable LLVM-MinGW toolchain and Opt5 dependencies):

    bash tools/opt5-arm/build.sh . /path/to/DXVK-GPLAsync-2.4.1-1-VMA-Opt4.wcp all

The build uses `opt6-output` by default, or `OPT5_OUT` if provided. It produces Opt6 X86-X64 and ARM64EC WCPs, only after the existing PE/CHPE checks succeed. Existing x86 code paths remain functional. ARM64EC uses O3 and disables FP contraction; no fast-math. Native CPU execution of the linked VMA, DXBC/DXSO-to-SPIR-V, pipeline and descriptor management, command stream, cache/hash and DXVK's shader decompression is a result of compiling all linked code for ARM64EC. Wine/Proton and FEX must support it. 32-bit DLLs remain x86.

Explicit NEON: float Vector4 addition/subtraction/multiplication/division/scale and NaN sanitization, inherited by CPU Matrix4 operations; selected D3D9 vertex/index data packing, texture row packing (including multiplane layout), and D3D11 staging copies. Small copies use bounded 16-byte vectors; other copies use CRT/builtin. Texture *format conversion shaders* remain on GPU by design: converting those on CPU is not implemented. GPU vertex shaders are unchanged. No new hash algorithm or compression format, so cache semantics are unchanged. No claims of speedup until hardware measurements; optimized CRT and compiler autovectorization may already be faster. Opt5 hybrid proof of concept is unchanged, not a native 32-bit DXVK backend.

Tests: `c++ -std=c++17 -O2 tools/opt6-arm/test.cpp -o /tmp/opt6-test && /tmp/opt6-test`. Run the same test with an ARM64 compiler and native ARM64 runtime, including ASan where available. A successful test on x86 only tests the copy fallback. Full source build and game regression tests are required before release. Reference upstream paths: src/util/util_vector.h, src/util/util_matrix.cpp, src/dxvk/dxvk_util.cpp, src/d3d9/d3d9_device.cpp, src/d3d9/d3d9_format_helpers.cpp, src/d3d11/d3d11_context.cpp (DXVK v2.4.1 + Opt4 patch).
