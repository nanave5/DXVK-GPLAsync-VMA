#pragma once
#include "devops.h"
namespace hybrid {
constexpr uint32_t BatchLimit=256*1024, BatchCommands=256;
struct BatchEntry {uint32_t op,args[8],bytes;};
static_assert(sizeof(BatchEntry)==40);
inline uint32_t batchPadded(uint32_t n){return (n+3u)&~3u;}
// Only commands with no return payload and no resource lifetime changes.
inline bool batchable(uint32_t op,uint32_t method){
  switch(op){
  case DevCall:return method==M_SetRenderState||method==M_SetTextureStageState||method==M_SetSamplerState||method==M_SetFVF||method==M_SetStreamSourceFreq||method==M_LightEnable||method==M_DrawPrimitive||method==M_DrawIndexedPrimitive;
  case DevData:return validDeviceMethod(op,method);
  case ResBind:case ShaderBind:case TexBind:case DeclBind:case DevClear:case DevDrawUP:case IndexedUP:return true;
  default:return false;
  }
}
inline bool batchEntryValid(const BatchEntry& e){
  if(!batchable(e.op,e.args[0])||e.bytes>BatchLimit-sizeof(e))return false;
  switch(e.op){case DevCall:case ResBind:case ShaderBind:case TexBind:case DeclBind:return !e.bytes;default:return true;}
}
// Validate all framing before executing any native command. No nested batches.
// A separate second pass avoids partially executing malformed messages.
template<class F> bool walkBatch(PayloadView v,uint32_t count,F fn){
  if(!count||count>BatchCommands||v.size()>BatchLimit)return false;
  size_t off=0;
  for(uint32_t i=0;i<count;i++){
    if(v.size()-off<sizeof(BatchEntry))return false;
    BatchEntry e{};std::memcpy(&e,v.data()+off,sizeof(e));off+=sizeof(e);
    if(!batchEntryValid(e)||batchPadded(e.bytes)>v.size()-off)return false;
    if(!fn(i,e,PayloadView{v.data()+off,e.bytes}))return false;
    off+=batchPadded(e.bytes);
  }
  return off==v.size();
}
inline bool validateBatch(PayloadView v,uint32_t count){return walkBatch(v,count,[](uint32_t,const BatchEntry&,PayloadView){return true;});}
struct BatchResult {uint32_t executed,failedIndex;};
static_assert(sizeof(BatchResult)==8);
}
