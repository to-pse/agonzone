/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gameplay.h"
#include "wireframe.h"

typedef struct {
    Player p;
    Enemy e;
    Projectile s;
    ImpactPool fx;
    Battle b;
    BattleStats log;
    ShotStats stats;
} Duel;

static Duel setup(int z,int yaw,int age) {
    return (Duel){.e={.body={.z=z,.yaw=yaw},.phase=204,.mode=ENEMY_AI,
                      .ai={.age=age,.target=yaw,.rng=8}}};
}

static void run(Duel *d,int fire,unsigned n,const Obstacle *o,unsigned count) {
    d->b.log=&d->log;
    battle_play(&d->p,&d->s,0,0,fire,n,NULL,&d->stats,o,count,&d->fx,&d->e,NULL,&d->b);
}

static void firing(void) {
    for(int angle=-2;angle<=2;angle++) {
        Duel d=setup(-200,(uint8_t)angle,1020);
        run(&d,0,1,NULL,0);
        assert(d.log.fired==(unsigned)(angle==0 || angle==1));
        if(d.log.fired) assert(d.b.incoming.vx==20*sin_q14(angle));
    }
    for(int a=-32;a<=32;a++) {
        Duel d=setup(311,128,128);
        d.p.yaw=a;
        run(&d,0,1,NULL,0);
        assert(d.log.fired==(unsigned)(a>-32 && a<32));
    }
    Duel d=setup(312,128,128);
    run(&d,0,1,NULL,0);
    assert(!d.log.bearings);
    run(&d,0,1,NULL,0);
    assert(d.log.fired==1);
    d=setup(700,128,1019);
    d.p.yaw=128;
    run(&d,0,2,NULL,0);
    assert(d.log.fired==1 && d.b.incoming.distance==20);
    d=setup(200,128,127);
    run(&d,0,1,NULL,0);
    assert(!d.log.bearings);
    run(&d,0,8,NULL,0);
    assert(d.log.bearings==1 && d.b.dead==PLAYER_DEAD);
    d=setup(200,127,1020);
    d.e.ai.target=150;
    run(&d,0,1,NULL,0);
    assert(!d.e.drive && d.log.fired && d.b.incoming.z==118); /* pivot */
    d=setup(200,127,1020);
    d.e.ai.target=128;
    run(&d,0,1,NULL,0);
    assert(d.e.drive && d.log.fired && d.b.incoming.z==118); /* fine, before translation */
    d=setup(200,128,1020);
    d.e.phase=0;
    run(&d,0,4,NULL,0);
    assert(!d.log.bearings);
    d.e.ai.reverse=1;
    d.e.phase=2;
    run(&d,0,2,NULL,0);
    assert(!d.log.bearings && d.e.phase==204);
    d.b.disabled=1;
    run(&d,0,1,NULL,0);
    assert(!d.log.bearings);
    d.b.disabled=0;
    run(&d,0,1,NULL,0);
    assert(d.log.fired);
    d.b.disabled=1;
    run(&d,0,1,NULL,0);
    assert(d.b.incoming.distance==40);
    d=setup(52,128,1020);
    run(&d,0,1,NULL,0);
    assert(d.b.dead==PLAYER_DEAD && d.b.incoming.impact==36 && !d.b.incoming.distance);
    const Obstacle wall={0,160,0};
    d=setup(232,128,1020);
    run(&d,0,1,&wall,1);
    assert(d.log.cover==1 && d.b.incoming.barrel==32 && d.e.ai.reverse);
    assert(d.b.incoming.impact==15 && !d.b.dead && !shot_busy(&d.s));
    d.e.ai.reverse=0;
    run(&d,1,1,&wall,1);
    assert(d.s.active && d.log.bearings==1);
}

