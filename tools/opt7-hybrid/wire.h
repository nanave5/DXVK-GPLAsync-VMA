#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <type_traits>

namespace hybrid {
constexpr uint32_t Magic = 0x374b5644; // DVK7, little endian
constexpr uint32_t Version = 5;
enum Op : uint32_t { Hello=1, Count, Identifier, ModeCount, EnumMode, DisplayMode,
  DeviceType, DeviceFormat, MultiSample, DepthMatch, FormatConversion, Caps, Stop, DevCreate, DevRelease, DevReset, DevPresent, DevClear, DevDrawUP,
  ResCreate, ResRelease, ResUpload, ResBind, ShaderCreate, ShaderBind,
  DevCall, DevGet, DevData, TexCreate, TexInfo, TexUpload, TexBind, TexUpdate, SurfaceCreate, SurfaceGet, SurfaceBind, SurfaceAction, SurfaceLock, SurfaceUnlock, DeclCreate, DeclGet, DeclBind, BlockCreate, BlockAction, QueryCreate, QueryAction, IndexedUP, SwapCreate, SwapGet, SwapAction, ExtraTexCreate, ExtraTexInfo, VolumeGet, VolumeInfo, VolumeLock, VolumeUnlock, ConstantGet, BufferLock, BufferUnlock, ApiEx, DeviceEx, DeviceExtra, BoundGet, ObjectInfo, ContainerGet, Batch, LastOp };
constexpr uint32_t MaxPayload=16u*1024u*1024u;
struct PayloadView { const uint8_t* ptr; size_t bytes; const uint8_t* data() const {return ptr;} size_t size() const {return bytes;} bool empty() const {return !bytes;} };
enum ExApi : uint32_t { ExModeCount, ExEnumMode, ExDisplayMode, ExLuid };
enum ExDevice : uint32_t { ExPresent, ExReset, ExGetPriority, ExSetPriority, ExVBlank, ExSetLatency, ExGetLatency, ExCheckState, ExDisplay, ExRenderTarget, ExOffscreen, ExDepth, ExKernel, ExCompose, ExResidency };
enum ExtraDevice : uint32_t { ExtraClipSet, ExtraClipGet, ExtraPaletteSet, ExtraPaletteGet, ExtraSoftwareVP, ExtraNPatchSet, ExtraNPatchGet, ExtraCursorSet, ExtraCursorPos, ExtraCursorShow, ExtraGammaSet, ExtraGammaGet, ExtraProcessVertices, ExtraRectPatch, ExtraTriPatch };
struct BoundResult { uint32_t id,kind,offset,stride; };
static_assert(sizeof(BoundResult)==16);
struct DisplayModeResult { uint32_t mode[6]; uint32_t rotation; };
static_assert(sizeof(DisplayModeResult)==28);
struct RectPair { int32_t src[4], dst[4]; uint32_t mask; };
static_assert(sizeof(RectPair)==36);
inline uint64_t vertexCount(uint32_t type,uint32_t count);
inline uint64_t indexedBytes(uint32_t type,uint32_t count,uint32_t vertices,uint32_t stride,uint32_t indexSize) {
  uint64_t n=vertexCount(type,count);
  if(!n||!vertices||!stride||(indexSize!=2&&indexSize!=4)||uint64_t(vertices)*stride>MaxPayload||n*indexSize>MaxPayload)return 0;
  uint64_t total=uint64_t(vertices)*stride+n*indexSize;return total<=MaxPayload?total:0;
}
struct Request { uint32_t magic=Magic, version=Version, op=0, serial=0; uint32_t args[8]{}; uint32_t bytes=0; };
struct Response { uint32_t magic=Magic, version=Version, serial=0, status=0, size=0; uint8_t data[2048]{}; };
// No native pointers in the protocol, even for Win32 HWNDs (32 significant bits).
struct PresentParams { uint32_t width,height,format,count,multi,quality,swap,window,windowed,autoDepth,depth,flags,refresh,interval; };
static_assert(sizeof(PresentParams)==56);
inline bool payloadSize(uint64_t n) {return n<=MaxPayload;}
inline uint64_t vertexCount(uint32_t type,uint32_t count) {
  switch(type){case 1:return count;case 2:return uint64_t(count)*2;case 3:return uint64_t(count)+1;case 4:return uint64_t(count)*3;case 5:case 6:return uint64_t(count)+2;default:return 0;}
}
// Full mip uploads only. D3DFORMAT values are fixed on the wire.
struct TextureLayout { uint32_t pitch=0,rows=0; };
inline TextureLayout textureLayout(uint32_t format,uint32_t width,uint32_t height) {
  if(!width||!height)return {};
  uint64_t pitch=0,rows=height;
  switch(format){
  case 20:pitch=uint64_t(width)*3;break; // R8G8B8
  case 21:case 22:case 31:case 32:case 33:case 34:case 35:case 62:case 63:case 64:case 67:case 82:case 84:case 112:case 114:case 119:pitch=uint64_t(width)*4;break;
  case 23:case 24:case 25:case 26:case 29:case 30:case 40:case 51:case 60:case 61:case 70:case 81:case 111:case 117:pitch=uint64_t(width)*2;break;
  case 27:case 28:case 41:case 50:case 52:case 85:pitch=width;break;
  case 36:case 110:case 113:case 115:pitch=uint64_t(width)*8;break;
  case 116:pitch=uint64_t(width)*16;break;
  case 0x31545844:case 0x31495441:pitch=((uint64_t(width)+3)/4)*8;rows=(uint64_t(height)+3)/4;break; // DXT1
  case 0x32545844:case 0x33545844:case 0x34545844:case 0x35545844:case 0x32495441:pitch=((uint64_t(width)+3)/4)*16;rows=(uint64_t(height)+3)/4;break;
  default:return {};
  }
  if(pitch>MaxPayload||rows>MaxPayload/pitch)return {};
  return {uint32_t(pitch),uint32_t(rows)};
}
// Both architectures compute the same tight layout. BC rectangles must begin
// on block boundaries; only the final right/bottom edges may be unaligned.
inline TextureLayout regionLayout(uint32_t format,uint32_t width,uint32_t height,int32_t left,int32_t top,int32_t right,int32_t bottom){
  if(left<0||top<0||right<=left||bottom<=top||uint32_t(right)>width||uint32_t(bottom)>height)return {};
  bool block=format==0x31545844||format==0x32545844||format==0x33545844||format==0x34545844||format==0x35545844||format==0x31495441||format==0x32495441;
  if(block&&((left%4)||(top%4)||(right%4&&uint32_t(right)!=width)||(bottom%4&&uint32_t(bottom)!=height)))return {};
  return textureLayout(format,uint32_t(right-left),uint32_t(bottom-top));
}
struct AdapterId {
  char driver[512], description[512], deviceName[32];
  uint32_t versionLow, versionHigh, vendor, device, subSys, revision;
  uint8_t guid[16]; uint32_t whql;
};
static_assert(sizeof(Request)==52 && sizeof(Response)==2068 && sizeof(AdapterId)==1100);
inline bool valid(const Request& r) { return r.magic==Magic && r.version==Version && r.serial && r.op>=Hello && r.op<LastOp && r.bytes<=MaxPayload; }
inline bool valid(const Request& q, const Response& r) { return r.magic==Magic && r.version==Version && r.serial==q.serial && r.size<=sizeof(r.data); }
template<class T> void put(Response& r, const T& v) {
  static_assert(std::is_trivially_copyable_v<T> && sizeof(T)<=sizeof(r.data));
  std::memcpy(r.data,&v,sizeof(T)); r.size=sizeof(T);
}
template<class T> bool get(const Response& r,T& v) {
  static_assert(std::is_trivially_copyable_v<T>);
  if (r.size!=sizeof(T)) return false;
  std::memcpy(&v,r.data,sizeof(T)); return true;
}
}
