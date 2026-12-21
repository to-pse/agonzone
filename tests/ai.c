/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Host only. libm is the independent angle oracle, never linked on Agon. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "gameplay.h"

typedef struct {
    Player p;
    Enemy e;
    EnemyStats stats;
    Projectile shot;
    ImpactPool fx;
} Run;

static void angles(void) {
    const double unit=acos(-1.0)/128;
    assert(enemy_bearing(0,0,139)==139);
    for(int k=0;k<256;k++) {
        int x=lround(16384*sin(k*unit)),z=lround(16384*cos(k*unit));
        assert(enemy_bearing(x,z,0)==k);
    }
    double worst=0;
    for(int i=-256;i<=256;i++) for(int j=-256;j<=256;j++) {
        if(!i && !j) continue;
        int x=i*64,z=j*64;
        double d=fabs(remainder(atan2(x,z)/unit-enemy_bearing(x,z,0),256));
        if(d>worst) worst=d;
        assert(d<0.503);
    }
    printf("bearing: max error %.6f yaw units\n",worst);
}

static Run setup(unsigned seed) {
    return (Run){.p={.z=400},.e={.mode=ENEMY_AI,.ai={.rng=seed}}};
}

static void step(Run *r,const Obstacle *world,unsigned count) {
    game_play(&r->p,&r->shot,0,0,0,1,NULL,NULL,world,count,&r->fx,&r->e,&r->stats);
    int x=r->e.body.x,z=r->e.body.z;
    assert(abs(x)<=8192 && abs(z)<=8192);
    assert((x-r->p.x)*(x-r->p.x)+(z-r->p.z)*(z-r->p.z)>=52*52);
    for(unsigned i=0;i<count;i++) {
        int a=abs(x-world[i].x)-40,b=abs(z-world[i].z)-40;
        assert((a>0?a*a:0)+(b>0?b*b:0)>=32*32);
    }
}

static void choices(void) {
    Run r=setup(0x1234);
    const unsigned rng[]={0x3830,0x20,0x3828,0x123e,0x3538};
    for(int i=0;i<5;i++) for(int j=1;j<=16;j++) {
        step(&r,NULL,0);
        assert(r.e.ai.rng==rng[i] && r.e.ai.threshold==(i%2 || i==4?16:2));
        assert(r.e.phase==(unsigned)(i==4?256:16)-j);
        assert(r.e.drive==(j>4 && i<4) && r.e.turn==(j>4 && i==4));
    }
    for(int i=0;i<240;i++) step(&r,NULL,0);
    assert(!r.e.phase && r.stats.direct==4 && r.stats.offset==1 && r.stats.bearings==5);
    for(int i=0;i<256;i++) step(&r,NULL,0);
    assert(r.e.ai.threshold==16 && r.e.ai.rng==0xc56c && r.stats.offset==2);
    step(&r,NULL,0);
    assert(r.e.ai.threshold==2 && r.e.ai.rng==0x2655 && r.stats.direct==5);

    r=setup(1);
    r.e.ai.age=1019;
    for(int i=1;i<=260;i++) {
        step(&r,NULL,0);
        assert(r.e.drive==-(i>4 && (i&1)) && r.e.turn==(i>4 && (i-4)%8==0));
        assert(r.e.ai.age==1020 && r.e.ai.rng==0x8181);
    }
    assert(r.stats.voluntary==1 && !r.stats.bearings && r.stats.completed==1);
    assert(r.stats.driven==128 && r.stats.turned==32 && r.e.ai.target==32);
    for(int i=0;i<204;i++) {
        step(&r,NULL,0);
        assert(r.e.body.yaw==32 && r.e.drive==1 && !r.e.turn);
    }
    step(&r,NULL,0);
    assert(r.stats.direct==1 && r.e.ai.rng==0x8181 && r.e.phase==15);

    /* Modular turn, exact half turn, threshold equality and fine cadence. */
    r=setup(8);
    r.p.z=-400;
    for(int i=0;i<5;i++) step(&r,NULL,0);
    assert(r.e.body.yaw==255 && !r.e.drive);
    r.e.ai.target=1;
    step(&r,NULL,0);
    assert(!r.e.body.yaw && !r.e.drive);
    step(&r,NULL,0);
    assert(r.e.body.yaw==1 && r.e.drive==1);
    r.e.ai.threshold=16;
    r.e.ai.target=17;
    step(&r,NULL,0);
    assert(r.e.body.yaw==2 && !r.e.drive);
    step(&r,NULL,0);
    assert(r.e.body.yaw==3 && r.e.drive);
    step(&r,NULL,0);
    assert(!r.e.drive && !r.e.turn);
}

