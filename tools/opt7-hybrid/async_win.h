#pragma once
#include <windows.h>
#include "async_ring.h"
namespace hybrid {
// Win32 Interlocked operations provide cross-process ordering on both x86
// and ARM64EC; no std::atomic ABI is exposed across the architecture boundary.
struct alignas(64) AsyncControl {
  volatile LONG write=0; uint8_t pad1[60]{};
  volatile LONG read=0; uint8_t pad2[60]{};
  volatile LONG error=0; uint8_t pad3[60]{};
};
static_assert(sizeof(LONG)==4&&sizeof(AsyncControl)==AsyncControlBytes);
static_assert(offsetof(AsyncControl,read)==64&&offsetof(AsyncControl,error)==128);
inline uint32_t loadCounter(volatile LONG& v){return uint32_t(InterlockedCompareExchange(&v,0,0));}
inline void storeCounter(volatile LONG& v,uint32_t n){InterlockedExchange(&v,static_cast<LONG>(n));}
inline AsyncControl* asyncControl(uint8_t* mapping){return reinterpret_cast<AsyncControl*>(mapping+MaxPayload);}
inline uint8_t* asyncBytes(uint8_t* mapping){return mapping+MaxPayload+AsyncControlBytes;}
}
