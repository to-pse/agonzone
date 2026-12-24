# AGONZONE engineering handover

**0.2.0** is a first-person wireframe tank game for the Agon Console8.
The eZ80 handles gameplay, projection and command generation. The standard
VDP draws the vectors and synthesizes sound. No firmware changes are needed.
Start with the [game](README.md) and [controls](GUIDE.md).

## Resume development

1. Follow [BUILD.md](BUILD.md) for agondev v0.23, AGONRUNTIME-ADDON 0.1.5,
   ez80math 0.1.10 and AGONVEC 0.1.10. `make` produces `bin/agonzone.bin`. Use
   `make BUILD=development` for `bin-development/agonzone.bin`, including
   interactive tests and benchmarks. Check `--version` on the target:
   the two files have the same name.
2. Locate the change in the [module map](docs/ARCHITECTURE.md).
   Both builds share the frame loop. Keep the simulation independent of
   render cadence, and preserve the direct renderer as a reference and
   fallback for the default **FULL-P-D** path.
3. Pick a [deterministic check](docs/BENCHMARKS.md) before changing behavior.
   The stationary REF scene tests rendering; seeded PLAY tests decisions
   across 3,600 simulation steps. Check both aspect ratios.
4. For agonvec integration, use the [0.2.0 platform baseline](docs/PERFORMANCE.md#platform-baseline)
   for the same target. Keep the 0.1.72 exports for historical comparisons.
   Record the local firmware and emulator versions when repeating a run.

## 0.2.0 build references

The original `v0.2.0` [clean builds](BUILD.md#build-from-the-source-snapshot)
used the bundled runtime. Use the separate add-on for current builds and
compare against these binaries. Host: Linux AArch64, GNU Make 4.4.1, agondev 0.23,
eZ80 Clang 15.0.7. Both used `OPT=-O2 PROFILE=0 PROJECTION_TEST=0`.

| Variant | File | Bytes | SHA-256 |
|---|---|---:|---|
| Release | `bin/agonzone.bin` | 189,105 | `f8a514a1e9232c90242d843244ed12f6deb8e5ad547266fb9f7af7fd487a86ef` |
| Development | `bin-development/agonzone.bin` | 325,491 | `7ecfa919749a7f210ff8b9ee249ad15e948ebbf4f2df5415dc26552aec7b5772` |

## Maintenance notes

- [Projection](docs/PROJECTION.md): coordinate bounds, rounding and clipping.
- [VDP](docs/VDP.md): resident programs, direct output and frame completion.
- [Development lessons](docs/DEVELOPMENT-LESSONS.md): compiler hazards,
  optimization choices and checks for toolchain changes.
- [Development tools](tools/README.md): renderer sweeps, ADL traces,
  runtime fixtures and their dependencies.
- [Third-party notices](THIRD-PARTY-NOTICES.md) and
  [relinking](BUILD.md#relinking-the-runtime): preserve matching sources,
  licenses and build instructions when changing dependencies.
