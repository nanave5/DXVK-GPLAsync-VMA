# Opt7 Hybrid strict — Stage 2 (experimental, NOT a game WCP)

The x86 frontend talks to a separate ARM64EC worker using version 2 of the
wire protocol. The worker loads the actual Opt6 ARM64EC D3D9 DLL, verifies its
CHPE metadata, and executes its D3D9 methods. There is no local DXVK x86 or
Wine builtin D3D9 fallback. The standard Opt6 WCPs remain separate artifacts.

## Implemented source paths

- Adapter enumeration and caps, one windowed D3D9 device per IDirect3D9 object,
  Reset, Present, Clear, BeginScene, EndScene, common fixed-function state,
  transforms, viewport, FVF and primitive draws (including UP and indexed
  vertex/index-buffer draws).
- Remote IDs and local COM proxies for vertex/index buffers, 2D textures and
  SM2/SM3 vertex/pixel shaders. Shader constants F/I/B setters.
- Buffer writes and full-mip 2D texture writes are staged locally and copied
  to a native lock at Unlock/UnlockRect. Supported formats are enumerated in
  textureLayout; row pitch is converted on the native side, including DXT1-5.
  Lock readback, nonblocking locks and partial texture rectangles are rejected.
  Staging is write-only: callers must write the entire locked region; native
  lock errors are reported at Unlock. Shared handles are not supported.
- Resource IDs, object type checks, local lifetime references to device and
  parent, bounded request payloads (16 MiB), versioned fixed-width structures.
- A worker-owned child window avoids cross-process DXVK window subclassing.
  Cross-process Win32 child windows and WSI under Wine/Android are NOT tested.
  The worker pumps its window messages; the frontend pumps sent messages while
  waiting for replies and rejects reentrant RPC on the same thread.

## Important limitations

Not a full D3D9 implementation. Unsupported entry points return E_NOTIMPL (or
log unsupported where the API has no HRESULT). In particular: standalone and
texture-level surfaces, render targets, swapchain proxies, readback, queries,
state blocks, vertex declarations, resource getters, shader model 1, most
D3D9Ex functions, fullscreen/exclusive mode, shared resources, D3D8/10/11,
input/focus/window transitions, and full COM identity semantics are incomplete.
The worker supports only one active device per adapter bridge. An app that
needs unsupported methods will fail, not silently use an x86 backend. There
is no direct WoW64 in-process thunk. Synchronous IPC and polling per draw can
be very expensive; no performance improvement is claimed. The write side of
the anonymous pipe is blocking. A stuck worker can still block a large write.

## Build

Run `bash tools/opt7-hybrid/build.sh /path/to/Opt6/ARM64EC/d3d9.dll output` with
the same LLVM-MinGW toolchain as Opt6. CI builds a separate Stage2 experimental
artifact (NOT WCP) and tests portable protocol helpers. Both the worker and
backend must be ARM64EC; frontend and smoke program are x86. No binaries from
a different fork are substituted. Do not install the frontend in a game prefix.

## Runtime validation on compatible ARM64 Wine/FEX

Keep the generated EXEs and DLLs together. In an isolated test directory, run
`wine opt7-test.exe`. It explicitly loads the sibling frontend and exercises
adapter enumeration, device creation, texture upload, vertex/index-buffer
upload, fixed-function triangle draws and 30 Present calls. HRESULT success is
not proof of visible pixels: visually check the triangle and inspect native
DXVK logs. The program reports the first failing stage and exits nonzero.
Rename `dxvk-opt7-worker.exe` or `dxvk-opt7-arm64ec.dll` and run
`wine opt7-test.exe --missing` to check fail-closed startup. Restore the file
before normal testing. No WCP is emitted for this experiment.

Portable protocol, shader-token length, texture layout and PE architecture
checks are covered by test.cpp. Full Windows cross-compilation and runtime
rendering remain to be verified; no assertion of game compatibility is made.
