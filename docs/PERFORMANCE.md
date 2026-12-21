# Performance evidence

These are **historical measurements**, not targets or guarantees for
0.2.0. FPS120 means frames per 120 MOS ticks. The later frame windows
count confirmed frames, not independently observed display changes.
Do not merge hardware and emulator runs or extrapolate from CPU timing.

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
