# Performance evidence

FPS120 means frames per 120 MOS ticks. The later frame windows
count confirmed frames, not independently observed display changes.
Do not merge hardware and emulator runs or extrapolate from CPU timing.

## Platform baseline

Use these original `0.2.0-signed12` Quick 16:9 exports as the primary
[agonvec comparison](BENCHMARKS.md#comparing-agonvec-with-020):
[Console8](../gameplay/tools/azbench-0.2.0-quick-16x9-hw.csv) and
[emulator](../gameplay/tools/azbench-0.2.0-quick-16x9-emu.csv).
Neither CSV records MOS, VDP or emulator versions. The [earlier setups](../README.md#get-started)
cannot establish those versions for these runs.

Both runs completed **16/16 windows** with status OK and **zero General
Poll errors**. Stationary REF produced geometry hash `2609252748` at
15.0 FPS120 on Console8 and 21.9 in emulation. Each frame used 1,291
wire bytes for 2,131 logical geometry bytes. PLAY used FULL-P-D, Auto FULL,
seed 42, radius 1,500, fade and diagnostics off, synthesis on, one start
and 3,600 steps. Both matched the [0.1.72 references](#gameplay-era-measurements)
for REF, gameplay (`1385505737`) and input (`2754501346`).

### PLAY frame pacing

| Platform | Version | Frames / ticks | Mean FPS120 | Min–max | Bins: <15 / 15–19 / 20–24 / ≥25 | Mean ms/frame | Longest (ticks) |
|---|---|---:|---:|---:|---:|---:|---:|
| Console8 | 0.1.72 | 1,415 / 7,208 | 23.6 | 18–30 | 0 / 3 / 37 / 20 | 42.45 | 10 |
| Console8 | 0.2.0 | 1,418 / 7,210 | 23.6 | 18–30 | 0 / 2 / 36 / 22 | 42.37 | 10 |
| Emulator | 0.1.72 | 1,756 / 7,208 | 29.2 | 25–30 | 0 / 0 / 0 / 60 | 34.21 | 8 |
| Emulator | 0.2.0 | 1,758 / 7,210 | 29.3 | 25–31 | 0 / 0 / 0 / 60 | 34.18 | 6 |

Minima, maxima and bin counts describe 60 complete 120-tick intervals.
The means use all ticks, with milliseconds calculated at a nominal 120 Hz.
The CSVs give the longest individual frame but no frame-time histogram
or percentiles. The emulator maximum fell from 8 to 6 ticks per frame
even as the busiest interval rose from 30 to 31 frames.

### PLAY traffic

Means below use byte sums divided by confirmed frames. Peaks are bytes
in a single frame. Savings compare geometry on the wire with logical geometry.

| Platform | Version | Logical B/f | Wire geometry B/f | Saved | Audio B/f | Peak geometry / audio | Total B/f |
|---|---|---:|---:|---:|---:|---:|---:|
| Console8 | 0.1.72 | 3,219.79 | 674.32 | 79.1% | 2.73 | 1,097 / 34 | 684.05 |
| Console8 | 0.2.0 | 3,222.05 | 673.77 | 79.1% | 2.85 | 1,097 / 44 | 683.62 |
| Emulator | 0.1.72 | 3,235.97 | 686.01 | 78.8% | 2.59 | 1,097 / 34 | 695.60 |
| Emulator | 0.2.0 | 3,237.18 | 685.34 | 78.8% | 2.53 | 1,097 / 34 | 694.87 |

Against 0.1.72, the [comparison tool](../gameplay/tools/compare_bench.py)
found unchanged per-frame byte counts in all 15 non-PLAY windows on each
platform. The largest absolute FPS120 shifts were +0.161 in dynamic world B
on Console8 and +0.106 in dynamic world C in emulation. PLAY gained
0.0434 (+0.2%) and 0.0252 (+0.1%) respectively using unrounded rates.
Audio bytes per frame rose 4.3% on hardware and fell 2.4% in emulation.
These single runs cannot distinguish small speed changes from run-to-run
variation or establish audio quality.

## Why both CPU and transport changed

The stationary 32-object scene on Console8 kept 243 lines and 1,945
direct geometry bytes while CPU geometry time fell from 89 ms in 0.1.25
to 34 ms in 0.1.30. Earlier culling reduced transformed vertices from
195 to 169. Outcode checks, cached edge offsets and native-width mesh
arithmetic cut CPU work without changing the reference stream.

| Console8, stationary | FULL FPS120 | CPU only | UART replay |
|---|---:|---:|---:|
| 0.1.25 | 6.6 | 11.0 | 15.0 |
| 0.1.30 | 10.0 | 28.5 | 15.0 |

Replay barely moved. In the MOS sender examined for 0.1.30, the CPU
waited for transmit permission and UART readiness byte by byte. A second
RAM buffer alone could not move that work off the eZ80. The VDP could
already draw while bytes arrived. The next changes reduced traffic and
overlapped the remaining reply wait with useful CPU work.

| 0.1.37 stationary REF, N=32 | Console8 FPS120 | Fab emulator FPS120 |
|---|---:|---:|
| FULL-R-C: direct, synchronous | 10.0 | 15.1 |
| FULL-R-D: direct, asynchronous | 12.3 | 18.5 |
| FULL-P-C: resident, synchronous | 12.0 | 19.9 |
| FULL-P-D: resident, asynchronous | 15.6 | 22.6 |

Compare rows with one variable changed. The [hybrid path](VDP.md)
reduced geometry to 1,245 transmitted bytes; the asynchronous path hid
part of the acknowledgement delay. Do not add the two FPS gains as if
they were independent time savings.

## Gameplay-era measurements

Quick, 16:9, FULL-P-D. The fixed scenes below isolate particular costs.
PLAY uses Auto, seed 42, sound on, diagnostics off and 3,600 steps.

Original schema-1 Quick exports for `0.1.72-signed12`:

- [Agon Console8 hardware](../gameplay/tools/azbench-0.1.72-quick-16x9-hw.csv)
- [Fab Agon Emulator on Windows](../gameplay/tools/azbench-0.1.72-quick-16x9-emu.csv)
  — emulator version **unknown**.

Both PLAY rows use radius 1,500, fade off and a single start. The CSVs
do not identify the firmware versions. Compare against the same platform
using the [CSV instructions](../BUILD.md#benchmarks).

| Window, FPS120 | Console8 0.1.61 | Console8 0.1.69 | Console8 0.1.72 | Windows emulator 0.1.72 |
|---|---:|---:|---:|---:|
| REF | 14.5 | 15.0 | 15.0 | 21.8 |
| Super tank | 21.6 | 23.6 | 23.5 | 30.0 |
| Missile | 21.6 | 23.7 | 23.6 | 30.0 |
| Dynamic world C | 17.6 | 21.6 | 21.6 | 28.4 |
| PLAY | 19.8 | 22.6 | 23.6 | 29.2 |

In 0.1.72 both platforms completed 16/16 windows with zero General Poll
errors and matching functional hashes. Over 7,208 ticks, Console8 confirmed
1,415 PLAY frames and Windows confirmed 1,756. Complete one-second bins
ranged from 18 to 30 FPS on Console8 and 25 to 30 on Windows. The longest
frames took 10 and 8 ticks respectively. A per-second minimum is not a
worst-frame bound.

The 0.1.69 and 0.1.72 PLAY runs had different input and gameplay hashes.
Changes to Auto steering, targeting and saucer timing altered the workload.
For example, the earlier Console8 run drew the saucer 234 times and the
later one never did. The extra 1.0 FPS cannot be assigned to rendering.

## Other cost measures

- In fixed 16:9 comparisons, resident missile drawing cut **model** traffic
  by 48.8% but **scene** geometry by 12.0%. Always state the denominator.
- During the 0.1.61–0.1.69 optimization series, bounded cell lookup cut
  the sampled collision `world_query` from 5,202 to 1,021 modeled ADL
  instructions. This measures a code path, not cycles or frames.
- Removing the PCM alternative reduced the documented 0.1.64 dual build
  from 344,098 bytes to 326,222 bytes in 0.1.65. The current game uses
  synthesis only. Those sizes predate the separate build variants.

Use the [benchmark procedure](BENCHMARKS.md) for a new comparison. If a
faster CPU path increases residual wait, inspect confirmed throughput,
wire bytes and long frames before calling it a regression.
