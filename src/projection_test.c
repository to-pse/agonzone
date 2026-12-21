/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifdef AGONZONE_PROJECTION_TEST
#include <stdint.h>
#include <stdio.h>
#include "wireframe.h"
static int check(int32_t x,int32_t z) {
    Point3 p={x,-x,z};
    Point2 q=project_vertex(p), r=project_vertical(p,123);
    int32_t expected=256L*x/z;
    if(q.x!=320L+expected || q.y!=240L+expected || r.x!=123 || r.y!=q.y) {
        printf("FAIL x=%ld z=%ld\n",(long)x,(long)z); return 1;
    }
    return 0;
}
int agonzone_projection_test(void) {
    unsigned long count=0;
    for(int z=128;z<=1024;z+=7) for(int x=-1023;x<=1023;x+=13) {
        if(check(x,z)) return 1;
        ++count;
    }
    static const int32_t xs[]={-65536,-65535,-1024,-1023,-1,0,1,1023,1024,65535,65536};
    static const int32_t zs[]={16,127,128,255,256,920,1024,65535,65536,262143,262144,8388608,16777215,16777216};
    for(unsigned i=0;i<sizeof(xs)/sizeof(xs[0]);++i) for(unsigned j=0;j<sizeof(zs)/sizeof(zs[0]);++j) {
        if(check(xs[i],zs[j])) return 1;
        ++count;
    }
    printf("PASS projection integration %lu cases\n",count); return 0;
}
#endif
