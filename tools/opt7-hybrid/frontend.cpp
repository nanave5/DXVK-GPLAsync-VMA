#include <windows.h>
#include <d3d9.h>
#include <atomic>
#include <mutex>
#include <string>
#include <initializer_list>
#include <new>
#include "wire.h"
#include "params.h"
#include "devops.h"
#include "batch.h"
#include "async_win.h"
#include <vector>
#include <unordered_map>
#include <algorithm>
#if !defined(__i386__) && !defined(_M_IX86)
#error The frontend must be compiled as x86
#endif
using namespace hybrid;
static HMODULE self;
static constexpr DWORD Timeout=30000;
static_assert(sizeof(D3DDISPLAYMODE)==16 && sizeof(D3DCAPS9)==304);
struct Handle { HANDLE h=nullptr; ~Handle(){ if(h&&h!=INVALID_HANDLE_VALUE) CloseHandle(h); } Handle()=default; Handle(const Handle&)=delete; Handle& operator=(const Handle&)=delete; };
class Bridge {
  Handle to, from, process, mapping, requestReady, responseReady, asyncReady, asyncProgress;
  struct View { uint8_t* p=nullptr; ~View(){if(p)UnmapViewOfFile(p);} } shared;
  uint32_t serial=0; bool alive=false, asynchronous=true;
  HRESULT terminal=S_OK;
  std::mutex mutex;
  void fail() { alive=false; OutputDebugStringA("DXVK Opt7: ARM64EC backend unavailable; no fallback\n"); if(process.h && WaitForSingleObject(process.h,0)==WAIT_TIMEOUT) TerminateProcess(process.h,1); }
  bool receive(void* p,DWORD n) {
    HANDLE waits[]={responseReady.h,process.h}; auto start=GetTickCount64();
    for(;;){auto elapsed=GetTickCount64()-start;if(elapsed>=Timeout)return false;
      DWORD result=MsgWaitForMultipleObjects(2,waits,FALSE,DWORD(Timeout-elapsed),QS_SENDMESSAGE);
      if(result==WAIT_OBJECT_0){auto* dst=static_cast<uint8_t*>(p);while(n){DWORD got=0;if(!ReadFile(from.h,dst,n,&got,nullptr)||!got)return false;dst+=got;n-=got;}return true;}
      if(result!=WAIT_OBJECT_0+2)return false;
      MSG msg;PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE|PM_QS_SENDMESSAGE);
    }
  }
  HRESULT exchange(Request& q,Response& r,const void* payload){
    if(serial==UINT32_MAX){fail();return E_FAIL;}q.serial=++serial;
    if(q.bytes)std::memcpy(shared.p,payload,q.bytes);
    DWORD sent=0;if(!WriteFile(to.h,&q,sizeof(q),&sent,nullptr)||sent!=sizeof(q)||!SetEvent(requestReady.h)||!receive(&r,sizeof(r))||!valid(q,r)){fail();return E_FAIL;}
    return HRESULT(r.status);
  }
  HRESULT checkAsync(){
    auto error=loadCounter(asyncControl(shared.p)->error);
    if(error){terminal=HRESULT(error);if(SUCCEEDED(terminal))terminal=E_FAIL;fail();return terminal;}
    if(WaitForSingleObject(process.h,0)!=WAIT_TIMEOUT){terminal=E_FAIL;fail();return terminal;}
    return S_OK;
  }
  bool waitProgress(ULONGLONG start){
    HANDLE waits[]={asyncProgress.h,process.h};
    for(;;){auto elapsed=GetTickCount64()-start;if(elapsed>=Timeout)return false;
      auto result=MsgWaitForMultipleObjects(2,waits,FALSE,DWORD(Timeout-elapsed),QS_SENDMESSAGE);
      if(result==WAIT_OBJECT_0||result==WAIT_OBJECT_0+1)return true;
      if(result!=WAIT_OBJECT_0+2)return false;
      MSG msg;PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE|PM_QS_SENDMESSAGE);
    }
  }
  HRESULT waitSpace(uint32_t need,bool drain){
    auto* c=asyncControl(shared.p);auto start=GetTickCount64();
    for(;;){auto hr=checkAsync();if(FAILED(hr))return hr;
      auto used=asyncUsed(loadCounter(c->write),loadCounter(c->read));
      if(used>AsyncCapacity){terminal=E_FAIL;fail();return terminal;}
      if(drain?!used:need<=AsyncCapacity-used)return S_OK;
      if(!waitProgress(start)){terminal=E_FAIL;fail();return terminal;}
    }
  }
  HRESULT enqueue(const Request& q,const void* payload){
    BatchEntry entry{};entry.op=q.op;entry.bytes=q.bytes;std::memcpy(entry.args,q.args,sizeof(entry.args));
    if(!asyncEntryValid(entry))return D3DERR_INVALIDCALL;
    auto size=asyncRecordSize(entry.bytes);auto hr=waitSpace(size,false);if(FAILED(hr))return hr;
    auto* c=asyncControl(shared.p);auto* ring=asyncBytes(shared.p);auto write=loadCounter(c->write);
    ringWrite(ring,write,&entry,sizeof(entry));ringWrite(ring,write+sizeof(entry),payload,entry.bytes);
    // Publish only after the entire record has been copied. The worker owns it
    // until it publishes its read cursor after native dispatch returns.
    storeCounter(c->write,write+size);
    if(!SetEvent(asyncReady.h)){terminal=E_FAIL;fail();return terminal;}
    return S_OK;
  }
