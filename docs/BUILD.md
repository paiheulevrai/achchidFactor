# Local build

## Prerequisites

The validated driver currently supports **Windows**, Python 3.10+, Git, CMake,
Ninja and MinGW GCC/G++ in `C:\msys64\mingw64\bin`.
It fetches pinned open-source dependencies; an initial Internet connection is required.

Supply independently:

1. A lawfully obtained Motorola DSP56300 toolchain compatible with the tested
   Chameleon `dsp56303` layout: `g563c.exe`, `asm56300.exe`, `dsplnk.exe`,
   `cldlod.exe`, `include` and `lib`. Do not copy it into the repository.
2. For a full CFW build, the exact official **PitchFactor 5.2.0[6]** BAM:
   SHA256 `9fab4fa00238de1f143dfc519645f45f5062aebb759c430682e94353ca367455`.
   Obtain it through legitimate channels, such as
   [Eventide's downloads](https://www.eventideaudio.com/downloads/?product=PitchFactor).
   Other images are rejected, not patched speculatively.

No updater, vendor toolchain or official image is provided here.

## Full build and validation

From the repository root, PowerShell:

```powershell
python .\scripts\build.py `
  --sdk 'C:\licensed-tools\dsp56303' `
  --firmware 'C:\local-inputs\PitchFactor_5.2.0[6].bam'
```

The script:

1. Checks the SDK and pinned dependency revisions, applies the disclosed patches,
   and builds the interpreter locally.
2. Runs the host/Motorola DSP Braids reference and native event tests.
3. Checks the supplied official image, extracts its resident load records **locally**,
   and generates Open303 wavetables.
4. Compiles our voice, UI and native routines, checks RAM overlaps/aliases, builds
   a compressed cold loader, and patches only the validated component-1 hook/fill.
5. Tests the actual packaged component from the original CRT, including long
   exact Swarm comparison, four boot/memory variants and a negative alias case.

Output, **local only**:

```text
pitchfactor-analysis\achchid-prototype\braids-resident\panel-stream\candidate\aChChid-PitchFactor-lab.bam
```

The candidate's manifest and `validation-results.json` are beside it. Log hashes
are bound to the candidate hash. The current cache-enabled candidate with audio
starvation diagnostics is 788,625 bytes, SHA256
`10801017b3561864c824df9e8ced80fe2e0f3e5e730aca274a82b0ee3d359097`.
The preceding diagnostic was 788,618 bytes, SHA256
`85eac17094917d9d8a5e7aae4ffd7428d5f9ba16c27301e7704aeb23f26cf654`;
its hardware test confirmed output starvation in Braids (`O999P00`, Peak),
with 303 stable. The earlier `d546d40e...01e16a` also had Braids artifacts.
On 2026-11-30 the user reported a successful flash of the cache-enabled successor:
303 normal, all four Braids models sounding clean, Peak off and no starvation
overlay on the settings tried. Long-duration and exhaustive tests remain open.
The generated validation/provenance fields marked `hardware_tested=false`
describe the offline build; this later user report does not rewrite those proofs.
See
[cache context](HARDWARE.md#instruction-cache-context) and
[counter interpretation](HARDWARE.md#audio-starvation-diagnostics).
Builds with modified sources/toolchains need their own validation; a matching
version label is not a matching image.

**Do not publish the generated BAM, component binaries, extracted residents,
SDK, generated loader files or raw logs.** The BAM contains preserved proprietary
components even though our new code is open source.

## Tests without Eventide firmware

```powershell
python .\scripts\build.py --sdk 'C:\licensed-tools\dsp56303' --units-only
```

This runs our Braids, native events and panel host/DSP suites, without reading an
Eventide image. It still needs the locally supplied DSP toolchain.
The source `-fno-strength-reduce` flag is mandatory: the old compiler otherwise
miscompiles MIDI note/accent array shifts.

## Publication check

```powershell
python .\scripts\audit_publication.py --self-test
python .\scripts\audit_publication.py
git add -A
python .\scripts\audit_publication.py --staged
```

The default-deny allowlist excludes all inputs and outputs. The audit checks
allowlisted text files, obvious secret/private-path patterns and existing Git
history. It is a mechanical guard, **not** a copyright or legal clearance engine.
Review provenance and license notices before adding a new file.

No build/test script opens the pedal or programs Flash. Any hardware transfer
requires a separate, informed decision and an official updater obtained separately.
Successful emulation does not guarantee recovery from a bad image.
