#pragma once
#include "batch.h"
namespace hybrid {
// Single producer (frontend mutex), single consumer (native device thread).
// Monotonic uint32_t byte counters wrap naturally; capacity is < 2^31.
constexpr uint32_t AsyncCapacity=32u*1024u*1024u;
constexpr uint32_t AsyncControlBytes=192;
constexpr uint32_t MappingBytes=MaxPayload+AsyncControlBytes+AsyncCapacity;
constexpr uint32_t asyncRecordSize(uint32_t bytes){return (uint32_t(sizeof(BatchEntry))+bytes+7u)&~7u;}
inline bool asyncEligible(uint32_t op,uint32_t method){
  // No output data, resource creation, Lock/readback or presentation.
  // Releases are ordered in the same FIFO; DevRelease is a barrier.
  return batchable(op,method)||op==ResUpload||op==TexUpload||op==TexUpdate||op==SurfaceBind||
    op==ResRelease||op==BufferUnlock||op==SurfaceUnlock||op==VolumeUnlock||
    op==BlockAction||(op==SurfaceAction&&(method==0||method==3||method==4))||
    (op==DevCall&&(method==M_BeginScene||method==M_EndScene));
}
inline bool asyncEntryValid(const BatchEntry& e){
  if(!asyncEligible(e.op,e.args[0])||e.bytes>MaxPayload)return false;
  switch(e.op){case DevCall:case ResBind:case ShaderBind:case TexBind:case DeclBind:case TexUpdate:case SurfaceBind:case ResRelease:case BlockAction:return !e.bytes;default:return true;}
}
inline uint32_t asyncUsed(uint32_t write,uint32_t read){return write-read;}
inline void ringWrite(uint8_t* ring,uint32_t pos,const void* src,uint32_t bytes){
  if(!bytes)return;
  auto off=pos&(AsyncCapacity-1);auto first=bytes<AsyncCapacity-off?bytes:AsyncCapacity-off;
  std::memcpy(ring+off,src,first);if(bytes>first)std::memcpy(ring,static_cast<const uint8_t*>(src)+first,bytes-first);
}
inline void ringRead(const uint8_t* ring,uint32_t pos,void* dst,uint32_t bytes){
  if(!bytes)return;
  auto off=pos&(AsyncCapacity-1);auto first=bytes<AsyncCapacity-off?bytes:AsyncCapacity-off;
  std::memcpy(dst,ring+off,first);if(bytes>first)std::memcpy(static_cast<uint8_t*>(dst)+first,ring,bytes-first);
}
inline bool asyncPeek(const uint8_t* ring,uint32_t read,uint32_t write,BatchEntry& entry){
  auto used=asyncUsed(write,read);
  if(used>AsyncCapacity||used<sizeof(entry)||(read&7u)||(write&7u))return false;
  ringRead(ring,read,&entry,sizeof(entry));
  return asyncEntryValid(entry)&&asyncRecordSize(entry.bytes)<=used;
}
}
