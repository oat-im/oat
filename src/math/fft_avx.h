// src/math/fft_avx.h - the kernels built for AVX2 and AVX-512, each in a unit
// of its own (src/oat_math_avx2.cpp, src/oat_math_avx512.cpp) so that only
// those two are compiled with the instruction set on. Called after a look at
// what the processor has.
#pragma once

namespace oat::math {

enum class FftStage : u8;

void fft_stage_avx2(f32* d, const f32* w, u32 n, FftStage stage);
void fft_stage_avx512(f32* d, const f32* w, u32 n, FftStage stage);

} // namespace oat::math
