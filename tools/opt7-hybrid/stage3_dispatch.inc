    case SurfaceCreate:{
      if(!payload.empty())return D3DERR_INVALIDCALL;IDirect3DSurface9* s=nullptr;HRESULT hr;
      switch(a[0]){
        case 0:hr=d->CreateRenderTarget(a[1],a[2],D3DFORMAT(a[3]),D3DMULTISAMPLE_TYPE(a[4]),a[5],BOOL(a[6]),&s,nullptr);break;
        case 1:hr=d->CreateDepthStencilSurface(a[1],a[2],D3DFORMAT(a[3]),D3DMULTISAMPLE_TYPE(a[4]),a[5],BOOL(a[6]),&s,nullptr);break;
        case 2:hr=d->CreateOffscreenPlainSurface(a[1],a[2],D3DFORMAT(a[3]),D3DPOOL(a[4]),&s,nullptr);break;
        default:return D3DERR_INVALIDCALL;
      }if(FAILED(hr))return hr;return add(6,s,0,r);
    }
    case SurfaceGet:{
      if(!payload.empty())return D3DERR_INVALIDCALL;IDirect3DSurface9* s=nullptr;HRESULT hr;
      switch(a[0]){
        case 0:hr=d->GetBackBuffer(a[1],a[2],D3DBACKBUFFER_TYPE(a[3]),&s);break;
        case 1:hr=d->GetRenderTarget(a[1],&s);break;
        case 2:hr=d->GetDepthStencilSurface(&s);break;
        case 3:{auto* t=obj<IDirect3DTexture9>(5,a[1]);if(!t)return D3DERR_INVALIDCALL;hr=t->GetSurfaceLevel(a[2],&s);break;}
        case 4:{auto* c=obj<IDirect3DSwapChain9>(10,a[1]);if(!c)return D3DERR_INVALIDCALL;hr=c->GetBackBuffer(a[2],D3DBACKBUFFER_TYPE(a[3]),&s);break;}
        case 5:{auto* c=obj<IDirect3DCubeTexture9>(11,a[1]);if(!c)return D3DERR_INVALIDCALL;hr=c->GetCubeMapSurface(D3DCUBEMAP_FACES(a[2]),a[3],&s);break;}
        default:return D3DERR_INVALIDCALL;
      }if(FAILED(hr))return hr;return add(6,s,0,r);
    }
    case SurfaceBind:{if(!payload.empty())return D3DERR_INVALIDCALL;auto* s=obj<IDirect3DSurface9>(6,a[2]);if(a[2]&&!s)return D3DERR_INVALIDCALL;
      if(a[0]==0)return d->SetRenderTarget(a[1],s);if(a[0]==1)return d->SetDepthStencilSurface(s);return D3DERR_INVALIDCALL;}
    case SurfaceAction:{
      auto* s=obj<IDirect3DSurface9>(6,a[1]);
      if(a[0]>=5){if(!s||!payload.empty())return D3DERR_INVALIDCALL;
        switch(a[0]){case 5:put(r,uint32_t(s->SetPriority(a[2])));return S_OK;case 6:put(r,uint32_t(s->GetPriority()));return S_OK;case 7:s->PreLoad();return S_OK;case 8:{D3DSURFACE_DESC desc{};auto hr=s->GetDesc(&desc);if(SUCCEEDED(hr))put(r,desc);return hr;}default:return D3DERR_INVALIDCALL;}}
      if(payload.size()!=sizeof(RectPair))return D3DERR_INVALIDCALL;RectPair pair{};std::memcpy(&pair,payload.data(),sizeof(pair));if(pair.mask>3)return D3DERR_INVALIDCALL;
      RECT sr{},dr{};std::memcpy(&sr,pair.src,sizeof(sr));std::memcpy(&dr,pair.dst,sizeof(dr));const RECT* src=pair.mask&1?&sr:nullptr;const RECT* dst=pair.mask&2?&dr:nullptr;
      auto* t=obj<IDirect3DSurface9>(6,a[2]);
      switch(a[0]){case 0:{POINT point{dr.left,dr.top};return s&&t?d->UpdateSurface(s,src,t,dst?&point:nullptr):D3DERR_INVALIDCALL;}
        case 1:return s&&t?d->GetRenderTargetData(s,t):D3DERR_INVALIDCALL;
        case 2:return t?d->GetFrontBufferData(a[3],t):D3DERR_INVALIDCALL;
        case 3:return s&&t?d->StretchRect(s,src,t,dst,D3DTEXTUREFILTERTYPE(a[3])):D3DERR_INVALIDCALL;
        case 4:return s?d->ColorFill(s,src,a[3]):D3DERR_INVALIDCALL;default:return D3DERR_INVALIDCALL;}
    }
    case SurfaceLock:{
      auto it=objects.find(a[0]);if(!payload.empty()||it==objects.end()||it->second.kind!=6||it->second.locked)return D3DERR_INVALIDCALL;
      auto& o=it->second;auto* s=static_cast<IDirect3DSurface9*>(o.ptr);D3DSURFACE_DESC desc{};auto hr=s->GetDesc(&desc);if(FAILED(hr))return hr;
      if(a[3]>1)return D3DERR_INVALIDCALL;RECT rect{LONG(a[4]),LONG(a[5]),LONG(a[6]),LONG(a[7])};auto l=a[3]?regionLayout(uint32_t(desc.Format),desc.Width,desc.Height,rect.left,rect.top,rect.right,rect.bottom):textureLayout(uint32_t(desc.Format),desc.Width,desc.Height);if(!l.pitch||uint64_t(l.pitch)*l.rows!=a[2])return D3DERR_INVALIDCALL;
      hr=s->LockRect(&o.lock,a[3]?&rect:nullptr,a[1]);if(FAILED(hr))return hr;
      if(!o.lock.pBits||o.lock.Pitch<0||uint32_t(o.lock.Pitch)<l.pitch){s->UnlockRect();return E_FAIL;}
      o.locked=true;o.layout=l;o.lockFlags=a[1];
      if(a[1]&D3DLOCK_DISCARD)std::memset(shared,0,a[2]);else for(uint32_t y=0;y<l.rows;y++)std::memcpy(shared+size_t(y)*l.pitch,static_cast<const uint8_t*>(o.lock.pBits)+size_t(y)*o.lock.Pitch,l.pitch);
      put(r,a[2]);return S_OK;
    }
    case SurfaceUnlock:{
      auto it=objects.find(a[0]);if(it==objects.end()||it->second.kind!=6||!it->second.locked)return D3DERR_INVALIDCALL;auto& o=it->second;
      auto* s=static_cast<IDirect3DSurface9*>(o.ptr);auto l=o.layout;bool readOnly=(o.lockFlags&D3DLOCK_READONLY)!=0;
      if(payload.size()!=(readOnly?0:uint64_t(l.pitch)*l.rows)){s->UnlockRect();o.locked=false;return D3DERR_INVALIDCALL;}
      if(!readOnly)for(uint32_t y=0;y<l.rows;y++)std::memcpy(static_cast<uint8_t*>(o.lock.pBits)+size_t(y)*o.lock.Pitch,payload.data()+size_t(y)*l.pitch,l.pitch);
      o.locked=false;return s->UnlockRect();
    }
    case DeclCreate:{
      if(payload.empty()||payload.size()%sizeof(D3DVERTEXELEMENT9)||payload.size()>65*sizeof(D3DVERTEXELEMENT9))return D3DERR_INVALIDCALL;
      auto* elements=reinterpret_cast<const D3DVERTEXELEMENT9*>(payload.data());auto n=payload.size()/sizeof(*elements);
      for(size_t i=0;i<n;i++)if((elements[i].Stream==0xff||elements[i].Type==D3DDECLTYPE_UNUSED)!=(i==n-1))return D3DERR_INVALIDCALL;
      if(elements[n-1].Stream!=0xff||elements[n-1].Type!=D3DDECLTYPE_UNUSED)return D3DERR_INVALIDCALL;
      IDirect3DVertexDeclaration9* v=nullptr;auto hr=d->CreateVertexDeclaration(elements,&v);if(FAILED(hr))return hr;return add(7,v,0,r);
    }
    case DeclGet:{if(!payload.empty())return D3DERR_INVALIDCALL;
      if(a[0]==0){IDirect3DVertexDeclaration9* v=nullptr;auto hr=d->GetVertexDeclaration(&v);if(FAILED(hr))return hr;if(!v){put(r,uint32_t(0));return hr;}return add(7,v,0,r);}
      if(a[0]!=1)return D3DERR_INVALIDCALL;auto* v=obj<IDirect3DVertexDeclaration9>(7,a[1]);if(!v)return D3DERR_INVALIDCALL;
      UINT n=0;auto hr=v->GetDeclaration(nullptr,&n);if(FAILED(hr))return hr;D3DVERTEXELEMENT9 elements[65]{};if(!n||n>65)return E_FAIL;hr=v->GetDeclaration(elements,&n);if(SUCCEEDED(hr)){if(!n||n>65)return E_FAIL;r.size=n*sizeof(*elements);std::memcpy(r.data,elements,r.size);}return hr;
    }
    case DeclBind:{if(!payload.empty())return D3DERR_INVALIDCALL;auto* v=obj<IDirect3DVertexDeclaration9>(7,a[0]);if(a[0]&&!v)return D3DERR_INVALIDCALL;return d->SetVertexDeclaration(v);}
    case BlockCreate:{if(!payload.empty())return D3DERR_INVALIDCALL;if(a[0]==1)return d->BeginStateBlock();IDirect3DStateBlock9* v=nullptr;HRESULT hr;
      if(a[0]==0)hr=d->CreateStateBlock(D3DSTATEBLOCKTYPE(a[1]),&v);else if(a[0]==2)hr=d->EndStateBlock(&v);else return D3DERR_INVALIDCALL;
      if(FAILED(hr))return hr;return add(8,v,0,r);}
    case BlockAction:{if(!payload.empty())return D3DERR_INVALIDCALL;auto* v=obj<IDirect3DStateBlock9>(8,a[0]);if(!v)return D3DERR_INVALIDCALL;if(a[1]==0)return v->Capture();if(a[1]==1)return v->Apply();return D3DERR_INVALIDCALL;}
    case QueryCreate:{if(!payload.empty()||a[1]>1)return D3DERR_INVALIDCALL;if(!a[1])return d->CreateQuery(D3DQUERYTYPE(a[0]),nullptr);IDirect3DQuery9* v=nullptr;auto hr=d->CreateQuery(D3DQUERYTYPE(a[0]),&v);if(FAILED(hr))return hr;return add(9,v,0,r);}
    case QueryAction:{if(!payload.empty())return D3DERR_INVALIDCALL;auto* v=obj<IDirect3DQuery9>(9,a[0]);if(!v)return D3DERR_INVALIDCALL;
      switch(a[1]){case 0:put(r,uint32_t(v->GetType()));return S_OK;case 1:put(r,uint32_t(v->GetDataSize()));return S_OK;case 2:return v->Issue(a[2]);case 3:{if(a[2]>sizeof(r.data))return D3DERR_INVALIDCALL;alignas(16) uint8_t result[sizeof(r.data)]{};auto hr=v->GetData(a[2]?result:nullptr,a[2],a[3]);if(hr==S_OK){r.size=a[2];std::memcpy(r.data,result,r.size);}return hr;}default:return D3DERR_INVALIDCALL;}}
    case IndexedUP:{auto indexSize=a[4]==D3DFMT_INDEX16?2u:a[4]==D3DFMT_INDEX32?4u:0u;auto total=indexedBytes(a[0],a[3],a[2],a[5],indexSize);if(a[1]||!total||payload.size()!=total)return D3DERR_INVALIDCALL;
      auto offset=uint64_t(a[2])*a[5]; // use aligned index storage even for odd vertex strides
      std::vector<uint32_t> indices((total-offset+3)/4);std::memcpy(indices.data(),payload.data()+offset,total-offset);
      return d->DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE(a[0]),a[1],a[2],a[3],indices.data(),D3DFORMAT(a[4]),payload.data(),a[5]);}
    case SwapCreate:{if(payload.size()!=sizeof(PresentParams))return D3DERR_INVALIDCALL;PresentParams pp{};std::memcpy(&pp,payload.data(),sizeof(pp));if(!pp.windowed||(pp.window&&pp.window!=uint32_t(uintptr_t(parent))))return E_NOTIMPL;auto params=unpackParams(pp);params.hDeviceWindow=child;
      IDirect3DSwapChain9* v=nullptr;auto hr=d->CreateAdditionalSwapChain(&params,&v);if(FAILED(hr))return hr;return add(10,v,0,r);}
    case SwapGet:{if(!payload.empty())return D3DERR_INVALIDCALL;IDirect3DSwapChain9* v=nullptr;auto hr=d->GetSwapChain(a[0],&v);if(FAILED(hr))return hr;return add(10,v,0,r);}
    case SwapAction:{if(a[1]!=1&&!payload.empty())return D3DERR_INVALIDCALL;if(!a[0]&&!a[1]){put(r,uint32_t(d->GetNumberOfSwapChains()));return S_OK;}auto* v=obj<IDirect3DSwapChain9>(10,a[0]);if(!v)return D3DERR_INVALIDCALL;
      switch(a[1]){case 1:{RectPair p{};if(payload.size()!=sizeof(p))return D3DERR_INVALIDCALL;std::memcpy(&p,payload.data(),sizeof(p));if(p.mask>3)return D3DERR_INVALIDCALL;if(!resize())return D3DERR_DEVICELOST;RECT src{},dst{};std::memcpy(&src,p.src,sizeof(src));std::memcpy(&dst,p.dst,sizeof(dst));return v->Present(p.mask&1?&src:nullptr,p.mask&2?&dst:nullptr,nullptr,nullptr,a[2]);}case 2:{auto* s=obj<IDirect3DSurface9>(6,a[2]);return s?v->GetFrontBufferData(s):D3DERR_INVALIDCALL;}
        case 3:{D3DRASTER_STATUS s{};auto hr=v->GetRasterStatus(&s);if(SUCCEEDED(hr))put(r,s);return hr;}case 4:{D3DDISPLAYMODE m{};auto hr=v->GetDisplayMode(&m);if(SUCCEEDED(hr))put(r,m);return hr;}
        case 5:{D3DPRESENT_PARAMETERS p{};auto hr=v->GetPresentParameters(&p);if(SUCCEEDED(hr)){auto pp=packParams(p);pp.window=uint32_t(uintptr_t(parent));put(r,pp);}return hr;}default:return D3DERR_INVALIDCALL;}}

    #include "stage3_texture_dispatch.inc"
