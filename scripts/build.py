"""Build locally from licensed inputs; never flash or publish an output."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT / "pitchfactor-analysis"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sdk", type=Path, required=True,
                    help="Licensed dsp56303 directory containing tools, include and lib")
parser.add_argument("--firmware", type=Path, help="User-supplied official 5.2.0[6] BAM")
parser.add_argument("--units-only", action="store_true",
                    help="Run our DSP/host unit tests without an Eventide image")
args = parser.parse_args()
if os.name != "nt":
    parser.error("This build driver currently supports Windows/MinGW only.")
if not args.units_only and args.firmware is None:
    parser.error("--firmware is required unless --units-only is selected.")
sdk = args.sdk.resolve()
for name in ("g563c.exe", "asm56300.exe", "dsplnk.exe", "cldlod.exe"):
    if not (sdk / name).is_file():
        parser.error(f"Missing licensed SDK tool: {sdk / name}")
env = os.environ.copy()
env["ACHCHID_DSP_SDK"] = str(sdk)
env["PATH"] = r"C:\msys64\mingw64\bin;" + env["PATH"]


def run(command, cwd=ROOT):
    print("RUN " + " ".join(map(str, command)), flush=True)
    subprocess.run(list(map(str, command)), cwd=cwd, env=env, check=True)


dependencies = json.loads((ROOT / "scripts/dependencies.json").read_text())
for name, dependency in dependencies.items():
    destination = ROOT / dependency["directory"]
    if not destination.exists():
        destination.parent.mkdir(parents=True, exist_ok=True)
        run(["git", "clone", "--filter=blob:none", "--no-checkout",
             dependency["url"], destination])
        run(["git", "checkout", "--detach", dependency["commit"]], destination)
    actual = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=destination,
                                     text=True).strip()
    if actual != dependency["commit"]:
        raise SystemExit(f"{name}: unexpected revision {actual}; do not silently update dependencies")

for name, filename in (("dsp56300", "emulator.patch"), ("open303", "open303.patch")):
    patch = ROOT / "scripts" / filename
    destination = ROOT / dependencies[name]["directory"]
    if patch.read_text().startswith("diff --git"):
        already_applied = subprocess.run(["git", "apply", "--ignore-space-change", "--reverse", "--check", str(patch)],
                                         cwd=destination, stdout=subprocess.PIPE,
                                         stderr=subprocess.PIPE).returncode == 0
        if not already_applied:
            run(["git", "apply", "--ignore-space-change", "--check", patch], destination)
            run(["git", "apply", "--ignore-space-change", patch], destination)

emulator = ANALYSIS / "dsp56300"
run(["git", "submodule", "update", "--init", "source/asmjit"], emulator)
run(["git", "submodule", "update", "--init", "stmlib"],
    ROOT / dependencies["mutable"]["directory"])
run(["cmake", "-S", emulator, "-B", ANALYSIS / "emulator-build-win", "-G", "Ninja",
     "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/gcc.exe",
     "-DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe",
     "-DCMAKE_MAKE_PROGRAM=C:/msys64/mingw64/bin/ninja.exe",
     "-DDSP56300_DEBUGGER=OFF", "-DDSP56K_FORCE_INTERPRETER=ON",
     "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
     "-DCMAKE_CXX_FLAGS=-fconstexpr-loop-limit=10000000 -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A000005"])
run(["cmake", "--build", ANALYSIS / "emulator-build-win", "--target",
     "dsp56kEmu", "dsp56kDisassemble", "-j", "4"])

target = ANALYSIS / "achchid-target"
run([sys.executable, target / "braids-port/build.py"])
run([sys.executable, target / "native-events/build.py"])
if args.units_only:
    run([sys.executable, target / "build_panel.py"])
    print("PASS: our host/DSP unit tests; no Eventide firmware required or accessed.")
    raise SystemExit(0)

firmware = args.firmware.resolve()
data = firmware.read_bytes()
expected = "9fab4fa00238de1f143dfc519645f45f5062aebb759c430682e94353ca367455"
if hashlib.sha256(data).hexdigest() != expected:
    raise SystemExit("Unsupported official image: only the exact tested PitchFactor 5.2.0[6] is accepted")
local_image = ANALYSIS / "PitchFactor_5.2.0[6].bam"
if local_image.resolve() != firmware:
    shutil.copyfile(firmware, local_image)
run([sys.executable, ANALYSIS / "inspect_bam.py", local_image, "--self-test",
     "--out", ANALYSIS / "PitchFactor_5.2.0[6].bam.components"])
run([sys.executable, ANALYSIS / "extract_resident.py"])
run([sys.executable, target / "build_oscillator.py"])
panel = ANALYSIS / "achchid-prototype/braids-resident/panel-stream"
run([sys.executable, panel / "release.py"])
run([sys.executable, ROOT / "scripts/audit_publication.py"])
print("LOCAL ONLY: " + str(panel / "candidate/aChChid-PitchFactor-lab.bam"))
print("Do not upload this BAM or its extracted components: they contain Eventide firmware.")
