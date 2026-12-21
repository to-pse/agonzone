/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONZONE_PROFILE_H
#define AGONZONE_PROFILE_H
#include <stdint.h>
enum { PR_OBJ, PR_MESH, PR_PROJ, PR_NEAR, PR_CLIP, PR_VDU, PR_INTERSECT, PR_COUNT };
#ifdef AGONZONE_PROFILE
#include <agon/mos.h>
extern int profile_active;
extern uint32_t profile_ticks[PR_COUNT], profile_calls[PR_COUNT];
extern uint32_t profile_intersections, profile_divisions;
extern uint32_t profile_bad, profile_reads;
extern uint32_t profile_max[3], profile_wide;
/* Runtime reads low 24 bits and high byte separately. Reject implausible
 * intervals even if a torn read or ABI problem escapes the repeated read. */
static inline uint32_t profile_now(void) {
    uint32_t a=getsysvar_time(), b=getsysvar_time();
    if ((uint32_t)(b-a)>1) b=getsysvar_time();
    return b;
}
static inline uint32_t profile_delta(uint32_t a, uint32_t b) {
    uint32_t d=b-a;
    if(d>120) { ++profile_bad; return 0; }
    return d;
}
#define PR_START(t) uint32_t t = profile_active ? profile_now() : 0
#define PR_END(t,k) do { if(profile_active) { uint32_t end=profile_now(); profile_ticks[k] += profile_delta((t),end); ++profile_calls[k]; profile_reads+=2; } } while(0)
#define PR_INC(x) do { if(profile_active) ++(x); } while(0)
#else
#define PR_START(t) ((void)0)
#define PR_END(t,k) ((void)0)
#define PR_INC(x) ((void)0)
#endif
#endif
