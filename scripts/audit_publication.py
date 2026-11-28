"""Mechanical publication checks; not a substitute for provenance/legal review."""
import argparse
import re
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--staged", action="store_true", help="Inspect index contents, not working files")
parser.add_argument("--self-test", action="store_true", help="Test publication refusal cases")
args = parser.parse_args()
allowed = {line[2:] for line in (ROOT / ".gitignore").read_text().splitlines()
           if line.startswith("!/")}
forbidden = re.compile(
    r"(?i)(\.(bam|bin|syx|exe|dll|cld|cln|lod|pdf|png|gpr|gzf)$|"
    r"disassembly|(^|/)(archives|resident-memory|startup-memory|updater-extracted)/)")
secrets = re.compile(
    rb"(gh[pousr]_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,}|"
    rb"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----|C:[\\/]+Users[\\/]+)")


def check(name, data):
    if name not in allowed or forbidden.search(name):
        raise SystemExit("Publication refused: path is not an approved source: " + name)
    if b"\0" in data or secrets.search(data):
        raise SystemExit("Publication refused: binary, secret or private path in " + name)
    data.decode("utf8")

if args.self_test:
    check("README.md", b"Independent source documentation")
    for name, data in (
        ("private.bam", b"text disguised as firmware"),
        ("README.md", b"binary\0payload"),
        ("README.md", b"ghp_" + b"x" * 40),
        ("README.md", b"C:" + b"\\Users\\" + b"example"),
    ):
        try:
            check(name, data)
        except SystemExit:
            continue
        raise AssertionError("Publication guard accepted a forbidden case")
    print("PASS: disallowed path, binary, token and private path rejected.")
    raise SystemExit(0)

for row in subprocess.check_output(["git", "ls-files", "--stage", "-z"], cwd=ROOT).decode().split("\0"):
    if row and row.split()[0] not in ("100644", "100755"):
        raise SystemExit("Publication refused: symlink or submodule in index: " + row)

command = ["git", "ls-files", "--cached", "-z"]
if not args.staged:
    command += ["--others", "--exclude-standard"]
names = set(filter(None, subprocess.check_output(command, cwd=ROOT).decode().split("\0")))
for name in sorted(names):
    if name not in allowed:
        raise SystemExit("Publication refused: path is not an approved source: " + name)
    data = (subprocess.check_output(["git", "show", ":" + name], cwd=ROOT)
            if args.staged else (ROOT / name).read_bytes())
    check(name, data)

has_head = subprocess.run(["git", "rev-parse", "--verify", "--quiet", "HEAD"],
                          cwd=ROOT, stdout=subprocess.PIPE).returncode == 0
if has_head:
    objects = subprocess.check_output(["git", "rev-list", "--objects", "--all"],
                                      cwd=ROOT, text=True).splitlines()
    for row in objects:
        sha, separator, name = row.partition(" ")
        if not separator:
            continue
        kind = subprocess.check_output(["git", "cat-file", "-t", sha],
                                        cwd=ROOT, text=True).strip()
        if kind == "blob":
            check(name, subprocess.check_output(["git", "cat-file", "blob", sha], cwd=ROOT))
print(f"PASS: {len(names)} allowlisted text sources; index/working tree and existing history checked.")