static void collisions(void) {
    for(int type=0;type<=LOW_BOX;type++) for(int side=0;side<2;side++) {
        const Obstacle o={0,160,type};
        Run r=setup(side?1:8);
        r.e.ai.age=1020;
        for(int i=0;i<30;i++) step(&r,&o,1);
        assert(r.e.body.z==88 && r.stats.driven==22 && !r.stats.motion.hits);
        step(&r,&o,1);
        assert(r.stats.forced==1 && r.e.phase==192 && r.e.body.z==88);
        for(int i=1;i<=192;i++) {
            step(&r,&o,1);
            assert(r.e.drive==-(i&1) && r.e.turn==(i%8?0:side?1:-1));
        }
        assert(r.stats.completed==1 && r.stats.driven==23+96 && r.stats.turned==24);
        assert(r.e.ai.target==(side?24:232) && r.e.phase==204);
        for(int i=0;i<204;i++) {
            step(&r,&o,1);
            assert(r.e.drive==1 && !r.e.turn && !r.e.ai.reverse);
        }
        assert(!r.e.phase && r.stats.bearings==2);
        step(&r,&o,1);
        assert(r.stats.bearings==3 && r.e.ai.pause==3);
    }
    const Obstacle walls[]={{0,72,HIGH_BOX},{72,0,LOW_BOX}};
    Run r=setup(8);
    r.e.body.yaw=r.e.ai.target=32; r.e.phase=10;
    r.p=(Player){.x=52};
    step(&r,walls,1);
    assert(r.stats.contacts[1]==1 && r.stats.motion.hits==1 && r.stats.forced==1);
    r=setup(8);
    r.e.body.yaw=r.e.ai.target=32; r.e.phase=10;
    step(&r,walls,2);
    assert(r.stats.motion.hits==2 && r.stats.forced==1 && r.e.ai.rng==0xe0a);
    r=setup(8);
    r.e.body.z=8192; r.e.phase=1;
    step(&r,NULL,0);
    assert(r.e.phase==192 && !r.stats.motion.hits && r.stats.forced==1);
    /* Fully trapped in reverse: two rear faces, no timer or RNG restart. */
    const Obstacle rear[]={{0,-72,0},{-72,0,0}};
    r=setup(1);
    for(int i=0;i<260;i++) step(&r,rear,2);
    assert(!r.e.body.x && !r.e.body.z && r.e.body.yaw==32 && r.stats.motion.limited==128);
    assert(r.e.phase==204 && r.e.ai.rng==0x8181 && !r.stats.forced);
    r=setup(8);
    r.p.z=52; r.e.ai.age=1020;
    for(int i=0;i<160;i++) step(&r,NULL,0);
    assert(r.stats.contacts[1]==120 && r.stats.direct==10 && !r.stats.forced && r.e.ai.rng==8);
}

static void pressure(void) {
    Run r=setup(8);
    r.p=(Player){.x=58,.yaw=192};
    r.e.ai.age=1020;
    /* Five direct choices under pressure, up to the end of pure pivoting. */
    for(int i=1;i<=80;i++) {
        game_play(&r.p,&r.shot,1,0,0,1,NULL,NULL,NULL,0,&r.fx,&r.e,&r.stats);
        assert(r.p.x==52 && !r.p.z && !r.e.body.x && !r.e.body.z);
        assert(!r.stats.forced && r.e.ai.rng==8 && r.e.ai.target==64);
        assert(r.e.phase==((16-i)&15));
    }
    assert(r.e.body.yaw==60 && r.stats.contacts[0]==79 && r.stats.direct==5);
    /* A lateral first step changes the chosen bearing before the pause. */
    r=setup(8);
    r.p.yaw=64;
    game_play(&r.p,&r.shot,1,0,0,1,NULL,NULL,NULL,0,&r.fx,&r.e,&r.stats);
    assert(r.p.x==6 && r.e.ai.target==1 && r.e.ai.pause==3);
}

static void same(const Enemy *a,const Enemy *b) {
    assert(a->body.x==b->body.x && a->body.z==b->body.z && a->body.yaw==b->body.yaw);
    assert(a->body.rx==b->body.rx && a->body.rz==b->body.rz && a->phase==b->phase);
    assert(a->drive==b->drive && a->turn==b->turn && a->ai.rng==b->ai.rng);
    assert(a->ai.target==b->ai.target && a->ai.age==b->ai.age && a->ai.pause==b->ai.pause);
    assert(a->ai.reverse==b->ai.reverse && a->ai.threshold==b->ai.threshold);
}

static void cadence(void) {
    const unsigned intervals[]={12,8,6,4,2,0};
    for(unsigned k=0;k<6;k++) {
        Run r={0};
        enemy_start(&r.e,&r.p);
        Run ref=r;
        r.p.yaw=128; /* opposite view, different firing direction */
        for(unsigned t=0,f=0;t<2400;f++) {
            unsigned n=game_steps(&r.p,r.p.clock+(k<5?intervals[k]:2*(f%9)));
            game_play(&r.p,&r.shot,0,0,1,n,NULL,NULL,landscape,landscape_count,&r.fx,&r.e,NULL);
            for(unsigned i=0;i<n;i++) step(&ref,landscape,landscape_count);
            same(&r.e,&ref.e);
            t+=n;
        }
        assert(ref.stats.forced && ref.stats.offset && ref.stats.direct);
        r.e.mode=ENEMY_HOLD;
        for(int i=0;i<50;i++) step(&r,landscape,landscape_count);
        same(&r.e,&ref.e);
    }
}

int main(void) {
    angles(); choices(); collisions(); pressure(); cadence();
    puts("AI PASS");
    return 0;
}
