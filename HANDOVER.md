# AGONZONE engineering handover

**0.2.0** is a first-person wireframe tank game for the Agon Console8.
The eZ80 handles gameplay, projection and command generation. The standard
VDP draws the vectors and synthesizes sound. No firmware changes are needed.
Start with the [game](README.md) and [controls](GUIDE.md).

## Resume development

1. Follow [BUILD.md](BUILD.md) for agondev v0.23, the bundled runtime and
   ez80math 0.1.10. `make` produces `bin/agonzone.bin`. Use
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
4. For performance work, use the [measurement history](docs/PERFORMANCE.md)
   to choose a comparison, then establish a baseline on the target in use.
   The 0.1.72 platform results are historical; the 0.2.0 host checks do
   not establish Console8 or emulator frame rates.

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
