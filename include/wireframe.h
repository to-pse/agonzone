/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef WIRE_FRAME_H
#define WIRE_FRAME_H
#include <stdint.h>
/* Set once before compiling display lists. Small screen-space offsets
 * round symmetrically, unlike the perspective divide (towards zero). */
extern uint8_t widescreen;
static inline int aspect_dx(int dx) {
    if(!widescreen) return dx;
    return (3*dx+(dx<0?-2:2))/4;
}
/* Camera space: x right, y up, z forward. Coordinates in integer world units.
 * Supported input range: -8192..8192 per component. */
typedef struct { int32_t x,y,z; } Point3;
typedef struct { int32_t x,y; } Point2;
/* Clip to z >= 16, then project to top-origin screen coordinates.
 * Output is not screen-clipped. Return zero for fully hidden segments. */
int project_edge(Point3 a, Point3 b, Point2 *p, Point2 *q);
/* Q14 yaw; world and camera components each within +/-8192. */
Point3 camera_transform(Point3 world, Point3 camera, uint8_t yaw);
/* Q14 raw X/Z, unscaled Y. Same bounds as camera_transform. */
Point3 camera_raw(Point3 world, Point3 camera, uint8_t yaw);
Point3 camera_finish(Point3 raw);
/* Shared square footprint of the box and pyramid. */
enum { MESH_HALF=40, BOX_HEIGHT=60, LOW_HEIGHT=BOX_HEIGHT/2, PYRAMID_HEIGHT=80 };
int sin_q14(uint8_t angle);
void mesh_offsets(Point3 offsets[8], uint8_t yaw);
/* Native ADL slots for the bounded mesh working set only. Raw Q14 values,
 * generic projection and the clipping APIs retain their wide coordinates.
 * Mesh components after rotation fit +/-32768; projection requires z>=16.
 * A non-null base must already have been projected at the same X/Z. */
typedef struct { int x,y,z; } MeshVertex;
typedef struct { int x,y; } MeshPoint;
/* Only the intersection for a cached mesh edge: a.z < 16 <= b.z. */
Point2 project_cut(MeshVertex a,MeshVertex b);
void mesh_vertex(MeshVertex *out, const Point3 *raw, const Point3 *offset);
void mesh_project(MeshPoint *out, const MeshVertex *v, const MeshPoint *base);
/* Requires camera-space z >= 16. */
Point2 project_vertex(Point3 p);
/* Same X/Z as an already projected vertex; z >= 16. */
Point2 project_vertical(Point3 p, int32_t screen_x);
int screen_clip(Point2 *a, Point2 *b);
#endif
