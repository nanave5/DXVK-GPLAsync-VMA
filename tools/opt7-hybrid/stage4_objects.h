#pragma once
// The backend returns a fresh lease for each getter. Reuse the existing local
// proxy if it is alive, and release the extra lease in that case.
inline HRESULT Device::bound(uint32_t kind,uint32_t slot,void** out,UINT* offset,UINT* stride){
  if(!out)return D3DERR_INVALIDCALL;*out=nullptr;std::lock_guard<std::recursive_mutex> lock(factoryMutex);
  BoundResult result{};auto hr=b.value(BoundGet,{kind,slot},&result);if(FAILED(hr))return hr;
  if(offset)*offset=result.offset;if(stride)*stride=result.stride;
  if(!result.id)return hr;
  if(result.kind!=kind&&!(kind==5&&(result.kind==11||result.kind==12))){b.status(ResRelease,{result.kind,result.id});return E_FAIL;}
  return makeBoundProxy(result,out);
}
inline HRESULT Device::makeBoundProxy(const BoundResult& r,void** out){
  if(auto* prior=existing(r.kind,r.id)){*out=prior;b.status(ResRelease,{r.kind,r.id});return S_OK;}
  HRESULT hr=S_OK;
  try{switch(r.kind){
    case 1:{D3DVERTEXBUFFER_DESC v{};hr=b.value(ObjectInfo,{r.kind,r.id},&v);if(SUCCEEDED(hr))*out=static_cast<IDirect3DVertexBuffer9*>(new Buffer<IDirect3DVertexBuffer9,1>(this,r.id,v.Size,v.Usage,v.FVF,v.Pool));break;}
    case 2:{D3DINDEXBUFFER_DESC v{};hr=b.value(ObjectInfo,{r.kind,r.id},&v);if(SUCCEEDED(hr))*out=static_cast<IDirect3DIndexBuffer9*>(new Buffer<IDirect3DIndexBuffer9,2>(this,r.id,v.Size,v.Usage,uint32_t(v.Format),v.Pool));break;}
    case 3:case 4:{UINT size=0;hr=b.value(ObjectInfo,{r.kind,r.id,0},&size);if(FAILED(hr))break;if(!size||size%4||size>MaxPayload){hr=E_FAIL;break;}std::vector<DWORD> code(size/4);Response response;hr=b.call(ObjectInfo,{r.kind,r.id,size},response,nullptr,0,code.data(),size);if(hr!=S_OK)break;
      if(r.kind==3)*out=static_cast<IDirect3DVertexShader9*>(new Shader<IDirect3DVertexShader9,3>(this,r.id,code.data(),code.size()));else *out=static_cast<IDirect3DPixelShader9*>(new Shader<IDirect3DPixelShader9,4>(this,r.id,code.data(),code.size()));break;}
    case 5:*out=static_cast<IDirect3DBaseTexture9*>(new Texture(this,r.id));break;
    case 10:*out=static_cast<IDirect3DSwapChain9*>(new SwapChain(this,r.id));break;
    case 11:*out=static_cast<IDirect3DBaseTexture9*>(new CubeTexture(this,r.id));break;
    case 12:*out=static_cast<IDirect3DBaseTexture9*>(new VolumeTexture(this,r.id));break;
    default:hr=E_NOTIMPL;break;
  }}catch(...){hr=E_OUTOFMEMORY;}
  if(!*out){b.status(ResRelease,{r.kind,r.id});return FAILED(hr)?hr:E_FAIL;}return hr;
}

// Native GetContainer decides whether the requested interface is supported.
// The returned canonical handle is converted back into the existing x86 proxy.
inline HRESULT Device::getContainer(uint32_t kind,uint32_t id,REFIID iid,void** out){
  if(!out)return E_POINTER;*out=nullptr;
  std::lock_guard<std::recursive_mutex> lock(factoryMutex);
  static_assert(sizeof(GUID)==16);Response response;auto hr=b.call(ContainerGet,{kind,id},response,&iid,sizeof(iid));if(FAILED(hr))return hr;
  BoundResult result{};if(!get(response,result))return E_FAIL;
  if(result.kind==14&&!result.id)return QueryInterface(iid,out);
  if(!result.id||(result.kind!=5&&result.kind!=10&&result.kind!=11&&result.kind!=12))return E_FAIL;
  void* object=nullptr;hr=makeBoundProxy(result,&object);if(FAILED(hr)||!object)return FAILED(hr)?hr:E_FAIL;
  auto* unknown=static_cast<IUnknown*>(object);hr=unknown->QueryInterface(iid,out);unknown->Release();return hr;
}
