/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * N: fixed-work OFF/ON pair. The live loop owns the final D echo and all
 * frame accounting. Only complete windows are published. */
enum { PAIR_WARM=8, PAIR_FRAMES=256, PAIR_END=PAIR_WARM+PAIR_FRAMES };
typedef struct {
    Balance time;
    uint32_t logic,wait,hash;
    unsigned ready,blocked,objects,vertices,world_lines,all_lines;
    unsigned range,contact,direction,bright,dim,peak;
    unsigned segments,moons,ridges,points,steps;
    unsigned disc_wire,disc_vertices,disc_lines,flight,seen,flash,peak_disc;
    unsigned extra_audio,extra_commands;
    TankFrame model;
    uint16_t tanks[2],flight_paths[2]; /* MSL and UFO use separate windows */
    unsigned spray,projected_spray,model_peak,shown,model_delta;
    uint32_t movement;
    EnemyStats probe;
    uint8_t shots,cover,kills,pings,doubles;
} PairResult;
static PairResult pair_result[2];
static ObjectCounts pair_counts[2];
static unsigned pair_leg,pair_index,pair_reverse,pair_sound,pair_bg,pair_disc,pair_kind,pair_bytes,pair_error;
static unsigned pair_on(void) { return pair_leg^pair_reverse; }
#include "world_test.inc"
static unsigned pair_audible(void) { return pair_bg || pair_on(); }
static uint8_t pair_yaw(void) {
    if(pair_index<PAIR_WARM+64 || pair_index>=PAIR_WARM+192) return 0;
    return 2*(pair_index-PAIR_WARM-63);
}

/* Select by confirmed-window index, never by wall time. These triggers do
 * not mutate the fixture, nor does the fixture feed the live sound observer. */
static void pair_audio(uint32_t now) {
    pair_bytes=0;
    if(!recording) {
        if(pair_audible() && !pair_index)
            pair_bytes=sound_motor(sound_wire,now,1,1)-sound_wire;
        return;
    }
    if(options.benchmark==MOTOR_PAIR) return;
    unsigned bits=0;
    switch((pair_index-PAIR_WARM)&63) {
    case 0: bits=S_FIRE; break;
    case 8: bits=S_HOSTILE; break;
    case 12: bits=S_COVER; break;
    case 24: bits=S_FIRE|S_KILL; break;
    case 40: bits=S_HOSTILE|S_LOSS; break;
    case 56: bits=S_PING; break;
    }
    if(!pair_audible() || !bits) return;
    PairResult *r=pair_result+pair_on();
    r->shots+=!!(bits&(S_FIRE|S_HOSTILE));
    r->cover+=!!(bits&S_COVER);
    r->kills+=!!(bits&(S_KILL|S_LOSS));
    r->pings+=!!(bits&S_PING);
    r->doubles+=!!(bits&(bits-1));
    sound.loss=0; /* pre-arbitrated, no frame-rate-dependent gate */
    pair_bytes=sound_effects(sound_wire,now,bits,0)-sound_wire;
}

static int pair_motors(void) {
    if(!pair_audible()) return audio_stopped(sound_setup.channels);
    for(unsigned k=0;k<2;k++) {
        uint8_t query[]={AUDIO_HEAD(k,1)};
        if(audio_request(query,sizeof query)!=7) return 0;
    }
    if(pair_kind || pair_wld) for(unsigned k=BUZZ;k<CRASH;k++) {
        uint8_t query[]={AUDIO_HEAD(k,1)};
        if(audio_request(query,sizeof query)!=(pair_kind==MISSILE && pair_on() && pair_index==PAIR_END?7:0)) return 0;
    }
    return 1;
}

static void pair_flight(void) {
    unsigned frame=pair_index-PAIR_WARM+1;
    if(frame==1) {
        disc_place(-512,640,1);
        battle.saucer=&saucer;
    }
    if(frame==241) disc_place(0,-640,0);
    for(unsigned i=0;i<4;i++) saucer_step(&saucer,&player,game.score);
    if(frame==217) {
        if(saucer.x!=356*32 || saucer.z!=640*32) pair_error=1;
        saucer_flash(&saucer);
    }
}

/* Geometry determines flight audibility. Append to the ordinary bundle
 * only after clipping, without issuing a second UART transfer. */
