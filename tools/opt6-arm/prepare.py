#!/usr/bin/env python3
"""Opt6 source integration. All anchors checked before writing any Opt6 changes."""
from pathlib import Path
import sys
root = Path(sys.argv[1]).resolve()
header = Path(__file__).with_name('util_opt6_neon.h').read_text()
updates = {}

def edit(file, replacements):
    p = root / file
    s = p.read_text()
    for old, new, count in replacements:
        if s.count(new) == count:
            continue
        if s.count(old) != count:
            raise SystemExit(f'Opt6: unexpected context in {file}: {old!r}; no Opt6 files changed')
        s = s.replace(old, new)
    updates[p] = s

def one(old,new): return old,new,1

def vector(old, op):
    return one(old, '#if DXVK_OPT6_NEON\n      if constexpr (std::is_same_v<T, float>) {\n        Vector4Base result;\n        opt6::'+op+'(result.data, data, '+('scalar' if op in ('scale4','divScalar4') else 'other.data')+');\n        return result;\n      }\n      #endif\n      '+old)

edit('src/util/util_vector.h', [
    one('#include "util_bit.h"', '#include "util_bit.h"\n#include "util_opt6_neon.h"'),
    vector('return {x + other.x, y + other.y, z + other.z, w + other.w};','add4'),
    vector('return {x - other.x, y - other.y, z - other.z, w - other.w};','sub4'),
    vector('return {scalar * x, scalar * y, scalar * z, scalar * w};','scale4'),
    vector('return {x / scalar, y / scalar, z / scalar, w / scalar};','divScalar4'),
    vector('Vector4Base result;\n      for (uint32_t i = 0; i < 4; i++)\n        result[i] = data[i] * other.data[i];\n      return result;','mul4'),
    vector('Vector4Base result;\n      for (uint32_t i = 0; i < 4; i++)\n        result[i] = data[i] / other.data[i];\n      return result;','div4'),
    one('    #else\n    for (int i = 0; i < 4; i++)\n      a[i] = std::isnan(a[i]) ? 0.0f : a[i];',
        '    #elif DXVK_OPT6_NEON\n    opt6::clearNaN4(a.data, a.data);\n    return a;\n    #else\n    for (int i = 0; i < 4; i++)\n      a[i] = std::isnan(a[i]) ? 0.0f : a[i];'),
])
# All matrix operators using Vector4 inherit its float SIMD paths.
# Only known non-overlapping texture repacking calls; preserve pitches/planes.
edit('src/dxvk/dxvk_util.cpp', [
    one('#include <cstring>','#include <cstring>\n#include "../util/util_opt6_neon.h"'),
    ('std::memcpy(dstData, srcData, bytesTotal);','opt6::copy(dstData, srcData, bytesTotal);',2),
    one('std::memcpy(\n            dstData + j * bytesPerRow,','opt6::copy(\n            dstData + j * bytesPerRow,'),
    one('std::memcpy(\n                dstData + j * dstRowPitch,','opt6::copy(\n                dstData + j * dstRowPitch,'),
])
edit('src/d3d9/d3d9_device.cpp', [
    one('#include "../util/util_bit.h"','#include "../util/util_bit.h"\n#include "../util/util_opt6_neon.h"'),
    one('std::memcpy(data + vertexBufferSize, pIndexData, indicesSize);','opt6::copy(data + vertexBufferSize, pIndexData, indicesSize);'),
    one('std::memcpy(data, src, copy.copyBufferLength);','opt6::copy(data, src, copy.copyBufferLength);'),
    one('std::memcpy(data + j * copy.copyElementSize, src + j * copy.copyElementStride, copy.copyElementSize);','opt6::copy(data + j * copy.copyElementSize, src + j * copy.copyElementStride, copy.copyElementSize);'),
    one('std::memcpy(data, src, iboUPBufferSize);','opt6::copy(data, src, iboUPBufferSize);'),
])
# This is the exact staging upload line in the prior Opt4 patch.
edit('src/d3d11/d3d11_context.cpp', [
    one('#include "d3d11_context.h"','#include "d3d11_context.h"\n#include "../util/util_opt6_neon.h"'),
    one('std::memcpy(stagingSlice.mapPtr(0), pSrcData, Length);','opt6::copy(stagingSlice.mapPtr(0), pSrcData, Length);'),
])
p = root / 'src/util/util_opt6_neon.h'
if p.exists() and p.read_text() != header:
    raise SystemExit(f'Opt6: conflicting {p}; no Opt6 files changed')
updates[p] = header
for p, s in updates.items():
    if not p.exists() or p.read_text() != s:
        p.write_text(s)
print('Opt6: NEON float vectors/matrices and selected vertex, texture and buffer copies integrated')
