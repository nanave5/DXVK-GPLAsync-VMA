#pragma once
// Remote COM handles. Identity across separate getter calls is not yet canonicalized.
static constexpr GUID iid_surface{0xcfbaf3a,0x9ff6,0x429a,{0x99,0xb3,0xa2,0x79,0x6a,0xf8,0xb8,0x9b}};
static constexpr GUID iid_decl{0xdd13c59c,0x36fa,0x4098,{0xa8,0xfb,0xc7,0xed,0x39,0xdc,0x85,0x46}};
static constexpr GUID iid_block{0xb07c4fe5,0x310d,0x4ba8,{0xa2,0x3c,0x4f,0x0f,0x20,0x6f,0x21,0x8b}};
static constexpr GUID iid_query{0xd9771460,0xa695,0x4f26,{0xbb,0xd3,0x27,0xb8,0x40,0xb5,0x41,0xcc}};
static constexpr GUID iid_swap{0x794950f2,0xadfc,0x458a,{0x90,0x5e,0x10,0xa1,0x0b,0x0b,0x50,0x3b}};
// Deletion through the derived type avoids relying on a COM virtual destructor.
template<class T,class Derived,unsigned Kind> class RemoteProxy : public T {
  std::atomic<ULONG> refs{1};
protected:
  Device* d;uint32_t id;
  Bridge& rpc(){return d->bridge();}
public:
  RemoteProxy(Device* dev,uint32_t i):d(dev),id(i){d->addObject(static_cast<T*>(this),Kind,id);d->AddRef();}
  ~RemoteProxy(){d->removeObject(static_cast<T*>(this),Kind,id);d->Release();}
  ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}
  ULONG STDMETHODCALLTYPE Release() override{auto n=d->dropProxy(static_cast<T*>(this),refs);if(!n)delete static_cast<Derived*>(this);return n;}
  HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** out) override{if(!out)return D3DERR_INVALIDCALL;*out=d;d->AddRef();return S_OK;}
};
class Surface final : public RemoteProxy<IDirect3DSurface9,Surface,6> {
  bool locked=false;uint32_t flags=0;std::vector<uint8_t> staging;
public:
  using RemoteProxy::RemoteProxy;
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{auto base=iid_resource();return queryProxy(iid_surface,q,out,static_cast<IDirect3DSurface9*>(this),&base);}
  HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID,const void*,DWORD,DWORD) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID,void*,DWORD*) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override{return E_NOTIMPL;}
  DWORD STDMETHODCALLTYPE SetPriority(DWORD v) override{DWORD old=0;rpc().value(SurfaceAction,{5,id,v},&old);return old;}
  DWORD STDMETHODCALLTYPE GetPriority() override{DWORD v=0;rpc().value(SurfaceAction,{6,id},&v);return v;}
  void STDMETHODCALLTYPE PreLoad() override{rpc().status(SurfaceAction,{7,id});}
  D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override{return D3DRTYPE_SURFACE;}
  HRESULT STDMETHODCALLTYPE GetContainer(REFIID iid,void** out) override{return d->getContainer(6,id,iid,out);}
  HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC* out) override{return rpc().value(SurfaceAction,{8,id},out);}
  HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT* out,const RECT* rect,DWORD fl) override{
    if(!out)return D3DERR_INVALIDCALL;*out={};if(locked)return D3DERR_INVALIDCALL;
    D3DSURFACE_DESC desc{};auto hr=GetDesc(&desc);if(FAILED(hr))return hr;
    auto layout=rect?regionLayout(uint32_t(desc.Format),desc.Width,desc.Height,rect->left,rect->top,rect->right,rect->bottom):textureLayout(uint32_t(desc.Format),desc.Width,desc.Height);if(!layout.pitch)return E_NOTIMPL;
    auto size=uint32_t(uint64_t(layout.pitch)*layout.rows);
    try{staging.resize(size);}catch(...){return E_OUTOFMEMORY;}
    Response r;hr=rect?rpc().call(SurfaceLock,{id,fl,size,1,uint32_t(rect->left),uint32_t(rect->top),uint32_t(rect->right),uint32_t(rect->bottom)},r,nullptr,0,staging.data(),size):rpc().call(SurfaceLock,{id,fl,size},r,nullptr,0,staging.data(),size);if(hr!=S_OK)return hr;
    locked=true;flags=fl;out->Pitch=INT(layout.pitch);out->pBits=staging.data();return S_OK;
  }
  HRESULT STDMETHODCALLTYPE UnlockRect() override{if(!locked)return D3DERR_INVALIDCALL;
    auto hr=(flags&D3DLOCK_READONLY)?rpc().status(SurfaceUnlock,{id}):rpc().data(SurfaceUnlock,{id},staging.data(),staging.size());
    locked=false;staging.clear();return hr;
  }
  HRESULT STDMETHODCALLTYPE GetDC(HDC* out) override{if(out)*out=nullptr;return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE ReleaseDC(HDC) override{return E_NOTIMPL;}
};
class Declaration final: public RemoteProxy<IDirect3DVertexDeclaration9,Declaration,7> {
public:
  using RemoteProxy::RemoteProxy;
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{return queryProxy(iid_decl,q,out,static_cast<IDirect3DVertexDeclaration9*>(this));}
  HRESULT STDMETHODCALLTYPE GetDeclaration(D3DVERTEXELEMENT9* out,UINT* count) override{
    if(!count)return D3DERR_INVALIDCALL;Response r;auto hr=rpc().call(DeclGet,{1,id},r);if(FAILED(hr))return hr;
    if(!r.size||r.size%sizeof(D3DVERTEXELEMENT9))return E_FAIL;auto n=UINT(r.size/sizeof(D3DVERTEXELEMENT9));
    if(!out){*count=n;return S_OK;}if(*count<n){*count=n;return D3DERR_MOREDATA;}std::memcpy(out,r.data,r.size);*count=n;return S_OK;
  }
};
class StateBlock final: public RemoteProxy<IDirect3DStateBlock9,StateBlock,8> {
public:
  using RemoteProxy::RemoteProxy;
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{return queryProxy(iid_block,q,out,static_cast<IDirect3DStateBlock9*>(this));}
  HRESULT STDMETHODCALLTYPE Capture() override{return rpc().status(BlockAction,{id,0});}
  HRESULT STDMETHODCALLTYPE Apply() override{return rpc().status(BlockAction,{id,1});}
};
class GpuQuery final: public RemoteProxy<IDirect3DQuery9,GpuQuery,9> {
public:
  using RemoteProxy::RemoteProxy;
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{return queryProxy(iid_query,q,out,static_cast<IDirect3DQuery9*>(this));}
  D3DQUERYTYPE STDMETHODCALLTYPE GetType() override{uint32_t v=0;rpc().value(QueryAction,{id,0},&v);return D3DQUERYTYPE(v);}
  DWORD STDMETHODCALLTYPE GetDataSize() override{DWORD v=0;rpc().value(QueryAction,{id,1},&v);return v;}
  HRESULT STDMETHODCALLTYPE Issue(DWORD f) override{return rpc().status(QueryAction,{id,2,f});}
  HRESULT STDMETHODCALLTYPE GetData(void* out,DWORD size,DWORD flags) override{
    if((!out&&size)||size>sizeof(Response::data))return D3DERR_INVALIDCALL;
    Response r;auto hr=rpc().call(QueryAction,{id,3,size,flags},r);if(hr!=S_OK)return hr; // S_FALSE means pending, not a transport error
    if(r.size!=size)return E_FAIL;if(size)std::memcpy(out,r.data,size);return hr;
  }
};
class SwapChain final: public RemoteProxy<IDirect3DSwapChain9,SwapChain,10> {
public:
  using RemoteProxy::RemoteProxy;
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{return queryProxy(iid_swap,q,out,static_cast<IDirect3DSwapChain9*>(this));}
  HRESULT STDMETHODCALLTYPE Present(const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty,DWORD flags) override{
    if(window||dirty)return E_NOTIMPL;RectPair p{};if(src){std::memcpy(p.src,src,sizeof(*src));p.mask|=1;}if(dst){std::memcpy(p.dst,dst,sizeof(*dst));p.mask|=2;}return rpc().data(SwapAction,{id,1,flags},&p,sizeof(p));
  }
  HRESULT STDMETHODCALLTYPE GetFrontBufferData(IDirect3DSurface9* out) override{uint32_t s=0;if(!out||!d->lookup(out,6,s))return D3DERR_INVALIDCALL;return rpc().status(SwapAction,{id,2,s});}
  HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT index,D3DBACKBUFFER_TYPE type,IDirect3DSurface9** out) override{return d->swapBackBuffer(id,index,type,out);}
  HRESULT STDMETHODCALLTYPE GetRasterStatus(D3DRASTER_STATUS* out) override{return rpc().value(SwapAction,{id,3},out);}
  HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE* out) override{return rpc().value(SwapAction,{id,4},out);}
  HRESULT STDMETHODCALLTYPE GetPresentParameters(D3DPRESENT_PARAMETERS* out) override{if(!out)return D3DERR_INVALIDCALL;PresentParams p{};auto hr=rpc().value(SwapAction,{id,5},&p);if(SUCCEEDED(hr))*out=unpackParams(p);return hr;}
};

