/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared with the single-step host reference. Exclude padding, pointers,
 * wall clock, audio edges and rendering caches. */
static uint32_t world_digest(void) {
    uint32_t h=0;
#define ADD(v) h=(h^(uint32_t)(v))*16777619u
#define BODY(v) ADD(v.x); ADD(v.z); ADD(v.rx); ADD(v.rz); ADD(v.yaw)
#define SHOT(v) BODY(v); ADD(v.prev_x); ADD(v.prev_z); ADD(v.distance); ADD(v.impact); \
    ADD(v.active); ADD(v.pending); ADD(v.vx); ADD(v.vz); ADD(v.barrel)
    BODY(player); BODY(enemy.body);
    SHOT(shot); SHOT(battle.incoming);
    ADD(terrain.key); ADD(terrain.x.field); ADD(terrain.x.index);
    ADD(terrain.z.field); ADD(terrain.z.index); ADD(terrain.returns); ADD(terrain.far);
    ADD(terrain.brain); ADD(terrain.opponent);
    ADD(game.random); ADD(game.score); ADD(game.lives); ADD(game.state); ADD(game.losses);
    ADD(enemy.mode); ADD(enemy.kind); ADD(enemy.phase); ADD(enemy.drive); ADD(enemy.turn);
    ADD(enemy.ai.rng); ADD(enemy.ai.target); ADD(enemy.ai.age); ADD(enemy.ai.pause);
    ADD(enemy.ai.reverse); ADD(enemy.ai.threshold);
    ADD(enemy.flight.course); ADD(enemy.flight.height); ADD(enemy.flight.hop); ADD(enemy.flight.thrust);
    ADD(waves.rng); ADD(waves.last); ADD(waves.clock); ADD(waves.frame); ADD(waves.count); ADD(waves.stage);
    ADD(saucer.rng); ADD(saucer.x); ADD(saucer.z); ADD(saucer.vx); ADD(saucer.vz);
    ADD(saucer.timer); ADD(saucer.clock); ADD(saucer.state); ADD(saucer.yaw);
    ADD(radar.tracked); ADD(radar.dx); ADD(radar.dz); ADD(radar.angle); ADD(radar.sweep);
    ADD(radar.shown); ADD(radar.blocked); ADD(radar.echo); ADD(radar.clock);
    ADD(battle.dead); ADD(battle.debris); ADD(battle.glass); ADD(impacts.live);
    for(unsigned j=0;j<IMPACT_SLOTS;j++) {
        ADD(impacts.slots[j].left); ADD(impacts.slots[j].point.x2); ADD(impacts.slots[j].point.z2);
    }
    ADD(volcano.rng); ADD(volcano.rest);
    for(unsigned j=0;j<BG_SLOTS;j++) {
        Ember q=volcano.slot[j];
        ADD(q.x); ADD(q.y); ADD(q.vx); ADD(q.vy); ADD(q.ttl);
    }
#undef SHOT
#undef BODY
#undef ADD
    return h;
}

/* Two timed REF windows, nine pairs in four configurations and five
 * extra WLD-B pairs. PLAY is last and retains its own session state. */
enum { MAX_WINDOWS=2+9*4*2+5*2, WORLD_WINDOWS=(3*4+5)*2 };
typedef struct {
    uint32_t init,renderer_ticks,audio_ticks;
    unsigned renderer_bytes,audio_bytes;
} Setup;
typedef struct {
    Balance time;
    Setup setup;
    ObjectCounts counts;
    uint32_t logic,wait,state,signature,motion;
    unsigned objects,vertices,lines,ready,blocked;
    const WorldResult *world;
    unsigned model_bytes;
    /* At most 256 frames of 28 vertices / 40 lines, peak is one mesh. */
    uint16_t model_vertices,model_lines,model_peak;
    uint16_t tanks[2],flight_paths[2];
    uint8_t scene,renderer,reverse,leg,range,fade;
    const char *error;
} Window;
static Window results[MAX_WINDOWS];
static WorldResult world_results[WORLD_WINDOWS];
static unsigned result_count,world_count;
static const char *const scenes[]={"SESSION","REF","SUP","MSL","UFO","SOUND",
                                   "WLD_A","WLD_B","WLD_C","SKY","RADAR","PLAY"};
