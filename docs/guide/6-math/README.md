# Signal math

Turn samples into a spectrum with `oat::math`: the Fourier transform, windows, decibels and bands, explained from zero.

You do not need any signal processing to start. The first chapter explains what a spectrum is and gets one out of a buffer of audio; the second covers radio (IQ) data and how the transform uses the processor's vector instructions; the third puts a live analyzer in the terminal.

## Chapters

<!-- chapters -->
1. [From samples to a spectrum](01-spectrum.md): Turn a buffer of samples into a spectrum with `Fft` and `spectrum`, and read off which frequencies are in it and how loud.
2. [IQ data, threads and vector widths](02-iq-and-simd.md): Analyse radio samples with `spectrum_iq`, run the transform forwards and back yourself, and know what makes an `Fft` fast.
3. [Project: a spectrum analyzer in the terminal](03-spectrum-analyzer.md): Build a live spectrum analyzer with a waterfall in the terminal from `spectrum`, `log_bands`, `peak_hold` and two chart calls.
<!-- /chapters -->
