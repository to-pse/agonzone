# From input to a frame

The [Makefile](../Makefile) builds two variants of the same game.
`AGONZONE_RELEASE_BUILD` removes development scenes, instrumentation and
benchmark controls. Live diagnostics, statistics and session CSV output
are available in both. The `.inc` files are included in a C translation
unit and often share its static state. Follow the include chain before
moving a function or adding a new global.

## Main loop and state

| Start here | Responsibility |
|---|---|
| [main.c](../src/main.c) | Parse options, select video and renderer, own `run()`, drain pending frames on transitions and release resources. |
| [attract.inc](../src/attract.inc), [play.inc](../src/play.inc), [input.inc](../src/input.inc) | Title, demo and game entry, input sampling, pause, Auto-Play and manual takeover. |
| [gameplay.c](../src/gameplay.c), [gameplay.h](../include/gameplay.h) | Fixed-step movement, collision candidates, shots, combat and shared state types. |
| [cycle.inc](../src/cycle.inc), [world.inc](../src/world.inc) | Game progression, terrain generation, placement and local coordinates. |
| [highscore.c](../src/highscore.c), [score_screen.inc](../src/score_screen.inc) | Persistent table and initials page. AGONVEC `scoreedit` handles mask input, repeats and the action timeout at two ticks per UI step. AGONZONE draws the fixed slots. See [eligibility and recovery](../GUIDE.md#playing-and-saving-scores). |
| [session.inc](../src/session.inc), [csv.inc](../src/csv.inc) | Aggregate confirmed play, format reports and write files. Development adds [suite orchestration](../src/dev/benchmark.inc). |

`begin_play()` distinguishes a manual start, Auto restart and demo.
`seeded_game()` initializes the terrain and independent random streams.
Domains 1–8 cover terrain, game, opponent placement, enemy decisions,
missile waves, saucer, volcano and player automation respectively.
The demo cycles seeds 42, 1 and 65535. Keep new visual effects from
consuming gameplay random numbers. Turning Auto off detaches the controller;
it does not restore high-score eligibility for that game.

`game_steps()` consumes two MOS ticks per simulation step, retains an odd
tick and limits catch-up to eight steps. Excess whole steps are discarded.
At 120 ticks/s that is nominally 60 simulation steps/s. A frame can also
have no step. Preserve input edges across these boundaries and reset the
clock on resume so paused time does not advance combat.

Within `battle_play()`, [Auto-Play](../src/player_auto.inc) chooses controls
per step. Player movement precedes enemy movement. The main opponent is
a [tank](../src/enemy_ai.inc) or [missile](../src/missile.inc); the
[saucer](../src/saucer.inc) has its own state. Player and incoming shots
have separate slots. Swept tests need both old and new positions; checking
only the final position can miss a crossing. [Impacts](../src/impact.c)
use a bounded pool. Radar advances every four steps, including intermediate
poses when several steps share one frame.

[Play](../src/play.inc) derives separate 16-bit streams with `world_stream()`.
AGONVEC `av_rng16_next()` advances only the word passed to it. Gameplay
uses the high byte; the [volcano](../src/panorama.inc) uses the full word.
Keep the draw order and masks at each call site so a fixed seed reproduces
the same decisions. Regenerating a world cell uses `world_mix()` directly.

## A moving window on the world

The 9×9 ring caches cells 480 units apart. `world_query()` uses the local
cache where possible; `world_cell()` can regenerate remote cells from their
coordinates and seed. Beyond 336 units on either player axis, `recenter()`
shifts the origin by whole cells and refills newly exposed strips. Returning
to a place must reproduce the same obstacles.

When adding an entity, check its coordinate units and update every live
position on recenter. Both ends of a shot move together. Hit coordinates
use twice the world displacement and the saucer uses 32 times that amount.
Test diagonal crossings, negative boundaries, return trips and respawns.
See [world fixtures](../tests/world.inc).

## Presentation

`run()` clears the back buffer and draws the horizon and panorama, then
[terrain](../src/world_draw.inc), opponent, debris, shots, impacts and
saucer. The sight, damage overlay and board follow. REF replaces the PLAY
scene with [fixed geometry](../src/dev/reference.inc). Both routes use
the [projection pipeline](PROJECTION.md) and [VDP transport](VDP.md).

[Sound events](../src/sound.inc) drive AGONVEC `audio_external` voices.
The game sets the channel plan, synthesis and priorities. The owner queues
commands in `sound_wire` for one explicit send after geometry. Development
checks running motors against the already accounted frame GP at a pair
boundary. Stop and busy checks use their own cursor barrier. A failed
audio exchange disables further probes on that owner for the session.
Waveforms and envelopes are configured at setup; the game batches events
and orders stops and retriggers for competing voices. The VDP runs the
envelopes without a stream of per-tick volume changes. The motor table in
[sound_motor.inc](../src/sound_motor.inc) has a [generator](../gameplay/g11_motor.py).
Check packet order with fixtures and levels at the actual audio output.

## Runtime boundary

The game and AGONVEC are GPL-3.0-or-later. Both variants statically link
the modified LGPL v3 agondev runtime subset from AGONRUNTIME-ADDON.
Startup avoids heap initialization,
handles partial redirection failures and uses 33 shared exit-callback slots.
The independent comparison helper, bounded exit implementation and integer
formatter have separate MIT terms, as does ez80math. Preserve the startup
attributions and zlib notice as well.

Before using a new libc function, check the manifest and supported formats
in `README.md` in the [external add-on](../BUILD.md#build-from-the-source-snapshot).
SDK declarations alone do not guarantee
a linked implementation. Verify the four direct objects and local archive
in the [link map](../BUILD.md#relinking-the-runtime); keep the
[license and source inventory](../THIRD-PARTY-NOTICES.md) in sync.
