/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

static const struct { int radius,divisor; } ranges[]={
    {1200,1655},{1400,2252},{PLAY_RADIUS,2585},{1600,2942},{1888,4096}
};
static struct {
    uint8_t range,fade,profile,key,scene,paused,seed,objects,far,life,border,entry;
    unsigned step,limit,hits;
    uint32_t fingerprint,last;
    int drive;
} wld;

static void world_defaults(void) {
    memset(&wld,0,sizeof wld);
    wld.range=2;
}

typedef struct {
    unsigned centers,band,resident,direct,fallback,cells,peak,slow,longest;
    uint32_t setup,sim[4],motion,max_frame[4];
} WorldResult;
static WorldResult wr[2];

static void world_fixture(unsigned key) {
    static const uint16_t seeds[]={1,42,65535};
    seeded_game(key=='1'?seeds[wld.seed++%3]:42);
    wld.scene=key;
    wld.paused=wld.step=wld.drive=wld.limit=wld.hits=0;
    wld.last=UINT32_MAX;
    battle.disabled=key!='1';
    if(key=='1') return;
    battle.saucer=NULL;
    enemy.mode=ENEMY_OFF;
    if(key=='2') {
        player.x=CELL/2;
        wld.limit=8192;
    } else if(key=='B') {
        /* Approach a known obstacle across the origin change. */
        unsigned kind=wld.border++%3;
        if(kind==2) {
            seeded_game(5);
            enemy.mode=ENEMY_OFF;
            battle.saucer=NULL;
            player.x=79; player.z=-200;
            wld.drive=-1; wld.limit=78;
            return;
        }
        int side=kind?-1:1;
        Cell c=world_cell(&terrain,0,side);
        player.x=c.x;
        player.yaw=side<0?128:0;
        wld.drive=1; wld.limit=120;
    } else if(key=='3') {
        unsigned kind=wld.objects++%3;
        player.x=CELL/2; player.z=300;
        wld.drive=1; wld.limit=7;
        enemy=(Enemy){.body={.x=240,.z=1050,.yaw=128},.mode=ENEMY_AI,
                      .kind=MISSILE,.flight={.course=128,.height=FLIGHT_HEIGHT}};
        if(kind==2) {
            enemy.mode=ENEMY_OFF; enemy.kind=TANK;
            battle.dead=ENEMY_DEAD; battle.debris=DEBRIS_TIME;
        }
        shot_launch(&shot,&player,MUZZLE);
        shot_launch(&battle.incoming,&enemy.body,ENEMY_MUZZLE);
        saucer=(Saucer){.state=SAUCER_FLY,.x=100*32+7,.z=780*32+3,.vx=32};
        battle.saucer=&saucer;
        if(kind==1) saucer_flash(&saucer);
        impacts.live=1;
        impacts.slots[0]=(Impact){{780,1401},IMPACT_LIFE};
    } else if(key=='4') {
        unsigned kind=wld.far++%4;
        enemy.mode=ENEMY_AI;
        enemy.kind=kind&1?SUPER_TANK:TANK;
        enemy.body=(Player){.x=240,.z=kind<2?-2400:2600};
        waves.stage=3; waves.frame=248;
        wld.limit=32;
    } else {
        unsigned kind=wld.life++%3;
        if(!kind) {
            battle.dead=PLAYER_DEAD; battle.glass=8;
            player.x=240; player.z=330;
            wld.limit=9;
        } else if(kind==1) {
            enemy.mode=ENEMY_AI;
            wld.paused=1;
        } else {
            /* Start one cell from the unsigned field boundary. */
            terrain.x.field=UINT32_MAX; terrain.x.index=4;
            world_refill(&terrain);
            player=(Player){.x=324,.z=240,.yaw=64};
            wld.drive=1; wld.limit=8;
        }
    }
}

