#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <type_traits>

namespace hybrid {
constexpr uint32_t Magic = 0x374b5644; // DVK7, little endian
constexpr uint32_t Version = 2;
enum Op : uint32_t { Hello=1, Count, Identifier, ModeCount, EnumMode, DisplayMode,
  DeviceType, DeviceFormat, MultiSample, DepthMatch, FormatConversion, Caps, Stop, DevCreate, DevRelease, DevReset, DevPresent, DevClear, DevDrawUP,
  ResCreate, ResRelease, ResUpload, ResBind, ShaderCreate, ShaderBind,
  DevCall, DevGet, DevData, TexCreate, TexInfo, TexUpload, TexBind, TexUpdate, LastOp };
constexpr uint32_t MaxPayload=16u*1024u*1024u;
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
  case 21:case 22:case 31:case 32:case 33:case 34:case 35:pitch=uint64_t(width)*4;break;
  case 23:case 24:case 25:case 26:case 29:case 30:case 51:case 81:pitch=uint64_t(width)*2;break;
  case 27:case 28:case 50:pitch=width;break;
  case 0x31545844:pitch=((uint64_t(width)+3)/4)*8;rows=(uint64_t(height)+3)/4;break; // DXT1
  case 0x32545844:case 0x33545844:case 0x34545844:case 0x35545844:pitch=((uint64_t(width)+3)/4)*16;rows=(uint64_t(height)+3)/4;break;
  default:return {};
  }
  if(pitch>MaxPayload||rows>MaxPayload/pitch)return {};
  return {uint32_t(pitch),uint32_t(rows)};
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
