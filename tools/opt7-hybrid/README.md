# Opt7 Hybrid strict — Stage 4 (experimental, NOT a game WCP)

The x86 D3D9 frontend sends requests to a separate ARM64EC worker, which loads
and verifies the actual Opt6 ARM64EC DXVK DLL (CHPE metadata). The standard
Opt6 WCPs remain separate. There is no DXVK x86 or Wine D3D9 fallback. Missing
or incompatible backend, IPC failures and unsupported methods fail explicitly.

## Stage 3 additions

- Version 3 of the wire protocol requires a 16 MiB anonymous shared memory
  mapping inherited by the worker. Request headers and responses still travel
  over the pipes, but bulk data no longer does. The frontend serializes calls
  and copies data into/out of this slot; the worker consumes the mapped view.
  This is not zero-copy GPU memory, batching, or asynchronous command processing.
- Render targets, depth/stencil, offscreen surfaces, back buffers, texture-level
  surfaces, render-target binding, ColorFill, StretchRect, UpdateSurface,
  GetRenderTargetData and front-buffer data calls.
- Full-surface locks and readback; native surface, volume and buffer locks are
  retained until matching unlock. Staging copies use checked row/slice pitch.
  One full-level lock per texture proxy; full-region buffer locks. Supported
  pixel layouts are explicitly bounded by 16 MiB. Partial texture rectangles
  and volume boxes, shared handles and DC access are not implemented.
- Cube and volume textures, face/level proxies, full-mip lock/write/read and
  texture binding/update. Additional common floating-point texture formats.
- Vertex declarations, state block creation/capture/apply and recording,
  GPU queries (preserving S_FALSE for pending queries), shader constant getters,
  indexed UP drawing with MinVertexIndex=0, and windowed swapchain proxies for
  the worker's child window. Stage 2's ordinary draw and shader paths remain.
- Smoke test adds exact pixel readback from a 16x16 native render target,
  backbuffer, declaration, state block, optional event query and 30 frames.

## Stage 4 additions

- Protocol version 4. Request/response auto-reset events replace sleep/pipe polling.
  The frontend waits for the response or worker death and dispatches sent window
  messages. The worker observes parent termination while idle. RPC remains
  synchronous (one outstanding command); this does not change HRESULT ordering.
- Separate native Direct3DCreate9Ex entry point with real native CreateDeviceEx,
  adapter mode enumeration/LUID, PresentEx, ResetEx, frame latency, priority,
  residency, display mode, VBlank, Ex surfaces, kernels and ComposeRects.
  Ex still uses the worker-owned child window; shared resource handles, exclusive
  fullscreen, and SwapChain9Ex are not supported.
- Native clip plane, palettes, gamma, cursor, NPatch, ProcessVertices and patch
  calls. Whether a particular function is supported is up to the native DXVK.
- Bound resource getters (texture, stream, indices, shaders) return real native
  data. Worker reference leases and a synchronized local registry reuse live
  proxies for repeated getters of the same native interface pointer and kind.
  This is not full IUnknown identity for every cross-interface/container case.
- Partial surface/2D/cube locks, including checked block-aligned BC regions.
  Volume boxes remain full-level only. Added portable checks and an Ex smoke
  test (`opt7-test.exe --ex`) plus a bound-buffer identity test.

## Limitations / remaining work

Experimental subset, NOT a completed D3D runtime. Full COM identity across
interfaces, GetContainer, private data, SM1, partial volume locks, dirty
regions, multi-window and exclusive fullscreen, multiple devices, SwapChain9Ex
and D3D8/10/11/DXGI remain incomplete or absent. Unsupported operations fail
without fallback. Batching/asynchronous commands are not enabled: deferring
HRESULT-returning calls would change their ordering and failure semantics.
The native backend's actual Wine/FEX child window and Vulkan WSI behavior,
GPU execution and gameplay have not been verified. The stage requires a
compatible ARM64EC Wine/FEX runtime. This is not a WCP.

## Build and runtime test

Run `bash tools/opt7-hybrid/build.sh /path/to/Opt6/ARM64EC/d3d9.dll output`
with the LLVM-MinGW toolchain used by Opt6. CI emits a separate experimental
artifact, not a WCP. Keep the EXEs and DLLs together in an isolated directory.
With compatible ARM64EC Wine/FEX, run `wine opt7-test.exe`. Verify the native
DXVK log, exact pixel test and visible triangle. Rename the worker or backend
DLL and run `wine opt7-test.exe --missing` to test fail-closed startup. Restore
it before the regular test. Run `wine opt7-test.exe --ex` for the Ex path. No x86 backend is bundled. Do not install this
bridge as a production WCP.

`test.cpp` exercises the portable wire ABI, bounds, shader token lengths,
texture layouts, indexed payload arithmetic and PE/CHPE rejection. It does not
exercise Win32 IPC, the COM implementation or actual GPU execution.
