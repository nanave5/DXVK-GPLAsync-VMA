// Experimental transport only. No Vulkan handles, guest pointers or COM objects cross it.
#include <cstdint>
#include <cstdio>
#include <array>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
// Wire: magic 'DXH1', count u32, then count pairs of 16-byte keys.
// Reply: magic, count, then one byte per pair (1 equal, 0 different).
static uint32_t decode(const unsigned char* b) {
  return uint32_t(b[0]) | (uint32_t(b[1])<<8) | (uint32_t(b[2])<<16) | (uint32_t(b[3])<<24);
}
static bool same(const unsigned char* a, const unsigned char* b) {
  unsigned char diff=0;
  for (unsigned i=0;i<16;i++) diff |= a[i]^b[i];
  return diff==0;
}
int main() {
#ifdef _WIN32
  if (_setmode(_fileno(stdin), _O_BINARY)==-1 || _setmode(_fileno(stdout), _O_BINARY)==-1) return 1;
#endif
  constexpr uint32_t limit=4096;
  std::array<unsigned char,8> header{};
  std::array<unsigned char,32> pair{};
  std::array<unsigned char,limit> reply{};
  for (;;) {
    const auto n=std::fread(header.data(),1,header.size(),stdin);
    if (!n && std::feof(stdin)) return 0;
    if (n!=header.size() || decode(header.data())!=0x31485844u) return 2;
    const auto count=decode(header.data()+4);
    if (!count || count>limit) return 3;
    for (uint32_t i=0;i<count;i++) {
      if (std::fread(pair.data(),1,pair.size(),stdin)!=pair.size()) return 4;
      reply[i]=same(pair.data(),pair.data()+16);
    }
    if (std::fwrite(header.data(),1,header.size(),stdout)!=header.size() ||
        std::fwrite(reply.data(),1,count,stdout)!=count || std::fflush(stdout)) return 5;
  }
}
