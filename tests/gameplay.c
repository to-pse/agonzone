/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Host tests: use an independent nearest-point oracle for world clearance. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "gameplay.h"
#include "wireframe.h"

static int gap2(int x,int z,const Obstacle *o,int half) {
    int a=abs(x-o->x)-half,b=abs(z-o->z)-half;
    return (a>0?a*a:0)+(b>0?b*b:0);
}
static int clear(int x,int z) {
    for(unsigned i=0;i<landscape_count;i++)
        if(gap2(x,z,landscape+i,MESH_HALF)<TANK_RADIUS*TANK_RADIUS) return 0;
    return 1;
}

static void check_land(void) {
    Point3 corners[8];
    mesh_offsets(corners,0);
    for(int i=0;i<4;i++) {
        assert(abs(corners[i].x)==MESH_HALF*16384 && abs(corners[i].z)==MESH_HALF*16384);
        assert(!corners[i].y && corners[i+4].y==60);
    }
    uint32_t hash=2166136261U;
    unsigned types[3]={0};
    assert(landscape_count==24 && clear(0,0));
    for(unsigned i=0;i<landscape_count;i++) {
        const Obstacle *o=landscape+i;
        hash=(hash^(uint16_t)o->x)*16777619U;
        hash=(hash^(uint16_t)o->z)*16777619U;
        hash=(hash^(o->type==PYRAMID))*16777619U; /* original footprints */
        assert(gap2(0,0,o,MESH_HALF)>=200*200);
        assert(abs(o->x)<=1100 && abs(o->z)<=1100 && o->type<=LOW_BOX);
        types[o->type]++;
        for(unsigned j=0;j<i;j++)
            assert(gap2(o->x,o->z,landscape+j,2*MESH_HALF)>=120*120);
    }
    assert(hash==0x2ee16527U);
    assert(types[HIGH_BOX]==8 && types[LOW_BOX]==4 && types[PYRAMID]==12);
    /* Flood from spawn. Axial grid edges are shorter than the footprint. */
    enum { W=121, CELLS=W*W };
    static int queue[CELLS],seen[CELLS];
    unsigned head=0,n=1,free_cells=0;
    queue[0]=CELLS/2; seen[queue[0]]=1;
    for(int i=0;i<CELLS;i++)
        free_cells+=clear((i%W-60)*20,(i/W-60)*20);
    while(head<n) {
        int i=queue[head++];
        const int rel[]={-1,1,-W,W};
        for(int k=0;k<4;k++) {
            int j=i+rel[k];
            if(j<0 || j>=CELLS || abs(j%W-i%W)>1 || seen[j]) continue;
            if(!clear((j%W-60)*20,(j/W-60)*20)) continue;
            seen[j]=1; queue[n++]=j;
        }
    }
    assert(n==free_cells);
    printf("landscape: %u/%u free grid points connected\n",n,free_cells);
}

static void same(Player a,Player b) {
    assert(a.x==b.x && a.z==b.z && a.yaw==b.yaw && a.rx==b.rx && a.rz==b.rz);
}
static void check_time(void) {
    const unsigned intervals[]={12,8,6,4,2,0};
    const unsigned uneven[]={1,0,9,2,16,5,7,4,10,8};
    const int controls[][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,-1},{1,0},{0,0}};
    Player baseline[8];
    for(int rate=0;rate<6;rate++) {
        uint32_t now=UINT32_MAX-55;
        Player p={.clock=now};
        GameStats stats={0};
        for(int k=0;k<8;k++) {
            unsigned left=120;
            for(unsigned f=0;left;f++) {
                unsigned t=rate<5?intervals[rate]:uneven[f%10];
                if(t>left) t=left;
                left-=t; now+=t;
                game_move(&p,controls[k][0],controls[k][1],game_steps(&p,now),NULL,0,&stats);
            }
            assert(stats.steps==60u*(k+1));
            if(!rate) baseline[k]=p;
            else same(p,baseline[k]);
        }
    }
    assert(baseline[0].z==360 && !baseline[0].x && !baseline[1].z);
    assert(baseline[2].yaw==120 && !baseline[3].yaw);
    assert(baseline[4].x>200 && baseline[4].yaw==120 && !baseline[5].yaw);
    same(baseline[6],baseline[7]);
    Player p={.clock=UINT32_MAX};
    assert(!game_steps(&p,0) && game_steps(&p,1)==1 && !game_steps(&p,1));
    assert(game_steps(&p,50000)==MAX_STEPS);
    assert(!game_steps(&p,50000) && game_steps(&p,50001)==1);
    p=(Player){.clock=50001};
    assert(!game_steps(&p,50001));

    /* Cross the low 24-bit boundary with an outstanding half-step. */
    p.clock=0x00fffffe;
    assert(!game_steps(&p,0x00ffffff) && game_steps(&p,0x01000000)==1);
    /* Long gaps must not alias short updates, even across a 32-bit wrap.
     * Only the odd tick can survive into the next sample. */
    const uint32_t gaps[]={0xffffff,0x1000000,0x1000001,0x2000002,UINT32_MAX};
    for(unsigned i=0;i<sizeof gaps/sizeof *gaps;i++) {
        p.clock=UINT32_MAX-10;
        uint32_t now=p.clock+gaps[i];
        assert(game_steps(&p,now)==MAX_STEPS);
        assert(!game_steps(&p,now));
        assert(game_steps(&p,now+1)==(gaps[i]&1));
    }
}

