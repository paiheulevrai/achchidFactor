# aChChid Factor

Independent, experimental synthesizer CFW for the Eventide PitchFactor DSP56367:
303 saw/square, four Braids models, shared filter/envelopes, DIN MIDI and physical UI.
This project is not affiliated with or endorsed by Eventide.

**Sources only. No Eventide firmware, disassembly, proprietary SDK, updater,
hardware capture or flashable image is distributed here.**
The local build uses an official firmware image and DSP toolchain supplied by
the user. Its resulting BAM still contains Eventide components and must not be
uploaded to this repository or redistributed as part of this source release.

## Start here

- [Build and test from a clean checkout](docs/BUILD.md).
- [Hardware interfaces, architecture and how to make your own CFW](docs/HARDWARE.md).
- [European interoperability framework and publication boundaries](docs/INTEROPERABILITY.fr.md).
- [Licenses and upstream sources](THIRD_PARTY.md).

Our original code is [MIT licensed](LICENSE); third-party licenses are preserved.
The emulator-derived timer test code and emulator patch remain GPL-3.0-only.
These tools are separate from the synthesizer code.

## Current milestone

SAW_SWARM now preserves Braids' high-pitch smoothing and render clamp. Its seven
increments and SVF coefficient are cached only while the effective pitch, Timbre
and Color remain identical; phase, strike, sync, RNG and audio state are never cached.

Validation of the local candidate:

- 6,144 original trajectory samples per Braids model match the C++ reference.
- 49,152 additional Swarm samples match on host and actual Motorola-compiled DSP,
  covering boundaries, repeated controls, strike, sync and smoothing.
- 98,280 Swarm PCM samples match unchanged Braids C++ during the packaged-BAM
  MIDI/UI stress test: 103,200 frames, 582/582 MIDI bytes, no PCM/output underruns.
- Four original-CRT boot cases preserve the 303/UI/MIDI checks and memory guards.

These are emulator results, not a proof of physical timing or listening quality.
The preceding sounding hardware image has working 303 controls and normal/accented
MIDI notes according to the user. CSAW crackles at some settings, and LED/display
glitches remain unresolved.
USB application MIDI, presets and an internal sequencer are not implemented.

The user subsequently reported successfully flashing the `d546d40e` Swarm
candidate, but all four Braids models still have audible artifacts; 303 is clean.
A direct recording shows repeated brief drops toward zero in Sine/Triangle.
The user then flashed diagnostic `85eac170`: the counter stays stable in 303,
but Braids immediately lights Peak and continuously reaches `O999P00`.
This confirms output queue starvation on hardware; no PCM starvation was observed.
The diagnostic exposes the existing starvation counters as
[`OxxxPxx` and fault LEDs](docs/HARDWARE.md#audio-starvation-diagnostics);
it changes neither oscillator arithmetic nor the audio ISR.

The current revision fixes a concrete execution-context difference: the cold
loader enables the instruction cache after loading program memory, and the C
bridges retain SR.CE rather than clearing it. Braids does its heavy work in
external program memory; 303 uses the native oscillator path.
Packaged-image tests check CE during masked initialization and interruptible
runtime execution. The emulator does not establish a physical cache speedup.
On 2026-11-30 the user reported installing cache-enabled candidate `10801017`:
303 sounds normal, all four Braids models produce clean sound, Peak stays off,
and no starvation overlay appears. No artifacts were observed on the settings
tried. This supports the cache-context fix on hardware, not an exhaustive
parameter sweep, long-duration validation or a measured CPU margin.

## Source layout

The historical folder names are retained to keep the validated build small:

- [`achchid-target`](pitchfactor-analysis/achchid-target): C89 synth, MIDI, panel,
  fixed-point controls, host/DSP tests and table generators.
- [`braids-port`](pitchfactor-analysis/achchid-target/braids-port): canonical Braids
  ports and C++ reference comparison.
- [`panel-stream`](pitchfactor-analysis/achchid-prototype/braids-resident/panel-stream):
  current foreground UI/audio/MIDI integration and release tests.
- [`placed-stream`](pitchfactor-analysis/achchid-prototype/braids-resident/placed-stream):
  our native assembly templates, address anchors, coefficient initialization,
  voice snapshot, cold loader and container packager.
- [`scripts`](scripts): public build driver, pinned open dependencies and publication audit.

The checked-in initialization JSON, fixtures and tables are our runtime data or
MIT-licensed Open303/Braids-derived data, **not extracted Eventide code**.
Resident driver blocks are extracted afresh from the user's local input and ignored by Git.

Publication uses a default-deny file allowlist. New source files must be explicitly
allowed and reviewed. Never force-add local firmware, build products or private captures.
