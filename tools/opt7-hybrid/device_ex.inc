HRESULT STDMETHODCALLTYPE SetConvolutionMonoKernel(UINT w,UINT h,float* rows,float* cols) override {
  if(!extended||!rows||!cols||!w||!h||(uint64_t(w)+h)*4>MaxPayload)return D3DERR_INVALIDCALL;
  try{std::vector<float> data(size_t(w)+h);std::memcpy(data.data(),rows,size_t(w)*4);std::memcpy(data.data()+w,cols,size_t(h)*4);return b.data(DeviceEx,{ExKernel,w,h},data.data(),uint64_t(data.size())*4);}catch(...){return E_OUTOFMEMORY;}
}
HRESULT STDMETHODCALLTYPE ComposeRects(IDirect3DSurface9* src,IDirect3DSurface9* dst,IDirect3DVertexBuffer9* sd,UINT count,IDirect3DVertexBuffer9* dd,D3DCOMPOSERECTSOP op,INT x,INT y) override {
  uint32_t s=0,t=0,v=0,w=0;if(!extended||!src||!dst||!sd||!dd||!lookup(src,6,s)||!lookup(dst,6,t)||!lookup(sd,1,v)||!lookup(dd,1,w))return D3DERR_INVALIDCALL;
  int32_t offset[]={x,y};return b.data(DeviceEx,{ExCompose,s,t,v,count,w,uint32_t(op)},offset,sizeof(offset));
}
HRESULT STDMETHODCALLTYPE PresentEx(const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty,DWORD flags) override {
  if(!extended||window||dirty)return E_NOTIMPL;RectPair p{};if(src){std::memcpy(p.src,src,sizeof(*src));p.mask|=1;}if(dst){std::memcpy(p.dst,dst,sizeof(*dst));p.mask|=2;}return b.data(DeviceEx,{ExPresent,flags},&p,sizeof(p));
}
HRESULT STDMETHODCALLTYPE GetGPUThreadPriority(INT* out) override {return extended?b.value(DeviceEx,{ExGetPriority},out):D3DERR_INVALIDCALL;}
HRESULT STDMETHODCALLTYPE SetGPUThreadPriority(INT priority) override {return extended?b.status(DeviceEx,{ExSetPriority,uint32_t(priority)}):D3DERR_INVALIDCALL;}
HRESULT STDMETHODCALLTYPE WaitForVBlank(UINT chain) override {return extended?b.status(DeviceEx,{ExVBlank,chain}):D3DERR_INVALIDCALL;}
HRESULT STDMETHODCALLTYPE CheckResourceResidency(IDirect3DResource9** resources,UINT32 count) override {
  if(!extended||(!resources&&count)||uint64_t(count)*8>MaxPayload)return D3DERR_INVALIDCALL;
  try{std::vector<uint32_t> ids(size_t(count)*2);for(UINT i=0;i<count;i++){bool found=false;for(auto k:{1u,2u,5u,6u,11u,12u}){uint32_t id=0;if(resources[i]&&lookup(resources[i],k,id)){ids[2*i]=k;ids[2*i+1]=id;found=true;break;}}if(!found)return D3DERR_INVALIDCALL;}return b.data(DeviceEx,{ExResidency,count},ids.data(),uint64_t(count)*8);}catch(...){return E_OUTOFMEMORY;}
}
HRESULT STDMETHODCALLTYPE SetMaximumFrameLatency(UINT latency) override {return extended?b.status(DeviceEx,{ExSetLatency,latency}):D3DERR_INVALIDCALL;}
HRESULT STDMETHODCALLTYPE GetMaximumFrameLatency(UINT* latency) override {return extended?b.value(DeviceEx,{ExGetLatency},latency):D3DERR_INVALIDCALL;}
HRESULT STDMETHODCALLTYPE CheckDeviceState(HWND window) override {return extended?b.status(DeviceEx,{ExCheckState,uint32_t(uintptr_t(window))}):D3DERR_INVALIDCALL;}
HRESULT STDMETHODCALLTYPE CreateRenderTargetEx(UINT w,UINT h,D3DFORMAT f,D3DMULTISAMPLE_TYPE multi,DWORD quality,BOOL lock,IDirect3DSurface9** out,HANDLE* shared,DWORD usage) override {
  if(!extended||shared){if(out)*out=nullptr;return E_NOTIMPL;}return remoteObject(6,DeviceEx,{ExRenderTarget,w,h,uint32_t(f),uint32_t(multi),quality,uint32_t(lock),usage},out);
}
HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurfaceEx(UINT w,UINT h,D3DFORMAT f,D3DPOOL pool,IDirect3DSurface9** out,HANDLE* shared,DWORD usage) override {
  if(!extended||shared){if(out)*out=nullptr;return E_NOTIMPL;}return remoteObject(6,DeviceEx,{ExOffscreen,w,h,uint32_t(f),uint32_t(pool),usage},out);
}
HRESULT STDMETHODCALLTYPE CreateDepthStencilSurfaceEx(UINT w,UINT h,D3DFORMAT f,D3DMULTISAMPLE_TYPE multi,DWORD quality,BOOL discard,IDirect3DSurface9** out,HANDLE* shared,DWORD usage) override {
  if(!extended||shared){if(out)*out=nullptr;return E_NOTIMPL;}return remoteObject(6,DeviceEx,{ExDepth,w,h,uint32_t(f),uint32_t(multi),quality,uint32_t(discard),usage},out);
}
HRESULT STDMETHODCALLTYPE ResetEx(D3DPRESENT_PARAMETERS* params,D3DDISPLAYMODEEX* mode) override {
  if(!extended||mode||!params||!params->Windowed)return D3DERR_INVALIDCALL;auto pp=packParams(*params);Response r;auto hr=b.call(DeviceEx,{ExReset},r,&pp,sizeof(pp));if(SUCCEEDED(hr)){if(!get(r,pp))return E_FAIL;*params=unpackParams(pp);}return hr;
}
HRESULT STDMETHODCALLTYPE GetDisplayModeEx(UINT chain,D3DDISPLAYMODEEX* mode,D3DDISPLAYROTATION* rotation) override {
  if(!extended||!mode||mode->Size!=sizeof(*mode))return D3DERR_INVALIDCALL;DisplayModeResult result{};auto hr=b.value(DeviceEx,{ExDisplay,chain},&result);if(SUCCEEDED(hr)){static_assert(sizeof(*mode)==sizeof(result.mode));std::memcpy(mode,result.mode,sizeof(*mode));if(rotation)*rotation=D3DDISPLAYROTATION(result.rotation);}return hr;
}
