/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "wireframe.h"
static void check_mesh_limits(void) {
    /* Exercise negative values and both sides of the native fast-path guards.
     * The expected numerator must not be evaluated in ADL int. */
    const int coords[]={-32768,-23200,-21846,-21845,-1024,-1023,-342,-341,-1,0,1,
                         341,342,1023,1024,21845,21846,23200,32768};
    const int depths[]={16,17,31,32,127,128,129,1800,32768};
    for(unsigned i=0;i<sizeof coords/sizeof *coords;i++)
        for(unsigned j=0;j<sizeof depths/sizeof *depths;j++) {
            MeshVertex v={coords[i],-coords[i],depths[j]};
            MeshPoint p,top;
            mesh_project(&p,&v,0);
            assert(p.x==320+(widescreen?192L:256L)*v.x/v.z && p.y==240-256L*v.y/v.z);
            v.y=35;
            mesh_project(&top,&v,&p);
            assert(top.x==p.x && top.y==240-256L*v.y/v.z);
        }
    /* Full world/camera range, including Q14 products beyond signed int24. */
    for(unsigned yaw=0;yaw<256;yaw++) {
        Point3 raw=camera_raw((Point3){8192,-8192,-8192},(Point3){-8192,8192,8192},yaw);
        Point3 offsets[8];
        mesh_offsets(offsets,yaw);
        for(unsigned i=0;i<8;i++) {
            MeshVertex v;
            mesh_vertex(&v,&raw,&offsets[i]);
            assert(v.x==((int64_t)raw.x+offsets[i].x)/16384);
            assert(v.z==((int64_t)raw.z+offsets[i].z)/16384);
            assert(v.y==-16384+offsets[i].y);
            assert(v.x>=-32768 && v.x<=32768 && v.z>=-32768 && v.z<=32768);
        }
    }
}
static void check_wide(void) {
    widescreen=1;
    check_mesh_limits();
    for(int x=0;x<=640;x++) {
        assert(aspect_dx(x)==(x*3+2)/4 && aspect_dx(-x)==-aspect_dx(x));
    }
    for(int z=16;z<=2100;z++) for(int x=-32768;x<=32768;x+=31) {
        Point2 p=project_vertex((Point3){x,x,z});
        assert(p.x==320+192L*x/z && p.y==240-256L*x/z);
        MeshPoint q;
        mesh_project(&q,&(MeshVertex){x,x,z},0);
        assert(p.x==q.x && p.y==q.y);
    }
    Point2 a,b;
    assert(project_edge((Point3){-500,0,192},(Point3){500,0,192},&a,&b));
    assert(screen_clip(&a,&b) && a.x==0 && b.x==639 && a.y==240 && b.y==240);
    assert(project_edge((Point3){0,0,0},(Point3){-32,0,32},&a,&b));
    assert(a.x==128 && b.x==128 && a.y==240);
    assert(project_vertex((Point3){400,0,256}).x==620);
    assert(project_vertex((Point3){-400,0,256}).x==20);
}
int main(void) {
    check_mesh_limits();
    /* Q14 truncation must match signed division, including full int32 limits. */
    const int32_t rem[] = {-16383,-1,0,1,16383};
    for (int32_t q=-131072; q<=131071; ++q) {
        for (unsigned i=0; i<sizeof(rem)/sizeof(rem[0]); ++i) {
            int64_t n=(int64_t)q*16384+rem[i];
            if(n<INT32_MIN || n>INT32_MAX) continue;
            int32_t x=(int32_t)n;
            Point3 v=camera_finish((Point3){x,123,x});
            assert(v.x==x/16384L && v.z==x/16384L && v.y==123);
        }
    }
    Point2 a,b;
    assert(project_edge((Point3){0,0,256},(Point3){64,32,256},&a,&b));
    assert(a.x==320 && a.y==240 && b.x==384 && b.y==208);
    assert(!project_edge((Point3){0,0,-1},(Point3){0,0,15},&a,&b));
    assert(project_edge((Point3){0,0,0},(Point3){32,0,32},&a,&b));
    assert(a.x==576 && b.x==576);
    assert(project_edge((Point3){32,0,32},(Point3){0,0,0},&a,&b));
    assert(a.x==576 && b.x==576);
    assert(project_edge((Point3){0,0,16},(Point3){0,0,16},&a,&b));
    Point3 v=camera_transform((Point3){0,0,100},(Point3){0,0,0},64);
    assert(v.x==-100 && v.z==0);
    for(unsigned i=0;i<256;i++) {
        Point3 o=camera_transform((Point3){0,0,-220},(Point3){0,0,0},(uint8_t)(0-i));
        Point3 cam={o.x,0,220+o.z};
        for(int x=-40;x<=40;x+=80) for(int y=-30;y<=30;y+=60) for(int z=180;z<=260;z+=80) {
            v=camera_transform((Point3){x,y,z},cam,(uint8_t)i);
            assert(v.z>16);
            a=project_vertex(v);
            assert(a.x>=0 && a.x<640 && a.y>=0 && a.y<480);
        }
    }
    a=(Point2){-100,240}; b=(Point2){800,240};
    assert(screen_clip(&a,&b) && a.x==0 && b.x==639);
    a=(Point2){-10,-10}; b=(Point2){-1,500};
    assert(!screen_clip(&a,&b));
    /* Cached local rotation must match full world-space rotation exactly. */
    const Point3 base[8]={{-40,0,-40},{40,0,-40},{40,0,40},{-40,0,40},{-40,60,-40},{40,60,-40},{40,60,40},{-40,60,40}};
    for(unsigned yaw=0;yaw<256;yaw++) {
        Point3 offsets[8]; mesh_offsets(offsets,(uint8_t)yaw);
        for(int x=-3000;x<=3000;x+=137) for(int z=-3000;z<=3000;z+=173) {
            Point3 center={x,0,z}, cam={17,45,-23};
            Point3 raw=camera_raw(center,cam,(uint8_t)yaw);
            for(unsigned i=0;i<9;i++) {
                Point3 local=i==8?(Point3){0,80,0}:base[i];
                Point3 off=i==8?local:offsets[i];
                MeshVertex a;
                mesh_vertex(&a,&raw,&off);
                Point3 b=camera_transform((Point3){x+local.x,local.y,z+local.z},cam,(uint8_t)yaw);
                assert(a.x==b.x && a.y==b.y && a.z==b.z);
                if(i>=4 && i<8 && a.z>=16) {
                    MeshVertex bottom;
                    mesh_vertex(&bottom,&raw,&offsets[i-4]);
                    assert(bottom.x==a.x && bottom.z==a.z);
                    Point2 top=project_vertex(b);
                    MeshPoint base_point,reused;
                    mesh_project(&base_point,&bottom,0);
                    mesh_project(&reused,&a,&base_point);
                    assert(top.x==reused.x && top.y==reused.y);
                    Point2 vertical=project_vertical(b,base_point.x);
                    assert(top.x==vertical.x && top.y==vertical.y);
                }
            }
        }
    }
    /* Exact comparison, including negative values and fallback paths. */
    for (int32_t z=16; z<=2100; ++z) {
        for (int32_t x=-32768; x<=32768; x+=31) {
            Point2 p=project_vertex((Point3){x,-x,z});
            assert(p.x==320+256L*x/z && p.y==240+256L*x/z);
        }
        for (int32_t x=-4096; x<=4096; ++x) {
            Point2 p=project_vertex((Point3){x,x,z});
            assert(p.x==320+256L*x/z && p.y==240-256L*x/z);
        }
    }
    const int32_t xs[]={-65536,-65535,-32768,-1,0,1,32768,65535,65536};
    const int32_t zs[]={16,17,255,256,2048,2049,65535,16777215,16777216};
    for(unsigned i=0;i<sizeof(xs)/sizeof(xs[0]);++i)
        for(unsigned j=0;j<sizeof(zs)/sizeof(zs[0]);++j) {
            int32_t x=xs[i], z=zs[j];
            Point2 p=project_vertex((Point3){x,x,z});
            assert(p.x==320+256L*x/z && p.y==240-256L*x/z);
        }
    check_wide();
    return 0;
}
