# Building and testing AGONZONE 0.3.0

[Installation](README.md) · [Controls and options](GUIDE.md) · [License status](THIRD-PARTY-NOTICES.md)

## Target system

AGONZONE uses double-buffered 640×480 graphics, buffered VDP commands and
General Poll. Both aspect settings use the same video mode. High scores
require MOS 3.0 or later for FatFS EOF, error, rename and unlink operations.
See the [reference setups](README.md#get-started) for example configurations.

## Tools

Use a Linux shell, GNU Make, standard Unix tools (`find`, `cmp`, `cp`, `mkdir`,
`rm`, `touch`) and **[agondev v0.23](https://github.com/AgonPlatform/agondev/releases/tag/v0.23)**.
The SDK supplies the eZ80 compiler, assembler, linker, archiver, application
make rules and `agondev-setname`. Use Python 3 (standard library only)
for ez80math, Development build metadata and host checks. For host checks
also use GCC with C99, libm and UBSan.
On Debian, install `build-essential diffutils findutils python3 libubsan1`.

Download the Linux SDK tarball for your host architecture. For example, on
AArch64, unpack into a fresh directory:

```sh
mkdir -p "$HOME/sdk/0.23"
tar -xzf agondev-linux_aarch64.tar.gz -C "$HOME/sdk/0.23"
export PATH="$HOME/sdk/0.23/agondev/bin:$PATH"
agondev-config --prefix
agondev-config --makefile
ez80-none-elf-clang --version
```

For x86-64 the archive name is `agondev-linux_x86_64.tar.gz`. Check that the
prefix and `config/makefile.inc` point to the installation just unpacked.
`agondev-config --version` alone is not an SDK version check (it reports
`1.0` on the reference installation). Keep the SDK directory layout intact.

## Build from the source snapshot

Unpack the game and these three complete source trees as siblings. Run
the commands below from `agonzone/`. For a different layout, export the
corresponding directory variables as absolute paths.

| Component | Directory | Variable | Git commit |
|---|---|---|---|
| AGONVEC 0.1.11 | `../agonvec` | `AGONVEC_DIR` | `ab162d8daf3f5a352b2d13fb5aa0f38930044632` |
| AGONRUNTIME-ADDON 0.1.5 | `../agonruntime-addon` | `AGONRUNTIME_ADDON_DIR` | `71159035580185212f9bd44f477ffda9bfe3a6d6` |
| ez80math 0.1.10 | `../ez80math` | `EZ80MATH_DIR` | `0b5a790d9ee4077db13ba55d2b5c77424df8803f` |

Make checks package versions. To reproduce a specific build, also verify
each checkout with `git rev-parse HEAD` and `git status --porcelain`
(empty), or check the supplied archive hashes. The original `v0.2.0`
game tag predates this integration; use the game revision recorded for
the binary, even when the displayed game version is the same.

Both builds use the add-on's `runtime.mk`, `sources.mk`, headers and
`linker.conf` and build their own static runtime. There is no SDK runtime
fallback. Optimized builds check `EZ80MATH_VERSION` in `public/ez80math.h`
and run the library's `lib` target. The ez80math tree must be writable
for generated objects and the archive.

The Makefile selects AGONVEC `audio_external`, `cli`, `clock`, `config`, `input`, `mos_env`, `resident_group`,
`rng16`, `scoreedit`, `scorestore`, `text_relative` and `vdp` through
`mk/agonvec.mk`, including `scorecodec`, `scores` and `decimal`. The game
uses `av_scorestore_load_ex` to block saves after a read error even when
a fallback file loads. Each variant builds its own objects under
`agonvec/` in its object directory. The MOS lookup uses the add-on's `agon/mos.inc`.
Both target builds use `input_adl.asm` with the live MOS keyboard map
and `rng16_adl.asm` for the one-word random streams. The host fixture
uses the portable `input.c` and `rng16.c` implementations.
Both use the [measured VDP fences](docs/VDP.md#one-outstanding-frame)
with a coherent 32-bit MOS clock.
`resident_group` links the shared `resident_io` once and enables cursor
queries in `vdp.c`. It uses the game's existing setup and release fences.
`text_relative` adds `text`, `display`, `font` and `plot`. The writer
builds programs in the game's existing buffers without a separate font bank.
`audio_external` shares the frame transport and uses the game's 144-byte
buffer. Only Development enables `audio_diagnostics` for checked probes
and selects `benchmark` and `benchmark_csv`. The former enables
optional values for `--benchmark` and supplies the PLAY step controller.
The latter brings in `csv`, `csv_wide`, `report_meta` and `report_platform`.

Run `make` from the AGONZONE root for the default Release build. For clean builds:

```sh
make BUILD=development clean
make BUILD=development OPT=-O2 PROFILE=0 PROJECTION_TEST=0
make BUILD=release clean
make BUILD=release OPT=-O2 PROFILE=0 PROJECTION_TEST=0
```

| `BUILD` | Objects | Program | Includes |
|---|---|---|---|
| `release` (default) | `obj/` | `bin/agonzone.bin` | Game, live diagnostics, session statistics and CSV export |
| `development` | `obj-development/` | `bin-development/agonzone.bin` | Game, diagnostics, interactive tests and benchmark suites |

Switch between `make` and `make BUILD=development` without cleaning.
`make clean` removes only Release outputs; `make BUILD=development clean`
removes only Development outputs. Clean before
switching SDKs or dependencies. The link map is `agonzone.map` beside the
program. Copy the final `.bin`, not the intermediate `.noname.bin`. Release
is a build configuration, **not permission to distribute the binary**.

Only Development accepts `PROFILE=1` (CPU profiling) or `PROJECTION_TEST=1`
(run the projection integration test instead of the game, bypassing normal
options). Use zero for both for normal runs and comparisons.

### Development build identity

`make BUILD=development` runs [the build adapter](tools/benchmark_build.py)
and AGONVEC's `tools/report_build.py` on each build. Keep the following
files from `obj-development/meta/` with the corresponding Development BIN:

- `manifest.json` records the pre-link build ID, per-file SHA-256 hashes,
  component versions, compiler, flags and link order. `report_build.h`
  supplies the ID and compact settings to the benchmark writer. Identical
  contents preserve timestamps.
- `game.origin.json`, `agonvec.origin.json`, `runtime.origin.json` and
  `ez80math.origin.json` record Git provenance when available. Use Git
  checkouts for commit IDs and dirty status. Dirty status covers selected
  build inputs only. In plain source copies these Git fields are unknown.
- `agonzone.bin.json` binds that ID to the size and SHA-256 of the final
  named `bin-development/agonzone.bin`. Use this SHA-256 to check the file.

With ez80math enabled the adapter hashes the linked archive and compares
it byte for byte with an isolated rebuild using the library's `lib` rule.
`ez80math.verified` caches the matching input fingerprint until the inputs
or archive change, or Development is cleaned. If the comparison fails,
[rebuild ez80math](#rebuilding-ez80math-0110) with the selected SDK.

### Matching sources to a binary

For each build, record the full game revision, the three library revisions,
SDK, flags, profile, final BIN SHA-256 and link map. From clean checkouts
export each component separately, for example:

```sh
git -C ../agonvec archive --format=tar --prefix=agonvec/ \
    ab162d8daf3f5a352b2d13fb5aa0f38930044632 > agonvec.tar
sha256sum agonvec.tar
```

Repeat with the corresponding revisions and prefixes `agonzone/`,
`agonruntime-addon/` and `ez80math/`. Include the hashes, build record,
[notices and license texts](THIRD-PARTY-NOTICES.md) with the matching
sources. Include all changes in the supplied sources; `git archive` omits
working-tree edits. Keep `tools/benchmark_build.py` in the game export.
Preserve the original Development metadata separately. A rebuild from
plain archives can have a different build ID and BIN hash because the Git
fields are unknown. Use component file hashes to compare the inputs.

## Relinking the runtime

Unpack all four source trees. Edit your copy of AGONRUNTIME-ADDON or set
`AGONRUNTIME_ADDON_DIR` to a compatible modified tree. Keep the 0.1.5
interface and repeat the clean build commands above. No SDK
installation changes or prebuilt game objects are required. The four direct
objects (`src/setflag.o` and `startup/{crt0,arg_processing,static_exit}.o`)
and `libagon.a` must come from `obj/agonruntime-addon-0.1.5/` or its `obj-development/`
counterpart. Missing definitions fail the link. Look for exactly one
`__setflag` from the MIT implementation and `_printf` and `_snprintf` from
`libagon.a(textformat.o)`. See “Supported interface” in the add-on's `README.md`.

For a visible test, use **disposable copies of the source trees**. After the
clean builds, add an unused data marker to a linked member and rebuild:

```sh
rt=${AGONRUNTIME_ADDON_DIR:-../agonruntime-addon}
echo 'const char rt_relink_test[] = "R04e-relink";' >> "$rt/src/lib/libc/errno.c"
make BUILD=release
grep -E '^LOAD |errno\.o|_rt_relink_test' bin/agonzone.map
grep -a -o 'R04e-relink' bin/agonzone.bin
```

The map must show the local archive and `_rt_relink_test`; the original
binary has no marker. Remove the added line and rebuild to restore the
original. Copy your rebuilt `agonzone.bin` to SD as described in the
[installation instructions](README.md#get-started). To change AGONVEC,
point `AGONVEC_DIR` at the modified sources and clean and rebuild likewise.
The map lists the selected objects under `agonvec/` before the math archive.

## Rebuilding ez80math 0.1.10

The library Makefile tracks the assembly and Python generator. To force a
fresh archive after changing SDKs, run these commands from the AGONZONE
root with the same SDK on `PATH`:

```sh
ezm=${EZ80MATH_DIR:-../ez80math}
make -C "$ezm" lib-clean
make -C "$ezm" lib
ez80-none-elf-ar t "$ezm/lib/libez80math.a"
```

Repeat the game builds above. Each variant recompiles consumers of a changed
public header and links the archive directly from `$ezm/lib/`. Check the
`LOAD` path in each map and the [member hashes](THIRD-PARTY-NOTICES.md#ez80math-0110).
The library's own `include/` is for standalone tests.

For the alternative C math paths, add `USE_EZ80MATH=0 FAST_PROJECTION=0`
to the game build command. The second setting selects the `-c` build label.

## Host checks

The host tests use C math. Run the standalone projection test and check the
generated motor frequencies without rewriting the table:

```sh
work=$(mktemp -d)
gcc -std=c99 -O2 -Wall -Wextra -Werror -Iinclude -DAGONZONE_FAST_CLIP \
    src/wireframe.c tests/projection.c -o "$work/projection"
"$work/projection"
python3 gameplay/g11_motor.py --check
```

For the integrated fixture, keep the same shell and use the add-on headers
*after* the host system headers. The fixture includes `main.c` itself,
uses the Development CLI and config resolver, and simulates a missing MOS
aspect variable, input, timing, storage and VDP responses. The host fixture
leaves target build identity blank; `bench-motor` supplies test metadata.

```sh
rt=${AGONRUNTIME_ADDON_DIR:-../agonruntime-addon}
av=${AGONVEC_DIR:-../agonvec}
gcc -std=c99 -O2 -Wall -Wextra -Werror -Iinclude -Itests \
    -I"$av/include" -idirafter "$rt/include" -DAGONVEC_SCORESTORE=1 \
    -fsanitize=undefined -fno-sanitize-recover=all -include tests/rt_fatfs.h \
    -c "$av/src/scorestore.c" -o "$work/scorestore.o"
gcc -std=c99 -O2 -Wall -Wextra -Werror -Iinclude -Itests \
    -I"$av/include" -idirafter "$rt/include" \
    -DAGONVEC_RESIDENT=1 -fsanitize=undefined -fno-sanitize-recover=all -include tests/vdp_mos.h \
    -c "$av/src/vdp.c" -o "$work/vdp.o"
gcc -std=c99 -O2 -Wall -Wextra -Werror -Iinclude -Itests \
    -I"$av/include" -idirafter "$rt/include" -DAGONVEC_AUDIO_DIAGNOSTICS=1 \
    -fsanitize=undefined -fno-sanitize-recover=all -include tests/rt_fatfs.h \
    -c "$av/src/audio_external.c" -o "$work/audio_external.o"
gcc -std=c99 -O2 -Wall -Wextra -Werror -Iinclude -Itests \
    -I"$av/include" -idirafter "$rt/include" -DAGONVEC_RESIDENT=1 \
    -fsanitize=undefined -fno-sanitize-recover=all -include tests/rt_fatfs.h \
    -c "$av/src/resident_group.c" -o "$work/resident_group.o"
gcc -std=c99 -O2 -Wall -Wextra -Werror -Iinclude -Itests \
    -I"$av/include" -DAGONVEC_BENCHMARK=1 -DAGONVEC_CLI_OPTIONAL_VALUES=1 \
    -DAGONVEC_BENCHMARK_CSV=1 -DAGONVEC_CSV=1 -DAGONVEC_SCORESTORE=1 -DAGONVEC_RESIDENT=1 \
    -DAGONVEC_TEXT_RELATIVE=1 -DAGONVEC_AUDIO_DIAGNOSTICS=1 \
    -idirafter "$rt/include" \
    -DAGONZONE_FAST_CLIP -DAGONZONE_FAST_PROJECTION \
    -fsanitize=undefined -fno-sanitize-recover=all \
    tests/frame_balance.c src/gameplay.c src/wireframe.c src/impact.c \
    src/highscore.c "$rt/src/textformat.c" "$av/src/cli.c" "$av/src/decimal.c" \
    "$work/vdp.o" "$work/scorestore.o" "$av/src/scorecodec.c" "$av/src/scores.c" \
    "$av/src/scoreedit.c" \
    "$work/audio_external.o" "$work/resident_group.o" "$av/src/resident_io.c" \
    "$av/src/text_relative.c" "$av/src/text.c" "$av/src/plot.c" \
    "$av/src/display.c" "$av/src/font.c" \
    "$av/src/config.c" "$av/src/clock.c" "$av/src/input.c" "$av/src/rng16.c" \
    "$av/src/benchmark.c" "$av/src/benchmark_csv.c" \
    "$av/src/csv.c" "$av/src/csv_wide.c" "$av/src/csv_ratio.c" \
    "$av/src/report_meta.c" "$av/src/report_platform.c" -lm -o "$work/frame"
"$work/frame" arcade-input --aspect=4:3
"$work/frame" arcade-ports --aspect=4:3
"$work/frame" arcade-stats --aspect=4:3
for t in wld-repeat wld-options sky-motion arcade-seeds arcade-variable bench-restart; do
    "$work/frame" "$t" --aspect=4:3
done
"$work/frame" scores-files --aspect=16:9
for t in setup unit boundary cursor late listen fail timeout life sync mismatch; do
    "$work/frame" "sound-$t" --aspect=4:3
done
"$work/frame" text-programs --aspect=4:3
"$work/frame" text-programs --aspect=16:9
"$work/frame" bench-names --aspect=16:9
"$work/frame" bench-quick --aspect=4:3
"$work/frame" bench-quick --aspect=16:9
```

Each invocation runs one case. A failed assertion or sanitizer diagnostic
indicates failure. Host timings do not predict frame rates on the Agon.
`"$work/frame" radar-table` prints the radar sweep offsets for comparison
with `src/radar.inc`.

## Benchmarks

Copy **Development** (`bin-development/agonzone.bin`) to a writable SD root.
Check `runbin agonzone.bin --version` for `0.3.0 development`. For example:

```text
runbin agonzone.bin --benchmark --aspect=16:9
runbin agonzone.bin --benchmark=full --seed=42 --aspect=16:9
runbin agonzone.bin --benchmark=sound
runbin agonzone.bin --benchmark=motor
```

| Profile | Successful run |
|---|---|
| `quick` (also bare `--benchmark`) | 16 rows: reference, paired tank/super, missile, saucer, audio and three world tests, then 3,600 PLAY steps. |
| `full` | 85 rows: both renderers, both pair orders, extra panorama, radar and world cases, then 3,600 PLAY steps. |
| `sound` | Two rows: audio off versus full synthesized audio. No PLAY. |
| `motor` | Two rows: audio off versus motors only. No PLAY. `profile=motor`, legacy `az_profile=sound`, active leg `az_variant=MOTOR`. |

The [profile table](src/cli.inc) fixes the step budgets. Both 4:3 and 16:9
are reference settings. The default PLAY seed is 42; specifying 42 preserves
reference status, while a different PLAY seed makes the run modified.
Dynamic world fixtures always use 42. Sound and Motor accept a valid seed
but ignore it. This classification is independent of historical hardware captures.

Benchmarks require sound enabled. They control Auto-Play, disable live
diagnostics and scores, collect statistics and replace any `--report` request
with a suite CSV. Suites ignore `AgonVec$Aspect` and use 4:3 unless
`--aspect` is specified. Aspect applies throughout. `Q` or `Esc` aborts. Check `Benchmark OK`,
the printed CSV path, expected row count, row statuses and GP errors. Reject
aborted, incomplete or failed runs.

Suites read optional MOS declarations once before measurement:
`AgonVec$Platform` (`hardware` or `emulator`), `AgonVec$Emulator` (`fab`),
`AgonVec$HostOS` (`linux` or `windows`), `AgonVec$HostArch` (`aarch64` or
`x86_64`), `AgonVec$MOSVersion`, `AgonVec$VDPVersion`,
`AgonVec$EmulatorVersion` and `AgonVec$HardwareID`. The last four accept
ASCII tokens of up to 32 bytes. Unknown values stay empty. These declarations
do not change the workload, aspect or reference classification.

After measurement the game creates one new schema-2 file in the SD root:
`/agonzone-bench-v2-000001.csv` through `/agonzone-bench-v2-999999.csv`.
Copy the printed file and keep its [build identity](#development-build-identity).
Check for `CSV ERR` even after `Benchmark OK`. A failed save can leave a
partial file. A successfully saved abort still has `run_status=ABORTED`.
For a like-for-like comparison use the same profile, aspect, seed and
platform. Rename the two copies on the host, then run:

```sh
python3 gameplay/tools/compare_bench.py baseline.csv candidate.csv > comparison.md
```

The tool reads schema 1 and 2 and prints Markdown deltas (candidate minus
baseline). When platform declarations are missing, including in schema 1,
verify the match independently and add `--same-platform`. This does not
override conflicting declarations. The tool checks status, GP errors,
measurement rules, workload and hashes. Exit status 0 means comparable, 1 flags warnings
or unmatched windows, 2 signals an input or usage error. Inspect the warnings
before interpreting FPS or bytes per frame. Use `--compare-sound` only to
compare and label differing PCM/SYNTH modes in otherwise matching reports.
Ordinary [session reports](GUIDE.md#session-reports) have no fixed work budget.
