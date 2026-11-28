# Braids DSP port notes

- Keep upstream 16/32-bit conversions explicit: native `int` is 24 bits and
  native `long` is 48 bits. A normal C89 PC build passing is insufficient.
- Run `python build.py` after DSP changes; logs stay in this folder. It compares
  both PC and the actual compiled DSP against unchanged Braids C++ references.
- Keep `-fno-strength-reduce`; `-O` alone did not change these generated binaries.
- Motorola supports `__inline__`, as demonstrated in its SDK headers. Prefer it
  for small arithmetic helpers; keep strict C89 on the host with `ACH_HOST`.
- Signed `long >>` uses native arithmetic ASR on this target. Portable sign
  branches in every sample are unnecessary when DSP validation proves equivalence.
- Do not use `((long)(v<<16))>>16` to sign-extend low32 to long48: the compiler
  retains accumulator extension bits through the cast. It failed the actual DSP
  SAW_SWARM comparison, despite passing the host build.
- `high * 16777216L` called the general long multiply in this compiler; a shorter
  expression is not evidence of cheaper DSP code. Compare measured cycles.
- Inline assembly returning a raw long48 product passed stored-product checks but
  failed when consumed by a shifted long-to-int cast: GCC's normalizer selected
  A1 instead of A0. Use the canonical integer24 Q-format helpers in products.h:
  MPY/MAC, the required shift, and explicit `move #0,A0/B0` before the int result.
  The 4-model audio regression is required in addition to arithmetic unit fixtures.
- LUT pitch differences reach 8555054, slightly above signed24 maximum. The native
  interpolation helper uses MPYsu with unsigned24 difference and signed nibble;
  ordinary signed MPY would corrupt the top-octave table entries.
- Keep waveform folding inside SINE_TRIANGLE: it is part of that oscillator model,
  independent from the optional post-oscillator Braids shaper the user may drop.
- The principal build links swarm_advance_native.cln AND sine_kernel_native.cln.
  It does not link the experimental lmpy replacements. SIN/TRI kernels replace
  only their two sub-samples; sync/parameter interpolation/gain remain in C.
  Pass step>>1 exactly: replacing two half increments with one full increment
  changes the odd-increment case. Each folder output is ASR1 before addition.
- Division `uint32 / uint16` can use two exact uint24 divisions, high24 then low8.
  Its helper requires nonzero denominator <=65535. Independent fixtures cover
  512 boundary/random quotient cases in the same DSP executable.
- CSAW's first analog shape change calls upstream `Init()` after parameter setters,
  restoring pitch60 and analog timbre/color0 for that first block. Preserve this
  when comparing against the original macro oscillator.
- Upstream long multiplication has observable accumulator extension/CCR behavior
  on overflow48. Fast replacements must validate ABI, not only low48 product bits.
- Numerically matching oscillators alone do not establish real time with the
  common filter/envelope/audio/MIDI chain. Keep mean and worst block costs separate.