#include "stage3_textures.h"

template<class T> HRESULT Device::remoteObject(uint32_t kind,Op op,std::initializer_list<uint32_t> args,T** out,const void* data,uint64_t size){
  std::lock_guard<std::recursive_mutex> lock(factoryMutex);if(!out)return D3DERR_INVALIDCALL;*out=nullptr;Response r;auto hr=b.call(op,args,r,data,size);if(FAILED(hr))return hr;
  uint32_t id=0;if(!get(r,id))return E_FAIL;if(!id)return hr;
  if(auto* prior=existing(kind,id)){*out=static_cast<T*>(prior);b.status(ResRelease,{kind,id});return hr;}
  try{
    if constexpr(std::is_same_v<T,IDirect3DSurface9>)*out=new Surface(this,id);
    else if constexpr(std::is_same_v<T,IDirect3DVertexDeclaration9>)*out=new Declaration(this,id);
    else if constexpr(std::is_same_v<T,IDirect3DStateBlock9>)*out=new StateBlock(this,id);
    else if constexpr(std::is_same_v<T,IDirect3DQuery9>)*out=new GpuQuery(this,id);
    else if constexpr(std::is_same_v<T,IDirect3DSwapChain9>)*out=new SwapChain(this,id);
    else if constexpr(std::is_same_v<T,IDirect3DCubeTexture9>)*out=new CubeTexture(this,id);
    else if constexpr(std::is_same_v<T,IDirect3DVolumeTexture9>)*out=new VolumeTexture(this,id);
    else if constexpr(std::is_same_v<T,IDirect3DVolume9>)*out=new Volume(this,id);
    else static_assert(!sizeof(T),"unsupported proxy type");
  }catch(...){b.status(ResRelease,{kind,id});return E_OUTOFMEMORY;}return hr;
}
inline HRESULT Device::makeDeclaration(const D3DVERTEXELEMENT9* elements,IDirect3DVertexDeclaration9** out){
  if(!out)return D3DERR_INVALIDCALL;*out=nullptr;if(!elements)return D3DERR_INVALIDCALL;
  for(uint32_t i=0;i<65;i++)if(elements[i].Stream==0xff&&elements[i].Type==D3DDECLTYPE_UNUSED)return remoteObject(7,DeclCreate,{},out,elements,(i+1)*sizeof(*elements));
  return D3DERR_INVALIDCALL;
}
inline HRESULT Device::makeQuery(D3DQUERYTYPE type,IDirect3DQuery9** out){if(!out)return b.status(QueryCreate,{uint32_t(type),0});return remoteObject(9,QueryCreate,{uint32_t(type),1},out);}
inline HRESULT Device::makeSwap(D3DPRESENT_PARAMETERS* p,IDirect3DSwapChain9** out){
  if(!out)return D3DERR_INVALIDCALL;*out=nullptr;if(!p||!p->Windowed)return E_NOTIMPL; // same worker-owned window only
  auto pp=packParams(*p);auto hr=remoteObject(10,SwapCreate,{},out,&pp,sizeof(pp));if(SUCCEEDED(hr)&&*out){hr=(*out)->GetPresentParameters(p);if(FAILED(hr)){(*out)->Release();*out=nullptr;}}return hr;
}
inline HRESULT Device::surfaceAction(uint32_t action,IDirect3DSurface9* src,IDirect3DSurface9* dst,const RECT* sr,const RECT* dr,uint32_t extra){
  uint32_t a=0,c=0;if(!lookup(src,6,a)||!lookup(dst,6,c))return D3DERR_INVALIDCALL;
  RectPair p{};if(sr){std::memcpy(p.src,sr,sizeof(*sr));p.mask|=1;}if(dr){std::memcpy(p.dst,dr,sizeof(*dr));p.mask|=2;}
  return b.data(SurfaceAction,{action,a,c,extra},&p,sizeof(p));
}
inline HRESULT Device::indexedUP(D3DPRIMITIVETYPE type,UINT min,UINT n,UINT count,const void* indices,D3DFORMAT format,const void* vertices,UINT stride){
  auto indexSize=format==D3DFMT_INDEX16?2u:format==D3DFMT_INDEX32?4u:0u;
  // Nonzero MinVertexIndex requires a larger source span; reject rather than read past it.
  if(min)return E_NOTIMPL;auto total=indexedBytes(uint32_t(type),count,n,stride,indexSize);if(!total||!indices||!vertices)return D3DERR_INVALIDCALL;
  auto ib=vertexCount(uint32_t(type),count)*indexSize; // worker realigns the index data if needed
  try{std::vector<uint8_t> payload(size_t(total),0);std::memcpy(payload.data(),vertices,size_t(total-ib));std::memcpy(payload.data()+total-ib,indices,size_t(ib));
    return b.data(IndexedUP,{uint32_t(type),min,n,count,uint32_t(format),stride},payload.data(),total);
  }catch(...){return E_OUTOFMEMORY;}
}