static const char *suite_error;

static void save_setup(Setup *s) {
    s->init=bench.init;
    s->renderer_ticks=object_init_ticks;
    s->renderer_bytes=object_inits?object_init_bytes+radar_init_bytes+bg_init_bytes+model_init_bytes:0;
    s->audio_ticks=sound_setup.ticks;
    s->audio_bytes=sound_setup.tried?audio.setup_bytes:0;
}

static const char *check_scene(void) {
    if(sync_error==RESIDENT_ERROR) return "RESIDENT_TRANSPORT";
    if(sync_error==PIXEL_TIMEOUT) return "PIXEL_TIMEOUT";
    if(sync_error) return sync_error==GP_TIMEOUT?"GP_TIMEOUT":sync_error==GP_MISMATCH?"GP_MISMATCH":"REPLAY";
    if(object_failed || mode!=bench.renderer) return "RENDERER";
    if(bench.aborted) return "USER";
    if((pair_sound || bench.scene==BENCH_PLAY) && !sound_setup.ready) return "AUDIO_INIT";
    if(pair_error) return "AUDIO_OR_FIXTURE";
    if(bench.scene==BENCH_REF) {
        const Balance *b=&windows[variant][mode];
        if(!bench.ref || b->ticks<WINDOW_TICKS || !b->frames || !balance_ok(b,mode,variant) ||
           b->logical!=b->frames*(widescreen?2131UL:1945UL)) return "REF_CHECK";
    } else if(bench.scene==BENCH_PLAY) {
        if(play_run.status!=AV_BENCHMARK_COMPLETE || session.steps!=play_run.budget ||
           !session.starts || session.errors || session.saturated ||
           !session.count.lo || session.config.seed!=fixed_seed || session.config.auto_play!=1 ||
           session.config.diag || session.config.sound!=1 ||
           session.config.path!=FULL_P*VARIANTS+ACK_ASYNC) return "PLAY_CHECK";
    } else if(!pair_ok()) return "PAIR_CHECK";
    return NULL;
}

