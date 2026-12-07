// The AVX-512 kernels of oat_math: the one unit built with that instruction set
// on, and the only code in it is static or named for it. It includes
// base.h alone so that no inline function of oat is compiled here.
#include <oat/base.h>

#if !defined(__GNUC__) && !defined(OAT_SIMD_INTRINSICS)
#  define OAT_SIMD_INTRINSICS 1
#endif
#if defined(OAT_SIMD_INTRINSICS)
#  include <immintrin.h>
#endif

#define OAT_SIMD_AVX2 1
#define OAT_SIMD_AVX512 1
#include "math/simd.h"

#include "math/fft_avx.h"
#include "math/fft_kernels.h"

namespace oat::math {

void fft_stage_avx512(f32* d, const f32* w, u32 n, FftStage stage) {
  fft_stage<simd::F32x4, simd::F32x8, simd::F32x16>(d, w, n, stage);
}

} // namespace oat::math