static unsigned pair_disc_audio(void) {
    if(!recording || !pair_on()) return pair_bytes;
    PairResult *r=pair_result+1;
    uint8_t *start=sound_wire+pair_bytes;
    int hit=pair_index==PAIR_WARM+216;
    unsigned n=sound_disc(start,hit,disc_frame.edges && saucer.state==SAUCER_FLY)-start;
    r->extra_audio+=n;
    for(unsigned i=0;i<n;i+=start[i+4]==9?5:10) r->extra_commands++;
    return pair_bytes+n;
}

/* Isolate the movement workload from the matched display path and radar. */
static void pair_motion(PairResult *r,int reset) {
    static Player pilot;
    static Projectile round;
    static ImpactPool pool;
    static Enemy target;
    static Game session;
    static Waves clock;
    static Battle duel;
    if(reset) {
        if(pair_index==PAIR_WARM) {
            pilot=(Player){0};
            round=(Projectile){0};
            pool=(ImpactPool){0};
            session=(Game){0};
        }
        clock=(Waves){.stage=2};
        duel=(Battle){.game=&session,.waves=&clock,.disabled=1};
        target=(Enemy){.mode=ENEMY_AI,.body={.z=1280,.yaw=128},.ai={.rng=AI_SEED}};
        target.kind=pair_on()?pair_kind:TANK;
        if(target.kind==MISSILE) {
            target.flight=(Missile){.height=FLIGHT_HEIGHT,.course=128};
        }
        return;
    }
    battle_play(&pilot,&round,0,0,0,4,NULL,NULL,landscape,landscape_count,
                &pool,&target,&r->probe,&duel);
    if(duel.dead || round.active || duel.incoming.active || target.kind!=enemy.kind) pair_error=1;
    r->movement=r->movement*33+target.body.x+257UL*target.body.z+target.body.yaw;
    r->movement=r->movement*33+target.flight.height+257UL*target.flight.hop+target.phase;
}

static void pair_frame(const Point3 *camera,uint8_t yaw) {
    if(pair_bg && !pair_index) {
        radar=(Radar){0};
        sight_clock=0;
        bg_reset();
        battle.saucer=NULL;
    }
    int side=pair_index>=PAIR_WARM+PAIR_FRAMES/2;
    unsigned i=recording?pair_index-PAIR_WARM:0;
    if(pair_wld) world_prepare(i);
    if(pair_kind || pair_wld) {
        unsigned j=i&63,k=j<32?j:63-j;
        enemy.body=(Player){.x=200,.z=1088-32*k,.yaw=128};
        enemy.kind=pair_on()?pair_kind:TANK;
        enemy.flight.height=k<24?96-4*k:0;
        enemy.flight.thrust=i&7;
    } else {
        enemy.body.x=side?512:216;
        enemy.body.z=side?0:512;
    }
    battle.radar=pair_sound || pair_on()?&radar:NULL;
    PairResult *r=pair_result+pair_on();
    if(pair_kind && recording && !(i&31)) pair_motion(r,1);
    /* Keep fixture resets out of sim. The probe runs four real steps. */
    uint32_t start=getsysvar_time();
    if(battle.radar) radar.blocked=side;
    for(unsigned i=0;i<4;i++) {
        sight_clock++;
        if(battle.radar) radar_step(&radar,&player,&enemy,0);
    }
    if(pair_bg && (pair_kind || pair_wld || pair_disc || pair_on())) {
        bg_advance(4,0);
        if(pair_index>=PAIR_WARM+131) bg_burst(pair_index-PAIR_WARM-131);
    }
    if(pair_disc && recording && pair_on()) pair_flight();
    if(pair_kind && recording) pair_motion(r,0);
    if(pair_wld && recording) world_motion(i);
    if(pair_sound) pair_audio(start);
    if(pair_kind==MISSILE && recording && pair_on()) {
        uint8_t *base=sound_wire+pair_bytes;
        unsigned n=sound_missile(base,missile_level(),0)-base;
        r->extra_audio+=n;
        for(unsigned j=0;j<n;j+=base[j+4]==2?6:10) r->extra_commands++;
        pair_bytes+=n;
    }
    uint32_t elapsed=getsysvar_time()-start;
    if(recording) {
        r->logic+=elapsed;
        if(pair_wld) world_sim_time(i,elapsed);
        game_stats.steps+=4;
        r->hash=r->hash*33+enemy.body.x+257UL*enemy.body.z+enemy.body.yaw;
        r->hash=r->hash*33+player.x+257UL*player.z+player.yaw+game.lives;
        r->hash=r->hash*33+camera->x+257UL*camera->z+camera->y+yaw;
        if(pair_bg) {
            r->hash=r->hash*33+game.random+enemy.ai.rng+game.score+game.state;
            if(yaw!=player.yaw || yaw!=pair_yaw()) pair_error=1;
        }
    }
}