static unsigned world_input(unsigned key) {
    if(key>='a' && key<='z') key-='a'-'A';
    if(wld.entry && key=='W') return 0;
    wld.entry=0;
    unsigned edge=key==wld.key?0:key;
    wld.key=key;
    if(edge && strchr("12B345",edge)) world_fixture(edge);
    if(edge=='P') wld.paused^=1;
    if(edge=='V') wld.range=(wld.range+1)%5;
    if(edge=='F') wld.fade^=1;
    if(edge=='T') wld.profile=(wld.profile+1)%3;
    if(edge=='6' || edge=='7') return edge;
    return key && strchr("WASDG ",key)?key:0;
}

static void world_step(unsigned steps,int drive,int turn,int fire) {
    if(wld.paused || game.state==GAME_OVER) return;
    if(wld.limit) {
        unsigned stop=wld.scene=='2' && wld.step<4096?4096:wld.limit;
        if(steps>stop-wld.step) steps=stop-wld.step;
        drive=wld.scene=='2'?(wld.step<4096?1:-1):wld.drive;
        turn=0;
        fire=wld.scene=='B' && wld.drive<0 && !wld.step;
    }
    GameStats stats={0};
    battle_play(&player,&shot,drive,turn,fire,steps,&stats,NULL,NULL,0,&impacts,&enemy,NULL,&battle);
    if(game.state==GAME_OVER) steps=terrain.final_step;
    wld.hits+=stats.hits;
    sight_clock+=steps;
    bg_advance(steps,1);
    wld.step+=steps;
    if(wld.limit && wld.step==wld.limit) { wld.paused=1; wld.limit=0; }
}

static void world_address(char *s,unsigned size) {
    /* Diagnostic only. Canonical spatial order even after wrap/reversal. */
    if(wld.last!=terrain.generated) {
        uint32_t h=0;
        for(int z=-HALF_RING;z<=HALF_RING;z++) for(int x=-HALF_RING;x<=HALF_RING;x++) {
            Cell c=world_cell(&terrain,x,z);
            h=h*33+(uint8_t)c.x+256u*(uint8_t)c.z+65536UL*c.type;
        }
        wld.fingerprint=h;
        wld.last=terrain.generated;
    }
    snprintf(s,size,"%s %lu:%u/%lu:%u N%lu H%lu K%u%s",names[mode],
             (unsigned long)terrain.x.field,(unsigned)terrain.x.index,
             (unsigned long)terrain.z.field,(unsigned)terrain.z.index,
             (unsigned long)terrain.generated,(unsigned long)wld.fingerprint,wld.hits,
             impacts.live?" HIT":"");
}

static void world_status(char *s,unsigned size) {
    snprintf(s,size,"%c V%u F%u %c S%u X%d Z%d C%lu R%lu %s %u %s",
             wld.scene,ranges[wld.range].radius,(unsigned)wld.fade,'A'+wld.profile,
             (unsigned)terrain.seed,player.x,player.z,(unsigned long)terrain.changes,
             (unsigned long)terrain.returns,enemy.kind==MISSILE?"MSL":enemy.kind==SUPER_TANK?"SUP":"T",
             wld.step,wld.paused?"PAUSE":"");
}

/* The pilot is separate from the shared G15b display fixture. B follows
 * the pilot in local coordinates; A/C always draw the static G15b scene. */
static Player pilot;
static Battle trip_battle;
static Game trip;
static Enemy dummy;
static void world_prepare(unsigned i) {
    if(!pair_index) {
        WorldResult *r=wr+pair_on();
        memset(r,0,sizeof *r);
        trip_battle=(Battle){.disabled=1};
        pilot=(Player){.x=200};
        dummy=(Enemy){0};
        if(pair_on()) {
            uint32_t start=getsysvar_time();
            world_init(&terrain,42);
            r->setup=getsysvar_time()-start;
            trip_battle.world=&terrain;
        }
    }
    if(!recording || wld.profile!=2) return;
    unsigned j=i&7;
    int side=j&1?-1:1;
    pilot=(Player){.z=240};
    dummy=(Enemy){0};
    trip_battle.game=NULL;
    if(j>=6) {
        pilot.x=pilot.z=side*220;
        trip=(Game){.lives=2,.random=side>0?14463:217};
        trip_battle.game=&trip;
        trip_battle.dead=PLAYER_DEAD;
    } else if(j>=2) {
        pilot.x=side*(RECENTER+1);
        if(j>=4) pilot.z=pilot.x;
    }
}

