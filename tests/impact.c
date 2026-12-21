/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "gameplay.h"
#include "wireframe.h"

static void check_hit(const Obstacle *o,int y,int x0,int z0,int x1,int z1,
                      int x2,int z2,int num,int den) {
    Projectile s={.prev_x=x0,.prev_z=z0,.x=x1,.z=z1};
    ShotHit h;
    const Obstacle *found=shot_trace(&s,y,o,1,&h,NULL);
    if(!den) { assert(!found); return; }
    assert(found==o && h.den>0 && h.num*den==num*h.den);
    assert(h.point.x2==x2 && h.point.z2==z2);
}

static void geometry(void) {
    const Obstacle box={0},pyr={0,0,1};
    const Obstacle low={0,0,LOW_BOX};
    check_hit(&low,29,0,-50,0,-30,0,-80,1,2);
    check_hit(&low,30,0,-50,0,-30,0,-80,1,2);
    check_hit(&low,31,0,-50,0,-30,0,0,0,0);
    check_hit(&low,45,0,-50,0,-30,0,0,0,0);
    for(int sign=-1;sign<=1;sign+=2) {
        int a=sign*50,b=sign*30;
        check_hit(&box,45,a,3,b,3,80*sign,6,1,2);
        check_hit(&box,45,3,a,3,b,6,80*sign,1,2);
        check_hit(&box,45,a,a,b,b,80*sign,80*sign,1,2);
        check_hit(&pyr,45,0,b,0,sign*10,0,35*sign,5,8);
        check_hit(&pyr,45,b,17,sign*10,17,35*sign,34,5,8);
        check_hit(&pyr,45,b,18,sign*10,18,0,0,0,0);
    }
    check_hit(&box,0,-40,-50,-40,-30,-80,-80,1,2);
    check_hit(&box,60,40,0,60,0,80,0,0,1);
    check_hit(&box,61,40,0,30,0,0,0,0,0);
    check_hit(&box,-1,0,0,0,1,0,0,0,0);
    check_hit(&box,45,0,0,0,0,0,0,0,1);
    check_hit(&pyr,80,-1,0,1,0,0,0,1,2);
    check_hit(&pyr,81,-1,0,1,0,0,0,0,0);
    /* Both endpoints outside: touch just the corner, cross it, miss it. */
    check_hit(&pyr,45,-24,-11,-11,-24,-35,-35,1,2);
    check_hit(&pyr,45,-24,-10,-10,-24,-35,-33,13,28);
    check_hit(&pyr,45,-24,-12,-12,-24,0,0,0,0);
    check_hit(&pyr,45,-24,-2,-4,5,-35,1,13,40);
    const Obstacle edge={-8192,8192,0};
    check_hit(&edge,45,-8256,8192,-8232,8192,-16464,16384,1,1);
    check_hit(&edge,45,10016,-10016,9992,-9992,0,0,0,0);
}

static void ordering(void) {
    Projectile s={.prev_x=-60,.x=-36};
    ShotHit h;
    ShotStats stats={0};
    const Obstacle list[][3]={
        {{0,0,0},{-23,0,1},{5,8000,0}},
        {{-23,0,1},{5,8000,0},{0,0,0}}
    };
    for(int i=0;i<2;i++) {
        const Obstacle *o=shot_trace(&s,45,list[i],3,&h,&stats);
        assert(o && o->type==PYRAMID && h.point.x2==-81); /* beats box by 0.5 */
        const Obstacle pair[]={{-10,0,i?HIGH_BOX:LOW_BOX},{0,0,i?LOW_BOX:HIGH_BOX}};
        o=shot_trace(&s,45,pair,2,&h,NULL);
        assert(o && o->type==HIGH_BOX && h.point.x2==(i?-100:-80));
    }
    assert(stats.scanned==6 && stats.tests==4);
    for(int sign=-1;sign<=1;sign+=2) {
        const Obstacle tie[]={{0,10*sign,0},{0,-10*sign,0}};
        const Obstacle *o=shot_trace(&s,45,tie,2,&h,NULL);
        assert(o && o->z==-10 && h.point.x2==-80);
    }
}

