#pragma once
static constexpr GUID iid_unknown{0,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static constexpr GUID iid_device(){return {0xd0223b96, 0xbf7a, 0x43fd,{ 0x92, 0xbd, 0xa4, 0x3b, 0xd, 0x82, 0xb9, 0xeb}};}
static constexpr GUID iid_resource(){return {0x5eec05d, 0x8f7d, 0x4362,{ 0xb9, 0x99, 0xd1, 0xba, 0xf3, 0x57, 0xc7, 0x4}};}
static constexpr GUID iid_vb(){return {0xb64bb1b5, 0xfd70, 0x4df6,{ 0xbf, 0x91, 0x19, 0xd0, 0xa1, 0x24, 0x55, 0xe3}};}
static constexpr GUID iid_ib(){return {0x7c9dd65e, 0xd3f7, 0x4529,{ 0xac, 0xee, 0x78, 0x58, 0x30, 0xac, 0xde, 0x35}};}
static constexpr GUID iid_vs(){return {0xefc5557e, 0x6265, 0x4613,{ 0x8a, 0x94, 0x43, 0x85, 0x78, 0x89, 0xeb, 0x36}};}
static constexpr GUID iid_ps(){return {0x6d3bdbdc, 0x5b02, 0x4415,{ 0xb8, 0x52, 0xce, 0x5e, 0x8b, 0xcc, 0xb2, 0x89}};}
template<class T> HRESULT queryProxy(const GUID& iid,REFIID requested,void** out,T* self,const GUID* base=nullptr) {
  if(!out)return E_POINTER;*out=nullptr;
  if(!IsEqualGUID(iid,requested)&&!IsEqualGUID(iid_unknown,requested)&&!(base&&IsEqualGUID(*base,requested)))return E_NOINTERFACE;
  *out=self;self->AddRef();return S_OK;
}
static constexpr GUID iid_texture(){return {0x85c31227,0x3de5,0x4f00,{0x9b,0x3a,0xf1,0x1a,0xc3,0x8c,0x18,0xb5}};}
static constexpr GUID iid_base_texture(){return {0x580ca87e,0x1d3c,0x4d54,{0x99,0x1d,0xb7,0xd3,0xe3,0xc2,0x98,0xce}};}
class Device final : public IDirect3DDevice9 {
  std::atomic<ULONG> refs{1}; Bridge& b; IDirect3D9* parent; D3DDEVICE_CREATION_PARAMETERS creation;
  std::mutex objectMutex; std::unordered_map<void*,std::pair<uint32_t,uint32_t>> objects;
  template<class T> HRESULT qi(const GUID& iid,REFIID q,void** out,T* s){return queryProxy(iid,q,out,s);}
  template<class T,unsigned Kind> HRESULT makeBuffer(UINT length,DWORD usage,DWORD format,D3DPOOL pool,T** out);
  template<class T,unsigned Kind> HRESULT makeShader(const DWORD* code,T** out);
  HRESULT makeTexture(UINT w,UINT h,UINT levels,DWORD usage,D3DFORMAT format,D3DPOOL pool,IDirect3DTexture9** out);
  HRESULT bindTexture(DWORD stage,IDirect3DBaseTexture9* tex){uint32_t id=0;if(!lookup(tex,5,id))return D3DERR_INVALIDCALL;return b.status(TexBind,{stage,id});}
  HRESULT updateTexture(IDirect3DBaseTexture9* src,IDirect3DBaseTexture9* dst){uint32_t a=0,c=0;if(!src||!dst||!lookup(src,5,a)||!lookup(dst,5,c))return D3DERR_INVALIDCALL;return b.status(TexUpdate,{a,c});}
  HRESULT bindBuffer(uint32_t kind,void* p,uint32_t stream,uint32_t offset,uint32_t stride){uint32_t id=0;if(!lookup(p,kind,id))return D3DERR_INVALIDCALL;return b.status(ResBind,{kind,id,stream,offset,stride});}
  HRESULT bindShader(uint32_t kind,void* p){uint32_t id=0;if(!lookup(p,kind,id))return D3DERR_INVALIDCALL;return b.status(ShaderBind,{kind,id});}
public:
  Device(Bridge& bridge,IDirect3D9* p,D3DDEVICE_CREATION_PARAMETERS c):b(bridge),parent(p),creation(c){parent->AddRef();}
  ~Device(){b.status(DevRelease,{});parent->Release();}
  Bridge& bridge(){return b;}
  void addObject(void* p,uint32_t kind,uint32_t id){std::lock_guard<std::mutex> lock(objectMutex);objects.emplace(p,std::make_pair(kind,id));}
  void removeObject(void* p,uint32_t kind,uint32_t id){ {std::lock_guard<std::mutex> lock(objectMutex);objects.erase(p);} b.status(ResRelease,{kind,id}); }
  bool lookup(void* p,uint32_t kind,uint32_t& id){if(!p){id=0;return true;}std::lock_guard<std::mutex> lock(objectMutex);auto i=objects.find(p);if(i==objects.end()||i->second.first!=kind)return false;id=i->second.second;return true;}
#include "device_methods.inc"
};
// Buffer proxies retain the device. Only explicit write/discard locks are supported.
// The staging pointer is local x86 memory, never passed into the ARM process.
template<class T,unsigned Kind> class Buffer final : public T {
  std::atomic<ULONG> refs{1};Device* d;uint32_t id,length,usage,format;D3DPOOL pool;
  std::vector<uint8_t> staging;bool locked=false;uint32_t offset=0,flags=0;
public:
  Buffer(Device* dev,uint32_t i,uint32_t n,uint32_t u,uint32_t f,D3DPOOL p):d(dev),id(i),length(n),usage(u),format(f),pool(p){d->addObject(static_cast<T*>(this),Kind,id);d->AddRef();}
  ~Buffer(){d->removeObject(static_cast<T*>(this),Kind,id);d->Release();}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override {auto base=iid_resource();return queryProxy(Kind==1?iid_vb():iid_ib(),q,out,static_cast<T*>(this),&base);}
  ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}
  ULONG STDMETHODCALLTYPE Release() override{auto n=--refs;if(!n)delete this;return n;}
  HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** out) override{if(!out)return D3DERR_INVALIDCALL;*out=d;d->AddRef();return S_OK;}
  HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID,const void*,DWORD,DWORD) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID,void*,DWORD*) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override{return E_NOTIMPL;}
  DWORD STDMETHODCALLTYPE SetPriority(DWORD) override{OutputDebugStringA("Opt7 unsupported: SetPriority\n");return 0;}
  DWORD STDMETHODCALLTYPE GetPriority() override{return 0;}
  void STDMETHODCALLTYPE PreLoad() override{OutputDebugStringA("Opt7 unsupported: PreLoad\n");}
  D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override{return Kind==1?D3DRTYPE_VERTEXBUFFER:D3DRTYPE_INDEXBUFFER;}
  HRESULT STDMETHODCALLTYPE Lock(UINT off,UINT size,void** out,DWORD fl) override{
    if(!out)return D3DERR_INVALIDCALL;*out=nullptr;if(locked||off>length||(fl&(D3DLOCK_READONLY|D3DLOCK_DONOTWAIT)))return D3DERR_INVALIDCALL;
    if(!size)size=length-off;if(!size||size>length-off||!payloadSize(size))return D3DERR_INVALIDCALL;
    try{staging.resize(size);}catch(...){return E_OUTOFMEMORY;}
    offset=off;flags=fl;locked=true;*out=staging.data();return S_OK;
  }
  HRESULT STDMETHODCALLTYPE Unlock() override{if(!locked)return D3DERR_INVALIDCALL;auto hr=d->bridge().data(ResUpload,{Kind,id,offset,flags},staging.data(),staging.size());locked=false;staging.clear();return hr;}
  using Desc=std::conditional_t<Kind==1,D3DVERTEXBUFFER_DESC,D3DINDEXBUFFER_DESC>;
  HRESULT STDMETHODCALLTYPE GetDesc(Desc* out) override{if(!out)return D3DERR_INVALIDCALL;*out={};out->Format=Kind==1?D3DFMT_VERTEXDATA:D3DFORMAT(format);out->Type=GetType();out->Usage=usage;out->Pool=pool;out->Size=length;if constexpr(Kind==1)out->FVF=format;return S_OK;}
};
template<class T,unsigned Kind> HRESULT Device::makeBuffer(UINT length,DWORD usage,DWORD format,D3DPOOL pool,T** out){
  if(!length)return D3DERR_INVALIDCALL;uint32_t id=0;auto hr=b.value(ResCreate,{Kind,length,usage,format,uint32_t(pool)},&id);if(FAILED(hr))return hr;
  try{*out=new Buffer<T,Kind>(this,id,length,usage,format,pool);}catch(...){b.status(ResRelease,{Kind,id});return E_OUTOFMEMORY;}return hr;
}
// Only shader model 2/3 bytecode: each instruction includes its length.
// SM1 does not encode instruction lengths and is deliberately rejected.
template<class T,unsigned Kind> class Shader final : public T {
  std::atomic<ULONG> refs{1};Device* d;uint32_t id;std::vector<DWORD> code;
public:
  Shader(Device* dev,uint32_t i,const DWORD* p,size_t n):d(dev),id(i),code(p,p+n){d->addObject(static_cast<T*>(this),Kind,id);d->AddRef();}
  ~Shader(){d->removeObject(static_cast<T*>(this),Kind,id);d->Release();}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{return queryProxy(Kind==3?iid_vs():iid_ps(),q,out,static_cast<T*>(this));}
  ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}
  ULONG STDMETHODCALLTYPE Release() override{auto n=--refs;if(!n)delete this;return n;}
  HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** out) override{if(!out)return D3DERR_INVALIDCALL;*out=d;d->AddRef();return S_OK;}
  HRESULT STDMETHODCALLTYPE GetFunction(void* out,UINT* bytes) override{if(!bytes)return D3DERR_INVALIDCALL;auto size=UINT(code.size()*4);if(!out){*bytes=size;return S_OK;}if(*bytes<size){*bytes=size;return D3DERR_MOREDATA;}std::memcpy(out,code.data(),size);*bytes=size;return S_OK;}
};
template<class T,unsigned Kind> HRESULT Device::makeShader(const DWORD* code,T** out){
  if(!out)return D3DERR_INVALIDCALL;*out=nullptr;auto n=shaderTokenCount(code,65536,Kind);if(!n)return D3DERR_INVALIDCALL;
  Response r;auto hr=b.call(ShaderCreate,{Kind},r,code,n*4);if(FAILED(hr))return hr;uint32_t id=0;if(!get(r,id))return E_FAIL;
  try{*out=new Shader<T,Kind>(this,id,code,n);}catch(...){b.status(ResRelease,{Kind,id});return E_OUTOFMEMORY;}return hr;
}