static void world_motion(unsigned i) {
    int drive=wld.profile==2?0:i<128?1:-1;
    battle_play(&pilot,&shot,drive,0,0,4,NULL,NULL,landscape,landscape_count,
                &impacts,&dummy,NULL,&trip_battle);
}

static void world_camera(Point3 *camera) {
    player.z=camera->z=wld.profile==1?pilot.z:0;
    enemy.body.z+=player.z;
}

/* Classify the same frame numbers on both sides, including the static
 * control. For C each pair of frames does the outward and return jump. */
static unsigned world_class(unsigned i) {
    if(wld.profile==2) return (i&7)/2;
    return i<128?i%20==14:i>=150 && i%20==10;
}

static void world_sim_time(unsigned i,uint32_t elapsed) {
    WorldResult *r=wr+pair_on();
    unsigned n=pair_on()?terrain.generated-81:0;
    unsigned delta=n-r->cells;
    if(trip_battle.dead || shot_busy(&shot) || trip_battle.incoming.active) pair_error=1;
    if(wld.profile!=2 && pilot.z!=(int)(i<128?i+1:255-i)*24-
       (pair_on()?((int)terrain.z.field*5+terrain.z.index-2)*CELL:0)) pair_error=1;
    unsigned k=world_class(i);
    static const uint8_t expected[]={0,9,17,45};
    if(pair_on() && delta!=expected[k]) pair_error=1;
    r->sim[k]+=elapsed;
    r->cells=n;
    r->motion=r->motion*33+pilot.x+257UL*pilot.z+delta;
}

static void world_geometry_end(void) {
    if(!recording) return;
    WorldResult *r=wr+pair_on();
    if(wld.profile!=1 || !pair_on()) r->centers+=landscape_count;
    r->resident+=boxes+pyramids;
    r->direct+=visible-boxes-pyramids;
    r->fallback+=fallbacks;
}

static void world_confirm(uint32_t ticks) {
    WorldResult *r=wr+pair_on();
    unsigned k=world_class(recording->frames);
    if(ticks>r->max_frame[k]) r->max_frame[k]=ticks;
    if(ticks>r->peak) r->peak=ticks;
    if(ticks>=8) {
        if(++r->slow>r->longest) r->longest=r->slow;
    } else r->slow=0;
}

static uint32_t world_signature(unsigned i) {
    const PairResult *p=pair_result+i;
    const WorldResult *r=wr+i;
    uint32_t h=0;
    /* Preserve the original WLD signature (includes three wire counts)
     * in direct-tank units. Actual UART sums stay unexpanded. */
    unsigned saved=p->model_delta;
#define WLD_ADD(v) h=h*33+(v)
    WLD_ADD(p->objects); WLD_ADD(p->vertices); WLD_ADD(p->world_lines);
    WLD_ADD(p->all_lines); WLD_ADD(p->time.logical); WLD_ADD(p->time.sent+saved);
    WLD_ADD(p->time.forward+saved); WLD_ADD(r->centers); WLD_ADD(r->band);
    WLD_ADD(r->resident); WLD_ADD(r->direct); WLD_ADD(r->fallback);
    WLD_ADD(p->model.bytes+saved); WLD_ADD(p->model.edges); WLD_ADD(p->model.vertices);
#undef WLD_ADD
    return h;
}

