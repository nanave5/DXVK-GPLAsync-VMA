    case ExtraTexCreate:{if(!payload.empty())return D3DERR_INVALIDCALL;HRESULT hr;IUnknown* v=nullptr;
      if(a[0]==11){IDirect3DCubeTexture9* t=nullptr;hr=d->CreateCubeTexture(a[1],a[2],a[3],D3DFORMAT(a[4]),D3DPOOL(a[5]),&t,nullptr);v=t;}
      else if(a[0]==12){IDirect3DVolumeTexture9* t=nullptr;hr=d->CreateVolumeTexture(a[1],a[2],a[3],a[4],a[5],D3DFORMAT(a[6]),D3DPOOL(a[7]),&t,nullptr);v=t;}else return D3DERR_INVALIDCALL;
      if(FAILED(hr))return hr;return add(a[0],v,0,r);}
    case ExtraTexInfo:{if(!payload.empty()||(a[0]!=11&&a[0]!=12))return D3DERR_INVALIDCALL;auto* t=texture(a[0],a[1]);if(!t)return D3DERR_INVALIDCALL;
      switch(a[2]){case 0:put(r,uint32_t(t->GetLevelCount()));return S_OK;
      case 1:{if(a[0]==11){D3DSURFACE_DESC desc{};auto hr=static_cast<IDirect3DCubeTexture9*>(t)->GetLevelDesc(a[3],&desc);if(SUCCEEDED(hr))put(r,desc);return hr;}D3DVOLUME_DESC desc{};auto hr=static_cast<IDirect3DVolumeTexture9*>(t)->GetLevelDesc(a[3],&desc);if(SUCCEEDED(hr))put(r,desc);return hr;}
      case 2:put(r,uint32_t(t->SetPriority(a[3])));return S_OK;case 3:put(r,uint32_t(t->GetPriority()));return S_OK;case 4:t->PreLoad();return S_OK;case 5:put(r,uint32_t(t->SetLOD(a[3])));return S_OK;case 6:put(r,uint32_t(t->GetLOD()));return S_OK;
      case 7:return t->SetAutoGenFilterType(D3DTEXTUREFILTERTYPE(a[3]));case 8:put(r,uint32_t(t->GetAutoGenFilterType()));return S_OK;case 9:t->GenerateMipSubLevels();return S_OK;
      case 10:return a[0]==11?static_cast<IDirect3DCubeTexture9*>(t)->AddDirtyRect(D3DCUBEMAP_FACES(a[3]),nullptr):static_cast<IDirect3DVolumeTexture9*>(t)->AddDirtyBox(nullptr);default:return D3DERR_INVALIDCALL;}}
    case VolumeGet:{if(!payload.empty())return D3DERR_INVALIDCALL;auto* t=obj<IDirect3DVolumeTexture9>(12,a[0]);if(!t)return D3DERR_INVALIDCALL;IDirect3DVolume9* v=nullptr;auto hr=t->GetVolumeLevel(a[1],&v);if(FAILED(hr))return hr;return add(13,v,0,r);}
    case VolumeInfo:{if(!payload.empty())return D3DERR_INVALIDCALL;auto* v=obj<IDirect3DVolume9>(13,a[0]);if(!v)return D3DERR_INVALIDCALL;D3DVOLUME_DESC desc{};auto hr=v->GetDesc(&desc);if(SUCCEEDED(hr))put(r,desc);return hr;}
    case VolumeLock:{auto it=objects.find(a[0]);if(!payload.empty()||it==objects.end()||it->second.kind!=13||it->second.locked)return D3DERR_INVALIDCALL;
      auto& o=it->second;auto* v=static_cast<IDirect3DVolume9*>(o.ptr);D3DVOLUME_DESC desc{};auto hr=v->GetDesc(&desc);if(FAILED(hr))return hr;
      auto l=textureLayout(uint32_t(desc.Format),desc.Width,desc.Height);auto slice=uint64_t(l.pitch)*l.rows;if(!slice||!desc.Depth||desc.Depth>MaxPayload/slice||slice*desc.Depth!=a[2])return D3DERR_INVALIDCALL;
      hr=v->LockBox(&o.box,nullptr,a[1]);if(FAILED(hr))return hr;if(!o.box.pBits||o.box.RowPitch<0||o.box.SlicePitch<0||uint32_t(o.box.RowPitch)<l.pitch||uint64_t(o.box.SlicePitch)<uint64_t(o.box.RowPitch)*(l.rows-1)+l.pitch){v->UnlockBox();return E_FAIL;}
      o.layout=l;o.depth=desc.Depth;o.lockFlags=a[1];o.locked=true;
      if(a[1]&D3DLOCK_DISCARD)std::memset(shared,0,a[2]);else for(uint32_t z=0;z<o.depth;z++)for(uint32_t y=0;y<l.rows;y++)std::memcpy(shared+size_t(z)*slice+size_t(y)*l.pitch,static_cast<const uint8_t*>(o.box.pBits)+size_t(z)*o.box.SlicePitch+size_t(y)*o.box.RowPitch,l.pitch);
      put(r,a[2]);return S_OK;}
    case VolumeUnlock:{auto it=objects.find(a[0]);if(it==objects.end()||it->second.kind!=13||!it->second.locked)return D3DERR_INVALIDCALL;auto& o=it->second;auto* v=static_cast<IDirect3DVolume9*>(o.ptr);
      auto l=o.layout;auto slice=uint64_t(l.pitch)*l.rows;bool readOnly=(o.lockFlags&D3DLOCK_READONLY)!=0;
      if(payload.size()!=(readOnly?0:slice*o.depth)){v->UnlockBox();o.locked=false;return D3DERR_INVALIDCALL;}
      if(!readOnly)for(uint32_t z=0;z<o.depth;z++)for(uint32_t y=0;y<l.rows;y++)std::memcpy(static_cast<uint8_t*>(o.box.pBits)+size_t(z)*o.box.SlicePitch+size_t(y)*o.box.RowPitch,payload.data()+size_t(z)*slice+size_t(y)*l.pitch,l.pitch);
      o.locked=false;return v->UnlockBox();}
    case ConstantGet:{if(!payload.empty()||a[0]>5)return D3DERR_INVALIDCALL;auto unit=(a[0]%3==2)?4u:16u;auto n=uint64_t(a[2])*unit;if(n>MaxPayload)return D3DERR_INVALIDCALL;HRESULT hr;
      switch(a[0]){case 0:hr=d->GetVertexShaderConstantF(a[1],reinterpret_cast<float*>(shared),a[2]);break;case 1:hr=d->GetVertexShaderConstantI(a[1],reinterpret_cast<int*>(shared),a[2]);break;case 2:hr=d->GetVertexShaderConstantB(a[1],reinterpret_cast<BOOL*>(shared),a[2]);break;
        case 3:hr=d->GetPixelShaderConstantF(a[1],reinterpret_cast<float*>(shared),a[2]);break;case 4:hr=d->GetPixelShaderConstantI(a[1],reinterpret_cast<int*>(shared),a[2]);break;default:hr=d->GetPixelShaderConstantB(a[1],reinterpret_cast<BOOL*>(shared),a[2]);break;}
      if(hr==S_OK)put(r,uint32_t(n));return hr;}

    case BufferLock:{auto it=objects.find(a[1]);if(!payload.empty()||it==objects.end()||(a[0]!=1&&a[0]!=2)||it->second.kind!=a[0]||it->second.locked)return D3DERR_INVALIDCALL;
      auto& o=it->second;if(a[2]>o.length||!a[3]||a[3]>o.length-a[2]||a[3]>MaxPayload)return D3DERR_INVALIDCALL;
      HRESULT hr=a[0]==1?static_cast<IDirect3DVertexBuffer9*>(o.ptr)->Lock(a[2],a[3],&o.bufferLock,a[4]):static_cast<IDirect3DIndexBuffer9*>(o.ptr)->Lock(a[2],a[3],&o.bufferLock,a[4]);
      if(FAILED(hr))return hr;if(!o.bufferLock){unlockBuffer(o);return E_FAIL;}
      o.locked=true;o.lockFlags=a[4];o.lockedBytes=a[3];
      // Never read write-only/discard/no-overwrite memory: those locks are for writes.
      DWORD usage=0;if(a[0]==1){D3DVERTEXBUFFER_DESC desc{};if(SUCCEEDED(static_cast<IDirect3DVertexBuffer9*>(o.ptr)->GetDesc(&desc)))usage=desc.Usage;}else{D3DINDEXBUFFER_DESC desc{};if(SUCCEEDED(static_cast<IDirect3DIndexBuffer9*>(o.ptr)->GetDesc(&desc)))usage=desc.Usage;}
      if((a[4]&(D3DLOCK_DISCARD|D3DLOCK_NOOVERWRITE))||(usage&D3DUSAGE_WRITEONLY))std::memset(shared,0,a[3]);else std::memcpy(shared,o.bufferLock,a[3]);put(r,a[3]);return S_OK;}
    case BufferUnlock:{auto it=objects.find(a[1]);if(it==objects.end()||(a[0]!=1&&a[0]!=2)||it->second.kind!=a[0]||!it->second.locked)return D3DERR_INVALIDCALL;
      auto& o=it->second;bool readOnly=(o.lockFlags&D3DLOCK_READONLY)!=0;if(payload.size()!=(readOnly?0:o.lockedBytes)){cleanupLock(o);return D3DERR_INVALIDCALL;}
      if(!readOnly)std::memcpy(o.bufferLock,payload.data(),o.lockedBytes);o.locked=false;o.bufferLock=nullptr;return unlockBuffer(o);}
