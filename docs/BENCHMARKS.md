# Reproducible checks and benchmarks

Use [BUILD.md](../BUILD.md#host-checks) for the host fixture and
[suite commands and CSV comparison](../BUILD.md#benchmarks) for the
Development binary. The [interactive controls](../GUIDE.md#development-keys-only)
are useful for isolating failures. Release has session reports but no suites.

## Choose the comparison

| Question | Workload | Evidence |
|---|---|---|
| Did projection or packing change? | Stationary REF, then boundary and motion cases | Expanded PLOT bytes, line order and hashes |
| Did simulation change? | Seeded PLAY, fixed step budget | Starts, input hash and gameplay hash |
| Did a feature change cost? | Paired windows, both orders in Full | Confirmed time, bytes and long frames for the same work |
| Where is the time going? | CPU, UART replay, resident replay, then FULL | Geometry, transmission and residual wait separately |

The host fixture substitutes a clock, input, storage and VDP responses.
It can check command bytes and state, not hardware timing. An ADL execution
model can expose target-only mistakes and count instructions, but those
counts are not cycles. Use the actual target for frame pacing, responsiveness,
audio balance and SD behavior.

Use the [renderer and ADL probes](../tools/README.md) for camera sweeps,
linked instruction counts, UART and audio comparisons, startup or formatter
checks.

### Comparing agonvec with 0.2.0

Use the [Quick 16:9 platform baseline](PERFORMANCE.md#platform-baseline).
From the project root, compare the original hardware export with a new
hardware capture as follows. For emulation use `-emu.csv` instead. Confirm
the platform independently before using `--same-platform`: schema 1 has
no platform fields.

```sh
python3 gameplay/tools/compare_bench.py --same-platform \
  gameplay/tools/azbench-0.2.0-quick-16x9-hw.csv candidate.csv
```

Both references have 16/16 OK windows, zero General Poll errors and the
16:9 REF and PLAY hashes below. Check those first, then compare geometry
and audio bytes per frame, FPS bins and the longest frame. A change in
wire encoding can change traffic while preserving the expanded REF stream.
The [0.1.72 captures](PERFORMANCE.md#gameplay-era-measurements) are historical.

## 0.2.0 functional references

These values come from the 0.2.0 host checks and fixture expectations.
The [REF check](../src/dev/trials.inc) captures the stationary 32-object
direct stream at yaw zero. [Hybrid tests](../tests/hybrid.inc) compare
the expanded stream with that reference. Counts exclude setup and the
separate diagnostic display.

| Aspect | Direct / expanded bytes | Hybrid wire bytes | FNV-1a, hex | CSV decimal |
|---|---:|---:|---|---:|
| 4:3 | 1,945 | 1,245 | `abfc2c34` | `2885430324` |
| 16:9 | 2,131 | 1,291 | `9b86098c` | `2609252748` |

For **Quick and Full**, either aspect, the [PLAY fixture](../tests/benchmark.inc)
uses seed 42, Auto FULL, synthesis on, diagnostics off and FULL-P-D.
Expect one start, 3,600 steps, `end_hash=1385505737` and
`az_input_hash=2754501346` (`gameplay_hash` and `input_hash` in schema 1).
Quick has 16 rows, Full 85, Sound and Motor
two each. The latter two do not run PLAY. Do not expect a fixed frame
count for a fixed number of steps.

The [schema-2 adapter](../src/dev/benchmark_csv.inc) adds 82 `az_` fields
to the 89 AGONVEC fields. Check `row_index` from 1 through `row_count`,
`run_status`, each window's `status` and `az_gp_errors`. `confirmed`
counts successful GP echoes, including the final drain. FPS uses 120 ticks/s,
rounded to the nearest tenth. PLAY extrema and bins use complete right-closed
120-tick windows (`fixed_right`); the remainder contributes to the average.
Frame bytes exclude setup uploads. Paired setup appears only on the first leg.

`az_world_digest_v1` identifies the PLAY end state. The ordered values in
[`world_digest`](../src/dev/benchmark.inc) are converted individually to
unsigned 32-bit words. Starting at zero, XOR each word into the accumulator
and multiply by 16777619 modulo 2³². `az_suite_v1` identifies the separate
scene signatures: REF stream or world geometry, fixture state, motion and
PLAY decisions. Compare each only within its scene and configuration.

For a mismatch, check the build, aspect, seed and start count first.
Compare input decisions before attributing a changed final state to
collision or rendering. Replay the same step inputs singly and in varying
groups including zero-step frames. For an intentional behavior change,
record the first divergence and explain any updated expectations.

The [fixture dispatcher](../tests/frame_balance.c) accepts one case per
invocation. Alongside the examples in BUILD.md, use `bench-full` for both
pair orders, `bench-restart` for a second start, `scores-files` for
recovery and the [VDP fault cases](VDP.md#accounting-and-fault-tests)
for resource cleanup. Use `--aspect=4:3` and `--aspect=16:9` explicitly.

## Isolating a bottleneck

From PLAY in Development, `C` enters REF. Leave the camera stationary
at N=32 with detail timing off. `T` compares R-C, P-C, R-D and P-D.
The [automatic renderer sequence](../src/dev/windows.inc) allows 360
warm-up ticks and measures at least 1,200 ticks per window. In the CSV
suites, paired feature legs instead use 256 confirmed frames each.

`2` computes and captures geometry without sending it; periodic HUD work
remains. Capture a standalone frame in CPU or FULL-R before `3` (UART
replay) or `4` (VDP buffer replay). FULL-P references existing VDP state
and cannot provide a standalone replay. Replay includes frame completion
and display overhead, so it is not a raw UART speed test.

### CPU profiling

Clean Development and build with `make BUILD=development PROFILE=1`.
Use stationary REF, select `2`, leave `P` off, collect 30–60 seconds
and quit with `Q`. Clean and rebuild with `PROFILE=0` for comparisons.
The [profiler](../src/dev/profile.inc) reports raw ticks and call counts:

- `INTERSECT` is nested in `CLIP`; exclude it from the sum for `REST`.
  Geometry includes instrumentation overhead. Short samples can be biased
  by the phase of the MOS timer.
- [Timer reads](../include/profile.h) are repeated. Intervals above 120
  ticks are rejected. Require zero bad intervals and a valid `REST`.
  The 4,096 empty pairs include loop and accumulation overhead. Do not
  subtract the calibration blindly.
- Clip maxima A/B/D are absolute factors and divisor. The wide count is
  for observed products outside signed 32 bits, not a proof of bounds.
- For a division microbenchmark, compare checksums within equivalent
  signed or unsigned paths before timing. Include loop, loads and call
  overhead. Synthetic operands do not reproduce the mix in a scene.

## Recording a result

Save the original CSV with version, platform, emulator and firmware
versions, SDK, flags, profile, aspect, seed and audio settings. Check the
clock against wall time before translating ticks to seconds. Reject
aborted runs, missing windows, non-OK rows or GP errors. Inspect the
[comparison tool](../gameplay/tools/compare_bench.py) warnings before
interpreting deltas. Compare fixed scenes first; matching seeds alone do
not make PLAY runs equivalent. Report setup costs separately and include
the longest frame alongside average FPS. See [measured examples](PERFORMANCE.md).
