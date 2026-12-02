#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace hybrid {
// Verify a PE32+ DLL with nonzero CHPE metadata in its load config.
inline bool arm64ecDll(const uint8_t* p,size_t n) {
  auto span=[&](uint64_t off,uint64_t len){return off<=n && len<=n-off;};
  auto u16=[&](uint64_t o){uint16_t v=0;if(span(o,2))std::memcpy(&v,p+o,2);return v;};
  auto u32=[&](uint64_t o){uint32_t v=0;if(span(o,4))std::memcpy(&v,p+o,4);return v;};
  auto u64=[&](uint64_t o){uint64_t v=0;if(span(o,8))std::memcpy(&v,p+o,8);return v;};
  if(!p||!span(0,64)||u16(0)!=0x5a4d)return false;
  uint64_t pe=u32(60), opt=pe+24; if(!span(pe,24)||u32(pe)!=0x4550)return false;
  auto machine=u16(pe+4); if(machine!=0x8664&&machine!=0xa641)return false;
  if(!(u16(pe+22)&0x2000))return false;
  auto optSize=u16(pe+20); if(optSize<200||!span(opt,optSize)||u16(opt)!=0x20b||u32(opt+108)<=10)return false;
  uint32_t rva=u32(opt+192), size=u32(opt+196); if(!rva||size<208)return false;
  uint64_t sec=opt+optSize; auto count=u16(pe+6); if(!span(sec,uint64_t(count)*40))return false;
  for(unsigned i=0;i<count;i++) {
    auto s=sec+40*i; uint32_t va=u32(s+12),rawSize=u32(s+16),raw=u32(s+20);
    if(rva>=va&&uint64_t(rva-va)+208<=rawSize) {
      uint64_t o=uint64_t(raw)+rva-va;
      if(span(o,208)&&u32(o)>=208&&u64(o+200))return true;
    }
  }return false;
}
}
