# Opt7 Hybrid — experimental, no fallback

This is a first real D3D9 adapter RPC implementation, NOT a playable DXVK replacement.
The 32-bit frontend exposes IDirect3D9, launches an ARM64EC helper and forwards
adapter enumeration, device capability and format queries. The helper loads the
actual Opt6 DXVK ARM64EC D3D9 DLL, checks CHPE metadata first, and calls the native
implementation. No local x86 DXVK or Wine builtin D3D9 path is used by the bridge.
If the helper or ARM64EC DLL is absent, startup fails. Protocol failure closes the
connection and terminates the helper. Calls are serialized. Raw pointers and COM
objects never cross the pipe. Adapter identity is marshaled field by field.

**Not implemented:** IDirect3DDevice9 creation, command submission, resources,
shared surfaces, locks, window/monitor ownership, COM proxies, D3D9Ex, D3D8/10/11,
shader offload for real games, or a direct Wine WoW64 in-process thunk. CreateDevice
returns E_NOTIMPL intentionally, not a fallback. Do not install in a game prefix.
The worker inherits the Wine environment; it requires an ARM64EC-capable Wine/FEX
runtime and a compatible Vulkan driver. Cross-process latency is not benchmarked.

## Build

Run `bash tools/opt7-hybrid/build.sh /path/to/Opt6/ARM64EC/d3d9.dll output` with the
same LLVM-MinGW toolchain as Opt6. The backend must be the actual ARM64EC DLL,
not the syswow64 DLL. CI adds a separate experimental artifact to the ARM64EC job.

## Test (on compatible ARM64 Wine, isolated directory)

Keep the generated DLLs and EXEs together. Run `wine opt7-test.exe` from the test
folder; it prints adapter information and caps, and checks that CreateDevice is
not implemented. For the negative test rename `dxvk-opt7-worker.exe` temporarily
and run `wine opt7-test.exe --missing`; repeat with `dxvk-opt7-arm64ec.dll` renamed.
The test uses an explicit frontend DLL path, not Wine's normal DLL search order.
Use separate logs from the native worker (DXVK_LOG_PATH) to inspect DXVK architecture.

The native ABI/Wine integration still requires actual testing. No WCP is generated
for this experiment because it cannot yet render games. Next milestones: device
creation, window/WSI ownership, COM/resource IDs and lifetime, mapped resources,
command batching, synchronization, and D3D9 rendering correctness. No fallback.
