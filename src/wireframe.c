/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "wireframe.h"
#include "profile.h"
#ifdef AGONZONE_USE_EZ80MATH
#include "ez80math.h"
#endif
#define NEAR 16L
#define FOCAL 256L
uint8_t widescreen;
static Point3 intersect(Point3 a, Point3 b) {
    PR_START(t);
    int32_t n=NEAR-a.z, d=b.z-a.z;
    Point3 p={a.x+(b.x-a.x)*n/d,a.y+(b.y-a.y)*n/d,NEAR};
    PR_END(t,PR_NEAR);
    return p;
}
/* Exact native-width projection. agondev eZ80 uses 24-bit int.
 * Unsigned numerator fits in 24 bits for |coordinate| <= 65535.
 * Host builds use unsigned int of at least 24 bits as well. */
#include <limits.h>
#if UINT_MAX < 16777215UL
#error Projection requires unsigned int of at least 24 bits
#endif
static inline int32_t project_fallback(int32_t v, int32_t z) {
#ifndef AGONZONE_REFERENCE_PROJECTION
    if (v >= -65535L && v <= 65535L && z >= NEAR && z <= 16777215L) {
        unsigned int magnitude = (unsigned int)(v < 0 ? -v : v);
#ifdef AGONZONE_USE_EZ80MATH
        uint32_t q = ezm_project((uint16_t)magnitude, (uint32_t)z);
#else
        unsigned int q = (magnitude << 8) / (unsigned int)z;
#endif
        return v < 0 ? -(int32_t)q : (int32_t)q;
    }
#endif
    return FOCAL*v/z;
}
#if !defined(AGONZONE_REFERENCE_PROJECTION) && defined(AGONZONE_FAST_PROJECTION) && \
    defined(AGONZONE_USE_EZ80MATH) && UINT_MAX == 16777215UL
#define USE_SIGNED12
#endif
static inline int32_t project_component(int32_t v, int32_t z) {
    PR_INC(profile_divisions);
#ifdef USE_SIGNED12
    if ((uint32_t)v + 1023UL <= 2046UL &&
        (uint32_t)z - 128UL <= 16777215UL - 128UL)
        return (int32_t)ezm_project_signed12((int)v, (unsigned int)z);
#endif
    return project_fallback(v,z);
}
static inline int mesh_component(int v, int z) {
    PR_INC(profile_divisions);
#ifdef USE_SIGNED12
    /* A positive native z already fits the unsigned divisor. */
    if ((unsigned)v + 1023U <= 2046U && z >= 128)
        return ezm_project_signed12(v,(unsigned)z);
#endif
    return (int)project_fallback(v,z);
}
void mesh_project(MeshPoint *out, const MeshVertex *v, const MeshPoint *base) {
    PR_START(t);
    if(base) out->x=base->x;
    else {
        int x=v->x,z=v->z;
        /* 256*(3*x)/(4*z) = 192*x/z. Cancel a factor of two for even
         * X to keep more vertices on Signed12, without early rounding.
         * |3*x|, 4*z fit ADL; mesh_component guards both ez80math paths. */
        if(widescreen) {
            if(x&1) { x*=3; z*=4; }
            else { x+=x>>1; z+=z; }
        }
        out->x=320+mesh_component(x,z);
    }
    out->y=240-mesh_component(v->y,v->z);
    PR_END(t,PR_PROJ);
}
Point2 project_vertex(Point3 p) {
    PR_START(t);
    int32_t x;
    if(!widescreen) x=project_component(p.x,p.z);
    else if((uint32_t)p.x+21845UL<=43690UL && p.z<=4194303L)
        x=project_component(3*p.x,4*p.z);
    else {
        PR_INC(profile_divisions);
        x=192L*p.x/p.z;
    }
    Point2 s={320L+x,240L-project_component(p.y,p.z)};
    PR_END(t,PR_PROJ);
    return s;
}
/* Vertical mesh edges share camera-space X and Z (yaw only).
 * Reuse the already projected X coordinate, retaining exact Y division. */
