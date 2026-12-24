# SPDX-License-Identifier: GPL-3.0-or-later
"""Run from the source root: python3 tools/check.py WORKDIR build|model|regression|host|native|syntax"""

import hashlib
import os
import pathlib
import re
import shutil
import subprocess
import sys

P = pathlib.Path
root = P(__file__).resolve().parent
if len(sys.argv) != 3 or P.cwd() != root.parent:
    sys.exit(__doc__)
work, action = sys.argv[1:]
version = re.search(r'#define AGONZONE_RELEASE "([\d.]+)"', P("include/version.h").read_text())[1]
base = P(work).resolve() / version
if not __debug__ or (
    root.parent in base.parents and root.parent / ".tool-work" not in base.parents
):
    sys.exit("Use .tool-work or an external work directory and enable Python assertions.")
base.mkdir(exist_ok=True, parents=True)
positions = [
    (0, 0),
    (110, 200),
    (-110, 220),
    (-500, 360),
    (0, 1000),
    (0, 1800),
    (400, -400),
    (-770, 204),
    (2500, -2500),
    (2500, 2500),
]
sweep_hash = "59f6936426e71c9866ba93b8d179da6034c6e8508bcb2003ad4824919208a75a"


def run(cmd, **args):
    p = subprocess.run(cmd, capture_output=True, **args)
    if p.returncode:
        (base / (action + ".err")).write_bytes(p.stderr + p.stdout)
        sys.exit(f"{action} failed, see {base}/{action}.err")
    return p.stdout


if action == "build":
    p = base / "target"
    p.mkdir()
    shutil.copytree("src", p / "src")
    shutil.copytree("include", p / "include", ignore=shutil.ignore_patterns("ez80math.h"))
    shutil.copy("Makefile", p)
    (p / "tools").mkdir()
    shutil.copy(root / "benchmark_build.py", p / "tools")
    # Resolve dependencies relative to the game, not the temporary target tree.
    runtime = P(os.environ.get("AGONRUNTIME_ADDON_DIR", "../agonruntime-addon")).resolve()
    math = P(os.environ.get("EZ80MATH_DIR", "../ez80math")).resolve()
    vec = P(os.environ.get("AGONVEC_DIR", "../agonvec")).resolve()
    make = ["make", "BUILD=development", f"AGONRUNTIME_ADDON_DIR={runtime}",
            f"EZ80MATH_DIR={math}", f"AGONVEC_DIR={vec}"]
    run(make + ["clean"], cwd=p)
    log = run(
        make + ["V=", "OPT=-O2", "PROFILE=0", "PROJECTION_TEST=0"], cwd=p
    )
    (base / "make.log").write_bytes(log)
    assert (
        b"-O2 " in log
        and b"-DAGONZONE_PROFILE" not in log
        and b"-DAGONZONE_PROJECTION_TEST" not in log
    )
    for d in ("bin-development", "obj-development"):
        (base / d).symlink_to(p / d)
    for obj in ("main", "wireframe"):
        (base / (obj + ".dis")).write_bytes(
            run(["ez80-none-elf-objdump", "-dr", base / "obj-development" / (obj + ".o")])
        )
    b = (base / "bin-development/agonzone.bin").read_bytes()
    assert (version + "-signed12").encode() in b
    print(version, len(b), hashlib.sha256(b).hexdigest())
elif action == "model":
    out = run([sys.executable, root / "model.py", base])
    (base / "model.log").write_bytes(out)
    b = (base / "tx.dat").read_bytes()
    assert (
        hashlib.sha256(b).hexdigest()
        == "2da921c5ed7f95b4fbdcb3f372e243945ead297bc431c8f61645faab0d4052ed"
    )
    assert b.count(b"\x19\x05") == 243
    print(
        out.splitlines()[0].decode(),
        out.splitlines()[1].decode(),
        out.splitlines()[2].split(b"runtime")[0].decode(),
    )
