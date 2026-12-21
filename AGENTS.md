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

### Licensing and compliance

Public documentation and release artifacts must contain the required license texts, copyright notices, attributions and distribution obligations.

Internal licensing questions, legal interpretations, compliance discussions and release approval deliberations must be kept in local reports outside the public repository.

Report unresolved licensing issues to the maintainer before publication. Do not silently resolve or conceal them.

Do not include internal legal deliberations or pending review tasks in public documentation.
