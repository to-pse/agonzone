# SPDX-License-Identifier: GPL-3.0-or-later
"""Run a preserved ADL probe against a matching binary and map."""

import argparse
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
# Recorded 0.2.0 UART (including audio packets) or console + session CSV.
REFERENCE = {
    "normal": "3772cd0f9be51b60fa9957ee2177d027fe3051816b8693e4309c62fbac16b471",
    "diagstats": "ba06f83b5fccd22abc6b989981062614c686481d473d6d1418fae1516af902b5",
    "direct": "ca5691428104008f441e2b1fe1d24666e1b217460f17df3b5b0a6d9d9e634d26",
    "shortdiagstats": "61e28c551349e992b9db37ec6f09189a6b196866193adf53f0d946cc65f2c2e6",
    "shortdirectstats": "d6ad94d7a7f246b0dc36be038136372d0f21788f732feb108ec4711c38ddd723",
}


def compile_probe(source, exe, library, binary=None):
    env = os.environ.copy()
    if binary:
        # Generate constants only for this probe, from this build's link map.
        symbols = re.findall(
            r"^\s*0x([0-9a-f]+)\s+_(\w+)$", binary.with_suffix(".map").read_text(), re.M
        )
        addresses = {name: addr for addr, name in symbols}
        required = sorted(set(re.findall(r"sym::(\w+)", source.read_text())))
        defs = "".join(f"pub const {key}: u32 = 0x{addresses[key]};\n" for key in required)
        path = exe.with_suffix(".rs")
        path.write_text("#[allow(non_upper_case_globals)] mod sym {\n" + defs + "}\n")
        env["ADL_SYMBOLS"] = str(path)
    subprocess.run(
        ["rustc", "--edition=2021", "-O", "--extern", f"ez80={library}", source, "-o", exe],
        check=True,
        env=env,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("case", choices=["startup", "format", *REFERENCE])
    parser.add_argument("--ez80", type=Path, required=True, help="path to libez80.rlib")
    parser.add_argument("--build-root", type=Path, default=ROOT)
    parser.add_argument("--fixture", type=Path, default=HERE / "fixture/bin/fixture.bin")
    parser.add_argument("--work", type=Path, default=ROOT / ".tool-work/adl")
    parser.add_argument(
        "--check-reference", action="store_true", help="require the 0.2.0 capture digest"
    )
    args = parser.parse_args()
    if not __debug__ or (args.check_reference and args.case not in REFERENCE):
        parser.error("Enable assertions; --check-reference is for PLAY and report captures only.")
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    if args.case == "startup":
        compile_probe(HERE / "trace.rs", work / "trace", args.ez80)
        header = (ROOT / "include/version.h").read_text()
        version = re.search(r'#define AGONZONE_RELEASE "([^"]+)"', header)[1]
        subprocess.run(
            [sys.executable, HERE / "startup.py", work, args.build_root, args.fixture, version],
            check=True,
        )
        return

    probe = "format" if args.case == "format" else "play"
    captures = []
    audio = []
    for variant, folder in [("release", "bin"), ("development", "bin-development")]:
        binary = args.build_root / folder / "agonzone.bin"
        exe = work / f"{variant}-{probe}"
        compile_probe(HERE / f"{probe}.rs", exe, args.ez80, binary)
        print(variant, args.case, flush=True)
        if probe == "format":
            subprocess.run([exe, binary], check=True)
            continue
        suffix = "out" if args.case.startswith("short") else "uart"
        path = work / f"{variant}-{args.case}.{suffix}"
        sound = path.with_suffix(".audio")
        subprocess.run([exe, binary, args.case, path, sound], check=True)
        captures.append(path.read_bytes())
        audio.append(sound.read_bytes())
    if captures:
        assert audio[0] and audio[0] == audio[1], "Missing or different audio packets"
        assert captures[0] == captures[1], "Release and Development captures differ"
        digest = hashlib.sha256(captures[0]).hexdigest()
        print("Matching captures:", digest)
        if args.check_reference:
            assert digest == REFERENCE[args.case], "Capture differs from 0.2.0"


if __name__ == "__main__":
    main()
