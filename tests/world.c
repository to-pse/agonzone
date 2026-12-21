/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "gameplay.h"
#include "wireframe.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static World w;
static Player p;
static Projectile s;
static Enemy e;
static Game g;
static Battle b;
static ImpactPool pool;
static Waves waves;
static Radar radar;
static SoundEvents sound;
static ShotStats shots;
static Saucer u;

static void reset(unsigned seed) {
    world_init(&w,seed);
    g=(Game){.lives=3,.random=world_stream(seed,2)};
    p=(Player){0}; e=(Enemy){0}; s=(Projectile){0};
    pool=(ImpactPool){0}; shots=(ShotStats){0};
    radar=(Radar){0}; sound=(SoundEvents){0};
    waves=(Waves){.stage=1,.count=255,.rng=world_stream(seed,5)};
    u=(Saucer){.rng=world_stream(seed,6)};
    b=(Battle){.world=&w,.game=&g,.waves=&waves,.saucer=&u,.sound=&sound,.radar=&radar};
}

static void run(int drive,int fire,unsigned n) {
    battle_play(&p,&s,drive,0,fire,n,NULL,&shots,NULL,0,&pool,&e,NULL,&b);
    assert(abs(p.x)<=RECENTER && abs(p.z)<=RECENTER);
}

/* Independent interval test against the entire field, including low boxes. */
static int crosses(int dx,int dz,int x,int z) {
    double lo=(z-56.)/dz,hi=(z+56.)/dz;
    if(lo>1 || hi<0) return 0;
    if(hi>1) hi=1;
    if(lo<0) lo=0;
    if(dx<0) { x=-x; dx=-dx; }
    return dx*hi>=x-56 && dx*lo<=x+56;
}

static void starts(void) {
    unsigned angles[256]={0},front[256]={0};
    for(unsigned seed=1;seed<=65535;seed++) {
        reset(seed);
        world_opponent(&w,&e,&p);
        int x=e.body.x,z=e.body.z;
        assert(e.mode==ENEMY_AI && e.kind==TANK && !e.ai.age && z>=768);
        assert(x*x+z*z>831*831 && x*x+z*z<833*833);
        assert(world_clear(&w,&p,20,&e.body) && world_clear(&w,&e.body,32,&p));
        unsigned bearing=enemy_bearing(x,z,0);
        assert(bearing<16 || bearing>=240);
        front[bearing]++; angles[e.body.yaw]++;
        unsigned counts[3]={0};
        for(int i=-2;i<=2;i++) for(int j=-2;j<=2;j++) {
            Cell c=world_cell(&w,i,j);
            if(!i && !j) { assert(c.type==EMPTY_CELL); continue; }
            assert(c.type<3);
            counts[c.type]++;
            assert(!crosses(x,z,i*CELL+c.x,j*CELL+c.z));
        }
        assert(counts[0]==8 && counts[1]==12 && counts[2]==4);
        if(seed<=512) {
            for(int j=0;j<16;j++) run(0,0,8);
            assert(!shot_busy(&b.incoming) && !(sound.events&S_HOSTILE));
        }
    }
    for(unsigned i=0;i<256;i++) {
        assert(angles[i]);
        if(i<16 || i>=240) assert(front[i]);
    }
    puts("65535 starts, free lanes, 256 headings, 32 bearings");
}

static int same(Cell a,Cell b) {
    return a.x==b.x && a.z==b.z && a.type==b.type;
}

static void ring_check(void) {
    World distant=w;
    distant.x.field-=2;
    for(int z=-4;z<=4;z++) for(int x=-4;x<=4;x++) {
        Cell c=world_cell(&w,x,z);
        assert(same(c,world_cell(&distant,x+10,z)));
        for(int k=0;k<2;k++) {
            Cell d=world_cell(&w,x+!k,z+k);
            if(c.type!=EMPTY_CELL && d.type!=EMPTY_CELL)
                assert(CELL+(k?d.z-c.z:d.x-c.x)>=225);
        }
    }
}

static void fields(void) {
    reset(42);
    ring_check();
    for(int wrap=0;wrap<2;wrap++) for(int z=0;z<5;z++) for(int x=0;x<5;x++) {
        w.x=(Axis){wrap?UINT32_MAX:0,x,2*x};
        w.z=(Axis){wrap?0:UINT32_MAX,z,2*z};
        uint32_t before=w.generated;
        world_refill(&w);
        assert(w.generated-before==RING*RING);
        ring_check(); /* compare all offsets with the general far path */
        assert(world_cell(&w,2-x,2-z).type==EMPTY_CELL);
    }
}

