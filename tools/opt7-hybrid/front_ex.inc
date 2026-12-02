UINT STDMETHODCALLTYPE GetAdapterModeCountEx(UINT adapter,const D3DDISPLAYMODEFILTER* filter) override {
  uint32_t n=0;if(extended&&filter&&filter->Size==sizeof(*filter))bridge.value(ApiEx,{ExModeCount,adapter,uint32_t(filter->Format),uint32_t(filter->ScanLineOrdering)},&n);return n;
}
HRESULT STDMETHODCALLTYPE EnumAdapterModesEx(UINT adapter,const D3DDISPLAYMODEFILTER* filter,UINT index,D3DDISPLAYMODEEX* mode) override {
  if(!extended||!filter||!mode||filter->Size!=sizeof(*filter)||mode->Size!=sizeof(*mode))return D3DERR_INVALIDCALL;
  return bridge.value(ApiEx,{ExEnumMode,adapter,uint32_t(filter->Format),uint32_t(filter->ScanLineOrdering),index},mode);
}
HRESULT STDMETHODCALLTYPE GetAdapterDisplayModeEx(UINT adapter,D3DDISPLAYMODEEX* mode,D3DDISPLAYROTATION* rotation) override {
  if(!extended||!mode||mode->Size!=sizeof(*mode))return D3DERR_INVALIDCALL;
  DisplayModeResult result{};auto hr=bridge.value(ApiEx,{ExDisplayMode,adapter},&result);if(SUCCEEDED(hr)){static_assert(sizeof(*mode)==sizeof(result.mode));std::memcpy(mode,result.mode,sizeof(*mode));if(rotation)*rotation=D3DDISPLAYROTATION(result.rotation);}return hr;
}
HRESULT STDMETHODCALLTYPE GetAdapterLUID(UINT adapter,LUID* luid) override {if(!extended)return D3DERR_INVALIDCALL;return bridge.value(ApiEx,{ExLuid,adapter},luid);}
HRESULT STDMETHODCALLTYPE CreateDeviceEx(UINT adapter,D3DDEVTYPE type,HWND focus,DWORD flags,D3DPRESENT_PARAMETERS* params,D3DDISPLAYMODEEX* mode,IDirect3DDevice9Ex** out) override {
  if(!out)return E_POINTER;*out=nullptr;if(!extended||mode||!params||!params->Windowed)return D3DERR_INVALIDCALL;
  IDirect3DDevice9* dev=nullptr;auto hr=CreateDevice(adapter,type,focus,flags,params,&dev);if(SUCCEEDED(hr))*out=static_cast<IDirect3DDevice9Ex*>(dev);return hr;
}