static void pair_world(void) {
    PairResult *r=pair_result+pair_on();
    r->objects+=visible;
    r->vertices+=transformed;
    r->world_lines+=lines-bg.lines-bg.points;
    if(tank_frame.bytes) {
        if(enemy.kind==MISSILE) r->flight_paths[missile_saved!=0]++;
        else r->tanks[tank_saved!=0]++;
    }
    r->model_delta+=tank_saved+missile_saved;
    if(pair_kind || pair_wld) {
        /* At these angles the pen touches a route endpoint. FULL-P must
         * emit that one obstacle directly to preserve the FULL-R stream.
         * A renderer fallback (object_failed) invalidates the entire pair. */
        unsigned i=pair_index-PAIR_WARM;
        unsigned direct=mode==FULL_P && (widescreen?(i==64 || i==182 || i==189 || i==190):
                                                    (i==65 || i==189));
        if((!pair_wld && fallbacks!=direct) || battle.saucer || battle.dead || shot_busy(&shot) || shot_busy(&battle.incoming))
            pair_error=1;
        r->vertices-=tank_frame.vertices;
        r->world_lines-=tank_frame.edges+thrust_points;
        r->model.vertices+=tank_frame.vertices;
        r->model.edges+=tank_frame.edges;
        r->model.bytes+=tank_frame.bytes;
        r->spray+=thrust_points;
        r->projected_spray+=thrust_projected;
        r->shown+=tank_frame.bytes!=0;
        if(tank_frame.bytes>r->model_peak) r->model_peak=tank_frame.bytes;
    }
}

static void pair_activity(void) {
    PairResult *r=pair_result+pair_on();
    r->all_lines+=lines-bg.lines-bg.points-disc_frame.edges;
    if(pair_kind || pair_wld) r->all_lines-=tank_frame.edges+thrust_points;
    if(pair_disc && battle.saucer) {
        if(disc_frame.bytes) r->flight_paths[disc_saved!=0]++;
        r->disc_wire+=disc_frame.bytes;
        r->disc_vertices+=disc_frame.vertices;
        r->disc_lines+=disc_frame.edges;
        r->flight+=saucer.state==SAUCER_FLY;
        r->seen+=disc_frame.edges!=0;
        r->flash+=saucer.state==SAUCER_FLASH && disc_frame.edges;
        if(disc_frame.bytes>r->peak_disc) r->peak_disc=disc_frame.bytes;
    }
    if(pair_bg) {
        r->segments+=bg.segments;
        r->moons+=bg.moon;
        r->ridges+=bg.lines;
        r->points+=bg.points;
    }
    unsigned mask=radar_mask(battle.radar);
    r->range+=!!(mask&(1<<RANGE_INK));
    r->contact+=!!(mask&(1<<BLOCK_INK));
    r->direction+=!!(mask&(1<<PREFIX_INK));
    r->bright+=radar.shown>=0xc0;
    r->dim+=radar.shown>=0x40 && radar.shown<0xc0;
    if(hud_wire>r->peak) r->peak=hud_wire;
}

static void pair_finish(void) {
    PairResult *r=pair_result+pair_on();
    pair_counts[pair_on()]=full_counts[variant][mode==FULL_P];
    pair_leg++;
    r->time=*recording;
    r->wait=overlap[mode].wait;
    r->ready=overlap[mode].ready;
    r->blocked=overlap[mode].blocked;
    r->steps=game_stats.steps;
    pair_index=0;
}

static int pair_audio_ok(const PairResult *r) {
    if(options.benchmark==MOTOR_PAIR)
        return !r->time.audio && !r->shots && !r->cover && !r->kills && !r->pings && !r->doubles;
    return r->time.audio==480+r->extra_audio && r->shots==16 && r->cover==4 &&
           r->kills==8 && r->pings==4 && r->doubles==8;
}