elif action == "native":
    # Compare selected linked ADL frames (N=32) with the verified host stream.
    frames = (base / "sweep.dat").read_bytes()
    assert hashlib.sha256(frames).hexdigest() == sweep_hash
    cmd = [sys.executable, root / "model.py", base]
    with (base / "native.log").open("wb") as log:
        log.write(run(cmd + ["native"]))
        pos = 0
        for index in range(len(positions) * 256):
            n = int.from_bytes(frames[pos : pos + 4], "little")
            pos += 4
            x, z = positions[index // 256]
            yaw = index % 256
            if (index // 256, yaw) in ((1, 32), (2, 249), (5, 128), (7, 223), (9, 160)):
                scene = base / "scene.dat"
                scene.unlink(missing_ok=True)
                log.write(run(cmd + ["scene", str(x), str(z), str(yaw)]))
                assert scene.read_bytes() == frames[pos : pos + n], (x, z, yaw)
            pos += n
    print("ADL native and scene checks PASS")
elif action in ("host", "regression", "syntax"):
    flags = [
        "cc",
        "-std=c99",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-O2",
        "-fsanitize=undefined",
        "-fno-sanitize-recover=all",
        "-Iinclude",
        "-DAGONZONE_FAST_CLIP",
        "-DAGONZONE_FAST_PROJECTION",
    ]
    if action == "regression":
        run(flags + ["src/wireframe.c", "tests/projection.c", "-o", base / "regression"])
        run([base / "regression"])
        print("projection PASS")
        sys.exit(0)
    body = P("src/mesh_draw.inc").read_text()
    # Instrument the host copy only. Check both endpoints of every interior edge
    # by checking every vertex against the original near and viewport limits.
    marker = "transformed+=n;"
    assert body.count(marker) == 1
    stats = "++objects; edge_count+=pyramid?8:12;"
    if "inside" in body:
        stats += """if(inside) {
            ++inner_objects; inner_v+=n; inner_e+=pyramid?8:12;
            for(unsigned k=0;k<n;k++) assert(v[k].z>=16 && code(p[k])==0);
        }"""
    body = body.replace(marker, marker + stats)
    # Optional control run: keep only the draw distance, and route all
    # remaining meshes through near-plane and screen clipping.
    assert body.count("if(cz < -42") == 1 and body.count("int inside=cz>=108") == 1
    body = body.replace("if(cz < -42", "if(unpruned ? cz>1800 : cz < -42")
    body = body.replace("int inside=cz>=108", "int inside=!unpruned && cz>=108")
    template = (root / "host.c").read_text()
    assert template.count("/*RENDER*/") == 1
    src = template.replace("/*RENDER*/", body)
    (base / "host.c").write_text(src)
    if action == "syntax":
        run(flags + ["-Isrc", "-fsyntax-only", base / "host.c"])
        print("Host syntax OK")
        sys.exit(0)
    run(flags + ["-Isrc", base / "host.c", "-o", base / "host"])
    inp = "".join(
        f"{n} {x} {z} {yaw}\n" for n in (32, 128) for x, z in positions for yaw in range(256)
    )
    out = run([base / "host", base / "boundary.dat", base / "stats.txt"], input=inp.encode())
    (base / "sweep.dat").write_bytes(out)
    # 0.1.26 reference, including each frame's little-endian 32-bit length.
    assert hashlib.sha256(out).hexdigest() == sweep_hash
    assert (
        hashlib.sha256((base / "boundary.dat").read_bytes()).hexdigest()
        == "923f943239ecd2231e74baad5247018281a9d3c94541bcf8f2f3355fe44a49f1"
    )
    print("Host PASS", (base / "stats.txt").read_text().strip())
    wide = [base / "wide-boundary.dat", base / "wide-stats.txt", "wide"]
    out = run([base / "host", *wide], input=inp.encode())
    check = run(
        [base / "host", base / "all-boundary.dat", base / "all-stats.txt", "wide", "all"],
        input=inp.encode(),
    )
    assert out == check and wide[0].read_bytes() == (base / "all-boundary.dat").read_bytes()
    print("Wide PASS", wide[1].read_text().strip())
else:
    sys.exit(__doc__)
