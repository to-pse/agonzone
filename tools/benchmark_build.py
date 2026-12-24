# SPDX-License-Identifier: GPL-3.0-or-later
"""Pass the Development build to AGONVEC, following AGONOIDS benchmark_build.py."""
from pathlib import Path
from shlex import split
import shutil
import subprocess
import sys
import tempfile


def verified_math(archive, output):
    """Bind the prebuilt archive to the inputs of ez80math's own lib rule."""
    root = archive.parent.parent
    files = ["Makefile", "tools/gen-lib.py", "src/project_d.s", "src/q14.s",
             "src/mul16_c.s", "src/fused_asm.s", "src/project_signed12.s"]
    component = dict(root=root, files=files, generated=[archive.relative_to(root).as_posix()],
                     version=["public/ez80math.h", "EZ80MATH_VERSION"])
    fingerprint = report_build.inspect_component(component, output.resolve())["inputs"]
    stamp = output / "ez80math.verified"
    if not stamp.exists() or stamp.read_text().strip() != fingerprint:
        output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
            for name in files:
                dest = Path(tmp) / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(root / name, dest)
            subprocess.run(["make", "-s", "-C", tmp, "lib"], check=True)
            if (Path(tmp) / "lib/libez80math.a").read_bytes() != archive.read_bytes():
                sys.exit(f"{archive} does not match the selected ez80math sources")
        report_build.write(stamp, (fingerprint + "\n").encode())
    return component


if __name__ == "__main__":
    (output, bindir, av, rt, archive, cc, target, modules, settings,
     game_files, av_files, rt_files, flags, av_flags, store_flags, runtime, members, link) = sys.argv[1:]
    sys.path.insert(0, str(Path(av) / "tools"))
    import report_build

    components = {
        "game": dict(root=".", files=game_files.split(),
                     version=["include/version.h", "AGONZONE_RELEASE"]),
        "agonvec": dict(root=av, files=av_files.split(),
                        version=["include/agonvec/version.h", "AGONVEC_VERSION"]),
        "runtime": dict(root=rt, files=rt_files.split(),
                        version=["runtime.mk", "AGONRUNTIME_ADDON_VERSION"]),
    }
    if archive:
        components["ez80math"] = verified_math(Path(archive), Path(output))

    # runtime.mk gives textformat its own C flags. The AV additions apply to
    # main.o, gameplay.o, highscore.o and AGONVEC C objects. Only scorestore
    # observes the FatFS results for the game's persistent read-error latch.
    rt_c = split(runtime)
    text = [f for f in rt_c if f != "-Oz"] + [
        "-DAGONDEV", "-O2", "-fno-builtin-printf", "-fno-builtin-snprintf"]
    spec = dict(
        components=components, cc=cc, agondev_config="agondev-config", sdk_release="0.23",
        profile="development", target=target, modules=modules.split(),
        settings=dict(pair.split("=", 1) for pair in settings.split()), cflags=split(flags),
        object_flags={
            "av": split(av_flags), "scorestore": split(store_flags), "runtime": rt_c, "text": text,
            "mos_and_rt_src": ["-march=ez80+full", "-I", rt + "/include"],
            "rt_asm": ["-march=ez80+full"], "rt_archive": split(members),
        },
        link=split(link),
        paths={"sdk": Path(cc).resolve().parents[1], "obj": Path(output).parent, "bin": bindir})
    report_build.generate(spec, output)
