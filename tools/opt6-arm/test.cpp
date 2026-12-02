#include "../../src/util/util_opt6_neon.h"
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <cstring>
int main() {
  std::array<unsigned char, 1024> src{}, dst{}, expected{};
  for (size_t i=0;i<src.size();++i) src[i]=static_cast<unsigned char>(i*31+7);
  for (size_t n=0;n<=512;++n) for (size_t o=0;o<16;++o) {
    dst.fill(0xa5); expected=dst;
    std::memcpy(expected.data()+o,src.data()+15-o,n);
    dxvk::opt6::copy(dst.data()+o,src.data()+15-o,n);
    assert(dst==expected);
  }
#if DXVK_OPT6_NEON
  float a[]={1,-2,3,-4}, b[]={2,4,-2,8}, out[4];
  dxvk::opt6::add4(out,a,b); for(int i=0;i<4;++i) assert(out[i]==a[i]+b[i]);
  dxvk::opt6::sub4(out,a,b); for(int i=0;i<4;++i) assert(out[i]==a[i]-b[i]);
  dxvk::opt6::mul4(out,a,b); for(int i=0;i<4;++i) assert(out[i]==a[i]*b[i]);
  dxvk::opt6::div4(out,a,b); for(int i=0;i<4;++i) assert(out[i]==a[i]/b[i]);
  dxvk::opt6::scale4(out,a,2); for(int i=0;i<4;++i) assert(out[i]==a[i]*2);
  dxvk::opt6::divScalar4(out,a,2); for(int i=0;i<4;++i) assert(out[i]==a[i]/2);
  a[0]=std::numeric_limits<float>::quiet_NaN(); a[1]=-0.f; a[2]=std::numeric_limits<float>::infinity();
  dxvk::opt6::clearNaN4(out,a); assert(out[0]==0 && !std::signbit(out[0]) && std::signbit(out[1]) && std::isinf(out[2]) && out[3]==a[3]);
#endif
}
