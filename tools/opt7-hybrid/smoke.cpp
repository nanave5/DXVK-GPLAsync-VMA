#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <string>
int main(int argc,char** argv) {
  // Explicit path: no Wine builtin D3D9 or ordinary DXVK is loaded.
  wchar_t path[32768]; DWORD n=GetModuleFileNameW(nullptr,path,32768); if(!n||n>=32768)return 1;
  std::wstring dll(path,n); auto i=dll.find_last_of(L"\\/");if(i==std::wstring::npos)return 1;dll.resize(i+1);dll+=L"d3d9.dll";
  HMODULE m=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);if(!m)return 2;
  using Create=IDirect3D9*(WINAPI*)(UINT);
  auto create=reinterpret_cast<Create>(GetProcAddress(m,"Direct3DCreate9"));if(!create)return 3;
  IDirect3D9* d=create(D3D_SDK_VERSION);
  // Negative test: rename worker/backend before calling with --missing.
  if(argc==2 && std::string(argv[1])=="--missing") {if(d){d->Release();return 4;}std::puts("PASS: unavailable ARM backend rejected");return 0;}
  if(!d)return 5; int result=0; auto count=d->GetAdapterCount();std::printf("ARM64EC backend: %u adapter(s)\n",count);
  if(!count)result=6;
  for(UINT a=0;a<count;a++){D3DADAPTER_IDENTIFIER9 id{};D3DCAPS9 caps{};D3DDISPLAYMODE mode{};
    if(FAILED(d->GetAdapterIdentifier(a,0,&id))||FAILED(d->GetDeviceCaps(a,D3DDEVTYPE_HAL,&caps))||FAILED(d->GetAdapterDisplayMode(a,&mode))){result=7;break;}
    std::printf("%s (%04lx:%04lx), %ux%u, texture limit %lux%lu\n",id.Description,(unsigned long)id.VendorId,(unsigned long)id.DeviceId,mode.Width,mode.Height,(unsigned long)caps.MaxTextureWidth,(unsigned long)caps.MaxTextureHeight);
  }
  IDirect3DDevice9* device=nullptr; if(d->CreateDevice(0,D3DDEVTYPE_HAL,nullptr,0,nullptr,&device)!=E_NOTIMPL||device)result=8;
  d->Release();FreeLibrary(m);return result;
}