class Texture final: public IDirect3DTexture9 {
  std::atomic<ULONG> refs{1};Device* d;uint32_t id;bool locked=false;uint32_t level=0,flags=0;TextureLayout layout{};std::vector<uint8_t> staging;
public:
  Texture(Device* dev,uint32_t i):d(dev),id(i){d->addObject(static_cast<IDirect3DBaseTexture9*>(this),5,id);d->AddRef();}
  ~Texture(){d->removeObject(static_cast<IDirect3DBaseTexture9*>(this),5,id);d->Release();}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override {auto base=iid_base_texture();if(IsEqualGUID(q,iid_resource()))base=iid_resource();return queryProxy(iid_texture(),q,out,static_cast<IDirect3DTexture9*>(this),&base);}
  ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}
  ULONG STDMETHODCALLTYPE Release() override{auto n=--refs;if(!n)delete this;return n;}
  HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** out) override{if(!out)return D3DERR_INVALIDCALL;*out=d;d->AddRef();return S_OK;}
  HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID,const void*,DWORD,DWORD) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID,void*,DWORD*) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override{return E_NOTIMPL;}
  DWORD STDMETHODCALLTYPE SetPriority(DWORD v) override{DWORD old=0;d->bridge().value(TexInfo,{id,2,v},&old);return old;}
  DWORD STDMETHODCALLTYPE GetPriority() override{DWORD v=0;d->bridge().value(TexInfo,{id,3},&v);return v;}
  void STDMETHODCALLTYPE PreLoad() override{d->bridge().status(TexInfo,{id,4});}
  D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override{return D3DRTYPE_TEXTURE;}
  DWORD STDMETHODCALLTYPE SetLOD(DWORD v) override{DWORD old=0;d->bridge().value(TexInfo,{id,5,v},&old);return old;}
  DWORD STDMETHODCALLTYPE GetLOD() override{DWORD v=0;d->bridge().value(TexInfo,{id,6},&v);return v;}
  DWORD STDMETHODCALLTYPE GetLevelCount() override{DWORD v=0;d->bridge().value(TexInfo,{id,0},&v);return v;}
  HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE t) override{return d->bridge().status(TexInfo,{id,7,uint32_t(t)});}
  D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override{uint32_t v=0;d->bridge().value(TexInfo,{id,8},&v);return D3DTEXTUREFILTERTYPE(v);}
  void STDMETHODCALLTYPE GenerateMipSubLevels() override{d->bridge().status(TexInfo,{id,9});}
  HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT l,D3DSURFACE_DESC* out) override{return d->bridge().value(TexInfo,{id,1,l},out);}
  HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT,IDirect3DSurface9** out) override{if(out)*out=nullptr;return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE LockRect(UINT l,D3DLOCKED_RECT* out,const RECT* rect,DWORD fl) override{
    if(!out)return D3DERR_INVALIDCALL;*out={};if(locked||rect||(fl&(D3DLOCK_READONLY|D3DLOCK_DONOTWAIT)))return E_NOTIMPL;
    D3DSURFACE_DESC desc{};auto hr=GetLevelDesc(l,&desc);if(FAILED(hr))return hr;layout=textureLayout(uint32_t(desc.Format),desc.Width,desc.Height);if(!layout.pitch)return E_NOTIMPL;
    try{staging.resize(size_t(layout.pitch)*layout.rows);}catch(...){return E_OUTOFMEMORY;}
    level=l;flags=fl;locked=true;out->Pitch=INT(layout.pitch);out->pBits=staging.data();return S_OK;
  }
  HRESULT STDMETHODCALLTYPE UnlockRect(UINT l) override{if(!locked||l!=level)return D3DERR_INVALIDCALL;auto hr=d->bridge().data(TexUpload,{id,level,flags,layout.pitch,layout.rows},staging.data(),staging.size());locked=false;staging.clear();return hr;}
  HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT* r) override{if(r)return E_NOTIMPL;return d->bridge().status(TexInfo,{id,10});}
};
inline HRESULT Device::makeTexture(UINT w,UINT h,UINT levels,DWORD usage,D3DFORMAT format,D3DPOOL pool,IDirect3DTexture9** out){
  if(!out)return D3DERR_INVALIDCALL;*out=nullptr;uint32_t id=0;auto hr=b.value(TexCreate,{w,h,levels,usage,uint32_t(format),uint32_t(pool)},&id);if(FAILED(hr))return hr;
  try{*out=new Texture(this,id);}catch(...){b.status(ResRelease,{5,id});return E_OUTOFMEMORY;}return hr;
}
