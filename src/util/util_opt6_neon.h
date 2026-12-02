#pragma once
#include <stddef.h>
#if defined(__clang__) && (defined(__aarch64__) || defined(__arm64ec__) || defined(_M_ARM64EC) || defined(_M_ARM64))
#define DXVK_OPT6_NEON 1
#define DXVK_OPT6_NEON_STATUS "enabled"
#include <arm_neon.h>
#else
#define DXVK_OPT6_NEON 0
#define DXVK_OPT6_NEON_STATUS "disabled"
#include <string.h>
#endif

namespace dxvk::opt6 {
  // Only for existing non-overlapping memcpy sites. Do not overread, and
  // leave large copies to the platform CRT, which may be faster.
  inline void copy(void* dst, const void* src, size_t size) {
    if (!size) return;
#if DXVK_OPT6_NEON
    auto* d = static_cast<unsigned char*>(dst);
    auto* s = static_cast<const unsigned char*>(src);
    if (size >= 16 && size <= 256) {
      while (size >= 16) {
        vst1q_u8(d, vld1q_u8(s));
        d += 16; s += 16; size -= 16;
      }
      if (size) __builtin_memcpy(d, s, size);
      return;
    }
    __builtin_memcpy(dst, src, size);
#else
    ::memcpy(dst, src, size);
#endif
  }
#if DXVK_OPT6_NEON
  inline void add4(float* out, const float* a, const float* b) {
    vst1q_f32(out, vaddq_f32(vld1q_f32(a), vld1q_f32(b)));
  }
  inline void sub4(float* out, const float* a, const float* b) {
    vst1q_f32(out, vsubq_f32(vld1q_f32(a), vld1q_f32(b)));
  }
  inline void mul4(float* out, const float* a, const float* b) {
    vst1q_f32(out, vmulq_f32(vld1q_f32(a), vld1q_f32(b)));
  }
  inline void scale4(float* out, const float* a, float b) {
    vst1q_f32(out, vmulq_n_f32(vld1q_f32(a), b));
  }
  inline void div4(float* out, const float* a, const float* b) {
    vst1q_f32(out, vdivq_f32(vld1q_f32(a), vld1q_f32(b)));
  }
  inline void divScalar4(float* out, const float* a, float b) {
    vst1q_f32(out, vdivq_f32(vld1q_f32(a), vdupq_n_f32(b)));
  }
  inline void clearNaN4(float* out, const float* a) {
    const auto v = vld1q_f32(a);
    vst1q_f32(out, vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(v), vceqq_f32(v, v))));
  }
#endif
}
