case DeviceEx:{
  if(!ex)return D3DERR_INVALIDCALL;
  switch(a[0]){
  case ExPresent:{if(payload.size()!=sizeof(RectPair))return D3DERR_INVALIDCALL;RectPair p{};std::memcpy(&p,payload.data(),sizeof(p));if(p.mask>3)return D3DERR_INVALIDCALL;if(!resize())return D3DERR_DEVICELOST;RECT src{},dst{};std::memcpy(&src,p.src,sizeof(src));std::memcpy(&dst,p.dst,sizeof(dst));return ex->PresentEx(p.mask&1?&src:nullptr,p.mask&2?&dst:nullptr,nullptr,nullptr,a[1]);}
  case ExReset:{if(payload.size()!=sizeof(PresentParams))return D3DERR_INVALIDCALL;PresentParams pp{};std::memcpy(&pp,payload.data(),sizeof(pp));if(!pp.windowed||(pp.window&&pp.window!=uint32_t(uintptr_t(parent))))return D3DERR_INVALIDCALL;if(!resize())return D3DERR_DEVICELOST;auto v=unpackParams(pp);v.hDeviceWindow=child;auto hr=ex->ResetEx(&v,nullptr);if(SUCCEEDED(hr)){auto result=packParams(v);result.window=uint32_t(uintptr_t(parent));put(r,result);}return hr;}
  case ExKernel:{if(!a[1]||!a[2]||(uint64_t(a[1])+a[2])*4!=payload.size())return D3DERR_INVALIDCALL;std::vector<float> v(size_t(a[1])+a[2]);std::memcpy(v.data(),payload.data(),payload.size());return ex->SetConvolutionMonoKernel(a[1],a[2],v.data(),v.data()+a[1]);}
  case ExCompose:{if(payload.size()!=8)return D3DERR_INVALIDCALL;auto* s=obj<IDirect3DSurface9>(6,a[1]);auto* t=obj<IDirect3DSurface9>(6,a[2]);auto* v=obj<IDirect3DVertexBuffer9>(1,a[3]);auto* w=obj<IDirect3DVertexBuffer9>(1,a[5]);int32_t xy[2];std::memcpy(xy,payload.data(),8);return s&&t&&v&&w?ex->ComposeRects(s,t,v,a[4],w,D3DCOMPOSERECTSOP(a[6]),xy[0],xy[1]):D3DERR_INVALIDCALL;}
  case ExResidency:{if(payload.size()!=uint64_t(a[1])*8)return D3DERR_INVALIDCALL;std::vector<IDirect3DResource9*> resources;resources.reserve(a[1]);for(uint32_t i=0;i<a[1];i++){uint32_t pair[2];std::memcpy(pair,payload.data()+size_t(i)*8,8);IDirect3DResource9* v=nullptr;switch(pair[0]){case 1:v=obj<IDirect3DVertexBuffer9>(1,pair[1]);break;case 2:v=obj<IDirect3DIndexBuffer9>(2,pair[1]);break;case 6:v=obj<IDirect3DSurface9>(6,pair[1]);break;default:v=texture(pair[0],pair[1]);}if(!v)return D3DERR_INVALIDCALL;resources.push_back(v);}return ex->CheckResourceResidency(resources.data(),a[1]);}
  }
  if(!payload.empty())return D3DERR_INVALIDCALL;
  switch(a[0]){
  case ExGetPriority:{INT v=0;auto hr=ex->GetGPUThreadPriority(&v);if(SUCCEEDED(hr))put(r,v);return hr;}
  case ExSetPriority:return ex->SetGPUThreadPriority(INT(a[1]));
  case ExVBlank:return ex->WaitForVBlank(a[1]);
  case ExSetLatency:return ex->SetMaximumFrameLatency(a[1]);
  case ExGetLatency:{UINT v=0;auto hr=ex->GetMaximumFrameLatency(&v);if(SUCCEEDED(hr))put(r,v);return hr;}
  case ExCheckState:if(a[1]&&a[1]!=uint32_t(uintptr_t(parent)))return D3DERR_INVALIDCALL;return ex->CheckDeviceState(child);
  case ExDisplay:{D3DDISPLAYMODEEX m{};m.Size=sizeof(m);D3DDISPLAYROTATION rotation{};auto hr=ex->GetDisplayModeEx(a[1],&m,&rotation);if(SUCCEEDED(hr)){DisplayModeResult v{};std::memcpy(v.mode,&m,sizeof(m));v.rotation=uint32_t(rotation);put(r,v);}return hr;}
  case ExRenderTarget:case ExOffscreen:case ExDepth:{IDirect3DSurface9* surface=nullptr;HRESULT hr;
    if(a[0]==ExRenderTarget)hr=ex->CreateRenderTargetEx(a[1],a[2],D3DFORMAT(a[3]),D3DMULTISAMPLE_TYPE(a[4]),a[5],BOOL(a[6]),&surface,nullptr,a[7]);
    else if(a[0]==ExDepth)hr=ex->CreateDepthStencilSurfaceEx(a[1],a[2],D3DFORMAT(a[3]),D3DMULTISAMPLE_TYPE(a[4]),a[5],BOOL(a[6]),&surface,nullptr,a[7]);
    else hr=ex->CreateOffscreenPlainSurfaceEx(a[1],a[2],D3DFORMAT(a[3]),D3DPOOL(a[4]),&surface,nullptr,a[5]);
    if(FAILED(hr))return hr;return add(6,surface,0,r);}
  default:return D3DERR_INVALIDCALL;
  }
}
case DeviceExtra:{
  switch(a[0]){
  case ExtraClipSet:{float plane[4];if(payload.size()!=sizeof(plane))return D3DERR_INVALIDCALL;std::memcpy(plane,payload.data(),sizeof(plane));return d->SetClipPlane(a[1],plane);}
  case ExtraPaletteSet:{PALETTEENTRY v[256];if(payload.size()!=sizeof(v))return D3DERR_INVALIDCALL;std::memcpy(v,payload.data(),sizeof(v));return d->SetPaletteEntries(a[1],v);}
  case ExtraGammaSet:{D3DGAMMARAMP v{};if(payload.size()!=sizeof(v))return D3DERR_INVALIDCALL;std::memcpy(&v,payload.data(),sizeof(v));d->SetGammaRamp(a[1],a[2],&v);return S_OK;}
  case ExtraRectPatch:{float v[4];D3DRECTPATCH_INFO info{};if(payload.size()!=sizeof(v)+sizeof(info)||a[2]>1||a[3]>1)return D3DERR_INVALIDCALL;std::memcpy(v,payload.data(),sizeof(v));std::memcpy(&info,payload.data()+sizeof(v),sizeof(info));return d->DrawRectPatch(a[1],a[2]?v:nullptr,a[3]?&info:nullptr);}
  case ExtraTriPatch:{float v[3];D3DTRIPATCH_INFO info{};if(payload.size()!=sizeof(v)+sizeof(info)||a[2]>1||a[3]>1)return D3DERR_INVALIDCALL;std::memcpy(v,payload.data(),sizeof(v));std::memcpy(&info,payload.data()+sizeof(v),sizeof(info));return d->DrawTriPatch(a[1],a[2]?v:nullptr,a[3]?&info:nullptr);}
  }
  if(!payload.empty())return D3DERR_INVALIDCALL;
  switch(a[0]){
  case ExtraClipGet:{float v[4]{};auto hr=d->GetClipPlane(a[1],v);if(SUCCEEDED(hr))put(r,v);return hr;}
  case ExtraPaletteGet:{PALETTEENTRY v[256]{};auto hr=d->GetPaletteEntries(a[1],v);if(SUCCEEDED(hr))put(r,v);return hr;}
  case ExtraSoftwareVP:put(r,d->GetSoftwareVertexProcessing());return S_OK;
  case ExtraNPatchSet:{float v;std::memcpy(&v,&a[1],4);return d->SetNPatchMode(v);}
  case ExtraNPatchGet:put(r,d->GetNPatchMode());return S_OK;
  case ExtraCursorSet:{auto* v=obj<IDirect3DSurface9>(6,a[3]);return v?d->SetCursorProperties(a[1],a[2],v):D3DERR_INVALIDCALL;}
  case ExtraCursorPos:d->SetCursorPosition(INT(a[1]),INT(a[2]),a[3]);return S_OK;
  case ExtraCursorShow:put(r,d->ShowCursor(BOOL(a[1])));return S_OK;
  case ExtraGammaGet:{D3DGAMMARAMP v{};d->GetGammaRamp(a[1],&v);put(r,v);return S_OK;}
  case ExtraProcessVertices:{auto* vb=obj<IDirect3DVertexBuffer9>(1,a[4]);auto* decl=obj<IDirect3DVertexDeclaration9>(7,a[5]);if(!vb||(a[5]&&!decl))return D3DERR_INVALIDCALL;return d->ProcessVertices(a[1],a[2],a[3],vb,decl,a[6]);}
  default:return D3DERR_INVALIDCALL;
  }
}
case BoundGet:{
  if(!payload.empty())return D3DERR_INVALIDCALL;IUnknown* ptr=nullptr;BoundResult v{0,a[0],0,0};uint32_t length=0;HRESULT hr;
  switch(a[0]){
  case 1:{IDirect3DVertexBuffer9* b=nullptr;UINT offset=0,stride=0;hr=d->GetStreamSource(a[1],&b,&offset,&stride);v.offset=offset;v.stride=stride;if(SUCCEEDED(hr)&&b){D3DVERTEXBUFFER_DESC desc{};hr=b->GetDesc(&desc);length=desc.Size;}ptr=b;break;}
  case 2:{IDirect3DIndexBuffer9* b=nullptr;hr=d->GetIndices(&b);if(SUCCEEDED(hr)&&b){D3DINDEXBUFFER_DESC desc{};hr=b->GetDesc(&desc);length=desc.Size;}ptr=b;break;}
  case 3:{IDirect3DVertexShader9* shader=nullptr;hr=d->GetVertexShader(&shader);ptr=shader;break;}
  case 4:{IDirect3DPixelShader9* shader=nullptr;hr=d->GetPixelShader(&shader);ptr=shader;break;}
  case 5:{IDirect3DBaseTexture9* tex=nullptr;hr=d->GetTexture(a[1],&tex);if(SUCCEEDED(hr)&&tex){switch(tex->GetType()){case D3DRTYPE_TEXTURE:v.kind=5;break;case D3DRTYPE_CUBETEXTURE:v.kind=11;break;case D3DRTYPE_VOLUMETEXTURE:v.kind=12;break;default:hr=E_NOTIMPL;break;}}ptr=tex;break;}
  default:return D3DERR_INVALIDCALL;
  }
  if(FAILED(hr)){if(ptr)ptr->Release();return hr;}if(ptr){hr=add(v.kind,ptr,length,r);if(FAILED(hr)||!get(r,v.id))return FAILED(hr)?hr:E_FAIL;}put(r,v);return S_OK;
}
case ObjectInfo:{
  if(!payload.empty())return D3DERR_INVALIDCALL;
  if(a[0]==1){auto* b=obj<IDirect3DVertexBuffer9>(1,a[1]);if(!b)return D3DERR_INVALIDCALL;D3DVERTEXBUFFER_DESC v{};auto hr=b->GetDesc(&v);if(SUCCEEDED(hr))put(r,v);return hr;}
  if(a[0]==2){auto* b=obj<IDirect3DIndexBuffer9>(2,a[1]);if(!b)return D3DERR_INVALIDCALL;D3DINDEXBUFFER_DESC v{};auto hr=b->GetDesc(&v);if(SUCCEEDED(hr))put(r,v);return hr;}
  if(a[2]>MaxPayload)return D3DERR_INVALIDCALL;UINT size=a[2];HRESULT hr;void* dst=size?shared:nullptr;
  if(a[0]==3){auto* v=obj<IDirect3DVertexShader9>(3,a[1]);if(!v)return D3DERR_INVALIDCALL;hr=v->GetFunction(dst,&size);}
  else if(a[0]==4){auto* v=obj<IDirect3DPixelShader9>(4,a[1]);if(!v)return D3DERR_INVALIDCALL;hr=v->GetFunction(dst,&size);}
  else return D3DERR_INVALIDCALL;
  if(SUCCEEDED(hr)){if(a[2]&&size!=a[2])return E_FAIL;put(r,uint32_t(size));}return hr;
}
