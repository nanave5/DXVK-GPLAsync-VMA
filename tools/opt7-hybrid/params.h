#pragma once
#include "wire.h"
#include <d3d9.h>
namespace hybrid {
inline PresentParams packParams(const D3DPRESENT_PARAMETERS& p) {
 return {p.BackBufferWidth,p.BackBufferHeight,uint32_t(p.BackBufferFormat),p.BackBufferCount,uint32_t(p.MultiSampleType),p.MultiSampleQuality,uint32_t(p.SwapEffect),uint32_t(uintptr_t(p.hDeviceWindow)),uint32_t(p.Windowed),uint32_t(p.EnableAutoDepthStencil),uint32_t(p.AutoDepthStencilFormat),p.Flags,p.FullScreen_RefreshRateInHz,p.PresentationInterval};
}
inline D3DPRESENT_PARAMETERS unpackParams(const PresentParams& p) {
 D3DPRESENT_PARAMETERS v{};v.BackBufferWidth=p.width;v.BackBufferHeight=p.height;v.BackBufferFormat=D3DFORMAT(p.format);v.BackBufferCount=p.count;v.MultiSampleType=D3DMULTISAMPLE_TYPE(p.multi);v.MultiSampleQuality=p.quality;v.SwapEffect=D3DSWAPEFFECT(p.swap);v.hDeviceWindow=reinterpret_cast<HWND>(uintptr_t(p.window));v.Windowed=BOOL(p.windowed);v.EnableAutoDepthStencil=BOOL(p.autoDepth);v.AutoDepthStencilFormat=D3DFORMAT(p.depth);v.Flags=p.flags;v.FullScreen_RefreshRateInHz=p.refresh;v.PresentationInterval=p.interval;return v;
}
}