static int trace(int x,int z,int u,int v,Player target,int dx,int dz,int hostile,
                 const Obstacle *wall) {
    Projectile s={.prev_x=x,.prev_z=z,.x=u,.z=v,.active=1};
    ImpactPool pool={0};
    ShotContact c;
    shot_probe(&c,&s,wall,!!wall,NULL,&target,dx,dz,hostile,NULL,0,0);
    return shot_stop(&s,0,&pool,NULL,&c);
}

static void geometry(void) {
    Player t={0};
    for(int a=0;a<256;a++) {
        t.yaw=a;
        for(int i=0;i<2;i++) {
            assert(trace(-31,0,31,0,t,0,0,i,NULL)==UNIT);
            assert(trace(0,31,0,-31,t,0,0,i,NULL)==UNIT);
            assert(trace(-31,25,31,25,t,0,0,i,NULL)==MISS);
        }
    }
    t=(Player){0};
    assert(trace(10,-10,10,10,t,0,0,1,NULL)==UNIT);
    assert(trace(11,-10,11,10,t,0,0,1,NULL)==MISS);
    assert(trace(-15,3,-15,-17,t,0,0,0,NULL)==MISS);
    assert(trace(-14,3,-14,-17,t,0,0,0,NULL)==UNIT);
    assert(trace(-10,5,10,5,t,0,0,0,NULL)==MISS); /* turret aft */
    /* Moving in from the side: both endpoints and the start pose miss. */
    assert(trace(11,-10,11,10,t,0,0,1,NULL)==MISS);
    t.x=6;
    assert(trace(11,-10,11,10,t,6,0,1,NULL)==UNIT);
    assert(trace(10,-8,30,-8,t,6,0,1,NULL)==UNIT);
    t.x=-6;
    assert(trace(11,-10,-9,-10,t,-6,0,1,NULL)==MISS);
    const Obstacle box={0,60,HIGH_BOX};
    for(int z=27;z<=29;z++) {
        t=(Player){.z=z};
        assert(trace(0,10,0,30,t,0,0,1,&box)==(z<28?UNIT:COVER));
    }
    t=(Player){.x=-8192,.z=8192,.yaw=192};
    assert(trace(-8254,8192,-8192,8192,t,0,0,0,NULL)==UNIT);
    assert(trace(10054,-8192,9992,-8192,t,0,0,0,NULL)==MISS);
    Duel d=setup(1828,128,1020);
    d.e.mode=ENEMY_HOLD;
    for(int i=0;i<89;i++) run(&d,!i,1,NULL,0);
    assert(!d.b.dead && d.s.active);
    run(&d,0,1,NULL,0);
    assert(d.b.dead==ENEMY_DEAD && !d.stats.expired && d.s.impact==36);
}

static void exchange(void) {
    Duel d=setup(240,128,1020);
    SoundEvents events={0};
    d.b.sound=&events;
    run(&d,1,8,NULL,0);
    assert(events.events==(S_FIRE|S_HOSTILE));
    events.events=0;
    assert(!d.b.dead && d.s.active && d.b.incoming.active);
    run(&d,0,1,NULL,0);
    assert(d.b.dead==3 && d.log.mutual==1 && d.s.impact==36 && d.b.incoming.impact==36);
    assert(events.events==(S_KILL|S_LOSS));
    assert(!d.e.mode && !d.b.incoming.active && !d.s.active);
    unsigned age=d.e.ai.age;
    for(int i=0;i<12;i++)
        battle_play(&d.p,&d.s,1,1,1,8,NULL,&d.stats,NULL,0,&d.fx,&d.e,NULL,&d.b);
    assert(!d.p.x && !d.p.z && !d.p.yaw && d.e.ai.age==age);
    assert(!d.b.glass && !d.b.debris && d.log.ended==6 && d.log.releases==2);
    assert(d.log.fired==1 && d.stats.launched==1);
    d=setup(200,128,1020);
    run(&d,1,7,NULL,0);
    assert(d.b.dead==PLAYER_DEAD && d.s.active);
    run(&d,0,1,NULL,0);
    assert(d.b.dead==3 && !d.log.mutual);
}

