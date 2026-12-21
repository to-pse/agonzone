# AGONZONE

**0.2.0 · Release candidate for the Agon Console8**

Both builds statically link the included, modified [agondev v0.23 runtime](third_party/agondev-runtime-0.23/)
under the [GNU LGPL v3](LICENSES/LGPL-3.0.txt), with separately licensed
helpers. [Build or relink with your changes](BUILD.md#relinking-the-runtime).

AGONZONE is a first-person wireframe tank game. Track an opponent on radar,
turn to line up a shot and use the terrain for cover. The landscape is
generated from a seed: drive back and you'll find the same obstacles.

![An enemy tank at close range, with radar above the gunsight and obstacles on the horizon](docs/screenshots/battle.png)

| Title screen | Incoming missile | Saucer in flight |
|:---:|:---:|:---:|
| ![Wireframe tank beneath the AGONZONE title](docs/screenshots/title.png) | ![A missile closing in on the gunsight](docs/screenshots/missile.png) | ![A flying saucer crossing the battlefield](docs/screenshots/saucer.png) |

## Get started

You need an Agon with MOS, a VDP supporting double-buffered 640×480 graphics,
buffered commands and General Poll, an SD card and a keyboard. A joystick
on either port is optional. Score file rotation requires the `ffs_rename`
and `ffs_unlink` calls available from MOS 3.0.
The development reference setups are:

| Platform | MOS | VDP |
|---|---|---|
| Heber Agon Console8 | 3.0.2 Arthur | 2.16.0 Bistromathics |
| Fab Agon Emulator 1.3.0-beta1 | 3.2.0 beta1 | 2.16.0 |

These are reference configurations from earlier development builds. Minimum
firmware versions and platform results for 0.2.0 have not been established.

1. [Build with agondev v0.23](BUILD.md). `make` builds Release by default.
2. Copy `bin/agonzone.bin` to the root of the SD card or the emulator's
   SD directory. No separate graphics or sound files are needed.
3. From the SD root in MOS, run `runbin agonzone.bin`. Use
   `runbin agonzone.bin --help` for options or `--version` to check the build.

## Play

Press **Space** or **joystick button 1** at the title, high scores or demo.
Release it before firing. Left alone, the game shows the tank and super tank
titles alternating with scores, ten seconds per page, then plays a demo for
up to 30 seconds. Fire starts a fresh game even during the demo.

| Keyboard | Joystick | Action |
|---|---|---|
| ↑ / ↓ | Up / down | Drive forward / reverse |
| ← / → | Left / right | Turn |
| Space | Button 1 | Fire; hold to shoot again once the shot and impact have cleared |
| Tab | | Pause / resume |
| A | | Toggle Auto-Play. Steer or fire to take over. |
| D | | Toggle live diagnostics |
| Q / Esc | | Quit to MOS |

The red radar tracks the tank or missile. The sight changes shape when
aligned with the enemy, even behind cover. One hit costs a life. You start
with **three lives**, respawn automatically and earn one extra life at
**15,000** and another at **100,000** points.

| Target | Points | Watch for |
|---|---:|---|
| Tank | 1,000 | Incoming shells; low obstacles may leave you exposed. |
| Missile | 2,000 | Can replace a tank on timeout or by chance from 10,000 points. Shoot it low before it rams you. |
| Super tank | 3,000 | A faster opponent that can appear after six missile launches. |
| Saucer | 5,000 | A separate crossing target from 2,000 points. |

After game over, enter three initials for a qualifying top-ten score. Use
up/down to change a character, left/right to move and fire to advance or
save. The game writes `/agonzone.hi`. Fixed seeds, demos and any use of
Auto-Play exclude a game from the table.

Sound is synthesized on the VDP. Game sound is on and demo sound is off by
default. Keep **4:3** unless your display stretches the picture to **16:9**.

```text
runbin agonzone.bin --aspect=16:9 --demo-sound
runbin agonzone.bin --auto=full --seed=42 --statistics
```

See [controls, launch options and reports](GUIDE.md) for all keys, including
renderer and enemy controls, and [building, testing and benchmarking](BUILD.md)
for the Development and Release variants.

## Credits and license

Copyright (C) 2026 Tobias Erichsen. Developed with assistance from ChatGPT.
Thanks to the Agon community, the MOS, VDP, agondev and Fab Agon Emulator
developers, and the people who tested the game on hardware and in emulation.
AGONZONE builds on work from AGONOIDS and includes its own models and sounds.

AGONZONE is free software under the [GNU GPL, version 3 or later](LICENSE),
without warranty. See [third-party notices](THIRD-PARTY-NOTICES.md) for
attributions, source availability and the runtime notice to check before
binary distribution.