static int pair_bg_ok(const PairResult *r) {
    unsigned logical=widescreen?41814:40590;
    unsigned wire=mode==FULL_P?(widescreen?10116:9876):logical;
    return (pair_kind || pair_wld || (r->direction==87 && r->bright==86 && r->dim==169)) &&
           r->segments==(widescreen?968:936) && r->moons==(widescreen?171:167) &&
           r->ridges==(widescreen?6422:6222) && r->points==120 &&
           r->time.bg_wire==wire && r->time.bg_logical==logical;
}

static unsigned disc_logical(const PairResult *r) {
    return r->disc_wire+r->flight_paths[1]*DISC_SAVED;
}

static int pair_disc_ok(const PairResult *a,const PairResult *b) {
    return !a->disc_wire && !a->extra_audio && !a->extra_commands && !a->flight &&
           !a->seen && !a->flash && !a->disc_vertices && !a->disc_lines &&
           b->flight==232 && b->flash==4 && b->seen==(widescreen?126:119) &&
           b->disc_vertices==(widescreen?2193:2057) && b->disc_lines==(widescreen?3925:3731) &&
           disc_logical(b)==(widescreen?26646:25350) && b->peak_disc==228 &&
           b->flight_paths[1]==(mode==FULL_P?(widescreen?117:111):0) &&
           b->flight_paths[0]+b->flight_paths[1]==b->seen &&
           b->extra_audio==45 && b->extra_commands==6;
}

static int pair_variant_ok(const PairResult *a,const PairResult *b) {
    if(pair_kind==SUPER_TANK)
        return a->probe.driven==424 && a->probe.turned==432 && a->probe.travel==1688 &&
               b->movement==518281624UL && b->probe.bearings==40 &&
               b->probe.driven==552 && b->probe.turned==312 && b->probe.travel==4400 &&
               !b->probe.candidates && !b->probe.motion.tests && !b->probe.motion.hits && !b->probe.lift &&
               b->model.vertices==(widescreen?5272:5029) && b->model.edges==(widescreen?6827:6609) &&
               b->model.bytes+b->model_delta==(widescreen?50616:49062) && b->shown==a->shown &&
               b->model_peak==(widescreen?306:mode==FULL_P?240:300) &&
               b->model_delta==(mode==FULL_P?(widescreen?25875:25323):0) &&
               !b->spray && !b->projected_spray &&
               !b->extra_audio && !b->extra_commands;
    return b->movement==2319309424UL && b->probe.bearings==232 && b->probe.candidates==48 &&
           b->probe.motion.tests==96 && b->probe.motion.hits==80 && b->probe.lift==96 &&
           b->model.vertices==4690 && b->model.edges==(widescreen?5449:5276) &&
           b->model.bytes+b->model_delta==(widescreen?42948:41616) && b->shown==(widescreen?171:166) &&
           b->flight_paths[1]==(mode==FULL_P?(widescreen?165:159):0) &&
           b->flight_paths[0]+b->flight_paths[1]==b->shown &&
           b->model_delta==b->flight_paths[1]*MISSILE_SAVED &&
           b->model_peak==(widescreen?252:258) && b->spray==(widescreen?680:659) && b->projected_spray==752 &&
           b->extra_audio==404 && b->extra_commands==66;
}

static int pair_model_ok(const PairResult *a,const PairResult *b) {
    return pair_bg_ok(a) && pair_bg_ok(b) && pair_audio_ok(a) &&
           a->hash==3104256512UL &&
           a->range==122 && a->direction==53 && a->bright==78 && a->dim==159 &&
           a->objects==(widescreen?2358:2100) && a->vertices==(widescreen?16196:13593) &&
           a->world_lines==(widescreen?22237:20558) && a->all_lines==(widescreen?87907:86228) &&
           a->peak==b->peak && a->peak==(mode==FULL_P?72:3744) &&
           a->movement==3881221176UL && a->probe.bearings==40 &&
           !a->probe.candidates && !a->probe.motion.tests && !a->probe.motion.hits && !a->probe.lift &&
           a->model.vertices==(widescreen?5281:5040) && a->model.edges==(widescreen?6833:6614) &&
           a->model.bytes+a->model_delta==(widescreen?51840:50370) && a->shown==(widescreen?173:167) &&
           a->model_peak==(mode==FULL_P?(widescreen?306:300):312) &&
           a->model_delta==(mode==FULL_P?(widescreen?25008:24924):0) &&
           !a->spray && !a->projected_spray &&
           a->time.logical==(widescreen?893068UL:876400UL) &&
           a->time.sent+a->model_delta==(mode==FULL_P?(widescreen?183481UL:172114UL):a->time.logical) &&
           !a->extra_audio && !a->extra_commands && pair_variant_ok(a,b) &&
           a->time.sent-a->model.bytes==b->time.sent-b->model.bytes &&
           a->time.logical-a->model.bytes-a->model_delta==b->time.logical-b->model.bytes-b->model_delta &&
           a->time.forward-a->model.bytes==b->time.forward-b->model.bytes-b->extra_audio;
}

