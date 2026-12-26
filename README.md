# AGONZONE 0.3.0

**A Battlezone-inspired 3D vector arcade game for the Agon platform.**

AGONZONE brings classic wireframe tank combat to the Agon Console8. Navigate a procedurally generated battlefield, track enemy tanks on your radar, dodge incoming missiles and hunt flying saucers.

Featuring authentic vector graphics, synthesized sound, joystick support, an arcade-style attract mode and persistent high scores. See the [changelog](CHANGELOG.md) for changes since 0.2.0.

![An enemy tank at close range, with radar above the gunsight and obstacles on the horizon](docs/screenshots/battle.png)

| Title screen | Incoming missile | Saucer in flight |
|:---:|:---:|:---:|
| ![Wireframe tank beneath the AGONZONE title](docs/screenshots/title.png) | ![A missile closing in on the gunsight](docs/screenshots/missile.png) | ![A flying saucer crossing the battlefield](docs/screenshots/saucer.png) |

## Get started

1. Check [GitHub Releases](../../releases) for a prebuilt `agonzone.bin`.
   If none is available, [build from source](BUILD.md). Running `make`
   produces `bin/agonzone.bin`.
2. Copy `agonzone.bin` to the root of your SD card or the emulator's SD
   directory. No separate graphics or sound files are needed.
3. From the SD root in MOS, run `runbin agonzone.bin`.
   For launch options, run `runbin agonzone.bin --help`.

Use the keyboard or plug a joystick into either port.

The author playtested 0.2.0. In the [Quick 16:9 benchmarks](docs/PERFORMANCE.md#platform-baseline),
Auto-Play averaged 23.6 frames per 120 MOS ticks on Console8 and 29.3 in
emulation. Both runs completed all 16 windows without General Poll errors.
The exports do not identify the firmware or emulator versions.

These earlier setups are examples. See [system requirements](BUILD.md#target-system)
for the graphics, polling and high-score file operations the game uses.

| Platform | MOS | VDP |
|---|---|---|
| Heber Agon Console8 | 3.0.2 Arthur | 2.16.0 Bistromathics |
| Fab Agon Emulator 1.3.0-beta1 | 3.2.0 beta1 | 2.16.0 |

## Play

Press **Space** or **joystick button 1** at the title, high scores or demo.
Button 1 selects that joystick for play and initials. Space keeps the
current port (initially port 1). Release the start button before firing.
Left alone, the game shows the title for ten seconds, then the high scores
for ten seconds, then plays a demo for up to 30 seconds. Each completed
cycle switches the title model between the tank and the super tank.
Fire starts a fresh game even during the demo.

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
Auto-Play exclude a game from the table. The next save upgrades old scores
to the AGONVEC format, which the original 0.2.0 cannot read. See
[saving and recovery](GUIDE.md#playing-and-saving-scores).

The default is **4:3**. If your display stretches the picture to **16:9**,
use `--aspect=16:9` for one run or `SET AgonVec$Aspect 16:9` at the MOS
prompt for interactive starts. Game sound is on by default;
the demo is silent unless you add `--demo-sound`.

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
without warranty.

Both builds compile AGONVEC 0.1.11 and statically link the modified agondev v0.23 runtime from
[AGONRUNTIME-ADDON 0.1.5](BUILD.md#build-from-the-source-snapshot)
under the [GNU LGPL v3](LICENSES/LGPL-3.0.txt), with separately licensed
helpers. Optimized builds also link ez80math 0.1.10.
[Build or relink with your changes](BUILD.md#relinking-the-runtime).
See [third-party notices](THIRD-PARTY-NOTICES.md) for attributions, source
availability and distribution terms.
