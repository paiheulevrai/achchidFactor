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

## Instruction-cache context

The old loader entered with SR.CE cleared, and both C bridge SR assignments
cleared it again. The native 303 oscillator does not execute the heavy external
Braids C loops, so a healthy 303 path did not establish sufficient Braids budget.

The loader still leaves CE clear while installing code and running the resident
initialization. Clearing CE at entry invalidates the cache; nothing fills it
while disabled. After all runtime images are loaded, it writes SR `080300`
and waits three NOP cycles before any program-space transfer. The boot bridge
retains that cache and interrupt-mask state. The runtime bridge uses SR `080300` for setup and
`080000` during C, restoring its caller's saved SR afterward. No cache toggle
or flush is added per audio block, and arithmetic modes, queue sizes, oscillator
math and external-memory wait-state registers are unchanged.

These are DSP56300 Family Manual Rev. 5 sections 8.2, 8.5 and 8.6.2 constraints:
cache-control instructions require CE enabled and three cycles after changing
it; program-space transfers also require a three-instruction separation.
Enabling the cache changes the internal RAM/cache partition, so this is not a
generic recipe for code occupying the cache's program-RAM window. Our loader
already rejects internal P destinations at or above `001C00`, leaving that
window unused.

The packaged-image regression fails at the old C entry with CE clear. It checks
CE at initialization/runtime C entries and at opcode fetches, including inside
aggregated DO loops and interrupts, alongside the existing audio, MIDI and memory tests.
The emulator does not model physical cache-hit/miss costs; passing these checks
does not prove that the hardware starvation is fixed. No bus wait states or
burst mode are shortened or enabled speculatively.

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

## Audio starvation diagnostics

The foreground panel service snapshots the existing native counters X:`532`
(output queue empty) and X:`512` (PCM queue empty). Neither audio ISR nor
oscillator arithmetic is changed. While both snapshots are zero the usual
model/parameter display remains. After a nonzero snapshot, the display reads
`OxxxPxx`: output starvation events, then PCM starvation events.
The displayed numbers saturate at 999 and 99 rather than wrapping decimal digits.
The underlying counters remain modulo 24 bits and reset on reboot, not on panic
or a model change.

The Overload LED means an output starvation was observed; Signal means a PCM
starvation was observed. In this build those LEDs are diagnostics, not audio
level meters. A healthy display without a fault overlay means both snapshots
are zero; it is not proof of correct audio or of uninterrupted DMA servicing.
Known physical display/LED glitches may make a hardware result inconclusive.
Controls, MIDI and model selection remain active behind a fault overlay.

Packaged-image tests inject counter values and check both the rendered pixels
and serialized rows, including `O007P03` and saturated `O999P99`.
A separate sensitivity test uses a deliberately smaller, hypothetical budget
of 1000 cycles/slot instead of 1458: actual simulated output starvation must
show `O999P00` and only the Overload LED. This is not a measurement of SRAM wait
states, clocks or available DSP time on the pedal.
The display runs at its existing cadence; formatting a fault adds foreground
work, so this diagnostic is not timing-neutral. No new audio interrupts are added.

Hardware result for diagnostic `85eac170` (user report): the counter stays
stable in 303; switching to Braids immediately lights Peak and eventually
shows `O999P00`. This confirms output queue starvation, without an observed
PCM starvation.

On 2026-11-30 the user reported successfully installing cache-enabled candidate
`10801017` (full SHA256 in the build documentation), retaining the same diagnostics:
303 sounds normal, all four Braids models produce clean sound, Peak stays off,
and no starvation overlay appears. No artifacts were observed on the settings
tried. The earlier report of silence was followed by explicit confirmation that
both families work; its cause was not established.

This is a user-reported listening/indicator result, not an instrumented timing
measurement, exhaustive parameter sweep or long-duration test. No physical
clock, cache speedup factor or remaining CPU margin has been measured.
Build-time validation/provenance JSON remains unchanged: its hardware flags
describe the offline build, before this manual installation and listening test.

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