static void travel(void) {
    reset(42);
    World initial=w;
    p.x=240;
    for(int sign=1;sign>=-1;sign-=2) for(int i=0;i<150000;i++) {
        uint32_t n=w.generated;
        run(sign,0,8);
        assert(p.x==240 && !p.rx && !p.rz);
        if(w.generated!=n) {
            assert(w.generated==n+9);
            ring_check();
        }
        int pos=sign>0?i+1:149999-i;
        assert(p.z+((int)w.z.field*5+w.z.index-2)*CELL==pos*48);
    }
    assert(!p.z && w.changes==30000 && !w.z.field && w.z.index==2);
    for(int z=-8;z<=8;z++) for(int x=-8;x<=8;x++)
        assert(same(world_cell(&w,x,z),world_cell(&initial,x,z)));
    w.x.index=w.z.index=4; w.x.field=w.z.field=UINT32_MAX;
    world_refill(&w);
    for(int i=0;i<6;i++) {
        int sign=i&1?-1:1;
        p.x=p.z=sign*337;
        uint32_t n=w.generated;
        run(0,0,1);
        assert(w.x.field==(sign>0?0:UINT32_MAX) && w.z.field==w.x.field);
        assert(w.generated==n+17 && p.x==p.z && p.x==-143*sign);
        ring_check();
    }
    puts("2400000 steps, 30000 shifts, diagonal unsigned wrap");
}

/* Original floor division, independent of the local fast path. Compare
 * the entire ordered result, including empty cells skipped at a seam. */
static int reference_index(int x) {
    x+=CELL/2;
    return x<0?-1-((-1-x)/CELL):x/CELL;
}

static void query_check(int x0,int z0,int x1,int z1) {
    Obstacle out[RING*RING];
    unsigned n=world_query(&w,out,x0,z0,x1,z1),i=0;
    for(int z=reference_index(z0);z<=reference_index(z1);z++)
        for(int x=reference_index(x0);x<=reference_index(x1);x++) {
            Cell c=world_cell(&w,x,z);
            if(c.type==EMPTY_CELL) continue;
            assert(i<n && out[i].x==x*CELL+c.x && out[i].z==z*CELL+c.z && out[i].type==c.type);
            i++;
        }
    assert(i==n);
}

static void bounds(void) {
    reset(42);
    int edge=HALF_RING*CELL+CELL/2;
    static const int spans[]={0,1,CELL-1,CELL,CELL+1,2*CELL+1};
    for(int x=-edge-1;x<=edge;x++) {
        for(unsigned j=0;j<sizeof spans/sizeof *spans;j++) {
            query_check(x,CELL,x+spans[j],CELL);
            query_check(CELL,x-spans[j],CELL,x);
        }
    }
    query_check(-edge,-edge,edge-1,edge-1);
    query_check(-241,239,-240,240);
    query_check(-WORLD_LIMIT,WORLD_LIMIT-CELL,-WORLD_LIMIT+CELL,WORLD_LIMIT);
    query_check(WORLD_LIMIT,-WORLD_LIMIT,WORLD_LIMIT,-WORLD_LIMIT);
}

static void queries(void) {
    reset(42);
    Obstacle full[21*21],near[4];
    unsigned len=0;
    for(int z=-10;z<=10;z++) for(int x=-10;x<=10;x++) {
        Cell c=world_cell(&w,x,z);
        if(c.type!=EMPTY_CELL) full[len++]=(Obstacle){x*CELL+c.x,z*CELL+c.z,c.type};
    }
    for(int z=-9;z<=5;z++) for(int x=-9;x<=5;x++) {
        unsigned n=0;
        for(int j=0;j<5;j++) for(int i=0;i<5;i++)
            n+=world_cell(&w,x+i,z+j).type!=EMPTY_CELL;
        assert(n==24);
    }
    static const int reach[]={60,72,107,119,135,149};
    for(int i=0;i<50000;i++) {
        int x=rand()%9001-4500,z=rand()%9001-4500,r=reach[i%6];
        if(i<300) x=(i/15-10)*480+240+i%3-1;
        unsigned n=world_query(&w,near,x-r,z-r,x+r,z+r);
        assert(n<=4);
        for(unsigned j=0;j<len;j++) {
            if(abs(x-full[j].x)>r || abs(z-full[j].z)>r) continue;
            unsigned k=0;
            while(k<n && (near[k].x!=full[j].x || near[k].z!=full[j].z)) k++;
            assert(k<n && near[k].type==full[j].type);
        }
        int dx=rand()%125-62,dz=rand()%125-62;
        s=(Projectile){.prev_x=x,.prev_z=z,.x=x+dx,.z=z+dz};
        n=world_query(&w,near,x+(dx<0?dx:0)-40,z+(dz<0?dz:0)-40,
                              x+(dx>0?dx:0)+40,z+(dz>0?dz:0)+40);
        ShotHit a,bh;
        const Obstacle *oa=shot_trace(&s,45,full,len,&a,NULL),*ob=shot_trace(&s,45,near,n,&bh,NULL);
        assert(!!oa==!!ob);
        if(oa) assert(oa->x==ob->x && oa->z==ob->z && a.point.x2==bh.point.x2 && a.point.z2==bh.point.z2);
    }
    puts("50000 candidate/segment comparisons incl. uncached cells");
}

