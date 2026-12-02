#pragma once
 #include "wire.h"
namespace hybrid { enum DevMethod : unsigned { M_TestCooperativeLevel, M_EvictManagedResources, M_BeginScene, M_EndScene, M_SetRenderState, M_SetTextureStageState, M_SetSamplerState, M_SetCurrentTexturePalette, M_SetSoftwareVertexProcessing, M_DrawPrimitive, M_DrawIndexedPrimitive, M_SetFVF, M_SetStreamSourceFreq, M_LightEnable, M_DeletePatch, M_SetDialogBoxMode, M_GetDeviceCaps, M_GetDisplayMode, M_GetRasterStatus, M_GetTransform, M_GetViewport, M_GetMaterial, M_GetLight, M_GetLightEnable, M_GetRenderState, M_GetClipStatus, M_GetTextureStageState, M_GetSamplerState, M_ValidateDevice, M_GetCurrentTexturePalette, M_GetScissorRect, M_GetFVF, M_GetStreamSourceFreq, M_SetTransform, M_MultiplyTransform, M_SetViewport, M_SetMaterial, M_SetLight, M_SetClipStatus, M_SetScissorRect, M_SetVertexShaderConstantF, M_SetVertexShaderConstantI, M_SetVertexShaderConstantB, M_SetPixelShaderConstantF, M_SetPixelShaderConstantI, M_SetPixelShaderConstantB };
inline bool validDeviceMethod(uint32_t op,uint32_t method) {
  if(op==DevCall)return method<=M_SetDialogBoxMode;
  if(op==DevGet)return method>=M_GetDeviceCaps&&method<=M_GetStreamSourceFreq;
  if(op==DevData)return method>=M_SetTransform&&method<=M_SetPixelShaderConstantB;
  return false;
}
// Bounded parser for SM2/3 instruction lengths; operand validation is DXVK's job.
template<class Word> size_t shaderTokenCount(const Word* p,size_t cap,unsigned kind){
  if(!p||!cap||(p[0]>>16)!=(kind==3?0xfffeu:0xffffu)||((p[0]>>8)&255)<2||((p[0]>>8)&255)>3)return 0;
  size_t i=1;while(i<cap){auto t=p[i];if(t==0x0000ffff)return i+1;size_t n=(t&0xffff)==0xfffe?((t>>16)&0x7fff):((t>>24)&15);if(n>=cap-i)return 0;i+=n+1;}return 0;
}
}
