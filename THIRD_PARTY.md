# Third-party notices

The root MIT license covers our original code, not a third party's rights.

| Component | Author / source | License | Use |
| --- | --- | --- | --- |
| Open303 | Robin Schmidt, [Open303](https://github.com/RobinSchmidt/Open303) | [MIT](licenses/Open303.txt) | 303 reference, derived controls/filter and wavetables |
| Braids / stmlib | Emilie Gillet, [eurorack](https://github.com/pichenettes/eurorack) | [MIT](licenses/Mutable.txt), source notices | Oscillator ports, derived tables and original C++ reference |
| Tracker-origin helpers | ChipNomad and paiheulevrai | [MIT](licenses/ChooChooTracker.txt) | Host voice/interface groundwork |
| DSP56300 emulator | [dsp56300 contributors](https://github.com/dsp56300/dsp56300) | [GPL v3](licenses/DSP56300.md) | Local interpreter and tests only |

The emulator-derived
[`timers_synchronized.cpp`](pitchfactor-analysis/achchid-prototype/braids-resident/placed-stream/timers_synchronized.cpp)
and [`emulator.patch`](scripts/emulator.patch) remain **GPL-3.0-only**, not MIT.
Emulator subdependencies retain their upstream licenses; they are fetched into
ignored local directories, not bundled into our source release or CFW.

Revisions are pinned in [dependencies.json](scripts/dependencies.json).
[open303.patch](scripts/open303.patch) preserves the existing project's MinGW
compatibility, explicit trigger/slide/release/external-input interface and 20 Hz
cutoff floor. The isolated wavetable bounds fix is applied by the table builder.
These Open303 adaptations are disclosed; they are not described as an unchanged
Open303 reference. The Braids oscillator C++ implementation is used unchanged.

The Motorola/Chameleon-compatible DSP compiler, assembler, linker and libraries
are **not distributed**. Supply a toolchain you are entitled to use.
Neither that toolchain nor Eventide firmware is covered by this project's MIT license.

Eventide product names identify compatibility only. No Eventide logos, manuals,
fonts, installers, proprietary code or firmware images are included.
