#include <windows.h>
#include <d3d9.h>
#include <string>
#include "wire.h"
#include "pe.h"
#include "params.h"
#include "devops.h"
#include <vector>
#include <unordered_map>
#include <memory>
static_assert(sizeof(D3DDISPLAYMODE)==16 && sizeof(D3DCAPS9)==304);
#if !defined(__arm64ec__) && !defined(_M_ARM64EC)
#error The native worker must be compiled as ARM64EC
#endif
using namespace hybrid;
static bool readAll(HANDLE h, void* p, DWORD n) {
  auto* b=static_cast<unsigned char*>(p); while(n) { DWORD got=0; if(!ReadFile(h,b,n,&got,nullptr)||!got) return false; b+=got; n-=got; } return true;
}
static bool writeAll(HANDLE h,const void* p,DWORD n) {
  auto* b=static_cast<const unsigned char*>(p); while(n) { DWORD got=0; if(!WriteFile(h,b,n,&got,nullptr)||!got) return false; b+=got; n-=got; } return true;
}
static std::wstring sibling() {
  wchar_t path[32768]; DWORD n=GetModuleFileNameW(nullptr,path,32768);
  if(!n||n>=32768) return {}; std::wstring s(path,n); auto pos=s.find_last_of(L"\\/");
  return pos==std::wstring::npos ? std::wstring{} : s.substr(0,pos+1)+L"dxvk-opt7-arm64ec.dll";
}
static bool verifyDll(const std::wstring& path) {
  HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
  if(file==INVALID_HANDLE_VALUE)return false;
  LARGE_INTEGER length{}; bool ok=false;
  if(GetFileSizeEx(file,&length)&&length.QuadPart>0&&length.QuadPart<=512ll*1024*1024) {
    HANDLE map=CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr);
    if(map) { auto* p=static_cast<const uint8_t*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));
      if(p) {ok=arm64ecDll(p,size_t(length.QuadPart));UnmapViewOfFile(p);} CloseHandle(map); }
  } CloseHandle(file);return ok;
}
// The ARM process owns the render window, so DXVK can subclass its WndProc.
// The child is embedded in the x86 application's window. This requires Wine
// support for cross-process child windows and Vulkan WSI.
struct NativeDevice {
  IDirect3DDevice9* d=nullptr; HWND child=nullptr,parent=nullptr; LONG width=0,height=0;
  struct Object { uint32_t kind; IUnknown* ptr; uint32_t length; };
  std::unordered_map<uint32_t,Object> objects; uint32_t next=1;
  ~NativeDevice(){release();}
  void release(){for(auto& kv:objects)kv.second.ptr->Release();objects.clear();if(d){d->Release();d=nullptr;}if(child){DestroyWindow(child);child=nullptr;}parent=nullptr;width=height=0;}
  template<class T> T* obj(uint32_t kind,uint32_t id) {auto it=objects.find(id);return it==objects.end()||it->second.kind!=kind?nullptr:static_cast<T*>(it->second.ptr);}
  HRESULT add(uint32_t kind,IUnknown* p,uint32_t length,Response& r){if(!p)return E_FAIL;if(!next){p->Release();return E_OUTOFMEMORY;}auto id=next++;try{objects.emplace(id,Object{kind,p,length});}catch(...){p->Release();return E_OUTOFMEMORY;}put(r,id);return S_OK;}
  bool resize(){RECT rect{};if(!IsWindow(parent)||!GetClientRect(parent,&rect)||rect.right<=0||rect.bottom<=0)return false;if(width==rect.right&&height==rect.bottom)return true;if(!SetWindowPos(child,HWND_TOP,0,0,rect.right,rect.bottom,SWP_NOACTIVATE|SWP_SHOWWINDOW))return false;width=rect.right;height=rect.bottom;return true;}
  HRESULT dispatch(IDirect3D9* api,const Request& q,const std::vector<uint8_t>& payload,Response& r) {
    auto* a=q.args;
    if(q.op==DevCreate){
      if(d||payload.size()!=sizeof(PresentParams))return D3DERR_INVALIDCALL;PresentParams pp{};std::memcpy(&pp,payload.data(),sizeof(pp));
      if(!pp.windowed||!pp.window||(a[3]&D3DCREATE_ADAPTERGROUP_DEVICE))return D3DERR_INVALIDCALL;
      parent=reinterpret_cast<HWND>(uintptr_t(pp.window));if(!IsWindow(parent))return D3DERR_INVALIDCALL;
      child=CreateWindowExW(0,L"STATIC",L"DXVK Opt7 ARM64EC",WS_CHILD|WS_VISIBLE,0,0,1,1,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
      if(!child||!resize()){release();return D3DERR_NOTAVAILABLE;}
      auto v=unpackParams(pp);v.hDeviceWindow=child;
      HRESULT hr=api->CreateDevice(a[0],D3DDEVTYPE(a[1]),child,a[3]|D3DCREATE_NOWINDOWCHANGES,&v,&d);
      if(FAILED(hr)){release();return hr;}auto result=packParams(v);result.window=pp.window;put(r,result);return hr;
    }
    if(q.op==DevRelease){if(!d)return D3DERR_INVALIDCALL;release();return S_OK;}
    if(!d)return D3DERR_INVALIDCALL;
    switch(q.op){
    case DevReset:{if(payload.size()!=sizeof(PresentParams))return D3DERR_INVALIDCALL;PresentParams pp{};std::memcpy(&pp,payload.data(),sizeof(pp));if(!pp.windowed||(pp.window&&pp.window!=uint32_t(uintptr_t(parent))))return D3DERR_INVALIDCALL;if(!resize())return D3DERR_DEVICELOST;auto v=unpackParams(pp);v.hDeviceWindow=child;auto hr=d->Reset(&v);if(SUCCEEDED(hr)){auto result=packParams(v);result.window=uint32_t(uintptr_t(parent));put(r,result);}return hr;}
    case DevPresent: if(!resize())return D3DERR_DEVICELOST;return d->Present(nullptr,nullptr,nullptr,nullptr);
    case DevClear:{if(payload.size()!=uint64_t(a[0])*sizeof(D3DRECT))return D3DERR_INVALIDCALL;float z;std::memcpy(&z,&a[3],4);return d->Clear(a[0],a[0]?reinterpret_cast<const D3DRECT*>(payload.data()):nullptr,a[1],a[2],z,a[4]);}
    case DevDrawUP:{auto n=vertexCount(a[0],a[1]);if(!n||!a[2]||n>MaxPayload/a[2]||payload.size()!=n*a[2])return D3DERR_INVALIDCALL;return d->DrawPrimitiveUP(D3DPRIMITIVETYPE(a[0]),a[1],payload.data(),a[2]);}
    case ResCreate:{
      HRESULT hr;IUnknown* ptr=nullptr;
      if(a[0]==1){IDirect3DVertexBuffer9* v=nullptr;hr=d->CreateVertexBuffer(a[1],a[2],a[3],D3DPOOL(a[4]),&v,nullptr);ptr=v;}
      else if(a[0]==2){IDirect3DIndexBuffer9* v=nullptr;hr=d->CreateIndexBuffer(a[1],a[2],D3DFORMAT(a[3]),D3DPOOL(a[4]),&v,nullptr);ptr=v;}
      else return D3DERR_INVALIDCALL;
      if(FAILED(hr))return hr;return add(a[0],ptr,a[1],r);
    }
    case ResRelease:{auto it=objects.find(a[1]);if(it==objects.end()||it->second.kind!=a[0])return D3DERR_INVALIDCALL;it->second.ptr->Release();objects.erase(it);return S_OK;}
    case ResUpload:{
      auto it=objects.find(a[1]);if(it==objects.end()||it->second.kind!=a[0]||a[2]>it->second.length||payload.empty()||payload.size()>it->second.length-a[2]||(a[3]&(D3DLOCK_READONLY|D3DLOCK_DONOTWAIT)))return D3DERR_INVALIDCALL;
      auto upload=[&](auto* buffer){void* dst=nullptr;auto hr=buffer->Lock(a[2],UINT(payload.size()),&dst,a[3]);if(FAILED(hr))return hr;if(!dst){buffer->Unlock();return E_FAIL;}std::memcpy(dst,payload.data(),payload.size());return buffer->Unlock();};
      if(a[0]==1)return upload(static_cast<IDirect3DVertexBuffer9*>(it->second.ptr));if(a[0]==2)return upload(static_cast<IDirect3DIndexBuffer9*>(it->second.ptr));return D3DERR_INVALIDCALL;
    }
    case ResBind:{if(a[0]==1){auto* v=obj<IDirect3DVertexBuffer9>(1,a[1]);if(a[1]&&!v)return D3DERR_INVALIDCALL;return d->SetStreamSource(a[2],v,a[3],a[4]);}if(a[0]==2){auto* v=obj<IDirect3DIndexBuffer9>(2,a[1]);if(a[1]&&!v)return D3DERR_INVALIDCALL;return d->SetIndices(v);}return D3DERR_INVALIDCALL;}
    case TexCreate:{IDirect3DTexture9* t=nullptr;auto hr=d->CreateTexture(a[0],a[1],a[2],a[3],D3DFORMAT(a[4]),D3DPOOL(a[5]),&t,nullptr);if(FAILED(hr))return hr;return add(5,t,0,r);}
    case TexInfo:{auto* t=obj<IDirect3DTexture9>(5,a[0]);if(!t)return D3DERR_INVALIDCALL;
      switch(a[1]){case 0:put(r,uint32_t(t->GetLevelCount()));return S_OK;case 1:{D3DSURFACE_DESC v{};auto hr=t->GetLevelDesc(a[2],&v);if(SUCCEEDED(hr))put(r,v);return hr;}
      case 2:put(r,uint32_t(t->SetPriority(a[2])));return S_OK;case 3:put(r,uint32_t(t->GetPriority()));return S_OK;case 4:t->PreLoad();return S_OK;case 5:put(r,uint32_t(t->SetLOD(a[2])));return S_OK;case 6:put(r,uint32_t(t->GetLOD()));return S_OK;
      case 7:return t->SetAutoGenFilterType(D3DTEXTUREFILTERTYPE(a[2]));case 8:put(r,uint32_t(t->GetAutoGenFilterType()));return S_OK;case 9:t->GenerateMipSubLevels();return S_OK;case 10:return t->AddDirtyRect(nullptr);default:return E_NOTIMPL;}
    }
    case TexUpload:{auto* t=obj<IDirect3DTexture9>(5,a[0]);if(!t||(a[2]&(D3DLOCK_READONLY|D3DLOCK_DONOTWAIT)))return D3DERR_INVALIDCALL;
      D3DSURFACE_DESC desc{};auto hr=t->GetLevelDesc(a[1],&desc);if(FAILED(hr))return hr;auto l=textureLayout(uint32_t(desc.Format),desc.Width,desc.Height);
      if(!l.pitch||a[3]!=l.pitch||a[4]!=l.rows||payload.size()!=uint64_t(l.pitch)*l.rows)return D3DERR_INVALIDCALL;
      D3DLOCKED_RECT dst{};hr=t->LockRect(a[1],&dst,nullptr,a[2]);if(FAILED(hr))return hr;if(!dst.pBits||dst.Pitch<0||uint32_t(dst.Pitch)<l.pitch){t->UnlockRect(a[1]);return E_FAIL;}
      for(uint32_t y=0;y<l.rows;y++)std::memcpy(static_cast<uint8_t*>(dst.pBits)+size_t(y)*dst.Pitch,payload.data()+size_t(y)*l.pitch,l.pitch);return t->UnlockRect(a[1]);
    }
    case TexBind:{auto* t=obj<IDirect3DTexture9>(5,a[1]);if(a[1]&&!t)return D3DERR_INVALIDCALL;return d->SetTexture(a[0],t);}
    case TexUpdate:{auto* src=obj<IDirect3DTexture9>(5,a[0]);auto* dst=obj<IDirect3DTexture9>(5,a[1]);return src&&dst?d->UpdateTexture(src,dst):D3DERR_INVALIDCALL;}
    case ShaderCreate:{
      if((a[0]!=3&&a[0]!=4)||payload.size()<8||payload.size()>65536*4||payload.size()%4)return D3DERR_INVALIDCALL;
      std::vector<DWORD> code(payload.size()/4);std::memcpy(code.data(),payload.data(),payload.size());
      if(shaderTokenCount(code.data(),code.size(),a[0])!=code.size())return D3DERR_INVALIDCALL;
      HRESULT hr;IUnknown* ptr=nullptr;
      if(a[0]==3){IDirect3DVertexShader9* v=nullptr;hr=d->CreateVertexShader(code.data(),&v);ptr=v;}else{IDirect3DPixelShader9* v=nullptr;hr=d->CreatePixelShader(code.data(),&v);ptr=v;}
      if(FAILED(hr))return hr;return add(a[0],ptr,0,r);
    }
    case ShaderBind:{if(a[0]==3){auto* v=obj<IDirect3DVertexShader9>(3,a[1]);if(a[1]&&!v)return D3DERR_INVALIDCALL;return d->SetVertexShader(v);}if(a[0]==4){auto* v=obj<IDirect3DPixelShader9>(4,a[1]);if(a[1]&&!v)return D3DERR_INVALIDCALL;return d->SetPixelShader(v);}return D3DERR_INVALIDCALL;}
    case DevCall:case DevGet:case DevData:
      if(q.op!=DevData&&!payload.empty())return D3DERR_INVALIDCALL;
      if(q.op==DevGet&&a[0]==0xffffffffu){put(r,uint32_t(d->GetAvailableTextureMem()));return S_OK;}
      if(!validDeviceMethod(q.op,a[0]))return D3DERR_INVALIDCALL;
      switch(a[0]){
#include "devdispatch.inc"
      default:return E_NOTIMPL;
      }
    default:return E_NOTIMPL;
    }
  }
};
static bool waitRequest(HANDLE in){for(;;){MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)return false;TranslateMessage(&msg);DispatchMessageW(&msg);}DWORD avail=0;if(!PeekNamedPipe(in,nullptr,0,nullptr,&avail,nullptr))return false;if(avail)return true;MsgWaitForMultipleObjects(0,nullptr,FALSE,5,QS_ALLINPUT);}}
int main() {
  auto path=sibling(); if(path.empty()||!verifyDll(path)) return 2;
  HMODULE dll=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!dll) return 3;
  using Create=IDirect3D9*(WINAPI*)(UINT);
  auto create=reinterpret_cast<Create>(GetProcAddress(dll,"Direct3DCreate9")); if(!create) return 4;
  IDirect3D9* d3d=create(D3D_SDK_VERSION); if(!d3d) return 5;
  HANDLE in=GetStdHandle(STD_INPUT_HANDLE), out=GetStdHandle(STD_OUTPUT_HANDLE);
  bool hello=false; uint32_t previous=0; int rc=0; NativeDevice device;
  for(;;) {
    Request q; if(!waitRequest(in)||!readAll(in,&q,sizeof(q))) break;
    if(!valid(q)||q.serial!=previous+1||(!hello&&q.op!=Hello)||(hello&&q.op==Hello)) {rc=6; break;} previous=q.serial;
    if(q.bytes&&q.op<=Stop){rc=6;break;}
    std::vector<uint8_t> payload;try{payload.resize(q.bytes);}catch(...){rc=6;break;}
    if(q.bytes&&!readAll(in,payload.data(),q.bytes)){rc=6;break;}
    Response r; r.serial=q.serial; HRESULT hr=S_OK; auto* a=q.args;
    switch(q.op) {
      case Hello: hello=true; put(r,uint32_t(0xa641)); break;
      case Count: put(r,uint32_t(d3d->GetAdapterCount())); break;
      case Identifier: { D3DADAPTER_IDENTIFIER9 v{}; hr=d3d->GetAdapterIdentifier(a[0],a[1],&v); if(SUCCEEDED(hr)) { AdapterId w{}; std::memcpy(w.driver,v.Driver,sizeof(w.driver)); std::memcpy(w.description,v.Description,sizeof(w.description)); std::memcpy(w.deviceName,v.DeviceName,sizeof(w.deviceName)); w.versionLow=v.DriverVersion.LowPart; w.versionHigh=uint32_t(v.DriverVersion.HighPart); w.vendor=v.VendorId; w.device=v.DeviceId; w.subSys=v.SubSysId; w.revision=v.Revision; std::memcpy(w.guid,&v.DeviceIdentifier,16); w.whql=v.WHQLLevel; put(r,w); } break; }
      case ModeCount: put(r,uint32_t(d3d->GetAdapterModeCount(a[0],D3DFORMAT(a[1])))); break;
      case EnumMode: { D3DDISPLAYMODE v{}; hr=d3d->EnumAdapterModes(a[0],D3DFORMAT(a[1]),a[2],&v); if(SUCCEEDED(hr)) put(r,v); break; }
      case DisplayMode: { D3DDISPLAYMODE v{}; hr=d3d->GetAdapterDisplayMode(a[0],&v); if(SUCCEEDED(hr)) put(r,v); break; }
      case DeviceType: hr=d3d->CheckDeviceType(a[0],D3DDEVTYPE(a[1]),D3DFORMAT(a[2]),D3DFORMAT(a[3]),BOOL(a[4])); break;
      case DeviceFormat: hr=d3d->CheckDeviceFormat(a[0],D3DDEVTYPE(a[1]),D3DFORMAT(a[2]),a[3],D3DRESOURCETYPE(a[4]),D3DFORMAT(a[5])); break;
      case MultiSample: { DWORD v=0; hr=d3d->CheckDeviceMultiSampleType(a[0],D3DDEVTYPE(a[1]),D3DFORMAT(a[2]),BOOL(a[3]),D3DMULTISAMPLE_TYPE(a[4]),a[5]?&v:nullptr); if(SUCCEEDED(hr)&&a[5]) put(r,uint32_t(v)); break; }
      case DepthMatch: hr=d3d->CheckDepthStencilMatch(a[0],D3DDEVTYPE(a[1]),D3DFORMAT(a[2]),D3DFORMAT(a[3]),D3DFORMAT(a[4])); break;
      case FormatConversion: hr=d3d->CheckDeviceFormatConversion(a[0],D3DDEVTYPE(a[1]),D3DFORMAT(a[2]),D3DFORMAT(a[3])); break;
      case Caps: { D3DCAPS9 v{}; hr=d3d->GetDeviceCaps(a[0],D3DDEVTYPE(a[1]),&v); if(SUCCEEDED(hr)) put(r,v); break; }
      case Stop: break;
      default: try{hr=device.dispatch(d3d,q,payload,r);}catch(const std::bad_alloc&){hr=E_OUTOFMEMORY;} break;
    }
    r.status=uint32_t(hr); if(!writeAll(out,&r,sizeof(r))) {rc=7; break;}
    if(q.op==Stop) break;
  }
  device.release();d3d->Release(); FreeLibrary(dll); return rc;
}
