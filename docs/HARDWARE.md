# Interfaces and CFW architecture

These are functional interoperability notes, not proprietary implementation
listings. The addresses below apply only to the exact supported 5.2.0[6] image.

## Working hardware model

The user reports a DSPB56367AG150, three CY7C1049 SRAM chips and two S29AL016 Flash
chips. The 150 MHz marking is a speed grade, not a measured clock.
With an assumed 12 MHz EXTAL, PCTL `0x240022` implies 140 MHz; neither that actual
frequency nor external bus wiring/cache/wait states has been measured.
Chip capacities do not establish a contiguous DSP memory map.

P, X and Y are distinct internal spaces. External low-18-bit alias conflicts are
rejected by the build. Tests include P/X sharing with Y separate from reset, and
joined external spaces after initialization. An all-shared reset model is rejected:
the original resident's Y clear would erase its executing P code. These tests are
model evidence, not proof of the real SRAM wiring.

## Locally supplied firmware interfaces

| Interface | Functional contract used by our program |
| --- | --- |
| Resident initialization P:`000100` | Run once; clears internal code/data before our images are installed |
| MIDI service P:`40064D` | Pops an available byte to X:(R0), returns nonzero A1 on success |
| Front serial service P:`40069B` | Callable RTS routine; the preceding `40069A` RTI is not a function |
| Received contacts X:`4004A3` | Last front-panel serial input |
| ADC snapshot X:`4004C0` | Thirty words; wait for a full ADC rotation before initializing pickup |
| Display words X:`400483` / `400493` | Two resident buffers updated from our pixel/LED words |
| Port configuration P:`4005E4` | Surviving resident configuration entry after initialization |
| Audio route Port E7 then E6 | Enable DSP route, wait at least 50 ms, then enable the second line |

No implementation of these vendor routines is distributed. The local extractor
reads 23 load records at DSP ROM `D2C494` in component 1, based at `D10000`.
Records contain source, memory-space tag, destination and length. It validates
source/destination spans and overlaps before emitting ignored local blocks.

Our cold loader loads those blocks from the user's input, runs initialization,
then installs our code, BSS, tables and queues **after** the resident clears.
The original CRT remains; the main-entry pointer at `D25318` is redirected to our
loader. The packager checks the old pointer and every insertion word's erased
fill. Only this hook and validated fill are changed in component 1; compressed
components 0/2/3/4 are preserved exactly.

## Our scheduling and memory

- C voice and tables occupy audited external windows; hot native routines use
  internal P RAM. C and native stacks have independent guards.
- The pre-filter ring holds 128 PCM samples. Event patches travel with each
  24-sample block and apply before the common control/filter processing.
- The post-filter queue has eight blocks of four stereo frames. A short DMA ISR
  only drains it; C/Braids/UI/MIDI processing stays in the foreground.
- A block processes at most 32 MIDI bytes and one callback action. Overflow
  panics and clears parser status so a lost byte cannot corrupt running status.
- DSP `int` is 24 bits, `long` 48 bits. Braids' 16/32-bit conversions, overflow
  before shifts, pitch smoothing and RNG must remain explicit.
- Braids raw pitch at the nominal 48 kHz host rate is `MIDI note * 128 + 1536`.
  Its output enters the same Open303 external-input filter/envelope path.

The frozen `placed-stream` assembly and initialization JSON describe **our**
runtime. They eliminate any dependency on the historical private analysis bench.
The JSON includes our quantized Open303 coefficients/lookup tables and state,
not Eventide executable words. Linker-derived C addresses are substituted into
the templates on every current build.

## Controls

| Physical control, left to right | Function |
| --- | --- |
| Six top pots | Volume, cutoff, resonance, env amount, decay, accent |
| Four bottom pots | Family, param1, param2, external shaper OFF |
| Encoder | 303 saw/square; Braids CSAW, Saw/Square, Sine/Triangle, Saw Swarm |
| Param1 / Param2 | Fine / slide in 303; Timbre / Color in Braids |
| Left / center / right footswitch | Held note 36 normal / accented / panic |

ADC slots are `10,9,5,6,7,8,1,2,3,4`. Encoder selection uses four valid Gray
transitions per logical model step; reversals/bounce cancel partial movement.
The UI has seven 3 x 5 glyph cells across a 28 x 5 pixel area.

DIN MIDI: notes, note-off, velocity >=112 accent and overlapping-note slide.
Pitch bend updates the 303 pitch multiplier; Braids pitch currently follows notes.
CCs: 7 volume, 74 cutoff, 71 resonance, 73 env amount, 75 decay, 20 family,
21 model, 22 accent, 23/24 params, 25 shaper OFF.
Braids model IDs are 0, 2, 3 and 14. Encoder press/save are inactive.
No USB application MIDI, presets, internal sequencer, sustain pedal or Eventide effects.

## Starting another CFW

1. Keep the strict official-input check and container/overlap checks.
2. Replace the voice/model dispatcher and callbacks in
   `placed-stream/wrapper.c` and `panel-stream/runtime.c`, or implement a different
   foreground producer while keeping the short DMA contract.
3. Edit canonical ports in `achchid-target/braids-port`. The production voice uses
   the `placed-stream/snapshot` copy: update both and its SHA256 manifest deliberately.
   Do not edit only generated LOD/ASM files.
4. Update the reference tests for intentional behavior changes. Check full context,
   arithmetic, queues and actual packaged-image boot, not only a host render.
5. Rebuild with your local licensed inputs; test the exact candidate at low gain
   only after a separate decision. Keep official recovery materials locally.

The current exact Swarm comparisons cover raw oscillator PCM **before** the
common filter. They do not establish bit-exact floating-point filter equivalence,
physical timing, safe Flash programming, or recovery after a defective image.
