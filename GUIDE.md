# AGONZONE controls and options

[Getting started](README.md) · [Build and benchmarks](BUILD.md)

## Launch options

Use `runbin agonzone.bin` followed by space-separated options. Use the exact
lowercase spelling and attach values with `=`. Repeated settings take the last
valid value. An invalid option stops parsing with an error.

| Both Development and Release | Default | Effect |
|---|---|---|
| `--help` | | Print the build's help and exit immediately. |
| `--version` | | Print version and build type and exit immediately. |
| `--aspect=4:3` / `--aspect=16:9` | `AgonVec$Aspect`, then 4:3 | Use square pixels or compensate for a display stretched to 16:9. The video mode stays the same. |
| `--seed=N` | variable | Decimal 1–65535. Start each new game with the same seed. The attract demo uses its own seeds. |
| `--auto=off` / `--auto=full` | off | Start at the title or go straight into repeating Auto-Play. |
| `--sound` / `--no-sound` | on | Enable or mute game audio. Muting also silences the demo. |
| `--demo-sound` / `--no-demo-sound` | off | Allow audio during the demo if game sound is enabled. |
| `--highscore` / `--no-highscore` | on | Allow eligible scores to be entered and saved. Disabling entry still loads the table. |
| `--diag` / `--no-diag` | off | Set the initial state of the live display toggled by `D`. |
| `--statistics` | off | Print session statistics on exit without writing a CSV. |
| `--report` | off | Enable statistics and request a session CSV on exit. |

For interactive starts on MOS 3.0 or later, use `SET AgonVec$Aspect 16:9`
or `SET AgonVec$Aspect 4:3` at the MOS prompt to set the default.
`--aspect=4:3` or `--aspect=16:9` overrides that setting. Only the exact
strings `4:3` and `16:9` are accepted from MOS. Missing, empty, invalid or
unreadable values fall back to 4:3. Use `UNSET AgonVec$Aspect` to clear it.

