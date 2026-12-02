#include <windows.h>
#include <d3d9.h>
#include <string>
#include "wire.h"
#include "pe.h"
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
int main() {
  auto path=sibling(); if(path.empty()||!verifyDll(path)) return 2;
  HMODULE dll=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!dll) return 3;
  using Create=IDirect3D9*(WINAPI*)(UINT);
  auto create=reinterpret_cast<Create>(GetProcAddress(dll,"Direct3DCreate9")); if(!create) return 4;
  IDirect3D9* d3d=create(D3D_SDK_VERSION); if(!d3d) return 5;
  HANDLE in=GetStdHandle(STD_INPUT_HANDLE), out=GetStdHandle(STD_OUTPUT_HANDLE);
  bool hello=false; uint32_t previous=0; int rc=0;
  for(;;) {
    Request q; if(!readAll(in,&q,sizeof(q))) break;
    if(!valid(q)||q.serial!=previous+1||(!hello&&q.op!=Hello)||(hello&&q.op==Hello)) {rc=6; break;} previous=q.serial;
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
      default: hr=E_NOTIMPL; break;
    }
    r.status=uint32_t(hr); if(!writeAll(out,&r,sizeof(r))) {rc=7; break;}
    if(q.op==Stop) break;
  }
  d3d->Release(); FreeLibrary(dll); return rc;
}