static int pair_ok(void) {
    PairResult *a=pair_result,*b=a+1;
    int ok=pair_leg==2 && !sync_error && !object_failed &&
           a->hash==b->hash && (pair_wld || (a->objects==b->objects && a->vertices==b->vertices &&
           a->world_lines==b->world_lines && (pair_kind || b->range==128))) && b->contact==64;
    if(!pair_bg) ok=ok && b->direction==64 && b->bright==79 && b->dim==171;
    if(pair_sound) {
        ok=ok && sound_setup.ready && sound_setup.bytes==sound_init_size() && !pair_error && pair_audio_ok(b) &&
           a->range==b->range && a->direction==b->direction && a->contact==b->contact &&
            a->bright==b->bright && a->dim==b->dim && (pair_wld || a->all_lines==b->all_lines);
        if(!pair_kind && !pair_wld) ok=ok && b->time.sent==a->time.sent+(pair_disc?b->disc_wire:b->time.bg_wire) &&
           b->time.logical==a->time.logical+(pair_disc?disc_logical(b):b->time.bg_logical) &&
           b->time.forward==a->time.forward+(pair_disc?b->disc_wire+b->extra_audio:
                                            b->time.bg_wire+(pair_bg?0:b->time.audio));
        if(pair_wld) ok=ok && pair_bg_ok(a) && pair_bg_ok(b) && pair_audio_ok(a) && world_ok();
        else if(pair_kind) ok=ok && pair_model_ok(a,b);
        else if(pair_disc) ok=ok && pair_bg_ok(a) && pair_bg_ok(b) && pair_audio_ok(a) && pair_disc_ok(a,b);
        else if(pair_bg) ok=ok && pair_bg_ok(b) && pair_audio_ok(a) && !a->time.bg_wire && !a->time.bg_logical &&
            !a->segments && !a->moons && !a->ridges && !a->points;
        else ok=ok && !a->time.audio;
    }
    for(unsigned leg=0;leg<pair_leg;leg++) {
        unsigned i=leg^pair_reverse;
        PairResult *r=pair_result+i;
        Balance *t=&r->time;
        uint32_t sum=0;
        for(unsigned j=0;j<PARTS;j++) sum+=t->part[j];
        if(!t->ticks || t->ticks!=sum || t->frames!=PAIR_FRAMES || t->flips!=PAIR_FRAMES ||
           r->ready+r->blocked!=PAIR_FRAMES || r->wait>t->part[FENCE] ||
           r->steps!=4*PAIR_FRAMES || r->logic>t->part[INPUT] || t->error) ok=0;
        if(pair_sound && (t->audio_tx>t->part[HUD_TX] ||
           t->audio!=15*(r->shots+r->cover+r->kills+r->pings)+r->extra_audio)) ok=0;
    }
    return ok;
}

