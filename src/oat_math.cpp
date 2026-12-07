// Unity build of oat_math.
#include <oat/oat.h>
#include <oat/math.h>

#include <cmath>

#if OAT_MATH_AVX && defined(_MSC_VER) && !defined(__clang__)
#  include <intrin.h> // __cpuidex, _xgetbv
#endif

#include "math/simd.h"

#include "math/fft_avx.h"
#include "math/fft_kernels.h"

#include "math/signal.cpp"
