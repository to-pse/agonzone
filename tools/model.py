# SPDX-License-Identifier: GPL-3.0-or-later
"""Limited ADL counter for the first direct REF frame, not a timing emulator."""

import re
import sys
import pathlib
import subprocess
import collections
import struct

if len(sys.argv) < 2 or not __debug__:
    sys.exit("Use python3 tools/model.py WORKDIR/VERSION [wide] [native] with assertions enabled.")
base = pathlib.Path(sys.argv[1])
path = base / "bin-development/agonzone.bin"
mp = path.with_suffix(".map").read_text()
addr = {k: int(a, 16) for a, k in re.findall(r"^\s+(0x[0-9a-f]+)\s+(_[\w.]+)$", mp, re.M)}
names = {v: k for k, v in addr.items()}
for k in ("__imulu", "__lmulu", "__llmulu", "__idvrmu", "__ldvrmu", "__lldvrmu"):
    if k in addr:
        names[addr[k]] = k
symbols = {}
for f in ("main", "wireframe"):
    a = int(
        re.search(r"^ .text\s+(0x[0-9a-f]+)\s+0x\w+ obj-development/" + f + r"\.o", mp, re.M).group(
            1
        ),
        16,
    )
    nm_text = subprocess.check_output(
        ["ez80-none-elf-nm", base / ("obj-development/" + f + ".o")], text=True
    )
    for off, name in re.findall(r"^([0-9a-f]+) t (_\w+)", nm_text, re.M):
        names[a + int(off, 16)] = name
    if f == "main":
        bss = int(
            re.search(r"^ .bss\s+(0x[0-9a-f]+)\s+0x\w+ obj-development/main.o", mp, re.M)[1], 16
        )
        symbols = {
            name: bss + int(off, 16)
            for off, name in re.findall(r"^([0-9a-f]+) b (_\w+)$", nm_text, re.M)
        }
mem = bytearray(0x1000000)
data = path.read_bytes()
mem[0x40000 : 0x40000 + len(data)] = data
mem[addr["_sys_vars"] : addr["_sys_vars"] + 3] = (0xB0100).to_bytes(3, "little")
start = int(re.search(r"^\.text\s+(0x[0-9a-f]+)", mp, re.M)[1], 16)
dis = subprocess.check_output(
    [
        "ez80-none-elf-objdump",
        "-D",
        "-z",
        "-b",
        "binary",
        "-m",
        "ez80-adl",
        "--adjust-vma=0x40000",
        f"--start-address={start:#x}",
        path,
    ],
    text=True,
)
ops = {}
for row in dis.splitlines():
    m = re.match(r"^\s*(\w+):\t([0-9a-f ]+)\t(\S+) *(.*)$", row)
    if not m:
        continue
    pc = int(m[1], 16)
    raw = bytes.fromhex(m[2])
    op = m[3]
    args = m[4].strip().split(",")
    nxt = pc + len(raw)
    # objdump sometimes displays an unsigned displacement for a backward branch.
    if op in ("djnz", "jr"):
        args[-1] = hex(nxt + struct.unpack("b", raw[-1:])[0])
    ops[pc] = (nxt, op, args)
pc = addr["_main"]
r = dict(bc=0, de=0, hl=0, ix=0, iy=0, af=0, sp=0xAFFF0)
reg8 = {k: (p, i * 8) for p in ["bc", "de", "hl", "af"] for i, k in enumerate(p[::-1])}
reg8.update({p + b: (p, i * 8) for p in ["ix", "iy"] for i, b in enumerate("lh")})


def size(a):
    return 1 if a in reg8 else 3


M = 0xFFFFFF


def ptr(k):
    if k in r:
        return r[k]
    if k.startswith("0x"):
        return int(k, 16)
    return (r[k[:2]] + int(k[2:])) & M


def read(pos, n):
    global rd
    rd += n
    return int.from_bytes(mem[pos : pos + n], "little")