static int world_ok(void) {
    /* Host-confirmed counters: shared A/C, static B, dynamic B in order
     * of radius (normal first, then scaled). P/R expand identically. */
    static const uint32_t expected[2][2][12]={
        {{1924281985,67386031,2145931430,3887449132,1066489772,2423701552,
          3739009478,340574836,3081020602,403529641,1354682209,2134004040},
         {1119791483,651087036,610523170,2493246308,2570759500,185503264,
          3060531176,1008659677,3663741645,1049690207,1052480821,543420611}},
        {{244427684,2889405197,1749288614,47910115,477899957,2744275694,
          2518258063,120067157,26104938,2309227214,4191197578,3359951737},
         {2349035654,4275589970,1421047320,386405993,2477012429,3143152580,
          3830509566,3140854489,1677480478,452938742,3540183843,3950961277}}
    };
    const uint32_t *ref=expected[widescreen][mode==FULL];
    int render=wld.profile==1,stress=wld.profile==2;
    if(variant!=ACK_ASYNC || !full_mode(mode)) return 0;
    for(unsigned i=0;i<2;i++) {
        const WorldResult *r=wr+i;
        const PairResult *p=pair_result+i;
        if(p->hash!=3104256512UL || p->range!=122 || p->direction!=53 ||
           p->bright!=78 || p->dim!=159 || p->peak!=(mode==FULL_P?72:3744) ||
           p->extra_audio || p->extra_commands ||
           p->model_peak!=(mode==FULL_P?(widescreen?306:300):312) ||
           p->shown!=(widescreen?173:167) || r->direct+r->resident!=p->objects ||
           r->sim[0]+r->sim[1]+r->sim[2]+r->sim[3]!=p->logic) return 0;
    }
    return world_signature(0)==ref[render] &&
           world_signature(1)==ref[render?2+wld.range+5*wld.fade:0] &&
           !wr[0].cells && wr[1].cells==(stress?4544:108) &&
           wr[0].motion==(stress?4291722752UL:1574586368UL) &&
           wr[1].motion==(stress?1943690176UL:3249969900UL);
}

static void world_report(unsigned i) {
    const WorldResult *r=wr+i;
    printf("WLD %c R%u fade=%u centers/band=%u/%u direct/resident/fallback=%u/%u/%u sig=%lu\n",
           'A'+wld.profile,ranges[wld.range].radius,(unsigned)wld.fade,r->centers,r->band,
           r->direct,r->resident,r->fallback,(unsigned long)world_signature(i));
    printf("init=%lu cells=%u sim(base/axis/diag/life)=%lu/%lu/%lu/%lu maxTicks=%u slowRun=%u motion=%lu\n",
           (unsigned long)r->setup,r->cells,(unsigned long)r->sim[0],(unsigned long)r->sim[1],
           (unsigned long)r->sim[2],(unsigned long)r->sim[3],r->peak,r->longest,(unsigned long)r->motion);
    printf("maxTicks(base/axis/diag/life)=%lu/%lu/%lu/%lu\n",
           (unsigned long)r->max_frame[0],(unsigned long)r->max_frame[1],
           (unsigned long)r->max_frame[2],(unsigned long)r->max_frame[3]);
}

static void world_difference(void) {
    const PairResult *a=pair_result,*b=a+1;
#define DELTA(f) ((long)b->f-(long)a->f)
    printf("DYNAMIC-STATIC FPS120(x10)=%ld ms(x10)=%ld ticks=%ld sim=%ld maxTicks=%ld slowRun=%ld\n",
           (long)(PAIR_FRAMES*1200UL/b->time.ticks)-(long)(PAIR_FRAMES*1200UL/a->time.ticks),
           (long)(b->time.ticks*10000UL/(120UL*PAIR_FRAMES))-(long)(a->time.ticks*10000UL/(120UL*PAIR_FRAMES)),
           DELTA(time.ticks),DELTA(logic),(long)wr[1].peak-wr[0].peak,(long)wr[1].longest-wr[0].longest);
    printf("I=%ld G=%ld GT=%ld HT=%ld F=%ld wait=%ld UART=%ld logical=%ld O/V/L=%ld/%ld/%ld\n",
           DELTA(time.part[INPUT]),DELTA(time.part[GEOM]),DELTA(time.part[GEOM_TX]),
           DELTA(time.part[HUD_TX]),DELTA(time.part[FENCE]),DELTA(wait),DELTA(time.sent),
           DELTA(time.logical),DELTA(objects),DELTA(vertices),DELTA(world_lines));
    if(wld.profile==2) for(unsigned j=0;j<4;j++)
        printf("C%u sim delta=%ld\n",j,(long)wr[1].sim[j]-wr[0].sim[j]);
#undef DELTA
}
