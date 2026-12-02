#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <type_traits>

namespace hybrid {
constexpr uint32_t Magic = 0x374b5644; // DVK7, little endian
constexpr uint32_t Version = 1;
enum Op : uint32_t { Hello=1, Count, Identifier, ModeCount, EnumMode, DisplayMode,
  DeviceType, DeviceFormat, MultiSample, DepthMatch, FormatConversion, Caps, Stop };
struct Request { uint32_t magic=Magic, version=Version, op=0, serial=0; uint32_t args[6]{}; };
struct Response { uint32_t magic=Magic, version=Version, serial=0, status=0, size=0; uint8_t data[2048]{}; };
struct AdapterId {
  char driver[512], description[512], deviceName[32];
  uint32_t versionLow, versionHigh, vendor, device, subSys, revision;
  uint8_t guid[16]; uint32_t whql;
};
static_assert(sizeof(Request)==40 && sizeof(Response)==2068 && sizeof(AdapterId)==1100);
inline bool valid(const Request& r) { return r.magic==Magic && r.version==Version && r.serial && r.op>=Hello && r.op<=Stop; }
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