Point2 project_vertical(Point3 p, int32_t screen_x) {
    PR_START(t);
    Point2 s={screen_x,240L-project_component(p.y,p.z)};
    PR_END(t,PR_PROJ);
    return s;
}
int project_edge(Point3 a, Point3 b, Point2 *p, Point2 *q) {
    if(a.z<NEAR && b.z<NEAR) return 0;
    if(a.z<NEAR) a=intersect(a,b);
    if(b.z<NEAR) b=intersect(b,a);
    *p=project_vertex(a); *q=project_vertex(b); return 1;
}
Point2 project_cut(MeshVertex a,MeshVertex b) {
    return project_vertex(intersect((Point3){a.x,a.y,a.z},(Point3){b.x,b.y,b.z}));
}

static const int16_t sine[256] = {
    0,402,804,1205,1606,2006,2404,2801,3196,3590,3981,4370,4756,5139,5520,5897,
    6270,6639,7005,7366,7723,8076,8423,8765,9102,9434,9760,10080,10394,10702,11003,11297,
    11585,11866,12140,12406,12665,12916,13160,13395,13623,13842,14053,14256,14449,14635,14811,14978,
    15137,15286,15426,15557,15679,15791,15893,15986,16069,16143,16207,16261,16305,16340,16364,16379,
    16384,16379,16364,16340,16305,16261,16207,16143,16069,15986,15893,15791,15679,15557,15426,15286,
    15137,14978,14811,14635,14449,14256,14053,13842,13623,13395,13160,12916,12665,12406,12140,11866,
    11585,11297,11003,10702,10394,10080,9760,9434,9102,8765,8423,8076,7723,7366,7005,6639,
    6270,5897,5520,5139,4756,4370,3981,3590,3196,2801,2404,2006,1606,1205,804,402,
    0,-402,-804,-1205,-1606,-2006,-2404,-2801,-3196,-3590,-3981,-4370,-4756,-5139,-5520,-5897,
    -6270,-6639,-7005,-7366,-7723,-8076,-8423,-8765,-9102,-9434,-9760,-10080,-10394,-10702,-11003,-11297,
    -11585,-11866,-12140,-12406,-12665,-12916,-13160,-13395,-13623,-13842,-14053,-14256,-14449,-14635,-14811,-14978,
    -15137,-15286,-15426,-15557,-15679,-15791,-15893,-15986,-16069,-16143,-16207,-16261,-16305,-16340,-16364,-16379,
    -16384,-16379,-16364,-16340,-16305,-16261,-16207,-16143,-16069,-15986,-15893,-15791,-15679,-15557,-15426,-15286,
    -15137,-14978,-14811,-14635,-14449,-14256,-14053,-13842,-13623,-13395,-13160,-12916,-12665,-12406,-12140,-11866,
    -11585,-11297,-11003,-10702,-10394,-10080,-9760,-9434,-9102,-8765,-8423,-8076,-7723,-7366,-7005,-6639,
    -6270,-5897,-5520,-5139,-4756,-4370,-3981,-3590,-3196,-2801,-2404,-2006,-1606,-1205,-804,-402
};

int sin_q14(uint8_t angle) { return sine[angle]; }

/* Keep Q14 numerators until after adding the local mesh offset.
 * This preserves truncation toward zero, even across the origin. */
Point3 camera_raw(Point3 world, Point3 camera, uint8_t yaw) {
    int32_t x=world.x-camera.x, z=world.z-camera.z;
    int32_t s=sine[yaw], c=sine[(uint8_t)(yaw+64)];
#if defined(AGONZONE_USE_EZ80MATH) && defined(AGONZONE_USE_EZ80MATH_MUL16)
    /* The public camera contract bounds differences to +/-16384.
     * Sine/cosine are also within +/-16384; raw products remain int32_t. */
    return (Point3){ezm_mul16((int16_t)x,(int16_t)c)-ezm_mul16((int16_t)z,(int16_t)s),
                    world.y-camera.y,
                    ezm_mul16((int16_t)x,(int16_t)s)+ezm_mul16((int16_t)z,(int16_t)c)};
#else
    return (Point3){x*c-z*s,world.y-camera.y,x*s+z*c};
#endif
}
/* Bias negative values before the arithmetic shift to truncate toward zero.
 * Adding 16383 cannot overflow for a negative int32_t, including INT32_MIN.
 * Clang and the host compilers use arithmetic signed right shifts. */
