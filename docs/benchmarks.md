# Measurements

Compile time, the container benchmarks and the Fourier transform, with the machines, compilers and what was not compared.

## Compile time

Measured with `tools/compile_time.py` (Clang `-ftime-trace`, fastest of several runs, `-O0`) on an Apple Silicon MacBook Pro with Apple clang 21.

| Translation unit | Time |
| --- | ---: |
| `#include <oat/oat.h>` only | 84 ms |
| `<vector>`, `<unordered_map>`, `<string>`, `<algorithm>` only | 174 ms |
| The same four from EASTL only | 88 ms |
| oat: every container instantiated for 20 element types | 324 ms |
| std: the equivalent code (`bench/compile_time/std_instantiate.cpp`) | 3,190 ms |

Including the headers is cheap for all three; the difference is in what each instantiation costs, which is where a game's build time goes. With oat in a precompiled header the include cost disappears as well. There is no EASTL version of the instantiation probe, so that comparison is not made here.

Read the 10x as the upper end, not as a typical figure. The probe is written to stress instantiation, and its std side uses some of the heaviest templates in the library for each of the 20 types: `std::deque`, `std::stable_sort`, `unique_ptr` and three unordered containers. A game that mostly uses `std::vector` would see a smaller gap. On CI the same probe measured 6x on Linux with both GCC and Clang, and 11x on macOS.

CI fails if the oat probe gets more than 20% slower than its recorded baseline. Because runners differ in speed from run to run, what is recorded and compared is the oat probe's time divided by the std probe's time in the same run.

## Benchmarks

`bench/bench.cpp`, nanoseconds per element, best of 7 runs after a warm-up, one million `u64`. Same machine and compiler as the compile-time table; EASTL 3.27.01. Run them yourself:

```
cmake -S . -B build/bench -G Ninja -DCMAKE_BUILD_TYPE=Release -DOAT_BUILD_BENCH=ON
cmake --build build/bench --target oat_bench_O0 oat_bench_O2
./build/bench/bench/oat_bench_O0 && ./build/bench/bench/oat_bench_O2
```

Benchmark code built with `-O0` (a debug build of the game):

| benchmark | oat | std | EASTL |
| --- | ---: | ---: | ---: |
| push 1M u64 | 2.80 | 21.47 | 13.46 |
| iterate 1M u64 | 0.60 | 2.53 | 0.59 |
| map insert 1M u64 -> u64 | 47.23 | 251.71 | 188.20 |
| map find 1M (all hits) | 43.82 | 96.97 | 58.26 |
| sort 1M u64 | 90.03 | 100.35 | 105.96 |

Benchmark code built with `-O2`:

| benchmark | oat | std | EASTL |
| --- | ---: | ---: | ---: |
| push 1M u64 | 0.60 | 0.32 | 0.35 |
| iterate 1M u64 | 0.07 | 0.07 | 0.07 |
| map insert 1M u64 -> u64 | 24.50 | 103.81 | 68.25 |
| map find 1M (all hits) | 6.64 | 10.65 | 9.32 |
| sort 1M u64 | 39.38 | 40.15 | 40.35 |

Reading these:

- In a debug build oat is several times faster than `std` at pushing and at map work, because the growth and rehash code is in the always-optimized library.
- The map is faster in both builds: one flat allocation instead of a node per entry.
- **`push` without `reserve` is slower than `std` and EASTL at `-O2`**, by well under a nanosecond per element. Run to run it varies between about 0.6 and 1.2 ns. Calling `reserve` first removes the difference.
- Sorting and iterating are a wash at `-O2`.

### The Fourier transform

Microseconds for one in-place transform of n complex `f32` (the mean of a forward and an inverse one, best of 7 runs), built with `-O3`.

Apple M4 Pro, Apple clang 21, against vDSP (`vDSP_fft_zip`) from Accelerate:

| n | oat (NEON) | oat, plain kernels | vDSP |
| ---: | ---: | ---: | ---: |
| 256 | 0.23 | 0.53 | 0.12 |
| 1,024 | 1.0 | 2.8 | 0.6 |
| 4,096 | 4.6 | 13.4 | 2.2 |
| 65,536 | 108 | 316 | 49 |
| 1,048,576 | 2,180 | 6,430 | 1,490 |

vDSP is 1.5 to 2.2 times faster. Its kernels on this processor are written by hand for SME2 and its matrix register, sixteen floats to a row, where NEON has four to a register. oat has no SME2 kernels: vector code of the ordinary kind, run in SME's streaming mode, measured 2 to 14 times slower than NEON on this machine. Both give the same values, within 2.4e-5 of the transform computed in `f64` at n = 4,096.

Xeon Gold 6154, GCC 12, each width of kernel on the same processor, against pocketfft as numpy 1.24 (`f64`) and scipy 1.10 (`f32`) call it, which adds the cost of a Python call to the small sizes:

| n | AVX-512 | AVX2 | SSE2 | plain kernels | numpy.fft | scipy.fft |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 0.41 | 0.60 | 0.69 | 2.1 | 3.4 | 5.5 |
| 1,024 | 1.8 | 2.5 | 3.2 | 11.3 | 9.7 | 10.8 |
| 4,096 | 8.7 | 12.9 | 15.1 | 58 | 39 | 45 |
| 65,536 | 191 | 270 | 312 | 1,334 | 1,622 | 911 |
| 1,048,576 | 5,170 | 6,120 | 6,930 | 28,200 | 38,500 | 21,200 |

Core i9-11900F, GCC 15, against FFTW 3.3.10 with a measured plan. Only its double-precision build was on the machine, so FFTW moves twice the bytes and fits half as many values in a register; its `f32` build would be faster than this column:

| n | AVX-512 | AVX2 | SSE2 | plain kernels | FFTW (`f64`) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 0.23 | 0.30 | 0.33 | 1.1 | 0.32 |
| 1,024 | 0.90 | 1.3 | 1.5 | 5.6 | 1.3 |
| 4,096 | 4.4 | 6.2 | 7.4 | 28.7 | 8.0 |
| 65,536 | 104 | 133 | 155 | 552 | 211 |
| 1,048,576 | 2,530 | 2,890 | 3,250 | 9,510 | 8,450 |

Not compared: FFTW in single precision, KissFFT and PFFFT, none of which were on these machines.

Building it: on that Xeon `src/oat_math.cpp` takes 1.2 s at `-O3`, most of it `<complex>` and `<cmath>`, and the AVX2 and AVX-512 units 0.4 s each, alongside it. They get their vectors from the compiler's own vector types on GCC and Clang, so `<immintrin.h>`, which alone costs 0.4 s there, is read only by MSVC.

[Back to the README](../README.md)
