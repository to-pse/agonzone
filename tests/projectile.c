/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "gameplay.h"
#include "wireframe.h"

/* Preserve G02's free-flight oracle in an empty test world. */
static void free_flight(Player *p,Projectile *s,int drive,int turn,int fire,
                        unsigned steps,ShotStats *stats) {
    ImpactPool pool={0};
    game_play(p,s,drive,turn,fire,steps,NULL,stats,NULL,0,&pool,NULL,NULL);
    assert(!pool.live);
}

/* Compare the incremental path with the absolute Q14 displacement. */
static int expected(int distance,int direction) {
    int64_t n=(int64_t)distance*direction+8192;
    return (int)(n<0?-((-n+16383)/16384):n/16384);
}

static void trajectories(void) {
    for(unsigned a=0;a<256;a++) {
        int sx=sin_q14(a),sz=sin_q14((uint8_t)(a+64));
        int x=sx<0?-WORLD_LIMIT:WORLD_LIMIT,z=sz<0?-WORLD_LIMIT:WORLD_LIMIT;
        Player p={.x=x,.z=z,.yaw=a};
        Projectile s={0};
        ShotStats stats={0};
        for(int i=1;i<=90;i++) {
            free_flight(&p,&s,i<45?-1:1,1,i==1,1,&stats);
            int d=24+20*i;
            assert(s.x==x+expected(d,sx) && s.z==z+expected(d,sz));
            assert(s.prev_x==x+expected(d-20,sx) && s.prev_z==z+expected(d-20,sz));
            assert(s.distance==20u*i && s.active==(i<90));
            assert(s.rx>=-8192 && s.rx<8192 && s.rz>=-8192 && s.rz<8192);
        }
        assert(stats.requests==1 && stats.launched==1 && !stats.rejected);
        assert(stats.expired==1 && stats.furthest==1800);
        assert(s.x>=-10016 && s.x<=10016 && s.z>=-10016 && s.z<=10016);
        if(!(a%64)) {
            const int dx[]={0,1824,0,-1824}, dz[]={1824,0,-1824,0};
            assert(s.x-x==dx[a/64] && s.z-z==dz[a/64]);
        }
        if(a==32) assert(s.x-x==1290 && s.z-z==1290);
    }
}

static void pulses(void) {
    Player p={.clock=UINT32_MAX-1};
    Projectile s={0};
    ShotStats stats={0};
    free_flight(&p,&s,0,0,1,game_steps(&p,UINT32_MAX),&stats);
    assert(s.pending && !s.active && !stats.requests);
    free_flight(&p,&s,0,0,0,game_steps(&p,0),&stats);
    assert(s.active && !s.pending && s.z==44 && s.prev_z==24);
    free_flight(&p,&s,0,0,1,game_steps(&p,0),&stats);
    free_flight(&p,&s,0,0,0,game_steps(&p,10000),&stats);
    assert(s.distance==180 && !s.pending && !stats.rejected && stats.requests==1);
    assert(!game_steps(&p,10000));
    for(int i=0;i<10;i++) free_flight(&p,&s,0,0,0,8,&stats);
    assert(s.active && s.distance==1780);
    free_flight(&p,&s,0,0,0,1,&stats);
    assert(!s.active && s.distance==1800 && stats.launched==1);
    free_flight(&p,&s,0,0,1,1,&stats);
    assert(s.active && s.distance==20 && stats.launched==2);
}

static void cadence(void) {
    const unsigned dt[]={12,8,6,4,2,0};
    const unsigned jitter[]={0,3,7,16,2,9,13,1};
    for(unsigned rate=0;rate<6;rate++) {
        Player p={.x=-180,.z=-250,.yaw=31},one=p;
        Projectile s={0},ref={0};
        ShotStats stats={0};
        unsigned now=0,t=0;
        for(unsigned frame=0;t<270;frame++) {
            now+=dt[rate]?dt[rate]:jitter[frame%8];
            unsigned n=game_steps(&p,now);
            if(n>270-t) n=270-t;
            unsigned before=stats.launched;
            free_flight(&p,&s,1,1,1,n,&stats);
            assert(stats.launched-before<=1);
            for(unsigned k=0;k<n;k++) free_flight(&one,&ref,1,1,1,1,NULL);
            t+=n;
            assert(p.x==one.x && p.z==one.z && p.yaw==one.yaw);
            assert(s.x==ref.x && s.z==ref.z && s.vx==ref.vx && s.vz==ref.vz);
            assert(s.rx==ref.rx && s.rz==ref.rz && s.active==ref.active);
            assert(s.distance==ref.distance && stats.requests==t);
            assert(stats.launched==(t+89)/90 && stats.expired==t/90);
        }
        assert(stats.rejected==267 && !s.active);
    }
}

int main(void) {
    trajectories();
    pulses();
    cadence();
    puts("projectile PASS");
    return 0;
}