static void independence(void) {
    /* A blocked AI shot cannot change steering or consume a random choice.
     * The distant, oblique course also exercises both Q14 remainders. */
    Duel a=setup(2000,160,1020);
    a.e.body.x=2000;
    Duel b=a;
    for(unsigned t=1;t<=90;t++) {
        b.b.disabled=t<=45;
        run(&a,0,1,NULL,0);
        run(&b,0,1,NULL,0);
        assert(a.e.body.x==b.e.body.x && a.e.body.z==b.e.body.z);
        assert(a.e.body.yaw==b.e.body.yaw && a.e.phase==b.e.phase);
        assert(a.e.ai.age==b.e.ai.age && a.e.ai.rng==b.e.ai.rng);
        assert(a.b.incoming.distance==20*t && a.b.incoming.active==(t<90));
        if(t<=45) assert(!b.log.bearings && !b.log.fired);
    }
    assert(a.log.releases==1 && a.log.fired==1 && a.stats.expired==1);
    assert(b.log.fired==1 && b.b.incoming.distance==900);
    run(&a,0,1,NULL,0);
    assert(a.log.fired==2 && a.b.incoming.distance==20);

    /* Force the visual pool to recycle an entry. Slot clocks stay local. */
    const Obstacle box={0,60,HIGH_BOX};
    a=setup(200,128,1020);
    a.b.incoming.impact=6;
    a.b.disabled=1;
    a.fx.live=2;
    a.fx.slots[0].left=5;
    a.fx.slots[1].left=6;
    run(&a,1,1,&box,1);
    assert(a.stats.replaced==1 && a.s.impact==15 && a.b.incoming.impact==5);
    a.fx=(ImpactPool){0};
    run(&a,1,5,&box,1);
    assert(!shot_busy(&a.b.incoming) && a.s.impact==10 && a.stats.launched==1);
    run(&a,1,8,&box,1);
    run(&a,1,2,&box,1);
    assert(a.s.impact==15 && a.stats.launched==2 && a.stats.rejected==14);
}

static void cadence(void) {
    const unsigned ticks[]={12,8,6,4,2,0};
    for(int k=0;k<6;k++) {
        Duel d=setup(480,128,1020),ref=d;
        d.p.clock=UINT32_MAX-1;
        for(unsigned f=0,t=0;t<144;f++) {
            unsigned n=game_steps(&d.p,d.p.clock+(ticks[k]?ticks[k]:2*(f%9)));
            run(&d,1,n,NULL,0);
            for(unsigned i=0;i<n;i++) run(&ref,1,1,NULL,0);
            assert(d.b.dead==ref.b.dead && d.b.debris==ref.b.debris && d.b.glass==ref.b.glass);
            assert(!memcmp(&d.log,&ref.log,sizeof d.log));
            assert(d.s.z==ref.s.z && d.b.incoming.z==ref.b.incoming.z);
            assert(d.s.impact==ref.s.impact && d.b.incoming.impact==ref.b.incoming.impact);
            assert(d.e.body.z==ref.e.body.z && d.e.ai.rng==ref.e.ai.rng);
            t+=n;
        }
        assert(d.b.dead==3 && !d.b.debris && !d.b.glass);
    }
}

