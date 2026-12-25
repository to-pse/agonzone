# Integer projection and clipping

The [public geometry contract](../include/wireframe.h) and
[implementation](../src/wireframe.c) distinguish wide intermediates from
the bounded mesh working set. On the ADL target, `int` is 24 bits. A host
test using 32-bit `int` cannot expose every narrowing or promotion error.

## Camera and meshes

World and camera inputs are in −8192…8192 per component. X points right,
Y up and Z forward. A yaw byte spans one turn; cosine is sine 64 entries
ahead. For camera-relative `x,z`, `camera_raw()` returns Q14 numerators
`x*c - z*s` and `x*s + z*c`, with Y unscaled. Differences and sine terms
are bounded by 16384, so the two products and their sum fit `int32_t`.

Rotate the shared footprint once per yaw using two corners and their
negatives. Add the raw local offset to the raw center **before** dividing
by 16384. Rounding them separately changes vertices near the origin.
The C path adds 16383 to negative values before the arithmetic shift to
truncate toward zero. Only then store the bounded result in `MeshVertex`.
Project each visible vertex once. A box top can reuse the base's projected
X because yaw alone preserves equal X and Z along a vertical edge.

## Perspective

Clip against `z >= 16` before dividing. Reject an edge wholly behind the
plane; for a crossing, interpolate from the hidden end using wide operands.
Projection gives top-origin pixels, with each division truncated toward zero:

```text
screen_x = 320 + (horizontal_focal * x) / z
screen_y = 240 - (256 * y) / z
```

Default 4:3 uses horizontal focal length 256. For a display stretched to
16:9 it is 192, still at 640×480. The mesh path passes `3*x, 4*z` to
the 256-based divider, cancelling a factor of two for even X. Rescaling
an already rounded screen coordinate would lose precision. Small overlay
offsets use symmetric rounding in `aspect_dx()` instead.

| Component path | Preconditions and reason |
|---|---|
| [Signed12](../THIRD-PARTY-NOTICES.md#ez80math-0110) (`src/project_signed12.s` in ez80math) | Optimized ADL build, magnitude ≤1023, depth 128…0xffffff. C checks the range **before** narrowing. Assembly trusts its arguments. |
| Native unsigned | Magnitude ≤65535 and depth 16…0xffffff. The numerator `magnitude << 8` fits 24 bits. Divide, then restore sign. |
| General C | For other supported coordinates, use wide signed division. The general widescreen path can use `192*x/z` directly. |

Signed12 divides the magnitude multiplied by 256. The prefix above the
lowest 12 bits is at most 63, smaller than the minimum divisor of 128.
Twelve restoring steps therefore suffice. The name describes the division
path, not permission to pass an arbitrary signed 12-bit coordinate.

## Visibility and output

[Obstacle rendering](../src/mesh_draw.inc) tests the rounded center first.
For boxes and pyramids, `side` is `4*cx` or `3*cx` in widescreen. The
outer bound is `abs(side) <= 5*cz + 432`; the fast interior needs
`cz >= 108` and `abs(side) < 5*cz - 400`. These margins depend on the
current footprint, heights and camera Y of 45. Re-derive them if a mesh
or field of view changes. The ambiguous band needs per-vertex checks.

Shared outcode bits reject an edge; two zero codes accept it. Otherwise
`screen_clip()` intersects the viewport at X 0…639, Y 0…479. For `a*b/d`
the fast path uses native signed math when both magnitudes are ≤2047 and
the divisor fits signed 24 bits. Signed 16-bit factors allow a 32-bit
product; larger cases use a 64-bit product. Narrow for [PLOT](VDP.md)
only after clipping.

## Changing the math

Use the [host projection checks](../BUILD.md#host-checks) and compare
against exact division. Include both signs, depths 15/16 and 127/128,
magnitudes 1023/1024 and 65535/65536, viewport corners, all yaws and both
aspects. Compare the culled renderer to a full traversal around each margin.

For the [target integration test](../src/projection_test.c), clean
Development, build with `make BUILD=development PROJECTION_TEST=1` and
run the resulting program. It checks component boundaries and vertical
reuse in 4:3, not the entire widescreen renderer. Clean again before normal
builds. `FAST_PROJECTION=0` disables Signed12; the other ez80math helpers
can still be linked. See [BUILD.md](../BUILD.md#rebuilding-ez80math-0110)
for the C alternative.