static void beyond(void) {
    for(int seed=1;seed<1000;seed++) {
        reset(seed);
        Cell c=world_cell(&w,0,3);
        if(c.type==LOW_BOX) continue;
        p.x=c.x; p.z=-200;
        for(int k=0;k<90;k++) {
            run(-1,!k,1);
            if(pool.live) {
                int distance=pool.slots[0].point.z2/2-p.z;
                if(distance>1936 && w.changes && s.distance>1500) {
                    printf("outside view seed=%d x=%d distance=%d shot=%u\n",seed,p.x,distance,s.distance);
                    return;
                }
                break;
            }
        }
    }
    assert(0);
}

/* All four lists are live in the first step. Both rounds hit different
 * types, then both moving tanks need fresh candidates after recentering. */
static void simultaneous(void) {
    for(int n=0;n<=MAX_STEPS;n++) {
        reset(42);
        w.ring[1][0]=(Cell){0,-70,HIGH_BOX};
        w.ring[1][1]=(Cell){0,-60,HIGH_BOX};
        w.ring[1][RING-1]=(Cell){0,0,HIGH_BOX};
        w.ring[1][2]=(Cell){0,0,PYRAMID};
        p.z=336;
        e=(Enemy){.body={.x=CELL,.z=336},.mode=ENEMY_TEST,.drive=1};
        s=(Projectile){.x=-CELL,.z=430,.vz=SHOT_STEP*16384,.active=1};
        b.incoming=(Projectile){.x=2*CELL,.z=450,.vz=SHOT_STEP*16384,.active=1};
        run(1,0,n);
        if(!n) {
            assert(!w.changes && p.z==336 && e.body.z==336 && s.active && b.incoming.active);
            continue;
        }
        assert(w.changes==1 && pool.live==2 && !s.active && !b.incoming.active);
        assert(shots.hits[0]==1 && shots.last[0].x2==-2*CELL && shots.last[0].z2==-80);
        assert(shots.hits[1]==1 && shots.last[1].x2==4*CELL && shots.last[1].z2==-35);
        assert(p.z==(n<3?336+n*DRIVE_STEP:350)-CELL);
        assert(e.body.z==(n<3?336+n*ENEMY_STEP:348)-CELL);
    }
}

static void anchors(void) {
    for(int kind=0;kind<4;kind++) {
        reset(42);
        p=(Player){.x=240,.z=336,.rx=-123,.rz=789};
        e=(Enemy){.body={.x=240,.z=1200,.yaw=128},.kind=kind%3,.mode=ENEMY_HOLD};
        if(kind==3) { b.debris=54; b.dead=ENEMY_DEAD; e.mode=0; }
        shot_launch(&s,&p,24);
        shot_launch(&b.incoming,&e.body,62);
        u=(Saucer){.x=1234,.z=20001,.state=kind&1?SAUCER_FLASH:SAUCER_FLY,
                   .control=COURSE_PAUSED,.timer=8};
        pool.live=2;
        for(int i=0;i<2;i++) {
            shots.hits[i]=1;
            shots.last[i]=(HitPoint){427,1501+i};
            pool.slots[i]=(Impact){shots.last[i],15};
        }
        radar=(Radar){.dx=42,.dz=321,.tracked=1,.sweep=77};
        run(1,0,1);
        assert(w.changes==1 && p.z==-138 && p.rx==-123 && p.rz==789);
        assert(s.active && s.prev_z==-120 && s.z==-100);
        assert(b.incoming.active && b.incoming.prev_z==658 && b.incoming.z==638);
        assert(e.body.z==720 && e.body.yaw==128 && u.z==20001-480*32);
        assert(radar.dx==42 && radar.dz==321 && radar.sweep==77);
        for(int i=0;i<2;i++) assert(pool.slots[i].point.z2==541+i && shots.last[i].z2==541+i);
    }
    puts("both sweeps, Q14/Q5, FLASH, debris, impacts, radar");
}

