#include <windows.h>
#include <d3d9.h>
#include <string>
#include "wire.h"
#include "pe.h"
#include "params.h"
#include "devops.h"
#include "batch.h"
#include "async_win.h"
#include <vector>
#include <unordered_map>
#include <memory>
#include <cstdlib>
#include <cerrno>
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
  IDirect3DDevice9* d=nullptr; IDirect3DDevice9Ex* ex=nullptr; HWND child=nullptr,parent=nullptr; LONG width=0,height=0;
  struct Object { uint32_t kind; IUnknown* ptr; uint32_t length; D3DLOCKED_RECT lock{}; TextureLayout layout{}; bool locked=false; uint32_t lockFlags=0; D3DLOCKED_BOX box{}; uint32_t depth=0; void* bufferLock=nullptr; uint32_t lockedBytes=0; uint32_t leases=1; };
  std::unordered_map<uint32_t,Object> objects; uint32_t next=1;
  ~NativeDevice(){release();}
  HRESULT unlockBuffer(Object& o){if(o.kind==1)return static_cast<IDirect3DVertexBuffer9*>(o.ptr)->Unlock();if(o.kind==2)return static_cast<IDirect3DIndexBuffer9*>(o.ptr)->Unlock();return D3DERR_INVALIDCALL;}
  void cleanupLock(Object& o){if(!o.locked)return;if(o.kind==6)static_cast<IDirect3DSurface9*>(o.ptr)->UnlockRect();else if(o.kind==13)static_cast<IDirect3DVolume9*>(o.ptr)->UnlockBox();else if(o.kind==1||o.kind==2)unlockBuffer(o);o.locked=false;}
  void release(){for(auto& kv:objects){auto& o=kv.second;cleanupLock(o);o.ptr->Release();}objects.clear();if(d){d->Release();d=nullptr;ex=nullptr;}if(child){DestroyWindow(child);child=nullptr;}parent=nullptr;width=height=0;}
  template<class T> T* obj(uint32_t kind,uint32_t id) {auto it=objects.find(id);return it==objects.end()||it->second.kind!=kind?nullptr:static_cast<T*>(it->second.ptr);}
  IDirect3DBaseTexture9* texture(uint32_t kind,uint32_t id){switch(kind){case 5:return obj<IDirect3DTexture9>(5,id);case 11:return obj<IDirect3DCubeTexture9>(11,id);case 12:return obj<IDirect3DVolumeTexture9>(12,id);default:return nullptr;}}
  HRESULT add(uint32_t kind,IUnknown* p,uint32_t length,Response& r){if(!p)return E_FAIL;for(auto& kv:objects){auto& o=kv.second;if(o.kind==kind&&o.ptr==p){p->Release();if(o.leases==UINT32_MAX)return E_OUTOFMEMORY;++o.leases;put(r,kv.first);return S_OK;}}if(!next){p->Release();return E_OUTOFMEMORY;}auto id=next++;try{objects.emplace(id,Object{kind,p,length});}catch(...){p->Release();return E_OUTOFMEMORY;}put(r,id);return S_OK;}
  bool resize(){RECT rect{};if(!IsWindow(parent)||!GetClientRect(parent,&rect)||rect.right<=0||rect.bottom<=0)return false;if(width==rect.right&&height==rect.bottom)return true;if(!SetWindowPos(child,HWND_TOP,0,0,rect.right,rect.bottom,SWP_NOACTIVATE|SWP_SHOWWINDOW))return false;width=rect.right;height=rect.bottom;return true;}
  HRESULT dispatch(IDirect3D9* api,const Request& q,const PayloadView& payload,Response& r,uint8_t* shared) {
    auto* a=q.args;
    if(q.op==DevCreate){
      if(d||payload.size()!=sizeof(PresentParams))return D3DERR_INVALIDCALL;PresentParams pp{};std::memcpy(&pp,payload.data(),sizeof(pp));
      if(!pp.windowed||!pp.window||(a[3]&D3DCREATE_ADAPTERGROUP_DEVICE))return D3DERR_INVALIDCALL;
      parent=reinterpret_cast<HWND>(uintptr_t(pp.window));if(!IsWindow(parent))return D3DERR_INVALIDCALL;
      child=CreateWindowExW(0,L"STATIC",L"DXVK Opt7 ARM64EC",WS_CHILD|WS_VISIBLE,0,0,1,1,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
      if(!child||!resize()){release();return D3DERR_NOTAVAILABLE;}
      auto v=unpackParams(pp);v.hDeviceWindow=child;
      HRESULT hr; if(a[4]){auto* apiEx=static_cast<IDirect3D9Ex*>(api);hr=apiEx->CreateDeviceEx(a[0],D3DDEVTYPE(a[1]),child,a[3]|D3DCREATE_NOWINDOWCHANGES,&v,nullptr,&ex);d=ex;}else hr=api->CreateDevice(a[0],D3DDEVTYPE(a[1]),child,a[3]|D3DCREATE_NOWINDOWCHANGES,&v,&d);
      if(FAILED(hr)){release();return hr;}auto result=packParams(v);result.window=pp.window;put(r,result);return hr;
    }
    if(q.op==DevRelease){if(!d)return D3DERR_INVALIDCALL;release();return S_OK;}
    if(!d)return D3DERR_INVALIDCALL;
    switch(q.op){
    case DevReset:{if(payload.size()!=sizeof(PresentParams))return D3DERR_INVALIDCALL;PresentParams pp{};std::memcpy(&pp,payload.data(),sizeof(pp));if(!pp.windowed||(pp.window&&pp.window!=uint32_t(uintptr_t(parent))))return D3DERR_INVALIDCALL;if(!resize())return D3DERR_DEVICELOST;auto v=unpackParams(pp);v.hDeviceWindow=child;auto hr=d->Reset(&v);if(SUCCEEDED(hr)){auto result=packParams(v);result.window=uint32_t(uintptr_t(parent));put(r,result);}return hr;}
    case DevPresent:{RectPair p{};if(payload.size()!=sizeof(p))return D3DERR_INVALIDCALL;std::memcpy(&p,payload.data(),sizeof(p));if(p.mask>3)return D3DERR_INVALIDCALL;if(!resize())return D3DERR_DEVICELOST;RECT src{},dst{};std::memcpy(&src,p.src,sizeof(src));std::memcpy(&dst,p.dst,sizeof(dst));return d->Present(p.mask&1?&src:nullptr,p.mask&2?&dst:nullptr,nullptr,nullptr);}
    case DevClear:{if(payload.size()!=uint64_t(a[0])*sizeof(D3DRECT))return D3DERR_INVALIDCALL;float z;std::memcpy(&z,&a[3],4);return d->Clear(a[0],a[0]?reinterpret_cast<const D3DRECT*>(payload.data()):nullptr,a[1],a[2],z,a[4]);}
    case DevDrawUP:{auto n=vertexCount(a[0],a[1]);if(!n||!a[2]||n>MaxPayload/a[2]||payload.size()!=n*a[2])return D3DERR_INVALIDCALL;return d->DrawPrimitiveUP(D3DPRIMITIVETYPE(a[0]),a[1],payload.data(),a[2]);}
    case ResCreate:{
      HRESULT hr;IUnknown* ptr=nullptr;
      if(a[0]==1){IDirect3DVertexBuffer9* v=nullptr;hr=d->CreateVertexBuffer(a[1],a[2],a[3],D3DPOOL(a[4]),&v,nullptr);ptr=v;}
      else if(a[0]==2){IDirect3DIndexBuffer9* v=nullptr;hr=d->CreateIndexBuffer(a[1],a[2],D3DFORMAT(a[3]),D3DPOOL(a[4]),&v,nullptr);ptr=v;}
      else return D3DERR_INVALIDCALL;
      if(FAILED(hr))return hr;return add(a[0],ptr,a[1],r);
    }
    case ResRelease:{auto it=objects.find(a[1]);if(it==objects.end()||it->second.kind!=a[0])return D3DERR_INVALIDCALL;if(--it->second.leases)return S_OK;cleanupLock(it->second);it->second.ptr->Release();objects.erase(it);return S_OK;}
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
    case TexBind:{auto* t=texture(a[2],a[1]);if(a[1]&&!t)return D3DERR_INVALIDCALL;return d->SetTexture(a[0],t);}
    case TexUpdate:{auto* src=texture(a[2],a[0]);auto* dst=texture(a[2],a[1]);return src&&dst?d->UpdateTexture(src,dst):D3DERR_INVALIDCALL;}
    case ShaderCreate:{
      if((a[0]!=3&&a[0]!=4)||payload.size()<8||payload.size()>65536*4||payload.size()%4)return D3DERR_INVALIDCALL;
      std::vector<DWORD> code(payload.size()/4);std::memcpy(code.data(),payload.data(),payload.size());
      if(shaderTokenCount(code.data(),code.size(),a[0])!=code.size())return D3DERR_INVALIDCALL;
      HRESULT hr;IUnknown* ptr=nullptr;
      if(a[0]==3){IDirect3DVertexShader9* v=nullptr;hr=d->CreateVertexShader(code.data(),&v);ptr=v;}else{IDirect3DPixelShader9* v=nullptr;hr=d->CreatePixelShader(code.data(),&v);ptr=v;}
      if(FAILED(hr))return hr;return add(a[0],ptr,0,r);
    }
    case ShaderBind:{if(a[0]==3){auto* v=obj<IDirect3DVertexShader9>(3,a[1]);if(a[1]&&!v)return D3DERR_INVALIDCALL;return d->SetVertexShader(v);}if(a[0]==4){auto* v=obj<IDirect3DPixelShader9>(4,a[1]);if(a[1]&&!v)return D3DERR_INVALIDCALL;return d->SetPixelShader(v);}return D3DERR_INVALIDCALL;}
    #include "stage3_dispatch.inc"
    #include "stage4_dispatch.inc"
    case ContainerGet:{
      if(payload.size()!=sizeof(GUID))return D3DERR_INVALIDCALL;
      GUID iid{};std::memcpy(&iid,payload.data(),sizeof(iid));void* returned=nullptr;HRESULT hr;
      if(a[0]==6){auto* s=obj<IDirect3DSurface9>(6,a[1]);if(!s)return D3DERR_INVALIDCALL;hr=s->GetContainer(iid,&returned);}
      else if(a[0]==13){auto* v=obj<IDirect3DVolume9>(13,a[1]);if(!v)return D3DERR_INVALIDCALL;hr=v->GetContainer(iid,&returned);}
      else return D3DERR_INVALIDCALL;
      if(FAILED(hr))return hr;if(!returned)return E_FAIL;
      auto* u=static_cast<IUnknown*>(returned);BoundResult result{};
      IDirect3DDevice9* dev=nullptr;
      if(SUCCEEDED(u->QueryInterface(__uuidof(IDirect3DDevice9),reinterpret_cast<void**>(&dev)))){
        bool same=dev==d;if(dev)dev->Release();u->Release();if(!same)return E_NOTIMPL;result.kind=14;put(r,result);return S_OK;
      }
      IUnknown* canonical=nullptr;
      auto query=[&](auto* type,REFIID typeId,uint32_t kind){using T=std::remove_pointer_t<decltype(type)>;T* v=nullptr;
        if(canonical)return;if(SUCCEEDED(u->QueryInterface(typeId,reinterpret_cast<void**>(&v)))&&v){canonical=v;result.kind=kind;}};
      query(static_cast<IDirect3DTexture9*>(nullptr),__uuidof(IDirect3DTexture9),5);query(static_cast<IDirect3DCubeTexture9*>(nullptr),__uuidof(IDirect3DCubeTexture9),11);
      query(static_cast<IDirect3DVolumeTexture9*>(nullptr),__uuidof(IDirect3DVolumeTexture9),12);query(static_cast<IDirect3DSwapChain9*>(nullptr),__uuidof(IDirect3DSwapChain9),10);
      u->Release();if(!canonical)return E_NOINTERFACE;
      hr=add(result.kind,canonical,0,r);if(FAILED(hr)||!get(r,result.id))return FAILED(hr)?hr:E_FAIL;put(r,result);return S_OK;
    }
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
static bool pumpMessages(){MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)return false;TranslateMessage(&msg);DispatchMessageW(&msg);}return true;}
static DWORD waitWork(HANDLE request,HANDLE ready,HANDLE parent){HANDLE waits[]={parent,ready,request};for(;;){DWORD result=MsgWaitForMultipleObjects(3,waits,FALSE,INFINITE,QS_ALLINPUT);if(result!=WAIT_OBJECT_0+3)return result;if(!pumpMessages())return WAIT_FAILED;}}
static HANDLE parseHandle(const char* str){char* end=nullptr;errno=0;auto v=std::strtoull(str,&end,10);return errno||!end||*end||!v||v>UINTPTR_MAX?nullptr:reinterpret_cast<HANDLE>(uintptr_t(v));}
int main(int argc,char** argv) {
  if(argc!=8)return 8;HANDLE mapping=parseHandle(argv[1]),requestEvent=parseHandle(argv[2]),responseEvent=parseHandle(argv[3]),parentWatch=parseHandle(argv[5]),asyncReady=parseHandle(argv[6]),asyncProgress=parseHandle(argv[7]);
  if(!mapping||!requestEvent||!responseEvent||!parentWatch||!asyncReady||!asyncProgress||(std::strcmp(argv[4],"0")&&std::strcmp(argv[4],"1")))return 8;
  bool extended=argv[4][0]=='1';
  struct Mapping {HANDLE h;uint8_t* p;~Mapping(){if(p)UnmapViewOfFile(p);CloseHandle(h);}} map{mapping,static_cast<uint8_t*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,MappingBytes))};
  if(!map.p)return 8;
  auto path=sibling(); if(path.empty()||!verifyDll(path)) return 2;
  HMODULE dll=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!dll) return 3;
  using Create=IDirect3D9*(WINAPI*)(UINT);
  IDirect3D9* d3d=nullptr;IDirect3D9Ex* apiEx=nullptr;
  if(extended){using CreateEx=HRESULT(WINAPI*)(UINT,IDirect3D9Ex**);auto create=reinterpret_cast<CreateEx>(GetProcAddress(dll,"Direct3DCreate9Ex"));if(!create||FAILED(create(D3D_SDK_VERSION,&apiEx))||!apiEx)return 4;d3d=apiEx;}
  else{auto create=reinterpret_cast<Create>(GetProcAddress(dll,"Direct3DCreate9"));if(!create)return 4;d3d=create(D3D_SDK_VERSION);}
  if(!d3d)return 5;
  HANDLE in=GetStdHandle(STD_INPUT_HANDLE), out=GetStdHandle(STD_OUTPUT_HANDLE);
  bool hello=false; uint32_t previous=0; int rc=0; NativeDevice device;
  auto* c=asyncControl(map.p);auto* ring=asyncBytes(map.p);std::vector<uint8_t> wrapped;
  auto asyncFailure=[&](HRESULT hr){storeCounter(c->error,uint32_t(hr));SetEvent(asyncProgress);rc=9;};
  for(;;) {
    if(WaitForSingleObject(parentWatch,0)!=WAIT_TIMEOUT)break;
    if(hello&&loadCounter(c->read)!=loadCounter(c->write)){
      // Keep all native device work on this window-owning thread. A burst
      // amortizes wakeups, then gives window messages and parent death a turn.
      for(unsigned i=0;i<64;i++){
        auto read=loadCounter(c->read),write=loadCounter(c->write);if(read==write)break;
        BatchEntry entry{};if(!asyncPeek(ring,read,write,entry)){asyncFailure(E_FAIL);break;}
        auto off=(read+uint32_t(sizeof(entry)))&(AsyncCapacity-1);const uint8_t* data=ring+off;
        HRESULT hr=S_OK;
        try{
          if(entry.bytes>AsyncCapacity-off){wrapped.resize(entry.bytes);ringRead(ring,read+sizeof(entry),wrapped.data(),entry.bytes);data=wrapped.data();}
          Request command;command.op=entry.op;command.bytes=entry.bytes;std::memcpy(command.args,entry.args,sizeof(entry.args));Response ignored;
          hr=device.dispatch(d3d,command,{data,entry.bytes},ignored,map.p);
        }catch(const std::bad_alloc&){hr=E_OUTOFMEMORY;}
        if(FAILED(hr)){asyncFailure(hr);break;}
        storeCounter(c->read,read+asyncRecordSize(entry.bytes));
      }
      if(!SetEvent(asyncProgress)){rc=9;break;}
      if(rc||!pumpMessages())break;
      continue;
    }
    auto wake=waitWork(requestEvent,asyncReady,parentWatch);
    if(wake==WAIT_OBJECT_0+1)continue;
    if(wake!=WAIT_OBJECT_0+2)break;
    Request q; if(!readAll(in,&q,sizeof(q)))break;
    if(!valid(q)||q.serial!=previous+1||(!hello&&q.op!=Hello)||(hello&&q.op==Hello)) {rc=6; break;} previous=q.serial;
    if(q.bytes&&q.op<=Stop){rc=6;break;}
    PayloadView payload{map.p,q.bytes};
    Response r; r.serial=q.serial; HRESULT hr=S_OK; auto* a=q.args;
    switch(q.op) {
      case Hello: if(a[0]!=uint32_t(extended)){hr=E_FAIL;break;}hello=true; put(r,uint32_t(0xa641)); break;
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
      case ApiEx: {if(!apiEx||q.bytes){hr=D3DERR_INVALIDCALL;break;}
        D3DDISPLAYMODEFILTER filter{sizeof(D3DDISPLAYMODEFILTER),D3DFORMAT(a[2]),D3DSCANLINEORDERING(a[3])};D3DDISPLAYMODEEX mode{};mode.Size=sizeof(mode);
        switch(a[0]){case ExModeCount:put(r,uint32_t(apiEx->GetAdapterModeCountEx(a[1],&filter)));break;
        case ExEnumMode:hr=apiEx->EnumAdapterModesEx(a[1],&filter,a[4],&mode);if(SUCCEEDED(hr))put(r,mode);break;
        case ExDisplayMode:{D3DDISPLAYROTATION rotation{};hr=apiEx->GetAdapterDisplayModeEx(a[1],&mode,&rotation);if(SUCCEEDED(hr)){DisplayModeResult v{};static_assert(sizeof(v.mode)==sizeof(mode));std::memcpy(v.mode,&mode,sizeof(mode));v.rotation=uint32_t(rotation);put(r,v);}break;}
        case ExLuid:{LUID v{};hr=apiEx->GetAdapterLUID(a[1],&v);if(SUCCEEDED(hr))put(r,v);break;}
        default:hr=D3DERR_INVALIDCALL;}break;}
      case Batch:{
        if(!validateBatch(payload,a[0])){hr=D3DERR_INVALIDCALL;break;}
        BatchResult result{0,UINT32_MAX};
        walkBatch(payload,a[0],[&](uint32_t index,const BatchEntry& e,PayloadView bytes){
          Request command;command.op=e.op;command.bytes=e.bytes;std::memcpy(command.args,e.args,sizeof(e.args));Response ignored;
          try{hr=device.dispatch(d3d,command,bytes,ignored,map.p);}catch(const std::bad_alloc&){hr=E_OUTOFMEMORY;}
          if(FAILED(hr)){result.failedIndex=index;return false;}++result.executed;return true;
        });put(r,result);break;}
      case Stop: break;
      default: if(q.op==DevCreate&&a[4]!=uint32_t(extended)){hr=D3DERR_INVALIDCALL;break;}try{hr=device.dispatch(d3d,q,payload,r,map.p);}catch(const std::bad_alloc&){hr=E_OUTOFMEMORY;} break;
    }
    r.status=uint32_t(hr); if(!writeAll(out,&r,sizeof(r))||!SetEvent(responseEvent)) {rc=7; break;}
    if(q.op==Stop) break;
  }
  device.release();d3d->Release(); FreeLibrary(dll);CloseHandle(requestEvent);CloseHandle(responseEvent);CloseHandle(parentWatch);CloseHandle(asyncReady);CloseHandle(asyncProgress);return rc;
}