static void check_contacts(void) {
    const int dx[]={0,1,0,-1}, dz[]={1,0,-1,0};
    for(int t=0;t<2;t++) for(int i=0;i<4;i++) for(int d=-1;d<=1;d+=2) {
        Obstacle o={-300,-450,t};
        Player p={.x=o.x-101*dx[i],.z=o.z-101*dz[i],.yaw=(uint8_t)(64*i+(d<0?128:0))};
        GameStats s={0};
        for(int j=0;j<100;j++) {
            game_move(&p,d,0,MAX_STEPS,&o,1,&s);
            assert(p.x==o.x-60*dx[i] && p.z==o.z-60*dz[i]);
        }
        assert(s.limited==794 && s.hits==794);
        Player contact=p;
        game_move(&p,0,1,5,&o,1,&s);
        assert(p.x==contact.x && p.z==contact.z && p.yaw==(uint8_t)(contact.yaw+10));
        game_move(&p,0,-1,5,&o,1,&s);
        game_move(&p,-d,0,1,&o,1,&s);
        assert(p.x==o.x-66*dx[i] && p.z==o.z-66*dz[i]);
    }
    Obstacle box={0,0,0};
    Player p={.x=-60,.z=-25,.yaw=32};
    game_move(&p,1,0,8,&box,1,NULL);
    assert(p.x==-60 && p.z==9);
    for(int i=0;i<4;i++) game_move(&p,1,0,8,&box,1,NULL);
    assert(p.x>0 && p.z>60); /* releases around the far corner */
    p=(Player){.x=52,.z=-68};
    game_move(&p,1,0,8,&box,1,NULL);
    assert(p.z==-56 && gap2(p.x,p.z,&box,40)==400); /* 12-16-20 */
    p=(Player){.x=59,.z=-59};
    game_move(&p,1,0,1,&box,1,NULL);
    assert(p.z==-53); /* inside expanded AABB but outside the circle */

    /* Two separate bases, both touching; exercise dense-list fallback. */
    const Obstacle pair[]={{60,-40,1},{-40,60,0},{-100,-100,1},{95,90,0},{98,-96,0}};
    p=(Player){.yaw=32};
    GameStats s={0};
    game_move(&p,1,0,8,pair,5,&s);
    assert(!p.x && !p.z && s.limited==8 && s.hits==16);
    game_move(&p,-1,0,1,pair,5,NULL);
    assert(p.x<0 && p.z<0);
    for(int side=-1;side<=1;side+=2) {
        p=(Player){.x=side*(WORLD_LIMIT-1),.z=side*(WORLD_LIMIT-1),.yaw=32};
        Obstacle far={-side*WORLD_LIMIT,-side*WORLD_LIMIT,0};
        game_move(&p,side,0,8,&far,1,NULL);
        assert(p.x==side*WORLD_LIMIT && p.z==side*WORLD_LIMIT);
        game_move(&p,-side,0,1,&far,1,NULL);
        assert(abs(p.x)<WORLD_LIMIT && abs(p.z)<WORLD_LIMIT);
    }
}

static void check_batches(void) {
    /* Identical controls with per-step versus per-batch spatial selection. */
    for(int angle=0;angle<256;angle++) {
        Player a={.yaw=angle},b=a;
        for(int k=0;k<64;k++) {
            int turn=k<12?0:k<30?1:-1,drive=k<40?1:-1;
            game_move(&a,drive,turn,8,landscape,landscape_count,NULL);
            for(int i=0;i<8;i++) {
                Player old=b;
                game_move(&b,drive,turn,1,landscape,landscape_count,NULL);
                assert(abs(b.x-old.x)<=DRIVE_STEP && abs(b.z-old.z)<=DRIVE_STEP);
                assert(clear(b.x,b.z));
            }
            same(a,b);
        }
    }
}
int main(void) {
    check_time(); check_contacts(); check_land(); check_batches();
    puts("gameplay PASS");
    return 0;
}