def write(pos, v, n):
    global wr
    wr += n
    mem[pos : pos + n] = int(v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")


def get(k, n=1):
    if k in reg8:
        reg, b = reg8[k]
        return (r[reg] >> b) & 255
    if k in r:
        return r[k]
    if k.startswith("("):
        return read(ptr(k[1:-1]), n)
    return int(k, 0)


def put(k, x, n=1):
    if k in reg8:
        reg, b = reg8[k]
        r[reg] = (r[reg] & ~(255 << b)) | ((x & 255) << b)
    elif k in r:
        r[k] = x & M
    elif k.startswith("("):
        write(ptr(k[1:-1]), x, n)
    else:
        raise ValueError(k)


def flag(mask, val):
    r["af"] = (r["af"] & ~mask) | (val & mask)


def cond(c):
    f = r["af"]
    return {
        "nz": not (f & 64),
        "z": f & 64,
        "nc": not (f & 1),
        "c": f & 1,
        "p": not (f & 128),
        "m": f & 128,
        "pe": f & 4,
        "po": not (f & 4),
        "": True,
    }[c]


def flags(x, mask=255, ov=0, carry=0, keep=0):
    f = (
        (128 if x & ((mask + 1) >> 1) else 0)
        | (64 if not (x & mask) else 0)
        | (4 if ov else 0)
        | (1 if carry else 0)
    )
    flag(0xC5 & ~keep, f)


def push(v):
    r["sp"] -= 3
    write(r["sp"], v, 3)


def pop():
    v = read(r["sp"], 3)
    r["sp"] += 3
    return v


mul_sites = collections.Counter()
calls = collections.Counter()
totals = collections.defaultdict(lambda: [0, 0, 0, 0])
seq = collections.deque(maxlen=13)
rd = wr = 0
steps = 0
time = 0
phase = False
copies = collections.Counter()
low_sp = r["sp"]
wide = "wide" in sys.argv
title = True
if wide:
    # main(2, argv) at the ADL ABI; native probes bypass main.
    mem[0xA00C0:0xA00CE] = b"--aspect=16:9\0"
    write(0xA00A3, 0xA00C0, 3)
    write(r["sp"] + 3, 2, 3)
    write(r["sp"] + 6, 0xA00A0, 3)
    if "native" in sys.argv:
        write(addr["_widescreen"], 1, 1)
projection_steps = 0
project_return = 0
scene = tuple(map(int, sys.argv[3:6])) if "scene" in sys.argv else None
starts = sorted((v, k) for v, k in names.items() if v >= start and v < 0x40000 + len(data))
fns = {}
for i, (a, k) in enumerate(starts[:-1]):
    for pos in range(a, starts[i + 1][0]):
        fns[pos] = k


def out():
    t = [sum(x[i] for x in totals.values()) for i in range(4)]
    print("SUM", t, "sum bytes", sum(t[1:]), "runtime", dict(calls))
    print("main.o __imulu sites", dict(mul_sites))
    print("LDIR lengths", dict(copies), "stack below initial SP", 0xAFFF0 - low_sp)
    for k, a in sorted(totals.items(), key=lambda x: -x[1][0]):
        print(k, *a)


def native_tests():
    # Call the linked mesh functions using their three ADL pointer slots.
    # Supply raw 32-bit operands and inspect actual packed 3-byte fields.
    raw, offset, vertex, point, base_point = 0xA0000, 0xA0020, 0xA0040, 0xA0060, 0xA0080

    def check(pos, *values):
        for i, value in enumerate(values):
            actual = int.from_bytes(mem[pos + 3 * i : pos + 3 * i + 3], "little", signed=True)
            assert actual == value, (hex(pos), i, actual, value)

    def trunc(a, b):
        return (abs(a) // b) * (-1 if a < 0 else 1)

    for x in (-268435456, -8388609, -8388608, -16385, -1, 0, 1, 16385, 8388607, 8388608, 268435456):
        for dx in (-655360, 0, 655360):
            mem[raw : raw + 12] = struct.pack("<iii", x, -45, -x)
            mem[offset : offset + 12] = struct.pack("<iii", dx, 80, -dx)
            yield "_mesh_vertex", vertex, raw, offset
            q = trunc(x + dx, 16384)
            check(vertex, q, 35, -q)
    for x in (
        -32768,
        -23200,
        -21846,
        -21845,
        -1024,
        -1023,
        -342,
        -341,
        -1,
        0,
        1,
        341,
        342,
        1023,
        1024,
        21845,
        21846,
        23200,
        32768,
    ):
        for z in (16, 17, 31, 32, 127, 128, 129, 1800, 32768):
            for i, value in enumerate((x, x, z)):
                write(vertex + 3 * i, value, 3)
            yield "_mesh_project", point, vertex, 0
            q = trunc(x * 256, z)
            check(point, 320 + trunc(x * (192 if wide else 256), z), 240 - q)
            write(base_point, -524288, 3)
            yield "_mesh_project", point, vertex, base_point
            check(point, -524288, 240 - q)


probes = native_tests() if "native" in sys.argv else None
if probes:
    pc = 0
try:
    while steps < 2500000:
        if probes and pc == 0:
            case = next(probes, None)
            if case is None:
                print("ADL native PASS", dict(calls))
                break
            name, *args = case
            r["sp"] = 0xAFFF0
            for arg in reversed(args):
                push(arg)
            push(0)
            pc = addr[name]
            calls[name] += 1
        low_sp = min(low_sp, r["sp"])
        steps += 1
        seq.append(
            (hex(pc), ops.get(pc), {k: hex(v) for k, v in r.items()})
        ) if "debug" in sys.argv else None
        nm = names.get(pc, "")
        if phase and nm == "_mesh_project":
            project_return = read(r["sp"], 3)
            project_start = steps
        if project_return and pc == project_return:
            projection_steps += steps - project_start
            project_return = 0
        if nm in ("_mos_fopen", "_ffs_stat"):
            put("a", 4 if nm == "_ffs_stat" else 0)
            pc = pop()
            continue
        if nm == "_strlen":
            p = read(r["sp"] + 3, 3)
            r["hl"] = mem.index(0, p) - p
            pc = pop()
            continue
        if nm == "_strcmp":
            p = read(r["sp"] + 3, 3)
            q = read(r["sp"] + 6, 3)
            a, b = mem[p : mem.index(0, p)], mem[q : mem.index(0, q)]
            r["hl"] = ((a > b) - (a < b)) & M
            pc = pop()
            continue
        if nm == "_strchr":
            p = read(r["sp"] + 3, 3)
            c = read(r["sp"] + 6, 1)
            r["hl"] = max(0, mem.find(bytes([c]), p, mem.index(0, p) + 1))
            pc = pop()
            continue
            # Keep the direct geometry oracle: report the first program ID as
        # occupied. No startup HUD text is consumed before the geometry send.
        if nm == "_getsysvar_cursorX":
            put("a", 1)
            pc = pop()
            continue
        if nm == "_vdp_getKeyCode" and title:
            title = False
            time = 0
            put("a", ord("c"))
            pc = pop()
            continue  # switch directly from TITLE to REF
        if nm in ("_snprintf", "_strcpy") and not phase:
            r["hl"] = 0
            pc = pop()
            continue
        if nm in ("_getsysvar_time", "_av_vdp_now"):
            time += 1
            if not title and time == 3:
                phase = True
            r["hl"] = 0
            put("e", 0)
            pc = pop()
            continue
        if nm == "_mos_puts":
            p = read(r["sp"] + 3, 3)
            n = read(r["sp"] + 6, 3)
            if mem[p : p + n] == b"\x17\x00\x82":
                mem[0xB0107] = 1  # occupied first ID: direct geometry oracle
                mem[0xB0104] |= 1
            if mem[p : p + n] == b"\x17\x00\x84\x00\x00\x00\x00":
                mem[0xB0104] |= 4
            h = 2166136261
            if title:
                pc = pop()
                continue
            for b in mem[p : p + n]:
                h = ((h ^ b) * 16777619) & 0xFFFFFFFF
            print("TX", n, hex(h), "timers", time, "steps", steps)
            counts = tuple(read(symbols[k], 3) for k in ("_visible", "_transformed", "_lines"))
            if scene:
                (base / ("wide-scene.dat" if wide else "scene.dat")).write_bytes(mem[p : p + n])
                print(
                    "scene",
                    scene,
                    counts,
                    "project_edge",
                    calls["_project_edge"],
                    "mesh steps",
                    projection_steps,
                )
                out()
                break
            print("O/V/L", *counts)
            if not wide and (base / "stats.txt").exists():
                assert counts == (26, int((base / "stats.txt").read_text().split()[2]), 243), counts
            (base / ("wide-tx.dat" if wide else "tx.dat")).write_bytes(mem[p : p + n])
            expected = (2131, 0x9B86098C) if wide else (1945, 0xABFC2C34)
            if not phase or (n, h) != expected:
                raise ValueError("unexpected geometry")
            out()
            print("mesh steps", projection_steps)
            break
        if scene and phase:
            # Replace just the input arguments to the real rotation functions.
            x, z, yaw = scene
            if nm == "_mesh_offsets":
                write(r["sp"] + 6, yaw, 1)
            if nm == "_camera_raw":
                write(r["sp"] + 18, x, 4)
                write(r["sp"] + 26, z, 4)
                write(r["sp"] + 30, yaw, 1)
        if nm == "_mos_sysvars":
            r["hl"] = 0xB0100
            pc = pop()
            continue
        if nm == "_mos_getkbmap":
            r["hl"] = 0xB0200  # live, all keys released
            pc = pop()
            continue
        if nm.startswith("_vdp") or nm in ("_resetJoysticks", "_getJoystickButtons"):
            r["hl"] = 65535 if nm == "_getJoystickButtons" else 0
            put("a", 0)
            pc = pop()
            continue
        if "trace" in sys.argv and nm in (
            "__idivs",
            "_screen_clip",
            "_ezm_q14",
            "_ezm_project_signed12",
            "_emit_line",
        ):
            print(nm, hex(r["hl"]), hex(r["bc"]), mem[r["sp"] + 3 : r["sp"] + 21].hex(" "))
        # Overlapping entry points in libagon's hand-written helpers.
        if pc not in ops and mem[pc] == 0xF5:
            ops[pc] = (pc + 1, "push", ["af"])
        if pc not in ops and mem[pc] == 0x29:
            ops[pc] = (pc + 1, "add", ["hl", "hl"])
        if pc not in ops and mem[pc] == 0x9F:
            ops[pc] = (pc + 1, "sbc", ["a", "a"])
        if pc not in ops and mem[pc] == 0xB7:
            ops[pc] = (pc + 1, "or", ["a", "a"])
        nxt, op, args = ops[pc]
        d = args[0]
        s = args[-1]
        go = nxt
        rd = wr = 0
        if op.startswith("ld."):
            op = "ld"
        if op == "ld":
            # LD (IX/IY+d),n stores one immediate byte, not an ADL word. Wider
            # writes corrupt the adjacent stack slots in buffer setup.
            sz = (1 if s.startswith("0x") else size(s)) if d.startswith("(") else size(d)
            put(d, get(s, sz), sz)
        elif op == "lea":
            put(d, ptr(s))
        elif op == "push":
            push(get(d))
        elif op == "pop":
            put(d, pop())
        elif op == "pea":
            push(ptr(d))
        elif op == "ldir":
            n = r["bc"]
            assert 0 < n < 0xFFFF
            if phase:
                copies[n] += 1
            for i in range(n):
                mem[r["de"] + i] = mem[r["hl"] + i]
            rd += n
            wr += n
            r["de"] += n
            r["hl"] += n
            r["bc"] = 0
            flag(4, 0)
        elif op in ("ex", "ex.sil"):
            x = get(d, 3)
            put(d, get(s), 3)
            put(s, x)
        elif op in ("call", "jp", "jr", "ret"):
            if cond(d if len(args) == 2 or op == "ret" else ""):
                if op == "ret":
                    go = pop()
                else:
                    go = ptr(s[1:-1]) if s.startswith("(") else get(s)
                    if op == "call":
                        push(nxt)
                        if phase:
                            calls[names.get(go, hex(go))] += 1
                        if phase and go == addr.get("__imulu") and fns.get(pc) == "_main":
                            mul_sites[hex(pc - addr["_main"])] += 1
        elif op == "djnz":
            put("b", get("b") - 1)
            if get("b"):
                go = get(d)
        elif op in ("or", "xor", "and"):
            x = get(d)
            y = get(s)
            v = {"or": x | y, "xor": x ^ y, "and": x & y}[op]
            put(d, v)
            flags(v, ov=v.bit_count() % 2 == 0)
        elif op == "cpl":
            put("a", ~get("a"))
        elif op == "scf":
            flag(1, 1)
        elif op == "ccf":
            flag(1, ~r["af"])
        elif op == "bit":
            v = get(s) & (1 << int(d))
            flags(v, ov=not v, keep=1)
        elif op == "dec.sil":
            put(d, (get(d) - 1) & 65535)
        elif op in ("inc", "dec"):
            v = get(d) + (1 if op == "inc" else -1)
            put(d, v)
            if size(d) == 1:
                flags(v, ov=(v == (128 if op == "inc" else 127)), keep=1)
        elif op == "mlt":
            x = get(d)
            put(d, (x & 255) * ((x >> 8) & 255))
        elif op.split(".")[0] in ("add", "adc", "sub", "sbc", "cp", "neg"):
            k = op.split(".")[0]
            if k == "neg":
                d = "a"
                s = "a"
            m = 65535 if "." in op else 255 if size(d) == 1 else M
            x = 0 if k == "neg" else get(d) & m
            y = get(s) & m
            bi = (r["af"] & 1) if k in ("sbc", "adc") else 0
            neg = k in ("sbc", "sub", "cp", "neg")
            v = x - y - bi if neg else x + y + bi
            if k != "cp":
                put(d, v & m)
            if k == "add" and m != 255:
                flag(1, int(v > m))
            else:
                flags(
                    v, m, ((x ^ y) if neg else ~(x ^ y)) & (x ^ v) & ((m + 1) >> 1), v < 0 or v > m
                )
        elif op in ("rlca", "rrca", "rla", "rra", "sra", "srl", "sla", "rr", "rl", "rlc", "rrc"):
            acc = op in ("rlca", "rrca", "rla", "rra")
            if acc:
                d = "a"
            v = get(d)
            left = op in ("sla", "rl", "rlc", "rlca", "rla")
            carry = v >> 7 if left else v & 1
            if op in ("srl", "sla"):
                hi = 0
            elif op == "sra":
                hi = v >> 7
            elif op in ("rlc", "rrc", "rlca", "rrca"):
                hi = carry
            else:
                hi = r["af"] & 1
            v = ((v << 1) | hi) & 255 if left else (v >> 1) | (hi << 7)
            put(d, v)
            if acc:
                flag(1, carry)
            else:
                flags(v, ov=v.bit_count() % 2 == 0, carry=carry)
        else:
            raise ValueError(op)
        if phase:
            a = totals[fns.get(pc, "?")]
            a[0] += 1
            a[1] += nxt - pc
            a[2] += rd
            a[3] += wr
        pc = go
    else:
        raise RuntimeError("instruction limit exceeded")
except Exception:
    for s in seq:
        print(s)
    print("pc", hex(pc), nm, "step", steps, "timer", time, "calls", calls)
    raise