static int pair_report(void) {
    PairResult *a=pair_result,*b=a+1;
    int ok=pair_ok();
    const char *label=pair_wld?"WLD":pair_kind==SUPER_TANK?"SUP":pair_kind?"MSL":pair_disc?"UFO":pair_bg?"SKY":pair_sound?"SOUND":"N";
    const char *other=pair_kind==SUPER_TANK?"SUPER":"MISSILE";
    printf("%s %s-D %s 4 steps/frame; times in MOS ticks, bytes and O/V/L totals\n",
           label,names[mode],widescreen?"16:9":"4:3");
    for(unsigned leg=0;leg<pair_leg;leg++) {
        unsigned i=leg^pair_reverse;
        PairResult *r=pair_result+i;
        Balance *t=&r->time;
        if(!t->ticks || !t->frames) continue;
        unsigned long fps=t->frames*1200UL/t->ticks;
        unsigned long ms=t->ticks*10000UL/(120UL*t->frames);
        printf("%s %s frames=%lu ticks=%lu FPS120=%lu.%lu ms=%lu.%lu hash=%lu\n",
               label,pair_wld?(i?"DYNAMIC":"STATIC"):pair_kind?(i?other:"TANK"):(i?"ON":"OFF"),(unsigned long)t->frames,(unsigned long)t->ticks,
               fps/10,fps%10,ms/10,ms%10,(unsigned long)r->hash);
        printf("I=%lu sim=%lu G=%lu GT=%lu F=%lu wait=%lu ready=%u blocked=%u\n",
               (unsigned long)t->part[INPUT],(unsigned long)r->logic,(unsigned long)t->part[GEOM],
               (unsigned long)t->part[GEOM_TX],(unsigned long)t->part[FENCE],
               (unsigned long)r->wait,r->ready,r->blocked);
        printf("geomUART=%lu logical=%lu allUART=%lu peakHUD=%u\n",
                (unsigned long)t->sent,(unsigned long)t->logical,(unsigned long)t->forward,r->peak);
        if(pair_bg) {
            printf("flips=%u steps=%u bgUART=%u bgLogical=%u sectors/moon/lines/points=%u/%u/%u/%u\n",
                   t->flips,r->steps,t->bg_wire,t->bg_logical,r->segments,r->moons,r->ridges,r->points);
            printf("HT=%lu H=%lu admin=%lu report=%lu loop=%lu (O/V/L, totalL exclude sky/UFO)\n",
                   (unsigned long)t->part[HUD_TX],(unsigned long)t->part[HUD],
                   (unsigned long)t->part[ADMIN],(unsigned long)t->part[REPORT],
                   (unsigned long)t->part[LOOP]);
        }
        if(pair_wld) world_report(i);
        if(r->tanks[0] || r->tanks[1]) printf("tank direct=%u resident=%u saved=%u\n",
                (unsigned)r->tanks[0],(unsigned)r->tanks[1],r->model_delta);
        if(r->flight_paths[0] || r->flight_paths[1]) printf("%s direct=%u resident=%u saved=%u\n",
                pair_disc?"saucer":"missile",(unsigned)r->flight_paths[0],(unsigned)r->flight_paths[1],
                pair_disc?disc_logical(r)-r->disc_wire:r->model_delta);
        if(pair_disc) printf("saucerUART=%u saucerLogical=%u V/L=%u/%u fly/seen/flash=%u/%u/%u peak=%u saucerAudio=%u cmds=%u\n",
                r->disc_wire,disc_logical(r),r->disc_vertices,r->disc_lines,r->flight,r->seen,
               r->flash,r->peak_disc,r->extra_audio,r->extra_commands);
        if(pair_kind) {
            printf("modelUART=%u modelLogical=%u bodyV/L/thrustV/points=%u/%u/%u/%u visible=%u peak=%u audio=%u cmds=%u\n",
                   r->model.bytes,r->model.bytes+r->model_delta,r->model.vertices-r->projected_spray,
                   r->model.edges,r->projected_spray,r->spray,
                   r->shown,r->model_peak,r->extra_audio,r->extra_commands);
            printf("motion=%lu bearings/candidates/tests/hits/lift=%u/%u/%u/%u/%u\n",
                   (unsigned long)r->movement,r->probe.bearings,r->probe.candidates,
                   r->probe.motion.tests,r->probe.motion.hits,r->probe.lift);
            if(pair_kind==SUPER_TANK) printf("drive/turn/travel=%u/%u/%u audioCmd=%u\n",
                r->probe.driven,r->probe.turned,r->probe.travel,2*(r->shots+r->cover+r->kills+r->pings));
        }
        if(pair_sound) {
            unsigned triggers=r->shots+r->cover+r->kills+r->pings;
            printf("audioUART=%lu audioTX=%lu replyB(calc)=%u shots/cover/tanks/ping/double=%u/%u/%u/%u/%u\n",
                   (unsigned long)t->audio,(unsigned long)t->audio_tx,8*triggers+4*r->extra_commands,
                   r->shots,r->cover,r->kills,r->pings,r->doubles);
        }
        printf("O/V/L=%u/%u/%u totalL=%u range/block/dir=%u/%u/%u big/small=%u/%u\n",
               r->objects,r->vertices,r->world_lines,r->all_lines,
               r->range,r->contact,r->direction,r->bright,r->dim);
    }
    if(ok && pair_wld) world_difference();
    else if(ok && pair_kind) {
#define DIFF(field) ((long)b->field-(long)a->field)
        printf("%s-TANK FPS120(x10)=%ld ms(x10)=%ld ticks=%ld sim=%ld wait=%ld ready=%ld blocked=%ld\n",other,
               (long)(PAIR_FRAMES*1200UL/b->time.ticks)-(long)(PAIR_FRAMES*1200UL/a->time.ticks),
               (long)(b->time.ticks*10000UL/(120UL*PAIR_FRAMES))-(long)(a->time.ticks*10000UL/(120UL*PAIR_FRAMES)),
               DIFF(time.ticks),DIFF(logic),DIFF(wait),DIFF(ready),DIFF(blocked));
        printf("%s-TANK I=%ld G=%ld GT=%ld HT=%ld F=%ld audioTX=%ld\n",other,
               DIFF(time.part[INPUT]),DIFF(time.part[GEOM]),DIFF(time.part[GEOM_TX]),
               DIFF(time.part[HUD_TX]),DIFF(time.part[FENCE]),DIFF(time.audio_tx));
        printf("%s-TANK geomUART=%ld logical=%ld audioUART=%ld replyB(calc)=%ld allUART=%ld\n",other,
               DIFF(time.sent),DIFF(time.logical),DIFF(time.audio),4*DIFF(extra_commands),DIFF(time.forward));
        printf("%s-TANK model=%ld V/L/points=%ld/%ld/%ld visible=%ld peak=%ld audioCmd=%ld\n",other,
               DIFF(model.bytes),DIFF(model.vertices),DIFF(model.edges),DIFF(spray),
               DIFF(shown),DIFF(model_peak),DIFF(extra_commands));
        if(pair_kind==SUPER_TANK) printf("SUPER-TANK drive/turn/travel=%ld/%ld/%ld bearings/candidates/tests/hits=%ld/%ld/%ld/%ld\n",
            DIFF(probe.driven),DIFF(probe.turned),DIFF(probe.travel),DIFF(probe.bearings),
            DIFF(probe.candidates),DIFF(probe.motion.tests),DIFF(probe.motion.hits));
#undef DIFF
    } else if(ok) {
        if(pair_sound) printf("ON-OFF FPS120(x10)=%ld I=%ld F=%ld audioTX=%ld\n",
               (long)(b->time.frames*1200UL/b->time.ticks)-(long)(a->time.frames*1200UL/a->time.ticks),
               (long)b->time.part[INPUT]-(long)a->time.part[INPUT],
               (long)b->time.part[FENCE]-(long)a->time.part[FENCE],
               (long)b->time.audio_tx-(long)a->time.audio_tx);
        if(pair_sound) {
            printf("ON-OFF ms(x10)=%ld ready=%d blocked=%d audioUART=%lu replyB(calc)=%u\n",
                   (long)(b->time.ticks*10000UL/(120UL*PAIR_FRAMES))-
                   (long)(a->time.ticks*10000UL/(120UL*PAIR_FRAMES)),
                   (int)b->ready-(int)a->ready,(int)b->blocked-(int)a->blocked,
                   (unsigned long)(b->time.audio-a->time.audio),pair_bg?4*b->extra_commands:256);
            if(pair_bg) printf("ON-OFF HT=%ld bgUART=%u bgLogical=%u\n",
                   (long)b->time.part[HUD_TX]-(long)a->time.part[HUD_TX],
                   b->time.bg_wire,b->time.bg_logical);
            printf("ON-OFF shots/cover/tanks/ping/double=%u/%u/%u/%u/%u\n",
                   b->shots-a->shots,b->cover-a->cover,b->kills-a->kills,
                   b->pings-a->pings,b->doubles-a->doubles);
        }
        printf("ON-OFF ticks=%ld sim=%ld G=%ld GT=%ld wait=%ld\n",
               (long)b->time.ticks-(long)a->time.ticks,(long)b->logic-(long)a->logic,
               (long)b->time.part[GEOM]-(long)a->time.part[GEOM],
               (long)b->time.part[GEOM_TX]-(long)a->time.part[GEOM_TX],(long)b->wait-(long)a->wait);
        printf("ON-OFF geomUART=%lu logical=%lu allUART=%lu\n",
               (unsigned long)(b->time.sent-a->time.sent),(unsigned long)(b->time.logical-a->time.logical),
               (unsigned long)(b->time.forward-a->time.forward));
    }
    printf("%s %s\n",label,ok?"OK":"ERR");
    return ok;
}
