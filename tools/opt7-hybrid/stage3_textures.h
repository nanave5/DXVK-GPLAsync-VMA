#pragma once
static constexpr GUID iid_cube{0xfff32f81,0xd953,0x473a,{0x92,0x23,0x93,0xd6,0x52,0xab,0xa9,0x3f}};
static constexpr GUID iid_volume_texture{0x2518526c,0xe789,0x4111,{0xa7,0xb9,0x47,0xef,0x32,0x8d,0x13,0xe6}};
static constexpr GUID iid_volume{0x24f416e6,0x1f67,0x4aa7,{0xb8,0x8e,0xd3,0x3f,0x6f,0x31,0x28,0xa1}};
template<class T,class Derived,unsigned Kind> class ExtraTexture : public RemoteProxy<T,Derived,Kind> {
  using Base=RemoteProxy<T,Derived,Kind>;
protected:
  using Base::d;using Base::id;using Base::rpc;
public:
  using Base::Base;
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{auto base=IsEqualGUID(q,iid_resource())?iid_resource():iid_base_texture();return queryProxy(Kind==11?iid_cube:iid_volume_texture,q,out,static_cast<T*>(this),&base);}
  HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID,const void*,DWORD,DWORD) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID,void*,DWORD*) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override{return E_NOTIMPL;}
  DWORD STDMETHODCALLTYPE SetPriority(DWORD v) override{DWORD old=0;rpc().value(ExtraTexInfo,{Kind,id,2,v},&old);return old;}
  DWORD STDMETHODCALLTYPE GetPriority() override{DWORD v=0;rpc().value(ExtraTexInfo,{Kind,id,3},&v);return v;}
  void STDMETHODCALLTYPE PreLoad() override{rpc().status(ExtraTexInfo,{Kind,id,4});}
  D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override{return Kind==11?D3DRTYPE_CUBETEXTURE:D3DRTYPE_VOLUMETEXTURE;}
  DWORD STDMETHODCALLTYPE SetLOD(DWORD v) override{DWORD old=0;rpc().value(ExtraTexInfo,{Kind,id,5,v},&old);return old;}
  DWORD STDMETHODCALLTYPE GetLOD() override{DWORD v=0;rpc().value(ExtraTexInfo,{Kind,id,6},&v);return v;}
  DWORD STDMETHODCALLTYPE GetLevelCount() override{DWORD v=0;rpc().value(ExtraTexInfo,{Kind,id,0},&v);return v;}
  HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE t) override{return rpc().status(ExtraTexInfo,{Kind,id,7,uint32_t(t)});}
  D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override{uint32_t v=0;rpc().value(ExtraTexInfo,{Kind,id,8},&v);return D3DTEXTUREFILTERTYPE(v);}
  void STDMETHODCALLTYPE GenerateMipSubLevels() override{rpc().status(ExtraTexInfo,{Kind,id,9});}
};
class CubeTexture final : public ExtraTexture<IDirect3DCubeTexture9,CubeTexture,11> {
  IDirect3DSurface9* active=nullptr;UINT level=0;D3DCUBEMAP_FACES face{};
public:
  using ExtraTexture::ExtraTexture;
  ~CubeTexture(){if(active)active->Release();}
  HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT l,D3DSURFACE_DESC* out) override{return rpc().value(ExtraTexInfo,{11,id,1,l},out);}
  HRESULT STDMETHODCALLTYPE GetCubeMapSurface(D3DCUBEMAP_FACES f,UINT l,IDirect3DSurface9** out) override{return d->cubeSurface(id,uint32_t(f),l,out);}
  HRESULT STDMETHODCALLTYPE LockRect(D3DCUBEMAP_FACES f,UINT l,D3DLOCKED_RECT* out,const RECT* rect,DWORD flags) override{
    if(active)return D3DERR_INVALIDCALL;auto hr=GetCubeMapSurface(f,l,&active);if(FAILED(hr))return hr;if(!active)return E_FAIL;
    hr=active->LockRect(out,rect,flags);if(FAILED(hr)){active->Release();active=nullptr;return hr;}level=l;face=f;return hr;
  }
  HRESULT STDMETHODCALLTYPE UnlockRect(D3DCUBEMAP_FACES f,UINT l) override{if(!active||level!=l||face!=f)return D3DERR_INVALIDCALL;auto hr=active->UnlockRect();active->Release();active=nullptr;return hr;}
  HRESULT STDMETHODCALLTYPE AddDirtyRect(D3DCUBEMAP_FACES f,const RECT* rect) override{if(rect)return E_NOTIMPL;return rpc().status(ExtraTexInfo,{11,id,10,uint32_t(f)});}
};
class Volume final : public RemoteProxy<IDirect3DVolume9,Volume,13> {
  bool locked=false;DWORD flags=0;std::vector<uint8_t> staging;
public:
  using RemoteProxy::RemoteProxy;
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID q,void** out) override{return queryProxy(iid_volume,q,out,static_cast<IDirect3DVolume9*>(this));}
  HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID,const void*,DWORD,DWORD) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID,void*,DWORD*) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override{return E_NOTIMPL;}
  HRESULT STDMETHODCALLTYPE GetContainer(REFIID iid,void** out) override{return d->getContainer(13,id,iid,out);}
  HRESULT STDMETHODCALLTYPE GetDesc(D3DVOLUME_DESC* out) override{return rpc().value(VolumeInfo,{id},out);}
  HRESULT STDMETHODCALLTYPE LockBox(D3DLOCKED_BOX* out,const D3DBOX* box,DWORD f) override{
    if(!out)return D3DERR_INVALIDCALL;*out={};if(locked)return D3DERR_INVALIDCALL;if(box)return E_NOTIMPL;
    D3DVOLUME_DESC desc{};auto hr=GetDesc(&desc);if(FAILED(hr))return hr;auto l=textureLayout(uint32_t(desc.Format),desc.Width,desc.Height);
    auto slice=uint64_t(l.pitch)*l.rows;if(!slice||!desc.Depth||desc.Depth>MaxPayload/slice)return E_NOTIMPL;
    auto size=uint32_t(slice*desc.Depth);try{staging.resize(size);}catch(...){return E_OUTOFMEMORY;}
    Response r;hr=rpc().call(VolumeLock,{id,f,size},r,nullptr,0,staging.data(),size);if(hr!=S_OK)return hr;
    locked=true;flags=f;out->pBits=staging.data();out->RowPitch=INT(l.pitch);out->SlicePitch=INT(slice);return S_OK;
  }
  HRESULT STDMETHODCALLTYPE UnlockBox() override{if(!locked)return D3DERR_INVALIDCALL;auto hr=(flags&D3DLOCK_READONLY)?rpc().status(VolumeUnlock,{id}):rpc().data(VolumeUnlock,{id},staging.data(),staging.size());locked=false;staging.clear();return hr;}
};
class VolumeTexture final : public ExtraTexture<IDirect3DVolumeTexture9,VolumeTexture,12> {
  IDirect3DVolume9* active=nullptr;UINT level=0;
public:
  using ExtraTexture::ExtraTexture;
  ~VolumeTexture(){if(active)active->Release();}
  HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT l,D3DVOLUME_DESC* out) override{return rpc().value(ExtraTexInfo,{12,id,1,l},out);}
  HRESULT STDMETHODCALLTYPE GetVolumeLevel(UINT l,IDirect3DVolume9** out) override{return d->volumeLevel(id,l,out);}
  HRESULT STDMETHODCALLTYPE LockBox(UINT l,D3DLOCKED_BOX* out,const D3DBOX* box,DWORD flags) override{if(active)return D3DERR_INVALIDCALL;auto hr=GetVolumeLevel(l,&active);if(FAILED(hr))return hr;if(!active)return E_FAIL;hr=active->LockBox(out,box,flags);if(FAILED(hr)){active->Release();active=nullptr;return hr;}level=l;return hr;}
  HRESULT STDMETHODCALLTYPE UnlockBox(UINT l) override{if(!active||level!=l)return D3DERR_INVALIDCALL;auto hr=active->UnlockBox();active->Release();active=nullptr;return hr;}
  HRESULT STDMETHODCALLTYPE AddDirtyBox(const D3DBOX* box) override{if(box)return E_NOTIMPL;return rpc().status(ExtraTexInfo,{12,id,10});}
};
