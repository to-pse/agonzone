# Changelog

## 0.3.0

Changes since 0.2.0:

- Start from the title, high scores or demo with Space or joystick button 1.
  Button 1 selects the port for play and initials. The title alternates
  between the tank and super tank on successive attract cycles.
- Set `AgonVec$Aspect` in MOS to remember the display aspect across
  interactive starts. `--aspect` overrides it for one run.
- Read legacy high scores and migrate them on the next successful save.
  The shared AGONVEC initials editor and score store support recovery from
  backup and temporary files. A read error blocks saves for that session.
  **0.2.0 cannot read the new format.** See [saving scores](GUIDE.md#playing-and-saving-scores).
- Use AGONVEC 0.1.11 for input, timing, random numbers, vector text,
  resident VDP programs and audio. Build with the external
  [AGONRUNTIME-ADDON 0.1.5 and ez80math 0.1.10 sources](BUILD.md#build-from-the-source-snapshot).
- Record build IDs and platform information in Development benchmark CSV
  schema 2. The comparison tool also reads schema 1. Session reports
  remain on schema 1.