**Development only:** `--benchmark` and `--benchmark=quick` select Quick.
`--benchmark=full`, `--benchmark=sound` and `--benchmark=motor` select
the other [benchmark profiles](BUILD.md#benchmarks). Release rejects all five
forms. Suites ignore the MOS setting and use 4:3 unless you specify an
aspect on the command line. A benchmark with sound finally set to off is an error.

## Playing and saving scores

Press button 1 at the title, high scores or demo to start and select that
joystick. If both joysticks start at once, port 1 wins. Space starts with
the current port (initially port 1). The selection stays through respawns,
automatic restarts, attract pages and demos. Each button held at start
must be released before it can fire again.

Use the arrow keys or the selected joystick for movement and initials,
Space or button 1 to fire or confirm. The other joystick is ignored during
play and initials entry. Button 2 is unused. `Q` or `Esc` exits, including
during initials entry, where it cancels the unsaved entry.

In PLAY, `Tab` pauses and resumes; release fire before resuming. `A` switches
Auto-Play on or off. Manual movement or fire takes over from Auto-Play.
If Auto stays active it starts another game about two seconds after game
over. Press `A` during that interval to stop automatic restarts. Fire during
the attract demo always starts a new manual game.

Only a positive score that fits in the top ten qualifies; equal scores go
after earlier ones. Demos, fixed seeds, any Auto use in that game and
Development measurement or CPU/replay runs are ineligible. The live display,
statistics/report options and `R`/`E` controls alone do not prevent entry.
Initials start at `AAA`. Up/down cycles letters, digits and punctuation;
left/right selects a position. Fire advances or confirms on the third
character. The game accepts the initials 15 seconds after entry or the
last edit, move or advance. Direction repeats restart the countdown;
holding fire does not. An edit on the deadline is too late to change
the saved initials.

Use a writable SD root. The game looks for valid scores in `/agonzone.hi`,
then `/agonzone.bak`, then `/agonzone.tmp`. It verifies a temporary file
before rotating saves. If saving fails, the new score stays in memory for
this run. Leave the backup and temporary files in place for recovery.
If a read fails, the game can still display a valid fallback but will
not save scores for the rest of the session.

Loading an `AGONZONE-HIGHSCORES-1` file does not change it. The next
successful save writes `AGONVEC-HIGHSCORES-1` with game ID `AGONZONE`
and keeps the previous valid main file as `/agonzone.bak`. The original
AGONZONE 0.2.0 cannot read the new format. Keep a separate copy of the
old file if you plan to switch back, as later saves rotate the backup.

## Live controls in both builds

| Key | Action |
|---|---|
| `D` | Toggle the two-line diagnostic overlay. |
| `G` | Switch between FULL-P (uses VDP-resident drawing programs) and FULL-R (direct drawing). |
| `1` | Select FULL-R directly. |
| `F` | Cycle frame acknowledgement: A = flush then pixel query, B = pixel query, C = synchronous General Poll, D = asynchronous General Poll. |
| `R` | Toggle enemy fire. Shells already in flight remain dangerous. |
| `E` | Cycle a live tank between AI, stationary and off; replace a missile with a tank. Unavailable during destruction. |

`D`, `G`, `1`, `F` and `R` also set options on the title and score pages.
During the demo use `D`, `G`, fire or quit. The initial setting is FULL-P-D;
if VDP program setup fails the game falls back to FULL-R and disables
switching back to FULL-P. An acknowledgement timeout or mismatch stops the
run. If audio setup fails, PLAY can continue with `NO AUDIO` in diagnostics.

The first line shows FPS, the minimum over complete active seconds, renderer
and acknowledgement, seed, Auto state and General Poll (GP) errors. `--`
means no complete minimum is available. `O/V/L` counts visible objects,
transformed vertices and lines. `TX`, `GEO`, `AUD` and `LOG` show bytes per
frame: total outgoing traffic, geometry, audio and equivalent expanded
geometry. LOG is a reference, not extra traffic.

## Session reports

```text
runbin agonzone.bin --statistics
runbin agonzone.bin --auto=full --seed=42 --report
```

Quit with `Q` or `Esc`. The PLAY summary counts confirmed manual and automatic
frames across games, excluding menus, pauses, attract demos and test windows.
It includes average FPS, complete one-second windows, longest frame, GP errors
and traffic statistics. There are 120 MOS ticks per second. `MIXED` marks
settings or seeds that changed. The overlay and report switches are independent.

`--report` writes `/azsession-0.3.0.csv` (schema 1). With no confirmed PLAY
frames and no session errors there is no CSV. Sessions try the unsuffixed
name first, then `-001` through `-999` before `.csv`. Development benchmark
suites instead create a [numbered schema-2 file](BUILD.md#benchmarks).
Check the printed path and any `CSV ERR` message before copying the file.

## Development keys only

Use a normal Development build for these tests. The title and score pages
provide shortcuts; some tests run to completion and exit to MOS. `Q`/`Esc`
quits. These keys are separate from the normal PLAY controls above.

| Context | Keys |
|---|---|
| Renderer tests | `C` toggles PLAY/reference scene (REF). In REF, `W/S` move, `A/D` turn, `+/-` adjust object count from 8 to 128. `P` toggles detail timing; `B` starts a measurement window. |
| In a running scene | `2` selects CPU. After capturing a frame in FULL-R or CPU, `3` replays over UART and `4` replays from a VDP buffer if available. Use `1` for FULL-R. |
| Automatic comparisons | `T` hybrid renderer, `V` reference sequence, `O` isolated object programs. |
| Scripted tests in FULL | `Y` driving/contact, `U` fire, `J` tank, `K` low cover, `L` AI, `H` sight, `M` combat, `I` game cycle, `Z` high scores in RAM, `X` aspect chart. |
| Paired tests in FULL | `N` radar off → on, `9` reverse; `6` sound off → on, `7` reverse. |
| Listening test (`5`) | `1/2/3` idle/rev/coast, `4/5` player/enemy fire, `6/7/8/9` cover/kill/loss/bump, `B` blocked, `P` ping, `A` alarm, `L` life, `M` mix, `R` double fire, `T` retrigger test, `0` stop and check. |

The following **previews start from the title or score pages**. In each,
`P` pauses, `G` changes renderer and `6`/`7` compare the preview cases in
forward/reverse order. Here `A/D` turn or step the view; `W/S` drive where
supported. Use Space to fire in combat previews.

| Start | Preview controls |
|---|---|
| `W` world | `1` start, `2` return trip, `B` contact, `3` coordinates, `4` tank return, `5` respawn/wrap, `V` range, `F` scaling, `T` workload. |
| `4` super tank | `1` AI, `2` movement, `V` close, `B` obstacle, `T` pivot, `4` bonus, `5` selection, `R` enemy fire. |
| `3` missile | `1` direct, `2` zigzag, `B` obstacles, `V` fly-by, `4` bonus, `T` sound distances, `U` saucer. |
| `0` saucer | `V` crossing, `1` player shot setup, `2` enemy shot setup. |
| `8` panorama | `0/1/2` start/volcano/moon, `V` eruption, `H` hide/show foreground. |