static void returns(void) {
    /* A due substitution beats even the final qualifying recall step. */
    reset(42);
    e=(Enemy){.mode=ENEMY_AI,.body={.z=-2500},.kind=SUPER_TANK};
    w.far=15; waves.clock=3; waves.frame=255; waves.stage=3;
    run(0,0,1);
    assert(!w.returns && e.kind==MISSILE && waves.stage==4 && !waves.count);
    /* Occupy the first two junctions with live rounds. */
    reset(42);
    e=(Enemy){.mode=ENEMY_AI,.body={.z=-2500},.phase=50,.ai={.pause=20}};
    w.far=15;
    shot_launch(&s,&(Player){.x=240,.z=-1244},24);
    shot_launch(&b.incoming,&(Player){.x=720,.z=-802},62);
    run(0,0,1);
    assert(w.returns==1 && e.body.x==-720 && e.body.z==-720 && s.active && b.incoming.active);
    for(unsigned k=0;k<4;k++) {
        reset(42);
        b.disabled=1;
        e.mode=ENEMY_AI; e.kind=k&1?SUPER_TANK:TANK;
        int dist=k>=2?2560:-2304;
        e.body=(Player){.z=dist}; e.ai.rng=123; e.ai.pause=255; e.phase=256;
        e.body.z+=k>=2?-1:1;
        run(0,0,8); assert(!w.far);
        e.body.z=dist;
        run(0,0,8); run(0,0,7);
        assert(w.far==15 && !w.returns);
        radar.blocked=radar.tracked=1;
        radar.echo=128; sound.known=1;
        shot_launch(&s,&p,24);
        shot_launch(&b.incoming,&(Player){.x=240,.z=900,.yaw=128},62);
        run(0,0,1);
        assert(w.returns==1 && !w.far && e.body.z<0 && !e.phase && !e.ai.reverse);
        assert(e.kind==(k&1?SUPER_TANK:TANK) && !e.body.yaw && e.ai.rng==123 && e.ai.age==24);
        assert(!b.dead && !b.debris && !g.score && !sound.known && !sound.events);
        assert(radar.tracked && radar.blocked && radar.dz==e.body.z && !radar.echo);
        assert(s.active && b.incoming.active && b.incoming.z==818);
        assert(world_clear(&w,&e.body,32,&p));
        uint16_t rng=waves.rng;
        for(unsigned j=24;j<3072;j++) {
            e.body=(Player){.z=dist};
            e.ai.pause=2; e.phase=20;
            run(0,0,1);
            if(j<3071) {
                assert(e.kind!=MISSILE && waves.stage==1+(j+1)/1024);
                assert(waves.rng==rng && !waves.last && waves.count==255);
                assert(waves.clock==(j+1)%4 && waves.frame==(uint8_t)((j+1)/4));
            }
        }
        assert(e.kind==MISSILE && waves.stage==4 && !waves.clock && !waves.frame && w.returns==191);
    }
    for(unsigned yaw=0;yaw<256;yaw++) for(int i=-336;i<=336;i+=48) {
        reset(42);
        p=(Player){.yaw=yaw,.x=i,.z=240};
        e=(Enemy){.mode=ENEMY_AI,.body={.z=3000},.phase=50,.ai={.pause=20}};
        w.far=15;
        run(0,0,1);
        assert(w.returns==1 && world_clear(&w,&e.body,32,&p));
        Point3 c=camera_transform((Point3){e.body.x,0,e.body.z},(Point3){p.x,45,p.z},yaw);
        assert(c.z< -500);
    }
    puts("returns: both classes/directions, 3072 deadline, 256 yaws");
}

static void lives(void) {
    reset(42);
    for(int i=0;i<10000;i++) {
        b.dead=PLAYER_DEAD;
        int x=p.x,z=p.z;
        Axis a=w.x,d=w.z;
        run(0,0,1);
        assert(g.state==RESPAWN && w.seed==42 && !g.score);
        assert(world_clear(&w,&e.body,32,&p) && world_clear(&w,&p,20,&e.body));
        int dx=p.x-x+((int)(w.x.field-a.field)*5+w.x.index-a.index)*CELL;
        int dz=p.z-z+((int)(w.z.field-d.field)*5+w.z.index-d.index)*CELL;
        assert(abs(dx)<=1024 && abs(dz)<=1024);
        world_opponent(&w,&e,&p);
        assert(world_clear(&w,&e.body,32,&p));
    }
    puts("10000 relative respawns and manual replacements");
}

int main(void) {
    starts(); fields(); bounds(); queries(); travel(); beyond(); simultaneous(); anchors(); returns(); lives();
    return 0;
}
