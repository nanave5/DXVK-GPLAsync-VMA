HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override { return qi(iid_device(),riid,ppvObject,static_cast<IDirect3DDevice9*>(this)); }
ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
ULONG STDMETHODCALLTYPE Release() override { auto n=--refs;if(!n)delete this;return n; }
HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override { return b.status(DevCall,{M_TestCooperativeLevel}); }
UINT STDMETHODCALLTYPE GetAvailableTextureMem() override { uint32_t n=0;b.value(DevGet,{0xffffffffu},&n);return n; }
HRESULT STDMETHODCALLTYPE EvictManagedResources() override { return b.status(DevCall,{M_EvictManagedResources}); }
HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9** ppD3D9) override { if(!ppD3D9)return D3DERR_INVALIDCALL;*ppD3D9=parent;parent->AddRef();return S_OK; }
HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9* pCaps) override { return b.value(DevGet,{M_GetDeviceCaps},pCaps); }
HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE* pMode) override { return b.value(DevGet,{M_GetDisplayMode,uint32_t(iSwapChain)},pMode); }
HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters) override { if(!pParameters)return D3DERR_INVALIDCALL;*pParameters=creation;return S_OK; }
HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap) override { OutputDebugStringA("Opt7 unsupported: SetCursorProperties\n");return E_NOTIMPL; }
void STDMETHODCALLTYPE SetCursorPosition(int X, int Y, DWORD Flags) override { OutputDebugStringA("Opt7 unsupported: SetCursorPosition\n"); }
BOOL STDMETHODCALLTYPE ShowCursor(BOOL bShow) override { OutputDebugStringA("Opt7 unsupported: ShowCursor\n");return {}; }
HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DSwapChain9** pSwapChain) override { if(pSwapChain)*pSwapChain=nullptr;OutputDebugStringA("Opt7 unsupported: CreateAdditionalSwapChain\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetSwapChain(UINT iSwapChain, IDirect3DSwapChain9** pSwapChain) override { if(pSwapChain)*pSwapChain=nullptr;OutputDebugStringA("Opt7 unsupported: GetSwapChain\n");return E_NOTIMPL; }
UINT STDMETHODCALLTYPE GetNumberOfSwapChains() override { return 1; }
HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* pPresentationParameters) override { if(!pPresentationParameters||!pPresentationParameters->Windowed)return D3DERR_INVALIDCALL;auto pp=packParams(*pPresentationParameters);Response r;auto hr=b.call(DevReset,{},r,&pp,sizeof(pp));if(SUCCEEDED(hr)){if(!get(r,pp))return E_FAIL;*pPresentationParameters=unpackParams(pp);}return hr; }
HRESULT STDMETHODCALLTYPE Present(const RECT *src_rect, const RECT *dst_rect, HWND dst_window_override, const RGNDATA *dirty_region) override { if(src_rect||dst_rect||dst_window_override||dirty_region)return E_NOTIMPL;return b.status(DevPresent,{}); }
HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer) override { if(ppBackBuffer)*ppBackBuffer=nullptr;OutputDebugStringA("Opt7 unsupported: GetBackBuffer\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus) override { return b.value(DevGet,{M_GetRasterStatus,uint32_t(iSwapChain)},pRasterStatus); }
HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL bEnableDialogs) override { return b.status(DevCall,{M_SetDialogBoxMode,uint32_t(bEnableDialogs)}); }
void STDMETHODCALLTYPE SetGammaRamp(UINT swapchain_idx, DWORD flags, const D3DGAMMARAMP *ramp) override { OutputDebugStringA("Opt7 unsupported: SetGammaRamp\n"); }
void STDMETHODCALLTYPE GetGammaRamp(UINT iSwapChain, D3DGAMMARAMP* pRamp) override { OutputDebugStringA("Opt7 unsupported: GetGammaRamp\n"); }
HRESULT STDMETHODCALLTYPE CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle) override { if(pSharedHandle){if(ppTexture)*ppTexture=nullptr;return E_NOTIMPL;}return makeTexture(Width,Height,Levels,Usage,Format,Pool,ppTexture); }
HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE* pSharedHandle) override { if(ppVolumeTexture)*ppVolumeTexture=nullptr;OutputDebugStringA("Opt7 unsupported: CreateVolumeTexture\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture9** ppCubeTexture, HANDLE* pSharedHandle) override { if(ppCubeTexture)*ppCubeTexture=nullptr;OutputDebugStringA("Opt7 unsupported: CreateCubeTexture\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle) override { if(!ppVertexBuffer)return D3DERR_INVALIDCALL;*ppVertexBuffer=nullptr;if(pSharedHandle)return E_NOTIMPL;return makeBuffer<IDirect3DVertexBuffer9,1>(Length,Usage,FVF,Pool,ppVertexBuffer); }
HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle) override { if(!ppIndexBuffer)return D3DERR_INVALIDCALL;*ppIndexBuffer=nullptr;if(pSharedHandle)return E_NOTIMPL;return makeBuffer<IDirect3DIndexBuffer9,2>(Length,Usage,uint32_t(Format),Pool,ppIndexBuffer); }
HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) override { if(ppSurface)*ppSurface=nullptr;OutputDebugStringA("Opt7 unsupported: CreateRenderTarget\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) override { if(ppSurface)*ppSurface=nullptr;OutputDebugStringA("Opt7 unsupported: CreateDepthStencilSurface\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const POINT *dst_point) override { OutputDebugStringA("Opt7 unsupported: UpdateSurface\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture) override { return updateTexture(pSourceTexture,pDestinationTexture); }
HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface) override { OutputDebugStringA("Opt7 unsupported: GetRenderTargetData\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface) override { OutputDebugStringA("Opt7 unsupported: GetFrontBufferData\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const RECT *dst_rect, D3DTEXTUREFILTERTYPE filter) override { OutputDebugStringA("Opt7 unsupported: StretchRect\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9 *surface, const RECT *rect, D3DCOLOR color) override { OutputDebugStringA("Opt7 unsupported: ColorFill\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) override { if(ppSurface)*ppSurface=nullptr;OutputDebugStringA("Opt7 unsupported: CreateOffscreenPlainSurface\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget) override { OutputDebugStringA("Opt7 unsupported: SetRenderTarget\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget) override { if(ppRenderTarget)*ppRenderTarget=nullptr;OutputDebugStringA("Opt7 unsupported: GetRenderTarget\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil) override { OutputDebugStringA("Opt7 unsupported: SetDepthStencilSurface\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface) override { if(ppZStencilSurface)*ppZStencilSurface=nullptr;OutputDebugStringA("Opt7 unsupported: GetDepthStencilSurface\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE BeginScene() override { return b.status(DevCall,{M_BeginScene}); }
HRESULT STDMETHODCALLTYPE EndScene() override { return b.status(DevCall,{M_EndScene}); }
HRESULT STDMETHODCALLTYPE Clear(DWORD rect_count, const D3DRECT *rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil) override { if(rect_count&&!rects)return D3DERR_INVALIDCALL;uint32_t zb;std::memcpy(&zb,&z,4);return b.data(DevClear,{rect_count,flags,color,zb,stencil},rects,uint64_t(rect_count)*sizeof(D3DRECT)); }
HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) override { return b.data(DevData,{M_SetTransform,uint32_t(state)},matrix,sizeof(*matrix)); }
HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix) override { return b.value(DevGet,{M_GetTransform,uint32_t(State)},pMatrix); }
HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) override { return b.data(DevData,{M_MultiplyTransform,uint32_t(state)},matrix,sizeof(*matrix)); }
HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9 *viewport) override { return b.data(DevData,{M_SetViewport},viewport,sizeof(*viewport)); }
HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9* pViewport) override { return b.value(DevGet,{M_GetViewport},pViewport); }
HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9 *material) override { return b.data(DevData,{M_SetMaterial},material,sizeof(*material)); }
HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9* pMaterial) override { return b.value(DevGet,{M_GetMaterial},pMaterial); }
HRESULT STDMETHODCALLTYPE SetLight(DWORD index, const D3DLIGHT9 *light) override { return b.data(DevData,{M_SetLight,uint32_t(index)},light,sizeof(*light)); }
HRESULT STDMETHODCALLTYPE GetLight(DWORD Index, D3DLIGHT9* arg1) override { return b.value(DevGet,{M_GetLight,uint32_t(Index)},arg1); }
HRESULT STDMETHODCALLTYPE LightEnable(DWORD Index, BOOL Enable) override { return b.status(DevCall,{M_LightEnable,uint32_t(Index),uint32_t(Enable)}); }
HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD Index, BOOL* pEnable) override { return b.value(DevGet,{M_GetLightEnable,uint32_t(Index)},pEnable); }
HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD index, const float *plane) override { OutputDebugStringA("Opt7 unsupported: SetClipPlane\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD Index, float* pPlane) override { OutputDebugStringA("Opt7 unsupported: GetClipPlane\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) override { return b.status(DevCall,{M_SetRenderState,uint32_t(State),uint32_t(Value)}); }
HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue) override { return b.value(DevGet,{M_GetRenderState,uint32_t(State)},pValue); }
HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE Type, IDirect3DStateBlock9** ppSB) override { if(ppSB)*ppSB=nullptr;OutputDebugStringA("Opt7 unsupported: CreateStateBlock\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE BeginStateBlock() override { OutputDebugStringA("Opt7 unsupported: BeginStateBlock\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9** ppSB) override { if(ppSB)*ppSB=nullptr;OutputDebugStringA("Opt7 unsupported: EndStateBlock\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS9 *clip_status) override { return b.data(DevData,{M_SetClipStatus},clip_status,sizeof(*clip_status)); }
HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9* pClipStatus) override { return b.value(DevGet,{M_GetClipStatus},pClipStatus); }
HRESULT STDMETHODCALLTYPE GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture) override { if(ppTexture)*ppTexture=nullptr;OutputDebugStringA("Opt7 unsupported: GetTexture\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture) override { return bindTexture(Stage,pTexture); }
HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue) override { return b.value(DevGet,{M_GetTextureStageState,uint32_t(Stage),uint32_t(Type)},pValue); }
HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) override { return b.status(DevCall,{M_SetTextureStageState,uint32_t(Stage),uint32_t(Type),uint32_t(Value)}); }
HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue) override { return b.value(DevGet,{M_GetSamplerState,uint32_t(Sampler),uint32_t(Type)},pValue); }
HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value) override { return b.status(DevCall,{M_SetSamplerState,uint32_t(Sampler),uint32_t(Type),uint32_t(Value)}); }
HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* pNumPasses) override { return b.value(DevGet,{M_ValidateDevice},pNumPasses); }
HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT palette_idx, const PALETTEENTRY *entries) override { OutputDebugStringA("Opt7 unsupported: SetPaletteEntries\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT PaletteNumber, PALETTEENTRY* pEntries) override { OutputDebugStringA("Opt7 unsupported: GetPaletteEntries\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT PaletteNumber) override { return b.status(DevCall,{M_SetCurrentTexturePalette,uint32_t(PaletteNumber)}); }
HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT *PaletteNumber) override { return b.value(DevGet,{M_GetCurrentTexturePalette},PaletteNumber); }
HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT *rect) override { return b.data(DevData,{M_SetScissorRect},rect,sizeof(*rect)); }
HRESULT STDMETHODCALLTYPE GetScissorRect(RECT* pRect) override { return b.value(DevGet,{M_GetScissorRect},pRect); }
HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL bSoftware) override { return b.status(DevCall,{M_SetSoftwareVertexProcessing,uint32_t(bSoftware)}); }
BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing() override { OutputDebugStringA("Opt7 unsupported: GetSoftwareVertexProcessing\n");return {}; }
HRESULT STDMETHODCALLTYPE SetNPatchMode(float nSegments) override { OutputDebugStringA("Opt7 unsupported: SetNPatchMode\n");return E_NOTIMPL; }
float STDMETHODCALLTYPE GetNPatchMode() override { OutputDebugStringA("Opt7 unsupported: GetNPatchMode\n");return {}; }
HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) override { return b.status(DevCall,{M_DrawPrimitive,uint32_t(PrimitiveType),uint32_t(StartVertex),uint32_t(PrimitiveCount)}); }
HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE arg0, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount) override { return b.status(DevCall,{M_DrawIndexedPrimitive,uint32_t(arg0),uint32_t(BaseVertexIndex),uint32_t(MinVertexIndex),uint32_t(NumVertices),uint32_t(startIndex),uint32_t(primCount)}); }
HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT primitive_count, const void *data, UINT stride) override { auto n=vertexCount(uint32_t(primitive_type),primitive_count);if(!n||!stride||!data||n>MaxPayload/stride)return D3DERR_INVALIDCALL;return b.data(DevDrawUP,{uint32_t(primitive_type),primitive_count,stride},data,n*stride); }
HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT min_vertex_idx, UINT vertex_count, UINT primitive_count, const void *index_data, D3DFORMAT index_format, const void *data, UINT stride) override { OutputDebugStringA("Opt7 unsupported: DrawIndexedPrimitiveUP\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags) override { OutputDebugStringA("Opt7 unsupported: ProcessVertices\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements, IDirect3DVertexDeclaration9 **declaration) override { if(declaration)*declaration=nullptr;OutputDebugStringA("Opt7 unsupported: CreateVertexDeclaration\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl) override { OutputDebugStringA("Opt7 unsupported: SetVertexDeclaration\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9** ppDecl) override { if(ppDecl)*ppDecl=nullptr;OutputDebugStringA("Opt7 unsupported: GetVertexDeclaration\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetFVF(DWORD FVF) override { return b.status(DevCall,{M_SetFVF,uint32_t(FVF)}); }
HRESULT STDMETHODCALLTYPE GetFVF(DWORD* pFVF) override { return b.value(DevGet,{M_GetFVF},pFVF); }
HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD *byte_code, IDirect3DVertexShader9 **shader) override { return makeShader<IDirect3DVertexShader9,3>(byte_code,shader); }
HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9* pShader) override { return bindShader(3,pShader); }
HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9** ppShader) override { if(ppShader)*ppShader=nullptr;OutputDebugStringA("Opt7 unsupported: GetVertexShader\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT reg_idx, const float *data, UINT count) override { return b.data(DevData,{M_SetVertexShaderConstantF,uint32_t(reg_idx),uint32_t(count)},data,uint64_t(count)*16); }
HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount) override { OutputDebugStringA("Opt7 unsupported: GetVertexShaderConstantF\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT reg_idx, const int *data, UINT count) override { return b.data(DevData,{M_SetVertexShaderConstantI,uint32_t(reg_idx),uint32_t(count)},data,uint64_t(count)*16); }
HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount) override { OutputDebugStringA("Opt7 unsupported: GetVertexShaderConstantI\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT reg_idx, const BOOL *data, UINT count) override { return b.data(DevData,{M_SetVertexShaderConstantB,uint32_t(reg_idx),uint32_t(count)},data,uint64_t(count)*4); }
HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT StartRegister, BOOL* pConstantData, UINT BoolCount) override { OutputDebugStringA("Opt7 unsupported: GetVertexShaderConstantB\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride) override { return bindBuffer(1,pStreamData,StreamNumber,OffsetInBytes,Stride); }
HRESULT STDMETHODCALLTYPE GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* OffsetInBytes, UINT* pStride) override { if(ppStreamData)*ppStreamData=nullptr;OutputDebugStringA("Opt7 unsupported: GetStreamSource\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT StreamNumber, UINT Divider) override { return b.status(DevCall,{M_SetStreamSourceFreq,uint32_t(StreamNumber),uint32_t(Divider)}); }
HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT StreamNumber, UINT* Divider) override { return b.value(DevGet,{M_GetStreamSourceFreq,uint32_t(StreamNumber)},Divider); }
HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9* pIndexData) override { return bindBuffer(2,pIndexData,0,0,0); }
HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9** ppIndexData) override { if(ppIndexData)*ppIndexData=nullptr;OutputDebugStringA("Opt7 unsupported: GetIndices\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD *byte_code, IDirect3DPixelShader9 **shader) override { return makeShader<IDirect3DPixelShader9,4>(byte_code,shader); }
HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9* pShader) override { return bindShader(4,pShader); }
HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9** ppShader) override { if(ppShader)*ppShader=nullptr;OutputDebugStringA("Opt7 unsupported: GetPixelShader\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT reg_idx, const float *data, UINT count) override { return b.data(DevData,{M_SetPixelShaderConstantF,uint32_t(reg_idx),uint32_t(count)},data,uint64_t(count)*16); }
HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount) override { OutputDebugStringA("Opt7 unsupported: GetPixelShaderConstantF\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT reg_idx, const int *data, UINT count) override { return b.data(DevData,{M_SetPixelShaderConstantI,uint32_t(reg_idx),uint32_t(count)},data,uint64_t(count)*16); }
HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount) override { OutputDebugStringA("Opt7 unsupported: GetPixelShaderConstantI\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT reg_idx, const BOOL *data, UINT count) override { return b.data(DevData,{M_SetPixelShaderConstantB,uint32_t(reg_idx),uint32_t(count)},data,uint64_t(count)*4); }
HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT StartRegister, BOOL* pConstantData, UINT BoolCount) override { OutputDebugStringA("Opt7 unsupported: GetPixelShaderConstantB\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT handle, const float *segment_count, const D3DRECTPATCH_INFO *patch_info) override { OutputDebugStringA("Opt7 unsupported: DrawRectPatch\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT handle, const float *segment_count, const D3DTRIPATCH_INFO *patch_info) override { OutputDebugStringA("Opt7 unsupported: DrawTriPatch\n");return E_NOTIMPL; }
HRESULT STDMETHODCALLTYPE DeletePatch(UINT Handle) override { return b.status(DevCall,{M_DeletePatch,uint32_t(Handle)}); }
HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE Type, IDirect3DQuery9** ppQuery) override { if(ppQuery)*ppQuery=nullptr;OutputDebugStringA("Opt7 unsupported: CreateQuery\n");return E_NOTIMPL; }