static void lifetime(void) {
    Player p={0};
    Projectile s={0};
    ImpactPool fx={0};
    ShotStats stats={0};
    const Obstacle box={0,60,0}; /* player touches box, muzzle inside */
    game_play(&p,&s,0,0,1,1,NULL,&stats,&box,1,&fx,NULL,NULL);
    assert(!s.active && s.z==20 && s.barrel==20 && !s.distance);
    assert(fx.live==1 && fx.slots[0].left==15 && fx.slots[0].point.z2==40);
    game_play(&p,&s,-1,1,0,8,NULL,&stats,&box,1,&fx,NULL,NULL);
    assert(fx.live==1 && fx.slots[0].left==7 && p.z<0 && p.yaw==16);
    assert(!fx.slots[0].point.x2 && fx.slots[0].point.z2==40);
    game_play(&p,&s,0,1,0,6,NULL,&stats,&box,1,&fx,NULL,NULL);
    assert(fx.slots[0].left==1);
    game_play(&p,&s,0,1,0,1,NULL,&stats,&box,1,&fx,NULL,NULL);
    assert(!fx.live && stats.ended==1 && stats.scanned==1);

    p=(Player){0}; stats=(ShotStats){0};
    game_play(&p,&s,1,0,1,8,NULL,&stats,&box,1,&fx,NULL,NULL);
    assert(!s.active && !p.z && stats.launched==1 && stats.rejected==7);
    assert(stats.created==1 && !stats.replaced && !stats.ended && fx.live==1);
    assert(fx.slots[0].left==8 && s.impact==8);
    game_play(&p,&s,0,0,1,8,NULL,&stats,&box,1,&fx,NULL,NULL);
    assert(s.impact==15 && stats.launched==2 && stats.rejected==14);
    game_play(&p,&s,0,0,0,8,NULL,&stats,&box,1,&fx,NULL,NULL);
    game_play(&p,&s,0,0,0,7,NULL,&stats,&box,1,&fx,NULL,NULL);
    assert(!fx.live && stats.ended==2 && stats.scanned==2);
}

static void priority(void) {
    for(int z=1863;z<=1865;z++) {
        const Obstacle box={0,z,0};
        Player p={0}; Projectile s={0}; ImpactPool fx={0}; ShotStats stats={0};
        for(int i=0;i<90;i++) game_play(&p,&s,0,0,i==0,1,NULL,&stats,&box,1,&fx,NULL,NULL);
        assert(!s.active && s.prev_z==1804);
        assert(stats.expired==(z==1865) && fx.live==(z!=1865));
        assert(s.z==(z==1863?1823:1824) && s.distance==(unsigned)(s.z-24));
    }
    /* Turn while the shot is flying. The target ends up behind the camera. */
    const Obstacle pyr={0,1440,1};
    Player p={0}; Projectile s={0}; ImpactPool fx={0}; ShotStats stats={0};
    for(int i=0;i<70;i++) game_play(&p,&s,0,1,i==0,1,NULL,&stats,&pyr,1,&fx,NULL,NULL);
    assert(p.yaw==140 && !s.active && fx.live && stats.hits[1]==1);
    assert(s.distance==1399 && s.z==1423 && s.rz==-8192 && fx.slots[0].point.z2==2845);
}

static void cadence(void) {
    const unsigned intervals[]={12,8,6,4,2,0};
    const unsigned jitter[]={0,3,7,16,2,9,13,1};
    for(int rate=0;rate<6;rate++) {
        Player p={.z=300},one=p;
        Projectile a={0},b={0};
        ImpactPool fx={0},ref={0};
        ShotStats stats={0},other={0};
        unsigned now=0,t=0;
        for(unsigned f=0;t<120;f++) {
            now+=intervals[rate]?intervals[rate]:jitter[f%8];
            unsigned n=game_steps(&p,now);
            if(n>120-t) n=120-t;
            game_play(&p,&a,-1,1,1,n,NULL,&stats,landscape,landscape_count,&fx,NULL,NULL);
            for(unsigned k=0;k<n;k++)
                game_play(&one,&b,-1,1,1,1,NULL,&other,landscape,landscape_count,&ref,NULL,NULL);
            t+=n;
            assert(a.x==b.x && a.z==b.z && a.active==b.active && a.distance==b.distance);
            assert(p.x==one.x && p.z==one.z && p.yaw==one.yaw);
            assert(stats.requests==t && stats.launched==other.launched);
            assert(stats.launched==stats.created+stats.expired+a.active);
            assert(stats.created==stats.ended+stats.replaced+fx.live && fx.live==ref.live);
            for(int j=0;j<2;j++) {
                assert(fx.slots[j].left==ref.slots[j].left);
                assert(fx.slots[j].point.x2==ref.slots[j].point.x2);
                assert(fx.slots[j].point.z2==ref.slots[j].point.z2);
            }
        }
        assert(stats.launched>=2 && !stats.replaced && stats.rejected);
    }
}

int main(void) {
    geometry(); ordering(); lifetime(); priority(); cadence();
    puts("impact PASS");
    return 0;
}