static void game_cycle(void) {
    Game g={0};
    game_start(&g);
    /* A dying shot crosses either threshold one step after the last loss. */
    for(unsigned i=0;i<2;i++) {
        unsigned threshold=i?100000:15000;
        g.score=threshold-1000;
        g.lives=1;
        Duel d=setup(200,128,1020);
        d.b.game=&g;
        SoundEvents events={0};
        d.b.sound=&events;
        run(&d,1,7,NULL,0);
        assert(events.events==(S_FIRE|S_HOSTILE|S_LOSS));
        events.events=0;
        assert(!g.lives && g.state==DESTROYING && d.s.active);
        run(&d,0,1,NULL,0);
        assert(g.lives==1 && g.score==threshold && g.bonuses==i+1);
        assert(events.events==(S_KILL|S_BONUS));
        for(unsigned j=0;j<12;j++) run(&d,0,8,NULL,0);
        assert(g.state==RESPAWN && g.lives==1 && g.high==threshold);
        d=setup(200,128,0);
        d.e.mode=ENEMY_HOLD;
        d.b.game=&g;
        run(&d,1,8,NULL,0);
        run(&d,0,1,NULL,0);
        assert(g.lives==1 && g.score==threshold+1000 && g.bonuses==i+1);
    }
    game_start(&g);
    assert(!g.score && g.high==101000 && g.lives==3 && !g.losses && !g.bonuses);
    for(unsigned i=1;i<=2;i++) {
        Duel d=setup(700,128,127);
        d.p.yaw=128;
        d.b.game=&g;
        g.score=i*1000;
        run(&d,0,1,NULL,0);
        assert(!d.log.fired);
        run(&d,0,1,NULL,0);
        assert(d.log.fired==i-1);
    }
    /* Include outward-facing world corners and both fixed fallback sites. */
    for(unsigned seed=1;seed<=65535;seed++) {
        Duel d=setup(200,128,0);
        g.random=seed;
        g.score=(seed%10)*1000;
        d.b.game=&g;
        d.b.dead=seed&1?PLAYER_DEAD:ENEMY_DEAD;
        d.e.mode=ENEMY_OFF;
        d.p.x=seed&2?WORLD_LIMIT:-WORLD_LIMIT;
        d.p.z=seed&4?WORLD_LIMIT:-WORLD_LIMIT;
        if(seed%8==0) { d.p.x=216; d.p.z=512; }
        d.p.yaw=seed>>4;
        Player before=d.p;
        run(&d,0,1,NULL,0);
        assert(spawn_clear(&d.p,TANK_RADIUS,&d.e.body));
        assert(spawn_clear(&d.e.body,ENEMY_RADIUS,&d.p));
        assert(!d.e.ai.age && d.e.mode==ENEMY_AI && !d.b.dead);
        if(!(seed&1)) assert(d.p.x==before.x && d.p.z==before.z && d.p.yaw==before.yaw);
    }
}

static void sound_observer(void) {
    Duel d=setup(200,128,0);
    SoundEvents events={0};
    d.e.mode=ENEMY_OFF;
    d.b.sound=&events;
    run(&d,1,0,NULL,0);
    assert(!events.events && d.s.pending);
    run(&d,0,1,NULL,0);
    assert(events.events==S_FIRE);
    events.events=0;
    for(unsigned i=1;i<SHOT_LIFE;i++) run(&d,1,1,NULL,0);
    assert(!events.events && d.stats.expired==1 && d.stats.rejected==SHOT_LIFE-1);
    Obstacle box={0,60,HIGH_BOX};
    run(&d,1,1,&box,1);
    assert(events.events==(S_FIRE|S_COVER));

    Duel a=setup(240,128,1020),b=a;
    Radar r={0},q=r;
    Game g={0},h;
    game_start(&g);
    h=g;
    a.b.radar=&r; a.b.game=&g;
    b.b.radar=&q; b.b.game=&h; b.b.sound=&events;
    for(unsigned i=0;i<512;i++) {
        events=(SoundEvents){0};
        run(&a,1,i%9,landscape,landscape_count);
        run(&b,1,i%9,landscape,landscape_count);
        Duel x=a,y=b;
        x.b.game=y.b.game=NULL; x.b.radar=y.b.radar=NULL;
        x.b.log=y.b.log=NULL; y.b.sound=NULL;
        assert(!memcmp(&x,&y,sizeof x) && !memcmp(&g,&h,sizeof g) && !memcmp(&r,&q,sizeof r));
    }
    assert(g.losses && g.random!=0xa537);
}

int main(void) {
    firing(); geometry(); exchange(); independence(); cadence(); game_cycle(); sound_observer();
    puts("battle PASS");
}
