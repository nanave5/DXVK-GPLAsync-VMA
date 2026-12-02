#!/usr/bin/env python3
"""Apply narrowly scoped ARM64 optimizations; fail rather than guess context."""
import pathlib, sys
root = pathlib.Path(sys.argv[1]).resolve()
p = root / 'src/util/util_bit.h'
s = p.read_text()
old = '''  inline uint32_t popcnt(uint32_t n) {
    n = popcntStep(n, 0x55555555, 1);'''
new = '''  inline uint32_t popcnt(uint32_t n) {
    #if defined(DXVK_ARCH_ARM64) && defined(__clang__)
    return static_cast<uint32_t>(__builtin_popcount(n));
    #else
    n = popcntStep(n, 0x55555555, 1);'''
end = '''    n = popcntStep(n, 0x0000FFFF, 16);
    return n;
  }'''
endnew = '''    n = popcntStep(n, 0x0000FFFF, 16);
    return n;
    #endif
  }'''
anchor = '#include "util_likely.h"'
inc = '''#if defined(DXVK_ARCH_ARM64) && defined(__clang__)
#include <arm_neon.h>
#endif

'''
fallback = '''    #else
    return !std::memcmp(a, b, sizeof(T));
    #endif'''
neon = '''    #elif defined(DXVK_ARCH_ARM64) && defined(__clang__)
    const auto* ap = reinterpret_cast<const unsigned char*>(a);
    const auto* bp = reinterpret_cast<const unsigned char*>(b);
    size_t i = 0;
    for (; i + 16 <= sizeof(T); i += 16) {
      const auto diff = veorq_u8(vld1q_u8(ap + i), vld1q_u8(bp + i));
      if (vmaxvq_u8(diff) != 0)
        return false;
    }
    return std::memcmp(ap + i, bp + i, sizeof(T) - i) == 0;
    #else
    return !std::memcmp(a, b, sizeof(T));
    #endif'''
changes = [(old,new),(end,endnew),(anchor,inc+anchor),(fallback,neon)]
if all(b in s for _,b in changes):
    print('ARM optimizations already present'); sys.exit(0)
for a,b in changes:
    if s.count(a) != 1: raise SystemExit(f'Unexpected source in {p}: {a[:80]}')
    s = s.replace(a,b,1)
p.write_text(s)
print('ARM popcount / NEON comparison enabled; x86 unchanged')