static int measure_scene(unsigned scene,unsigned renderer,unsigned reverse,unsigned range,unsigned fade) {
    memset(&bench,0,sizeof bench);
    bench.scene=scene; bench.renderer=renderer; bench.reverse=reverse;
    bench.range=range; bench.fade=fade;
    printf("Benchmark %s %s-D %s\n",scenes[scene],names[renderer],reverse?"reverse":"");
    /* run() drains and releases each owner before the next scene. */
    object_inits=radar_inits=object_init_ticks=0;
    game_window=recording=NULL;
    detailed=sync_error=geometry=0;
    memset(windows,0,sizeof windows);
    memset(full_counts,0,sizeof full_counts);
    memset(overlap,0,sizeof overlap);
    memset(&game,0,sizeof game);
    memset(&terrain,0,sizeof terrain);
    bench.init=av_vdp_now();
    run(renderer,ACK_ASYNC,scene==BENCH_PLAY?START_TITLE:START_REF);
    suite_error=check_scene();
    if(scene==BENCH_PLAY) {
        if(bench.aborted) av_benchmark_abort(&play_run);
        else if(suite_error) av_benchmark_fail(&play_run);
        return !suite_error;
    }
    unsigned legs=scene==BENCH_REF?1:pair_leg==2?2:pair_leg+1;
    for(unsigned k=0;k<legs;k++) {
        if(result_count>=MAX_WINDOWS) { suite_error="CAPACITY"; return 0; }
        Window *w=results+result_count++;
        memset(w,0,sizeof *w);
        w->scene=scene; w->renderer=renderer; w->leg=k; w->reverse=reverse;
        w->range=range; w->fade=fade;
        /* An interruption in leg two does not invalidate a finished leg.
         * A failed check of the completed pair still applies to both. */
        w->error=k+1<legs && pair_leg<2?NULL:suite_error;
        if(!k) save_setup(&w->setup);
        if(scene==BENCH_REF) {
            w->time=windows[variant][mode];
            w->counts=full_counts[variant][mode==FULL_P];
            w->wait=overlap[mode].wait; w->ready=overlap[mode].ready; w->blocked=overlap[mode].blocked;
            w->signature=bench.ref;
            w->objects=visible*w->time.frames; w->vertices=transformed*w->time.frames;
            w->lines=lines*w->time.frames;
        } else if(k<pair_leg) {
            unsigned i=k^reverse;
            const PairResult *r=pair_result+i;
            w->time=r->time; w->logic=r->logic; w->wait=r->wait;
            w->ready=r->ready; w->blocked=r->blocked; w->counts=pair_counts[i];
            w->objects=r->objects; w->vertices=r->vertices; w->lines=r->world_lines;
            w->state=r->hash; w->motion=r->movement;
            w->model_bytes=pair_disc?r->disc_wire:r->model.bytes;
            w->model_vertices=pair_disc?r->disc_vertices:r->model.vertices;
            w->model_lines=pair_disc?r->disc_lines:r->model.edges;
            w->model_peak=pair_disc?r->peak_disc:r->model_peak;
            memcpy(w->tanks,r->tanks,sizeof w->tanks);
            memcpy(w->flight_paths,r->flight_paths,sizeof w->flight_paths);
            if(pair_wld) {
                if(world_count>=WORLD_WINDOWS) { suite_error=w->error="CAPACITY"; return 0; }
                world_results[world_count]=wr[i];
                w->world=world_results+world_count++;
                w->signature=world_signature(i); w->motion=wr[i].motion;
            }
        }
    }
    return !suite_error;
}

#include "benchmark_csv.inc"

static int benchmark_suite(const av_benchmark_result *result,const av_config *config,
                           const ParsedOptions *parsed,const av_cli_args *args) {
    av_report_env env;
    av_report_env_read(&env,av_mos_env_read,NULL);
    const av_report_meta meta={&report_build,config,&env,NULL};
    SuiteCsv csv_run={.request=parsed};
    int full=options.benchmark==FULL_SUITE;
    options.statistics=options.automatic=options.no_scores=1;
    options.diag=0;
    fixed_seed=result->seed;
    result_count=world_count=0;
    if(options.benchmark==SOUND_PAIR || options.benchmark==MOTOR_PAIR) {
        measure_scene(AUDIO,FULL_P,0,2,0);
        goto done;
    }
    for(unsigned r=0;r<=(unsigned)full;r++) {
        unsigned renderer=r?FULL:FULL_P;
        if(!measure_scene(BENCH_REF,renderer,0,2,0)) goto done;
        for(unsigned scene=SUP;scene<=(full?RADAR:WLD_C);scene++)
            for(unsigned reverse=0;reverse<=(unsigned)full;reverse++)
                if(!measure_scene(scene,renderer,reverse,2,0)) goto done;
    }
    if(full) for(unsigned i=0;i<5;i++)
        if(!measure_scene(WLD_B,FULL_P,0,i,i==2)) goto done;
    if(!av_benchmark_run_init(&play_run,result)) { suite_error="PLAY_CHECK"; goto done; }
    measure_scene(BENCH_PLAY,FULL_P,0,2,0);
done:
    if(bench.scene==BENCH_PLAY) {
        csv_run.saturated=!count_windows(&csv_run);
        if(csv_run.saturated) suite_error="SATURATED";
        printf("PLAY steps=%lu starts=%lu hash=%lu input=%lu\n",(unsigned long)session.steps,(unsigned long)session.starts,
               (unsigned long)world_digest(),(unsigned long)bench.input);
        session_report();
    }
    printf("Benchmark %s %s\n",bench.aborted?"ABORTED":suite_error?"ERR":"OK",suite_error?suite_error:"");
    return !save_benchmark(&meta,result,&csv_run,args) || suite_error!=NULL;
}
