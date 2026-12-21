# Copyright (c) 2026 Tobias Erichsen
# SPDX-License-Identifier: MIT
"""Verify trace.rs output using the local version and the runtime fixture."""

import subprocess as sp
import json
import sys
from pathlib import Path

if not __debug__ or len(sys.argv) != 5:
    sys.exit("Use run.py startup with Python assertions enabled.")
r, build, fixture = map(Path, sys.argv[1:4])
version = sys.argv[4]
ok = b"\r\nOk   \r\n"
err = b"\r\nQuit \r\n"
abort = b"\r\nAbort\r\n"


def run(name, path, cmds):
    log = sp.check_output([r / "trace", path, *cmds], timeout=30, text=True)
    (r / (name + ".trace")).write_text(log)
    out = []
    for cmd, line in zip(cmds, log.splitlines(), strict=True):
        ev, term, files, st = line.split("\t")
        out.append(
            (
                ev.split(),
                bytes(json.loads(term)),
                {k: bytes(v) for k, v in json.loads(files).items()},
                json.loads(st),
            )
        )
    print(name, len(cmds), [max(t[-1][i] for t in out) for i in range(3)])
    return out


for game, rel in [("development", "bin-development/agonzone.bin"), ("release", "bin/agonzone.bin")]:
    banner = f"AGONZONE {version} {game}".encode()
    shared = [
        ":--version",
        ":--version <in",
        ":--version >out",
        ":--version >>out",
        ":--version < in > out",
        ":--version >> out < in",
        ":--help >out",
        ":--bad >out",
        ":--version >first >>out",
        ":--version",
    ]
    fail = [
        ":--version <bad",
        ":--version >bad",
        ":--version <in >bad",
        ":--version >out <bad",
        ":--version >out >>bad",
        ":--version <in <bad",
        ":--version >",
        ":--version >>bad",
    ]
    faults = [
        "close:--version <in >out",
        "flush:--version <in >out",
        "close:--version >out",
        "close:--version >out >>other",
    ]
    cmds = shared + fail + faults + [":--version"]
    new = run(game, build / rel, cmds)
    print("shared maxima", [max(t[-1][i] for t in new[: len(shared)]) for i in range(3)])
    for i, (ev, term, files, st) in enumerate(new):
        cmd = cmds[i]
        redir = "<" in cmd or ">" in cmd
        assert ev.count("reg") == ev.count("cleanup") == int(redir), (cmd, ev)
        if i < len(shared):
            if ">" not in cmd:
                assert term == banner + b"\r\n" + ok and files["out"] == b"old"
            elif "--version" in cmd:
                assert (
                    term == ok and files["out"] == (b"old" if ">>" in cmd else b"") + banner + b"\n"
                )
            elif "--help" in cmd:
                assert files["out"].startswith(banner + b"\n--help / --version\n")
            else:
                assert files["out"] == b"Invalid option: --bad\r\nUse --help\r\n"
            assert "main:" + cmd.split(":")[1].split()[0] in ev, ev
            assert term.endswith(err if "--bad" in cmd else ok)
            if ">>" in cmd:
                assert "seek:3" in ev and files["out"].startswith(b"old")
        elif cmd in fail:
            assert not any(e.startswith("main:") for e in ev) and term == err and "exit:1" in ev, (
                cmd,
                ev,
            )
        elif cmd in faults:
            assert ev.count("fault") == 1 and term == err and "end:1" in ev, (cmd, ev)
            if "<in" in cmd:
                assert "close:1" in ev and "close:2" in ev
            if "other" in cmd:
                assert not any("other" in e for e in ev)
        else:
            assert (term, files) == new[0][1:3]
        for j, e in enumerate(ev):
            if e.startswith("flush:") and e != "flush:128":
                assert ev[j + 1 + (ev[j + 1] == "fault")] == "close:" + e.split(":")[1]
    assert new[2][0][-4:] == ["cleanup", "flush:1", "close:1", "end:0"]
    assert new[4][0][-5:] == ["cleanup", "close:1", "flush:2", "close:2", "end:0"]
    assert new[8][0].count("close:1") == 2
cases = [
    ("n", b"CBASA" + ok, b"old"),
    ("e", b"CBASA" + err, b"old"),
    ("h", b"CBASA" + err, b"old"),
    ("n >out", ok, b"CBASA"),
    ("e >out", err, b"CBASA"),
    ("i <in >>out", ok, b"oldI\r\nX"),
    ("f", b"FCB" + b"A" * 32 + ok, b"old"),
    ("g >out", ok, b"FCB" + b"A" * 31),
    ("s", err, b"old"),
    ("x", err, b"old"),
    ("z", abort, b"old"),
    ("n", b"CBASA" + ok, b"old"),
]
for (cmd, t, f), (ev, term, files, st) in zip(
    cases, run("fixture", fixture, [":" + x[0] for x in cases]), strict=True
):
    assert (term, files["out"]) == (t, f), (cmd, term, files)
    if cmd == "h":
        assert "end:1192961" in ev
print("ADL PASS")
