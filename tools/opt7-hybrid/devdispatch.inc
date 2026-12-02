case M_TestCooperativeLevel: return d->TestCooperativeLevel();
case M_EvictManagedResources: return d->EvictManagedResources();
case M_BeginScene: return d->BeginScene();
case M_EndScene: return d->EndScene();
case M_SetRenderState: return d->SetRenderState(D3DRENDERSTATETYPE(a[1]),DWORD(a[2]));
case M_SetTextureStageState: return d->SetTextureStageState(DWORD(a[1]),D3DTEXTURESTAGESTATETYPE(a[2]),DWORD(a[3]));
case M_SetSamplerState: return d->SetSamplerState(DWORD(a[1]),D3DSAMPLERSTATETYPE(a[2]),DWORD(a[3]));
case M_SetCurrentTexturePalette: return d->SetCurrentTexturePalette(UINT(a[1]));
case M_SetSoftwareVertexProcessing: return d->SetSoftwareVertexProcessing(BOOL(a[1]));
case M_DrawPrimitive: return d->DrawPrimitive(D3DPRIMITIVETYPE(a[1]),UINT(a[2]),UINT(a[3]));
case M_DrawIndexedPrimitive: return d->DrawIndexedPrimitive(D3DPRIMITIVETYPE(a[1]),INT(a[2]),UINT(a[3]),UINT(a[4]),UINT(a[5]),UINT(a[6]));
case M_SetFVF: return d->SetFVF(DWORD(a[1]));
case M_SetStreamSourceFreq: return d->SetStreamSourceFreq(UINT(a[1]),UINT(a[2]));
case M_LightEnable: return d->LightEnable(DWORD(a[1]),BOOL(a[2]));
case M_DeletePatch: return d->DeletePatch(UINT(a[1]));
case M_SetDialogBoxMode: return d->SetDialogBoxMode(BOOL(a[1]));
case M_GetDeviceCaps: { D3DCAPS9 v{}; auto hr=d->GetDeviceCaps(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetDisplayMode: { D3DDISPLAYMODE v{}; auto hr=d->GetDisplayMode(UINT(a[1]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetRasterStatus: { D3DRASTER_STATUS v{}; auto hr=d->GetRasterStatus(UINT(a[1]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetTransform: { D3DMATRIX v{}; auto hr=d->GetTransform(D3DTRANSFORMSTATETYPE(a[1]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetViewport: { D3DVIEWPORT9 v{}; auto hr=d->GetViewport(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetMaterial: { D3DMATERIAL9 v{}; auto hr=d->GetMaterial(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetLight: { D3DLIGHT9 v{}; auto hr=d->GetLight(DWORD(a[1]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetLightEnable: { BOOL v{}; auto hr=d->GetLightEnable(DWORD(a[1]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetRenderState: { DWORD v{}; auto hr=d->GetRenderState(D3DRENDERSTATETYPE(a[1]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetClipStatus: { D3DCLIPSTATUS9 v{}; auto hr=d->GetClipStatus(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetTextureStageState: { DWORD v{}; auto hr=d->GetTextureStageState(DWORD(a[1]),D3DTEXTURESTAGESTATETYPE(a[2]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetSamplerState: { DWORD v{}; auto hr=d->GetSamplerState(DWORD(a[1]),D3DSAMPLERSTATETYPE(a[2]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_ValidateDevice: { DWORD v{}; auto hr=d->ValidateDevice(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetCurrentTexturePalette: { UINT v{}; auto hr=d->GetCurrentTexturePalette(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetScissorRect: { RECT v{}; auto hr=d->GetScissorRect(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetFVF: { DWORD v{}; auto hr=d->GetFVF(&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_GetStreamSourceFreq: { UINT v{}; auto hr=d->GetStreamSourceFreq(UINT(a[1]),&v); if(SUCCEEDED(hr))put(r,v);return hr; }
case M_SetTransform: { if(payload.size()!=sizeof(D3DMATRIX))return D3DERR_INVALIDCALL; D3DMATRIX v{};std::memcpy(&v,payload.data(),sizeof(v));return d->SetTransform(D3DTRANSFORMSTATETYPE(a[1]),&v); }
case M_MultiplyTransform: { if(payload.size()!=sizeof(D3DMATRIX))return D3DERR_INVALIDCALL; D3DMATRIX v{};std::memcpy(&v,payload.data(),sizeof(v));return d->MultiplyTransform(D3DTRANSFORMSTATETYPE(a[1]),&v); }
case M_SetViewport: { if(payload.size()!=sizeof(D3DVIEWPORT9))return D3DERR_INVALIDCALL; D3DVIEWPORT9 v{};std::memcpy(&v,payload.data(),sizeof(v));return d->SetViewport(&v); }
case M_SetMaterial: { if(payload.size()!=sizeof(D3DMATERIAL9))return D3DERR_INVALIDCALL; D3DMATERIAL9 v{};std::memcpy(&v,payload.data(),sizeof(v));return d->SetMaterial(&v); }
case M_SetLight: { if(payload.size()!=sizeof(D3DLIGHT9))return D3DERR_INVALIDCALL; D3DLIGHT9 v{};std::memcpy(&v,payload.data(),sizeof(v));return d->SetLight(DWORD(a[1]),&v); }
case M_SetClipStatus: { if(payload.size()!=sizeof(D3DCLIPSTATUS9))return D3DERR_INVALIDCALL; D3DCLIPSTATUS9 v{};std::memcpy(&v,payload.data(),sizeof(v));return d->SetClipStatus(&v); }
case M_SetScissorRect: { if(payload.size()!=sizeof(RECT))return D3DERR_INVALIDCALL; RECT v{};std::memcpy(&v,payload.data(),sizeof(v));return d->SetScissorRect(&v); }
case M_SetVertexShaderConstantF: { if(payload.size()!=uint64_t(a[2])*16)return D3DERR_INVALIDCALL; return d->SetVertexShaderConstantF(UINT(a[1]),reinterpret_cast<const float*>(payload.data()),UINT(a[2])); }
case M_SetVertexShaderConstantI: { if(payload.size()!=uint64_t(a[2])*16)return D3DERR_INVALIDCALL; return d->SetVertexShaderConstantI(UINT(a[1]),reinterpret_cast<const int*>(payload.data()),UINT(a[2])); }
case M_SetVertexShaderConstantB: { if(payload.size()!=uint64_t(a[2])*4)return D3DERR_INVALIDCALL; return d->SetVertexShaderConstantB(UINT(a[1]),reinterpret_cast<const BOOL*>(payload.data()),UINT(a[2])); }
case M_SetPixelShaderConstantF: { if(payload.size()!=uint64_t(a[2])*16)return D3DERR_INVALIDCALL; return d->SetPixelShaderConstantF(UINT(a[1]),reinterpret_cast<const float*>(payload.data()),UINT(a[2])); }
case M_SetPixelShaderConstantI: { if(payload.size()!=uint64_t(a[2])*16)return D3DERR_INVALIDCALL; return d->SetPixelShaderConstantI(UINT(a[1]),reinterpret_cast<const int*>(payload.data()),UINT(a[2])); }
case M_SetPixelShaderConstantB: { if(payload.size()!=uint64_t(a[2])*4)return D3DERR_INVALIDCALL; return d->SetPixelShaderConstantB(UINT(a[1]),reinterpret_cast<const BOOL*>(payload.data()),UINT(a[2])); }
