#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <string>
#include <cstring>
struct Vertex {float x,y,z,rhw;DWORD color;};
static LRESULT CALLBACK wndproc(HWND h,UINT msg,WPARAM w,LPARAM l){return DefWindowProcW(h,msg,w,l);}
static void pump(){MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
static bool ok(HRESULT hr,const char* stage){if(FAILED(hr)){std::printf("FAIL: %s = 0x%08lx\n",stage,(unsigned long)hr);return false;}return true;}
// Verify exact pixel readback through a native render target and shared memory.
static bool testResources(IDirect3DDevice9* d){
  IDirect3DSurface9 *target=nullptr,*readback=nullptr;IDirect3DStateBlock9* block=nullptr;
  IDirect3DVertexDeclaration9* decl=nullptr;IDirect3DQuery9* query=nullptr;
  IDirect3DSwapChain9* chain=nullptr;IDirect3DSurface9* back=nullptr;bool result=false;
  do{
    if(!ok(d->GetSwapChain(0,&chain),"GetSwapChain")||!chain||!ok(chain->GetBackBuffer(0,D3DBACKBUFFER_TYPE_MONO,&back),"GetBackBuffer")||!back)break;
    D3DSURFACE_DESC desc{};if(!ok(back->GetDesc(&desc),"Backbuffer desc")||!desc.Width||!desc.Height)break;
    if(!ok(d->CreateRenderTarget(16,16,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&target,nullptr),"CreateRenderTarget")||!target)break;
    if(!ok(d->CreateOffscreenPlainSurface(16,16,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readback,nullptr),"CreateOffscreenPlainSurface")||!readback)break;
    constexpr DWORD color=0xff1256ab;
    if(!ok(d->ColorFill(target,nullptr,color),"ColorFill")||!ok(d->GetRenderTargetData(target,readback),"GetRenderTargetData"))break;
    D3DLOCKED_RECT lock{};if(!ok(readback->LockRect(&lock,nullptr,D3DLOCK_READONLY),"Read-only surface LockRect"))break;
    bool equal=lock.pBits&&lock.Pitch>=64;if(equal)for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++){DWORD value;std::memcpy(&value,static_cast<const char*>(lock.pBits)+y*lock.Pitch+4*x,4);if(value!=color)equal=false;}
    if(!ok(readback->UnlockRect(),"Readback Unlock")||!equal){std::puts("FAIL: pixel comparison");break;}
    D3DVERTEXELEMENT9 elements[]={{0,0,D3DDECLTYPE_FLOAT3,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},D3DDECL_END()};
    if(!ok(d->CreateVertexDeclaration(elements,&decl),"CreateVertexDeclaration")||!decl)break;
    UINT n=0;if(!ok(decl->GetDeclaration(nullptr,&n),"GetDeclaration count")||n!=2)break;
    D3DVERTEXELEMENT9 actual[2]{};if(!ok(decl->GetDeclaration(actual,&n),"GetDeclaration")||std::memcmp(elements,actual,sizeof(elements)))break;
    if(!ok(d->CreateStateBlock(D3DSBT_ALL,&block),"CreateStateBlock")||!block||!ok(block->Capture(),"Capture state")||!ok(block->Apply(),"Apply state"))break;
    if(SUCCEEDED(d->CreateQuery(D3DQUERYTYPE_EVENT,nullptr))){
      if(!ok(d->CreateQuery(D3DQUERYTYPE_EVENT,&query),"CreateQuery")||!query||!ok(query->Issue(D3DISSUE_END),"Issue event"))break;
      BOOL done=FALSE;HRESULT hr=S_FALSE;for(unsigned i=0;i<200&&hr==S_FALSE;i++){hr=query->GetData(&done,sizeof(done),D3DGETDATA_FLUSH);if(hr==S_FALSE)Sleep(5);}if(hr!=S_OK||!done){std::puts("FAIL: query did not complete");break;}
    }
    result=true;
  }while(false);
  if(query)query->Release();if(block)block->Release();if(decl)decl->Release();if(readback)readback->Release();if(target)target->Release();if(back)back->Release();if(chain)chain->Release();
  if(result)std::puts("PASS: native surface pixel readback, declaration and state block");return result;
}
static int render(IDirect3D9* api,IDirect3D9Ex* apiEx=nullptr){
  WNDCLASSW wc{};wc.lpfnWndProc=wndproc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"Opt7Smoke";if(!RegisterClassW(&wc))return 10;
  HWND win=CreateWindowExW(0,wc.lpszClassName,L"Opt7 ARM64EC rendering test",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,640,480,nullptr,nullptr,wc.hInstance,nullptr);if(!win)return 11;pump();
  D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=win;pp.BackBufferFormat=D3DFMT_UNKNOWN;pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
  IDirect3DDevice9* d=nullptr;IDirect3DVertexBuffer9* vb=nullptr;IDirect3DIndexBuffer9* ib=nullptr;IDirect3DTexture9* tex=nullptr;
  int rc=0;void* data=nullptr; IDirect3DDevice9Ex* deviceEx=nullptr;auto pool=apiEx?D3DPOOL_DEFAULT:D3DPOOL_MANAGED;
  Vertex v[]={{80,80,.5f,1,0xffff0000},{500,100,.5f,1,0xff00ff00},{200,360,.5f,1,0xff0000ff}};const uint16_t indices[]={0,1,2};
  do {
    HRESULT created;if(apiEx){created=apiEx->CreateDeviceEx(0,D3DDEVTYPE_HAL,win,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,nullptr,&deviceEx);d=deviceEx;}else created=api->CreateDevice(0,D3DDEVTYPE_HAL,win,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d);
    if(!ok(created,"CreateDevice ARM64EC")||!d){rc=12;break;}
    if(deviceEx){UINT latency=0;D3DDISPLAYMODEEX mode{};mode.Size=sizeof(mode);if(!ok(deviceEx->SetMaximumFrameLatency(2),"SetMaximumFrameLatency")||!ok(deviceEx->GetMaximumFrameLatency(&latency),"GetMaximumFrameLatency")||latency!=2||!ok(deviceEx->GetDisplayModeEx(0,&mode,nullptr),"GetDisplayModeEx")){rc=24;break;}}
    if(!testResources(d)){rc=23;break;}
    if(!ok(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE),"SetRenderState")||!ok(d->SetRenderState(D3DRS_LIGHTING,FALSE),"Lighting")||!ok(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE),"SetFVF")){rc=13;break;}
    if(!ok(d->CreateVertexBuffer(sizeof(v),D3DUSAGE_WRITEONLY,D3DFVF_XYZRHW|D3DFVF_DIFFUSE,pool,&vb,nullptr),"CreateVertexBuffer")||!ok(vb->Lock(0,sizeof(v),&data,0),"VB Lock")){rc=14;break;}
    std::memcpy(data,v,sizeof(v));if(!ok(vb->Unlock(),"VB Unlock")||!ok(d->SetStreamSource(0,vb,0,sizeof(Vertex)),"SetStreamSource")){rc=15;break;}
    if(!ok(d->CreateIndexBuffer(sizeof(indices),D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,pool,&ib,nullptr),"CreateIndexBuffer")||!ok(ib->Lock(0,sizeof(indices),&data,0),"IB Lock")){rc=16;break;}
    std::memcpy(data,indices,sizeof(indices));if(!ok(ib->Unlock(),"IB Unlock")||!ok(d->SetIndices(ib),"SetIndices")){rc=17;break;}
    if(!ok(d->CreateTexture(4,4,1,apiEx?D3DUSAGE_DYNAMIC:0,D3DFMT_A8R8G8B8,pool,&tex,nullptr),"CreateTexture")){rc=18;break;}
    IDirect3DSurface9* mip=nullptr;IDirect3DTexture9* container=nullptr;
    auto ch=tex->GetSurfaceLevel(0,&mip);if(SUCCEEDED(ch)&&mip)ch=mip->GetContainer(__uuidof(IDirect3DTexture9),reinterpret_cast<void**>(&container));
    bool same=SUCCEEDED(ch)&&container==tex;if(container)container->Release();if(mip)mip->Release();if(!same){std::puts("FAIL: texture container identity");rc=28;break;}
    // A getter is a barrier and must see the last queued state.
    DWORD cull=0;if(!ok(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_CW),"Set CULL CW")||!ok(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE),"Set CULL NONE")||!ok(d->GetRenderState(D3DRS_CULLMODE,&cull),"Batch state barrier")||cull!=D3DCULL_NONE){rc=29;break;}
    D3DLOCKED_RECT lr{};if(!ok(tex->LockRect(0,&lr,nullptr,apiEx?D3DLOCK_DISCARD:0),"Texture LockRect")){rc=19;break;}
    for(unsigned y=0;y<4;y++)std::memset(static_cast<char*>(lr.pBits)+y*lr.Pitch,255,16);
    if(!ok(tex->UnlockRect(0),"Texture UnlockRect")||!ok(d->SetTexture(0,tex),"SetTexture")||!ok(d->SetTexture(0,nullptr),"Unbind texture")){rc=20;break;}
    IDirect3DVertexBuffer9* vbAgain=nullptr;UINT offset=0,stride=0;auto gh=d->GetStreamSource(0,&vbAgain,&offset,&stride);bool identity=SUCCEEDED(gh)&&vbAgain==vb&&offset==0&&stride==sizeof(Vertex);if(vbAgain)vbAgain->Release();
    IDirect3DIndexBuffer9* ibAgain=nullptr;gh=d->GetIndices(&ibAgain);identity=identity&&SUCCEEDED(gh)&&ibAgain==ib;if(ibAgain)ibAgain->Release();if(!identity){std::puts("FAIL: bound resource COM identity");rc=25;break;}
    // Draw both paths. The UP call clears stream 0, so rebind for indexed draws.
    for(unsigned i=0;i<30;i++){
      pump();if(!ok(d->Clear(0,nullptr,D3DCLEAR_TARGET,0xff202020,1,0),"Clear")||!ok(d->BeginScene(),"BeginScene")){rc=21;break;}
      HRESULT hr=i%2?d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,1,v,sizeof(Vertex)):d->SetStreamSource(0,vb,0,sizeof(Vertex));
      if(i%2==0&&SUCCEEDED(hr))hr=d->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,0,0,3,0,1);
      const bool drawn=ok(hr,"Draw"), ended=ok(d->EndScene(),"EndScene");
      if(!drawn||!ended||!ok(deviceEx?deviceEx->PresentEx(nullptr,nullptr,nullptr,nullptr,0):d->Present(nullptr,nullptr,nullptr,nullptr),"Present")){rc=22;break;}Sleep(30);
    }
  }while(false);
  if(tex)tex->Release();if(ib)ib->Release();if(vb)vb->Release();if(d)d->Release();DestroyWindow(win);UnregisterClassW(wc.lpszClassName,wc.hInstance);
  if(!rc)std::puts("PASS: ARM64EC backend returned success for 30 frames. Visually verify the triangle; this is not a pixel comparison.");return rc;
}
int main(int argc,char** argv){
  if(argc==2&&(std::string(argv[1])=="--sync"||std::string(argv[1])=="--sync-ex")){
    if(!SetEnvironmentVariableW(L"DXVK_OPT7_ASYNC",L"0"))return 30;
  }
  wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);if(!n||n>=32768)return 1;
  std::wstring dll(path,n);auto i=dll.find_last_of(L"\\/");if(i==std::wstring::npos)return 1;dll.resize(i+1);dll+=L"d3d9.dll";
  HMODULE m=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);if(!m)return 2;
  using Create=IDirect3D9*(WINAPI*)(UINT);auto create=reinterpret_cast<Create>(GetProcAddress(m,"Direct3DCreate9"));if(!create)return 3;
  if(argc==2&&(std::string(argv[1])=="--ex"||std::string(argv[1])=="--batch-ex"||std::string(argv[1])=="--sync-ex"||std::string(argv[1])=="--async-ex")){
    using CreateEx=HRESULT(WINAPI*)(UINT,IDirect3D9Ex**);auto createEx=reinterpret_cast<CreateEx>(GetProcAddress(m,"Direct3DCreate9Ex"));IDirect3D9Ex* ex=nullptr;
    if(!createEx||!ok(createEx(D3D_SDK_VERSION,&ex),"Direct3DCreate9Ex")||!ex)return 26;
    D3DDISPLAYMODEEX mode{};mode.Size=sizeof(mode);int rc=ok(ex->GetAdapterDisplayModeEx(0,&mode,nullptr),"GetAdapterDisplayModeEx")?render(ex,ex):27;ex->Release();FreeLibrary(m);return rc;
  }
  IDirect3D9* d=create(D3D_SDK_VERSION);
  if(argc==2&&std::string(argv[1])=="--missing"){if(d){d->Release();return 4;}std::puts("PASS: missing backend rejected");return 0;}
  if(!d)return 5;auto count=d->GetAdapterCount();std::printf("ARM64EC backend: %u adapter(s)\n",count);
  int result=count?render(d):6;d->Release();FreeLibrary(m);return result;
}
