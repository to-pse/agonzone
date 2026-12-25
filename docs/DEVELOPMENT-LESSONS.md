# Development lessons

## Check the linked ADL code

A green host test does not validate target argument layout, register
lifetimes or stack addressing. With agondev v0.23, inspect the linked
caller and callee together, including library helpers. First determine
whether the output is **wrong** or just expensive.

### Failures worth keeping as regression cases

- **Endpoint reversal.** In 0.1.24 the generated swap sequence lost the
  original X coordinate. [emit_line](../src/plot.inc) now selects pointers
  to unchanged endpoints. Test a pen matching the second endpoint, a
  degenerate line, and a clipped line followed by a continuation. Check
  the emitted bytes, not just the line count.
- **64-bit report arithmetic.** A constant division produced short
  `LD.SIS` accesses to an ADL stack in a different bank from MB. The
  wrong quotient led to a write before the digit buffer and a hang after
  `PLAY `. Increasing stack space would not fix the address. The
  [session formatter](../src/session.inc) scales eight explicit bytes with
  carry, divides in 64 binary steps, rounds using the remainder and limits
  output to 18 digits. On a compiler upgrade, test with different MB and
  stack banks and guards around the buffer. A historical report case
  produced `82.43 s`, `2250 frames`, `27.3 FPS`.
- **Mixed variadic arguments.** With `-O2`, inlining a `%lu` read could
  fetch the high byte after advancing to the next argument. Keep
  `read_ulong(va_list *)` out of line in the
  [runtime formatter](../THIRD-PARTY-NOTICES.md#mit-runtime-additions)
  (`src/textformat.c` in AGONRUNTIME-ADDON).
  Vary the following argument without changing the 32-bit value. Check
  actual report text, return counts, truncation and zero-sized output.

An earlier, separate `-Oz` hash loop appeared to increment a pointer before
loading `*p++`. There is no isolated compiler reproducer for that observation.
When investigating a digest mismatch, compare indexed reads against a known
byte sequence, vary the adjacent field and serialize fields explicitly.
Do not treat every post-increment as faulty.

## Optimizations that depend on the target

| Area | Reason to retain the current form | What to check when changing it |
|---|---|---|
| [Outcodes and edges](../src/plot.inc) | An unsigned range check before a sign test avoided long multi-byte shifts. Precomputed byte offsets avoid repeated index multiplication. | Negative coordinates, exact viewport edges, stride and generated helper calls. |
| [Cell lookup](../src/world.inc) | Local comparisons and bounded wrap corrections are cheaper than repeated division. Remote queries still need floor semantics. | Negative half-cell boundaries, outside-ring queries and identical cell order after recentering. |
| [Ring traversal](../src/world_draw.inc) | Two contiguous runs per wrapped row avoid an index product for each cell. | Compare draw order, including empty cells and both wrap axes. |
| [XY packing](../src/object_programs.inc) | Reserving a group once and keeping `pack_xy` out of large mesh stack frames reduced spills. | Count call overhead and peak stack across the full chain, not just the loop body. |
| [Radar sweep](../src/radar.inc) | One signed component table and a quarter-turn offset preserve the original rounding order. | Compare all 256 angles and emitted bytes in both aspects. The host fixture has a `radar-table` case. |

The old reciprocal table needed multiplication and exact quotient
correction. In the 0.1.6 to 0.1.7 stationary Console8 comparison, FULL
fell from 5.0 to 4.2 FPS120. Do not trade exact [projection](PROJECTION.md)
for a lookup without measuring the complete path.

## Keep behavior measurable

For AI changes, compare several seeds and short demo windows as well as a
long run. Count direction reversals, time in each drive state, hits and
game length. An unchanged final score can hide oscillating controls.
For effects, check when a slot becomes available again: a longer saucer
flash once changed the next flight and hence the entire PLAY workload.

Keep a toolchain change separate from an algorithm change. Compare normal
outputs before collecting [performance data](PERFORMANCE.md). A smaller
instruction count need not improve throughput if the VDP is already busy.