static inline int32_t q14_trunc(int32_t v) {
#if defined(AGONZONE_USE_EZ80MATH) && defined(AGONZONE_USE_EZ80MATH_Q14)
    return ezm_q14(v);
#else
    return (v < 0 ? v + 16383L : v) >> 14;
#endif
}
Point3 camera_finish(Point3 raw) {
    return (Point3){q14_trunc(raw.x),raw.y,q14_trunc(raw.z)};
}
Point3 camera_transform(Point3 world, Point3 camera, uint8_t yaw) {
    return camera_finish(camera_raw(world,camera,yaw));
}
void mesh_offsets(Point3 offsets[8], uint8_t yaw) {
    Point3 a=camera_raw((Point3){MESH_HALF,0,MESH_HALF},(Point3){0,0,0},yaw);
    Point3 b=camera_raw((Point3){MESH_HALF,0,-MESH_HALF},(Point3){0,0,0},yaw);
    offsets[0]=(Point3){-a.x,0,-a.z}; offsets[1]=b;
    offsets[2]=a; offsets[3]=(Point3){-b.x,0,-b.z};
    for(unsigned i=0;i<4;i++) { offsets[i+4]=offsets[i]; offsets[i+4].y=BOX_HEIGHT; }
}
void mesh_vertex(MeshVertex *out, const Point3 *raw, const Point3 *offset) {
    /* Add and truncate in 32 bits before storing the native result. */
    out->x=(int)q14_trunc(raw->x+offset->x);
    out->y=(int)(raw->y+offset->y);
    out->z=(int)q14_trunc(raw->z+offset->z);
}

static unsigned outcode(Point2 p) {
    uint8_t r = 0;
    if ((uint32_t)p.x >= 640U)
        r = p.x < 0 ? 1 : 2;
    if ((uint32_t)p.y >= 480U)
        r |= p.y < 0 ? 4 : 8;
    return r;
}
/* Exact fast paths; bounds also exclude MIN/-1 overflow.
 * 2047^2 < 2^23; 32768^2 <= 2^30. The divisor is nonzero
 * for a crossing selected by screen_clip. */
static inline int32_t clip_ratio_calc(int32_t a, int32_t b, int32_t d) {
#ifdef AGONZONE_FAST_CLIP
    if (a >= -2047L && a <= 2047L && b >= -2047L && b <= 2047L &&
        d >= -8388608L && d <= 8388607L)
        return (int32_t)(((int)a * (int)b) / (int)d);
    if (a >= -32768L && a <= 32767L && b >= -32768L && b <= 32767L)
        return (a*b)/d;
#endif
    return (int32_t)(((int64_t)a*b)/d);
}

static inline int32_t clip_ratio(int32_t a, int32_t b, int32_t d) {
    PR_START(t);
    int32_t result=clip_ratio_calc(a,b,d);
    PR_END(t,PR_INTERSECT);
#ifdef AGONZONE_PROFILE
    if(profile_active) {
        int32_t values[3]={a,b,d};
        for(unsigned i=0;i<3;i++) {
            uint32_t m=values[i]<0 ? 0u-(uint32_t)values[i] : (uint32_t)values[i];
            if(m>profile_max[i]) profile_max[i]=m;
        }
        int64_t product=(int64_t)a*b;
        if(product>INT32_MAX || product<INT32_MIN) ++profile_wide;
    }
#endif
    return result;
}
int screen_clip(Point2 *a, Point2 *b) {
    PR_START(t);
    for (;;) {
        unsigned u=outcode(*a),v=outcode(*b);
        if (!(u|v)) { PR_END(t,PR_CLIP); return 1; }
        if (u&v) { PR_END(t,PR_CLIP); return 0; }
        Point2 p=u?*a:*b, q=u?*b:*a;
        unsigned c=u?u:v;
        PR_INC(profile_intersections);
        if(c&12) {
            int32_t y=(c&4)?0:479;
            p.x+=clip_ratio(q.x-p.x,y-p.y,q.y-p.y); p.y=y;
        } else {
            int32_t x=(c&1)?0:639;
            p.y+=clip_ratio(q.y-p.y,x-p.x,q.x-p.x); p.x=x;
        }
        if(u) *a=p; else *b=p;
    }
}
