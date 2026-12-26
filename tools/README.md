# Renderer and ADL checks

Run from the repository root on Linux. Use Python 3.10 or later with
assertions enabled (no `-O` or `PYTHONOPTIMIZE`). The Python tools use
the standard library. Work files below `.tool-work/` are disposable.
Use separate work directories for concurrent runs or different builds.

For regular [host checks and platform benchmarks](../BUILD.md#host-checks),
start with the existing fixtures, [motor table check](../gameplay/g11_motor.py)
and [CSV comparison](../gameplay/tools/compare_bench.py). The probes here
answer narrower questions. Neither ADL path models elapsed hardware time.

## Renderer checks

[check.py](check.py) uses a version subdirectory under the work directory.
Use a fresh one for each revision, even when the version number is unchanged.
Host actions need GCC (`cc`), C99 and UBSan.

```sh
work=.tool-work/renderer
python3 tools/check.py "$work" syntax
python3 tools/check.py "$work" regression
python3 tools/check.py "$work" host
```

- `syntax` prepares [host.c](host.c) and checks it without linking. The
  template needs an instrumented copy of `src/mesh_draw.inc` inserted at
  its marker. If the renderer changes, review the source substitutions.
- `regression` runs only the standalone C projection test.
- `host` checks pen continuation, outcodes and interior bounds, then sweeps
  32 and 128 objects at ten positions and all 256 yaws. `sweep.dat` and
  `boundary.dat` frame each stream with a four-byte little-endian length.
  The boundary cases cover both shapes, both signs and 21 depths around
  clipping and culling limits. The 4:3 checksums date from 0.1.26. For
  16:9 the control keeps the distance cutoff but disables side culling
  and the fast interior path. Compare output before changing a baseline.

For linked renderer probes install [agondev v0.23](../BUILD.md#tools),
including `ez80-none-elf-nm` and `ez80-none-elf-objdump`. After `host`:

```sh
python3 tools/check.py "$work" build
python3 tools/check.py "$work" model
python3 tools/check.py "$work" native
python3 tools/model.py "$work/0.3.0" wide
python3 tools/model.py "$work/0.3.0" wide native
```

`build` creates a fresh `target/` copy and builds Development there using
the [game's AGONRUNTIME-ADDON, ez80math and AGONVEC source trees](../BUILD.md#build-from-the-source-snapshot).
It links the work directory's `bin-development/` and `obj-development/`
to that copy. The build log, disassembly and any action error logs stay
in the version directory. Use the same source revision for all actions.

[model.py](model.py) interprets a limited subset of the linked instructions.
It selects REF from the title, simulates a busy program ID to force direct
output and checks the first geometry block. `model` checks 1,945 bytes
and 243 DRAWs. The first `SUM` value counts modeled instructions from
the third timer read after selecting REF to the geometry send, counting
`LDIR` once. `steps` also includes initialization. `native` exercises
the linked mesh routines and compares five scenes against the host sweep.
The standalone `wide native` invocation checks mesh operands only.

Map layout, disassembler syntax, timer call order and ADL argument slots
are assumptions. An unsupported instruction or a changed extraction point
requires inspection before interpreting a mismatch. This model does not
run the full game.

## PLAY and runtime probes

These use the separate [ez80 v0.9.2](https://github.com/tomm/ez80/tree/v0.9.2)
CPU library, not the renderer interpreter. Install `rustc` (tested with
1.85), a host linker and the [game build tools](../BUILD.md#tools).
Obtain the tagged library source separately. Set `EZ80_SRC` to the root
of that checkout and compile with the same `rustc` used by the runner:

```sh
mkdir -p .tool-work/adl
lib=.tool-work/adl/libez80.rlib
rustc --edition=2018 --crate-name ez80 --crate-type rlib -O \
    "$EZ80_SRC/src/lib.rs" -o "$lib"
```

Use the [normal optimized builds](../BUILD.md#build-from-the-source-snapshot)
with profiling and projection tests off. [run.py](adl/run.py) reads both
`bin/agonzone.bin` and `bin-development/agonzone.bin`, each with the
matching `agonzone.map`. It generates Rust symbol constants from each
map for the PLAY and formatting probes. `--build-root DIR` selects another
build tree; `--work DIR` changes where host probes and captures are written.

```sh
python3 tools/adl/run.py format --ez80 "$lib"
python3 tools/adl/run.py shortdiagstats --ez80 "$lib" --check-reference
python3 tools/adl/run.py shortdirectstats --ez80 "$lib" --check-reference
python3 tools/adl/run.py normal --ez80 "$lib" --check-reference
python3 tools/adl/run.py diagstats --ez80 "$lib" --check-reference
python3 tools/adl/run.py direct --ez80 "$lib" --check-reference
```

- [format](adl/format.rs) calls the linked `printf` and `snprintf` with
  mixed 24/32-bit arguments. It checks 71 expected bytes, the return value,
  truncation, termination and a guard byte at sizes 0, 1, 10, 71 and 72.
- [PLAY](adl/play.rs) enters `main` with Auto FULL, seed 42, 16:9 and
  sound enabled. It advances eight MOS ticks per key query and stubs MOS
  time, input, scores, VDP responses and file access. `normal` uses the
  default renderer, `diagstats` adds diagnostics and statistics, and
  `direct` marks ID 0x5A50 busy to exercise fallback.
- These three runs stop at 902 frames and 3,600 steps. `total` and `max`
  count emulated instructions over the last 900 frame intervals. Stubbed
  calls are excluded. Stack depths are relative to the synthetic entry SP.
  The `.uart` capture contains `mos_puts` bytes after input sampling begins.
  `.audio` collects audio command packets including setup, not sound samples.
- The two `short` cases request a report and send `Q` after ten frames.
  One enables diagnostics, the other forces fallback. The mock filesystem
  makes the first name unavailable; the `.out` capture combines console
  and CSV bytes and must contain the `-001.csv` suffix.
- The runner compares the two builds' captures and audio bytes.
  `--check-reference` additionally requires the original 0.2.0 SHA-256
  for `.uart` or `.out`. Omit it for intentionally changed output. Neither
  identical output nor the instruction counts certify visual or audio timing.

### Startup and exit

```sh
make -C tools/adl/fixture
python3 tools/adl/run.py startup --ez80 "$lib"
```

The [fixture](adl/fixture/src/main.c) uses the same AGONRUNTIME-ADDON 0.1.5
as the game. For a custom location export an absolute `AGONRUNTIME_ADDON_DIR`. Pass
`--fixture PATH` for an existing `fixture.bin` with a sibling `fixture.map`.
[trace.rs](adl/trace.rs) starts at 0x040000, reuses RAM across starts and
models MOS restart calls. [startup.py](adl/startup.py) checks 23 invocations
per game build plus 12 fixture cases: BSS initialization, registers, streams,
redirection failures, cleanup, callback order and capacity, `exit`, `_Exit`
and `abort`. The `.trace` files contain modeled events, output and stack
depths. Check real SD behavior separately. These probes are tied to the
current memory layout, ABI and runtime symbols.

## Licensing

The renderer, PLAY and formatting tools use the project's
[GPL-3.0-or-later](../LICENSE). The startup checks, fixture and shared
RAM adapter carry [MIT](../LICENSES/MIT.txt) notices. The external ez80
library is [BSD-3-Clause](https://github.com/tomm/ez80/tree/v0.9.2);
its sources and compiled probes are not bundled. Retain its license and
notices if redistributing linked tools.
