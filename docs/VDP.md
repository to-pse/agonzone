# VDP transport and frame completion

[The frame loop](../src/main.c) uses mode 129: 640×480, four colors,
double buffered, with pixel coordinates. `FULL-P-D` combines the hybrid
renderer (P) with asynchronous General Poll (D). Drawing and acknowledgement
are independent choices; use the [live controls](../GUIDE.md#live-controls-in-both-builds)
to change one at a time.

`av_vdp_enter_split` sends mode 129, pixel coordinates and cursor off in
three MOS writes (2/4/3 bytes). The game sets the palette. Complete and
account for any pending GP before changing modes. After audio and resident
cleanup, call `av_vdp_leave_split` once for mode 0 and cursor on (2/3 bytes).
On a transport fault it still sends both commands and returns false.

## Two ways to draw the same geometry

**FULL-R** sends direct PLOT commands. [plot.inc](../src/plot.inc) packs
opcode 25, mode and two little-endian 16-bit coordinates. An absolute
MOVE followed by DRAW takes 12 bytes; continuing from the pen takes six.
An edge can be reversed if its other end matches. Preserve the cursor over
a command-buffer flush, but invalidate cached state at frame start and
when another drawing sequence changes its meaning. Segment order matters
even when the endpoints describe the same shape.

**FULL-P** reuses [resident programs](../src/object_programs.inc).
For an intact box or pyramid, `COPY_REF` creates two views of shared
four-byte XY blocks. SET sees contiguous points. CALL sees PLOT prefixes
interleaved with references to those points. Reserve the complete update
before packing: 11 bytes of SET overhead, four bytes per vertex and six
for CALL. That is 49 bytes for a box and 37 for a pyramid. The VDP still
draws the lines. [Model programs](../src/tank_program.inc), HUD, radar
and background also use resident data.

The [HUD](../src/vector_hud.inc) uses AGONVEC `text_relative` to compile
digits at heights 20 and 12. FULL-R copies a digit program after a cell
MOVE. FULL-P uses MOVE/CALL in a 12-byte slot and updates only the changed
span. Labels and pages use the relative line writer: every visible cell
starts with its own absolute MOVE, followed by the complete relative
glyph. Round each origin from its layout anchor, separately from the
glyph's local X coordinates. No additional glyph bank is needed.

Keep the direct route for clipped geometry and cases where the planned
MOVE sequence changes. For example, two vertices can land on the same
pixel. `emit_program()` checks the incoming pen and each planned break
before it writes anything. Compare expanded output with direct output,
including pen position, color and subsequent draws.

One AGONVEC `resident_group` shares the frame transport. The object plan
uses SOURCE for the points and PLOT prefixes (`0x5A50–59`, `0x5A8C–9F`).
SET updates their bytes through the XY views without replacing the source
blocks. The other ranges are CHECKED. Leave `0x5A81/82` alone; claim the
optional page `0x5A79` only on first use. Page replacement needs no new
claim or drawing fence. Development replay uses a separate plan for
`0x5A41`, keeping CLEAR, WRITE header and payload in separate blocks.

Claim on the hidden page before replacing a marker. Verify the expanded
lengths before inline SETs. A busy ID must survive. Normal play can fall
back to FULL-R-D; a benchmark requesting P must flag that change instead
of recording R as P. Drain a measured GP before group I/O. Fence once
after setup and once after releasing the owned IDs in descending order,
views before sources. After a transport fault, use group emergency cleanup
without requesting another reply.

## One outstanding frame

1. Batch commands in the 4096-byte CPU buffer. `av_vdp_send` needs an explicit
   length because the stream contains zero bytes. End the frame with swap
   `23,0,0xC3` and send the remaining bytes.
2. One `av_vdp` owns the stream. `av_vdp_request_measured` checks
   continuity of MOS `sysvar_gp` and requests
   `23,0,0x80,(previous+1) mod 256`. MOS owns the response byte. Do not
   clear it or share the channel with another poll producer.
3. In D, prepare frame N+1 while N completes. **Before the first send**
   of N+1, `send_bytes()` completes N, even if a full command buffer forces
   an early flush. Drain before pause, scene or mode changes, measurement
   boundaries and exit. A loop with no geometry transmission also needs a
   completion point. Use `av_vdp_drain_measured` explicitly: an implicit
   drain in a subsequent send would lose the measurement.
4. Accept only the expected echo. An unchanged value can still be pending.
   An unexpected change is a mismatch. The deadline is 120 MOS ticks from
   the request; bounded polling also handles a stopped clock. Stop on failure,
   clear pending state and report the error. Never retry into an ambiguous
   stream or credit the failed frame.

Variant C waits for the same echo immediately, with a null gate. A uses a
separate drawing flush and pixel query; B uses the query alone.
`av_vdp_pixel_measured` preserves unrelated reply flags. Missing point
replies now stop the run at the same tick or poll limit as GP.
A completed fence is not an independent measurement of physical scanout.

## Audio on the frame transport

The [sound code](../src/sound.inc) binds one `av_audio_external` owner
to the same `av_vdp`. Append directly to the 144-byte wire buffer. Send
the occupied span once after geometry, before HUD, swap and the frame GP.
There is no automatic flush or drain. Complete a pending frame before
setup, stop, diagnostics or release.

Only Development checks running motors. At a pair boundary, pass the
actual READY or BLOCKED result to `av_audio_external_ack_gp` immediately
after `commit_async()`. The GP must follow the last audio write on this
ordered stream. Never save the result for a later write. Stop and busy
checks still require their own cursor barrier.

An audio setup timeout disables sound for the session. A lost diagnostic
reply ends the test; do not reuse an uncertain reply slot. Release only
channels with a confirmed ENABLE, even after partial setup. On transport
failure send the audio resets, emergency resident cleanup and split leave
without requesting further replies.

## Accounting and fault tests

Use `av_vdp_now()` for coherent unsigned 32-bit MOS timestamps. Keep the
original `av_vdp_fence.start` until completion. `complete_async()` passes
the existing gate timestamp and measures the remaining wait. A first
match is READY, a later match is BLOCKED even within the same tick. Neither
IDLE nor ERROR confirms a frame. `commit_async()` attributes the remaining
wait to N's fence; subtract it from N+1 geometry exactly once. In
[balance.inc](../src/dev/balance.inc) check that ready plus blocked equals
the number of flips in D. Keep setup bytes, logical geometry, transmitted
geometry, audio and total traffic distinct.

The [host fixture](../tests/frame_balance.c) models buffer references and
echoes. Use `start`, `start-fallback`, `hybrid`, `hybrid-scenes`,
`hybrid-busy`, `hybrid-timeout` and `hybrid-esc` to exercise ownership,
expanded bytes and cleanup. `fences`, `deadline-send` and `deadline-gate`
check sampling, same-tick classification and the 119/120 boundary.
`pixel-frame`, `pixel-play`, `pixel-init`, `pixel-title` and `pixel-release`
drop point replies. `bench-gp` and `bench-busy` check that suite
failures stay visible. See [benchmark methodology](BENCHMARKS.md).
