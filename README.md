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
glitches remain unresolved. The new Swarm candidate has **not been flashed**.
USB application MIDI, presets and an internal sequencer are not implemented.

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
