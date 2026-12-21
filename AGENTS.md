# Working on AGONZONE

- Read [HANDOVER.md](HANDOVER.md) and the relevant source before editing.
  Keep changes focused. Preserve unrelated work and existing notices.
- Use [BUILD.md](BUILD.md) for commands. Keep Release and Development
  separate. Do not edit generated tables without checking their generators.
- Match verification to the request. For behavior changes, compare fixed
  seeds and step counts. For renderer changes, check both aspects, direct
  and resident output, and fallback. See [benchmarks](docs/BENCHMARKS.md).
- Report what ran, on which platform, and what remains unverified. Separate
  host checks, target instruction counts and measured frame rates.
- Keep public documentation in English. Update affected instructions with
  the change. Keep local paths, logs, captures and build products out of Git.
- Commit, push, tag or publish only when requested.