public:
  ~Bridge() { if(alive) { Response r; call(Stop,{},r); } if(process.h && WaitForSingleObject(process.h,1000)==WAIT_TIMEOUT) TerminateProcess(process.h,1); }
  bool start(bool extended=false) {
    wchar_t path[32768]; DWORD n=GetModuleFileNameW(self,path,32768); if(!n||n>=32768) return false;
    std::wstring exe(path,n); auto pos=exe.find_last_of(L"\\/"); if(pos==std::wstring::npos) return false; exe.resize(pos+1); exe+=L"dxvk-opt7-worker.exe";
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE}; Handle childIn,childOut,childErr,parentWatch;
    if(!DuplicateHandle(GetCurrentProcess(),GetCurrentProcess(),GetCurrentProcess(),&parentWatch.h,SYNCHRONIZE,TRUE,0))return false;
    mapping.h=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,MappingBytes,nullptr);
    requestReady.h=CreateEventW(&sa,FALSE,FALSE,nullptr);responseReady.h=CreateEventW(&sa,FALSE,FALSE,nullptr);
    asyncReady.h=CreateEventW(&sa,FALSE,FALSE,nullptr);asyncProgress.h=CreateEventW(&sa,FALSE,FALSE,nullptr);
    if(!requestReady.h||!responseReady.h||!asyncReady.h||!asyncProgress.h||!mapping.h)return false;shared.p=static_cast<uint8_t*>(MapViewOfFile(mapping.h,FILE_MAP_ALL_ACCESS,0,0,MappingBytes));if(!shared.p)return false;
    new (asyncControl(shared.p)) AsyncControl{};
    if(!CreatePipe(&childIn.h,&to.h,&sa,4096)||!CreatePipe(&from.h,&childOut.h,&sa,4096)) return false;
    if(!SetHandleInformation(to.h,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(from.h,HANDLE_FLAG_INHERIT,0)) return false;
    childErr.h=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr); if(childErr.h==INVALID_HANDLE_VALUE) return false;
    SIZE_T bytes=0; InitializeProcThreadAttributeList(nullptr,1,0,&bytes); if(!bytes) return false;
    auto* list=static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(HeapAlloc(GetProcessHeap(),0,bytes)); if(!list) return false;
    if(!InitializeProcThreadAttributeList(list,1,0,&bytes)){HeapFree(GetProcessHeap(),0,list);return false;}
    HANDLE inherit[]={childIn.h,childOut.h,childErr.h,mapping.h,requestReady.h,responseReady.h,parentWatch.h,asyncReady.h,asyncProgress.h};
    STARTUPINFOEXW si{}; si.StartupInfo.cb=sizeof(si); si.StartupInfo.dwFlags=STARTF_USESTDHANDLES; si.StartupInfo.hStdInput=childIn.h; si.StartupInfo.hStdOutput=childOut.h; si.StartupInfo.hStdError=childErr.h; si.lpAttributeList=list;
    PROCESS_INFORMATION pi{}; std::wstring cmd=L"\""+exe+L"\" "+std::to_wstring(uintptr_t(mapping.h))+L" "+std::to_wstring(uintptr_t(requestReady.h))+L" "+std::to_wstring(uintptr_t(responseReady.h))+L" "+(extended?L"1":L"0")+L" "+std::to_wstring(uintptr_t(parentWatch.h))+L" "+std::to_wstring(uintptr_t(asyncReady.h))+L" "+std::to_wstring(uintptr_t(asyncProgress.h));
    bool ok=UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherit,sizeof(inherit),nullptr,nullptr) && CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,nullptr,nullptr,&si.StartupInfo,&pi);
    DeleteProcThreadAttributeList(list); HeapFree(GetProcessHeap(),0,list);
    if(!ok) return false; process.h=pi.hProcess; CloseHandle(pi.hThread);
    CloseHandle(childIn.h); childIn.h=nullptr; CloseHandle(childOut.h); childOut.h=nullptr; CloseHandle(childErr.h); childErr.h=nullptr;
    wchar_t mode[2]{};asynchronous=!(GetEnvironmentVariableW(L"DXVK_OPT7_ASYNC",mode,2)==1&&mode[0]==L'0');
    alive=true; Response r; uint32_t machine=0;
    if(FAILED(call(Hello,{uint32_t(extended)},r))||!get(r,machine)||machine!=0xa641) { fail(); return false; }
    OutputDebugStringA("DXVK Opt7: ARM64EC D3D9 adapter bridge connected\n"); if(asynchronous)OutputDebugStringA("DXVK Opt7: asynchronous ARM64EC queue enabled\n"); return true;
  }
  HRESULT call(Op op,std::initializer_list<uint32_t> args,Response& r,const void* payload=nullptr,uint64_t bytes=0,void* readback=nullptr,uint32_t readBytes=0) {
    static thread_local bool inRpc=false; if(inRpc)return D3DERR_INVALIDCALL;
    struct Guard{bool& v;explicit Guard(bool& b):v(b){v=true;}~Guard(){v=false;}} guard(inRpc);
    std::lock_guard<std::mutex> lock(mutex); if(!alive)return FAILED(terminal)?terminal:E_FAIL;
    if(args.size()>8||!payloadSize(bytes)||(bytes&&!payload)||!payloadSize(readBytes)||(readBytes&&!readback)||(bytes&&readBytes))return E_FAIL;
    Request q;q.op=op;q.bytes=uint32_t(bytes);unsigned i=0;for(auto a:args)q.args[i++]=a;
    if(asynchronous&&!readBytes&&asyncEligible(op,q.args[0])){
      auto hr=enqueue(q,payload);r={};return hr;
    }
    // A synchronous command is an ordering barrier: its response must reflect
    // every earlier command and no queued command may outlive a resource release.
    auto deferred=waitSpace(0,true);if(FAILED(deferred))return deferred;
    auto status=exchange(q,r,payload);if(!alive)return status;
    if(readBytes&&HRESULT(r.status)==S_OK){uint32_t actual=0;if(!get(r,actual)||actual!=readBytes){fail();return E_FAIL;}std::memcpy(readback,shared.p,readBytes);}
    return HRESULT(r.status);
  }
  HRESULT data(Op op,std::initializer_list<uint32_t> args,const void* p,uint64_t n) { Response r;return call(op,args,r,p,n); }
  HRESULT status(Op op,std::initializer_list<uint32_t> args) { Response r; return call(op,args,r); }
  template<class T> HRESULT value(Op op,std::initializer_list<uint32_t> args,T* out) {
    if(!out) return D3DERR_INVALIDCALL; Response r; HRESULT hr=call(op,args,r); if(FAILED(hr)) return hr; return get(r,*out)?hr:E_FAIL;
  }
};
#include "device.h"
class Front final: public IDirect3D9Ex {
  std::atomic<ULONG> refs{1}; Bridge bridge; bool extended=false;
public:
  bool start(bool ex=false){extended=ex;return bridge.start(ex);}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
    if(!out)return E_POINTER; *out=nullptr;
    static constexpr GUID unknown={0,0,0,{0xc0,0,0,0,0,0,0,0x46}};
    static constexpr GUID d3d={0x81bdcbca,0x64d4,0x426d,{0xae,0x8d,0xad,1,0x47,0xf4,0x27,0x5c}};
    static constexpr GUID d3dex={0x02177241,0x69fc,0x400c,{0x8f,0xf1,0x93,0xa4,0x4d,0xf6,0x86,0x1d}};
    if(!IsEqualGUID(iid,unknown)&&!IsEqualGUID(iid,d3d)&&!(extended&&IsEqualGUID(iid,d3dex)))return E_NOINTERFACE; *out=static_cast<IDirect3D9*>(this); AddRef(); return S_OK;
  }
  ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
  ULONG STDMETHODCALLTYPE Release() override {auto n=--refs;if(!n)delete this;return n;}
  HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void*) override {return E_NOTIMPL;}
  UINT STDMETHODCALLTYPE GetAdapterCount() override {uint32_t n=0;bridge.value(Count,{},&n);return n;}
  HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT a,DWORD f,D3DADAPTER_IDENTIFIER9* p) override {
    if(!p)return D3DERR_INVALIDCALL; AdapterId w{}; auto hr=bridge.value(Identifier,{a,f},&w); if(FAILED(hr))return hr;
    *p={};std::memcpy(p->Driver,w.driver,sizeof(w.driver));std::memcpy(p->Description,w.description,sizeof(w.description));std::memcpy(p->DeviceName,w.deviceName,sizeof(w.deviceName));p->DriverVersion.LowPart=w.versionLow;p->DriverVersion.HighPart=LONG(w.versionHigh);p->VendorId=w.vendor;p->DeviceId=w.device;p->SubSysId=w.subSys;p->Revision=w.revision;std::memcpy(&p->DeviceIdentifier,w.guid,16);p->WHQLLevel=w.whql;return hr;
  }
  UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT a,D3DFORMAT f) override {uint32_t n=0;bridge.value(ModeCount,{a,uint32_t(f)},&n);return n;}
  HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT a,D3DFORMAT f,UINT m,D3DDISPLAYMODE* p) override {return bridge.value(EnumMode,{a,uint32_t(f),m},p);}
  HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT a,D3DDISPLAYMODE* p) override {return bridge.value(DisplayMode,{a},p);}
  HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT a,D3DDEVTYPE t,D3DFORMAT d,D3DFORMAT b,BOOL w) override {return bridge.status(DeviceType,{a,uint32_t(t),uint32_t(d),uint32_t(b),uint32_t(w)});}
  HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT a,D3DDEVTYPE t,D3DFORMAT f,DWORD u,D3DRESOURCETYPE r,D3DFORMAT c) override {return bridge.status(DeviceFormat,{a,uint32_t(t),uint32_t(f),u,uint32_t(r),uint32_t(c)});}
  HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT a,D3DDEVTYPE t,D3DFORMAT f,BOOL w,D3DMULTISAMPLE_TYPE m,DWORD* p) override {auto args={a,uint32_t(t),uint32_t(f),uint32_t(w),uint32_t(m),uint32_t(p!=nullptr)}; if(!p)return bridge.status(MultiSample,args);uint32_t v=0;auto hr=bridge.value(MultiSample,args,&v);if(SUCCEEDED(hr))*p=v;return hr;}
  HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT a,D3DDEVTYPE t,D3DFORMAT f,D3DFORMAT r,D3DFORMAT d) override {return bridge.status(DepthMatch,{a,uint32_t(t),uint32_t(f),uint32_t(r),uint32_t(d)});}
  HRESULT STDMETHODCALLTYPE CheckDeviceFormatConversion(UINT a,D3DDEVTYPE t,D3DFORMAT s,D3DFORMAT d) override {return bridge.status(FormatConversion,{a,uint32_t(t),uint32_t(s),uint32_t(d)});}
  HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT a,D3DDEVTYPE t,D3DCAPS9* p) override {return bridge.value(Caps,{a,uint32_t(t)},p);}
  HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT) override {return nullptr;}
  HRESULT STDMETHODCALLTYPE CreateDevice(UINT adapter,D3DDEVTYPE type,HWND focus,DWORD flags,D3DPRESENT_PARAMETERS* params,IDirect3DDevice9** out) override {
    if(!out)return D3DERR_INVALIDCALL;*out=nullptr;
    if(!params||!params->Windowed||!focus||(flags&D3DCREATE_ADAPTERGROUP_DEVICE))return D3DERR_INVALIDCALL;
    auto pp=packParams(*params);if(!pp.window)pp.window=uint32_t(uintptr_t(focus));
    Response r;auto hr=bridge.call(DevCreate,{adapter,uint32_t(type),uint32_t(uintptr_t(focus)),flags,uint32_t(extended)},r,&pp,sizeof(pp));
    if(FAILED(hr))return hr;if(!get(r,pp)){bridge.status(DevRelease,{});return E_FAIL;}
    auto* d=new(std::nothrow) Device(bridge,this,{adapter,type,focus,flags},extended);if(!d){bridge.status(DevRelease,{});return E_OUTOFMEMORY;}
    *params=unpackParams(pp);*out=d;return hr;
  }
#include "front_ex.inc"
};
extern "C" BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {if(reason==DLL_PROCESS_ATTACH) self=h;return TRUE;}
extern "C" __declspec(dllexport) IDirect3D9* WINAPI Direct3DCreate9(UINT sdk) {if(sdk!=D3D_SDK_VERSION)return nullptr;auto* f=new(std::nothrow) Front;if(!f)return nullptr;if(!f->start()){f->Release();return nullptr;}return f;}
extern "C" __declspec(dllexport) HRESULT WINAPI Direct3DCreate9Ex(UINT sdk,IDirect3D9Ex** out) {if(!out)return E_POINTER;*out=nullptr;if(sdk!=D3D_SDK_VERSION)return D3DERR_INVALIDCALL;auto* f=new(std::nothrow) Front;if(!f)return E_OUTOFMEMORY;if(!f->start(true)){f->Release();return D3DERR_NOTAVAILABLE;}*out=f;return S_OK;}
