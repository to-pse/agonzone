/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "gameplay.h"
#include "wireframe.h"

typedef struct {
    Player p;
    Enemy e;
    EnemyStats stats;
    Projectile s;
    ImpactPool fx;
} Scene;

static void advance(Scene *a,int drive,int turn,int fire,unsigned n,
                    const Obstacle *world,unsigned count) {
    game_play(&a->p,&a->s,drive,turn,fire,n,NULL,NULL,world,count,&a->fx,&a->e,&a->stats);
    if(!a->e.mode) return;
    int x=a->e.body.x,z=a->e.body.z;
    assert(abs(x)<=8192 && abs(z)<=8192);
    assert((x-a->p.x)*(x-a->p.x)+(z-a->p.z)*(z-a->p.z)>=52*52);
    for(unsigned i=0;i<count;i++) {
        int dx=abs(world[i].x-x)-40,dz=abs(world[i].z-z)-40;
        assert((dx>0?dx*dx:0)+(dz>0?dz*dz:0)>=32*32);
    }
}

static void obstacles(void) {
    for(int type=0;type<=LOW_BOX;type++) for(int angle=0;angle<256;angle+=64) {
        const Obstacle o={-200,-400,type};
        int x=sin_q14(angle)/16384,z=sin_q14((uint8_t)(angle+64))/16384;
        Scene a={.e={.mode=ENEMY_TEST,.drive=1,
                      .body={.x=o.x-80*x,.z=o.z-80*z,.yaw=angle}}};
        advance(&a,0,0,0,8,&o,1);
        assert(a.e.body.x==o.x-72*x && a.e.body.z==o.z-72*z);
        assert(a.stats.motion.scanned==1 && a.stats.motion.limited==6 && a.stats.motion.hits==6);
        a.e.drive=-1;
        advance(&a,0,0,0,2,&o,1);
        assert(a.e.body.x==o.x-80*x && a.e.body.z==o.z-80*z);
        a.e.body=(Player){.x=o.x,.z=o.z-72,.yaw=32};
        a.e.drive=1;
        advance(&a,0,0,0,8,&o,1);
        assert(a.e.body.x==o.x+23 && a.e.body.z==o.z-72);
        advance(&a,0,0,0,1,&o,1);
        assert(a.e.body.z==o.z-72); /* single-step preselection */
        for(int d=-1;d<=1;d+=2) {
            Player p={.x=o.x-80*x,.z=o.z-80*z,.yaw=angle+(d<0?128:0)};
            game_move(&p,d,0,8,&o,1,NULL);
            assert(p.x==o.x-60*x && p.z==o.z-60*z);
            p.yaw+=32;
            game_move(&p,d,0,4,&o,1,NULL);
            assert(p.x==o.x-60*x+17*z && p.z==o.z-60*z-17*x);
        }
    }
    Scene edge={.p={.x=-8192,.z=8192},
                .e={.mode=ENEMY_TEST,.drive=1,.body={.x=8192,.z=-8192,.yaw=96}}};
    advance(&edge,0,0,0,8,NULL,0);
    assert(edge.e.body.x==8192 && edge.e.body.z==-8192 && edge.stats.motion.limited==8);
}

static void contact(void) {
    Scene a={.e={.mode=ENEMY_TEST,.drive=1,.body={.z=112,.yaw=128}}};
    for(int i=0;i<100;i++) advance(&a,1,0,0,8,NULL,0);
    assert(a.p.z==36 && a.e.body.z==88 && !a.p.rz && !a.e.body.rz);
    assert(a.stats.contacts[0]==794 && a.stats.contacts[1]==794);
    a.e.drive=-1;
    advance(&a,-1,0,0,1,NULL,0);
    assert(a.p.z==30 && a.e.body.z==92);
    a.e.drive=1;
    advance(&a,1,0,0,1,NULL,0);
    a.e.drive=0; a.e.turn=1;
    for(int i=0;i<4;i++) advance(&a,0,1,0,8,NULL,0);
    assert(a.p.yaw==64 && a.e.body.yaw==160 && a.p.z==36 && a.e.body.z==88);
    a.e.mode=ENEMY_HOLD;
    advance(&a,1,0,0,8,NULL,0);
    advance(&a,1,0,0,1,NULL,0);
    assert(a.p.x==54);
    a.p.yaw=0;
    advance(&a,1,0,0,8,NULL,0);
    assert(a.p.z==84 && a.e.body.z==88);

    /* A projectile crosses an active tank; only the real box can stop it. */
    a=(Scene){.e={.mode=ENEMY_HOLD,.body={.z=80}}};
    advance(&a,0,0,1,8,landscape,landscape_count);
    assert(a.s.active && a.s.z==184 && !a.fx.live);
    advance(&a,0,0,0,7,landscape,landscape_count);
    assert(!a.s.active && a.s.z==320 && a.fx.live);
    a.e.mode=ENEMY_OFF;
    for(int i=0;i<2;i++) advance(&a,1,0,0,8,landscape,landscape_count);
    assert(a.p.z==96 && a.e.body.z==80);
    for(int x=104;x<=216;x++) {
        a.p=(Player){.x=x,.z=512};
        enemy_start(&a.e,&a.p);
        assert(a.e.body.x==(x<=164?216:104) && a.e.body.z==512);
        advance(&a,0,0,0,1,landscape,landscape_count);
    }
}

static void equal_pose(const Player *a,const Player *b) {
    assert(a->x==b->x && a->z==b->z && a->yaw==b->yaw && a->rx==b->rx && a->rz==b->rz);
}

static void cadence(void) {
    const unsigned intervals[]={12,8,6,4,2,0};
    const unsigned jitter[]={0,3,7,16,2,9,13,1};
    for(int r=0;r<6;r++) {
        Scene a={.p={.clock=UINT32_MAX-1}};
        enemy_start(&a.e,&a.p);
        a.e.mode=ENEMY_PATROL; /* retain the original G04 diagnostic route */
        Scene ref=a;
        uint32_t now=a.p.clock;
        for(unsigned t=0,f=0;t<792;f++) {
            now+=intervals[r]?intervals[r]:jitter[f%8];
            unsigned n=game_steps(&a.p,now);
            if(n>792-t) n=792-t;
            advance(&a,0,1,1,n,landscape,landscape_count);
            for(unsigned k=0;k<n;k++) advance(&ref,0,1,1,1,landscape,landscape_count);
            equal_pose(&a.e.body,&ref.e.body);
            assert(a.e.phase==ref.e.phase && a.e.phase==(t+n)%396);
            t+=n;
        }
        assert(a.e.body.x==216 && a.e.body.z==512 && a.e.body.yaw==128);
        assert(a.stats.driven==296 && a.stats.turned==256 && !a.stats.motion.limited);
        advance(&a,0,0,0,game_steps(&a.p,now+60000),landscape,landscape_count);
        assert(a.e.phase==8);
    }
    for(unsigned yaw=0;yaw<256;yaw++) {
        Scene a={.p={.yaw=yaw},.e={.mode=ENEMY_TEST,.turn=-1,.drive=1,
                                   .body={.z=53,.yaw=yaw+128}}};
        Scene ref=a;
        for(int batch=0;batch<8;batch++) {
            advance(&a,1,1,0,8,NULL,0);
            for(int j=0;j<8;j++) advance(&ref,1,1,0,1,NULL,0);
            equal_pose(&a.p,&ref.p);
            equal_pose(&a.e.body,&ref.e.body);
        }
    }
}

int main(void) {
    obstacles(); contact(); cadence();
    puts("enemy PASS");
    return 0;
}
