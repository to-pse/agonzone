/* SPDX-License-Identifier: GPL-3.0-or-later
 * Schema and field order from AGONVEC tests/adl/az.c. The completed
 * windows remain in results[]; PLAY is the last, separate session. */
#include <agonvec/benchmark_csv.h>
#ifdef AGONDEV
#include "report_build.h"
#else
/* Host fixtures are not the linked ADL program. */
#include <agonvec/version.h>
static const av_report_build report_build={
    .game={AGONZONE_RELEASE,NULL,NULL},.agonvec={AGONVEC_VERSION,NULL,NULL},
    .build_profile="development"
};
#endif

static const char suite_header[]=AV_BCSV_HEADER ","
    "az_build,az_profile,az_scene,az_variant,az_order,az_leg,az_radius,az_fade,az_starts,az_sound_mode,"
    "az_demo_sound_req,az_demo_sound,az_statistics_req,az_statistics,az_report_req,az_report,az_input,"
    "az_renderer_req,az_ack_req,az_warmup_ticks,az_warmup_frames,az_target_ticks,az_target_frames,az_steps_per_frame,"
    "az_lt15,az_lt20,az_lt25,az_ge25,az_longest_ticks,az_slow_run,az_gp_errors,"
    "az_sim_ticks,az_input_ticks,az_geom_ticks,az_geom_tx_ticks,az_hud_ticks,az_hud_tx_ticks,az_fence_ticks,"
    "az_admin_ticks,az_report_ticks,az_loop_ticks,az_wait_ticks,az_ready,az_blocked,az_audio_tx_ticks,"
    "az_logical_sum,az_logical_avg,az_logical_max,az_reduction_pct,az_objects,az_vertices,az_lines,az_direct,"
    "az_resident,az_fallback,az_model_bytes,az_model_vertices,az_model_lines,az_model_peak,az_bg_bytes,az_bg_logical,"
    "az_world_init_ticks,az_cells,az_base_ticks,az_axis_ticks,az_diag_ticks,az_life_ticks,"
    "az_base_max,az_axis_max,az_diag_max,az_life_max,"
    "az_geometry_hash,az_state_hash,az_motion_hash,az_input_hash,az_signature_set,"
    "az_tank_direct,az_tank_resident,az_missile_direct,az_missile_resident,az_saucer_direct,az_saucer_resident\n";
_Static_assert(sizeof suite_header==2125+1 && AV_BCSV_CORE_FIELDS+82==171,"suite schema");
_Static_assert(sizeof cmd>=AV_CSV_LINE_MAX+1 && AV_CSV_LINE_MAX>=3969,"CSV line plus NUL");

typedef struct {
    const ParsedOptions *request;
    uint32_t windows;
    bool saturated;
} SuiteCsv;

static bool count_windows(SuiteCsv *run) {
    if(session.saturated) return false;
    for(unsigned i=0;i<4;i++) {
        if(UINT32_MAX-run->windows<session.bins[i]) return false;
        run->windows+=session.bins[i];
    }
    return true;
}

static av_bcsv_number suite_number(uint32_t n) { return (av_bcsv_number){n,true}; }
static av_bcsv_count counted(Total48 n) { return (av_bcsv_count){{n.lo,n.hi},true}; }
static av_bcsv_switch toggle(unsigned v) {
    return v==MIXED?AV_BCSV_MIXED:v?AV_BCSV_ON:AV_BCSV_OFF;
}
static av_bcsv_status measurement_status(const char *error) {
    return !error?AV_BCSV_OK:bench.aborted?AV_BCSV_ABORTED:AV_BCSV_ERR;
}
static bool world_scene(unsigned s) { return s>=WLD_A && s<=WLD_C; }
static bool window_sound(const Window *w) {
    return w->scene!=BENCH_REF && w->scene!=RADAR && (w->scene!=AUDIO || (w->leg^w->reverse));
}

static bool suite_sample(const void *ctx,uint8_t index,av_bcsv_row *r) {
    const SuiteCsv *run=ctx;
    const Window *w=index<=result_count?results+index-1:NULL;
    r->reason=w?w->error:suite_error;
    r->status=measurement_status(r->reason);
    r->aspect_render=widescreen?AV_ASPECT_16_9:AV_ASPECT_4_3;
    r->highscore=AV_BCSV_OFF;
    if(!w || !w->leg) {
        Setup live;
        if(!w) save_setup(&live);
        const Setup *s=w?&w->setup:&live;
        r->init_ticks=suite_number(s->init);
        r->renderer_init_ticks=suite_number(s->renderer_ticks);
        r->renderer_upload_bytes=suite_number(s->renderer_bytes);
        r->sound_init_ticks=suite_number(s->audio_ticks);
        r->sound_upload_bytes=suite_number(s->audio_bytes);
    }
    if(w) {
        if(world_scene(w->scene) && (w->leg^w->reverse)) {
            r->seed_mode="FIXTURE";
            r->seed=42;
        }
        if(w->scene!=BENCH_REF) r->step_budget=suite_number(4*PAIR_FRAMES);
        if(!w->time.frames) return true;
        r->renderer=names[w->renderer];
        r->ack="D";
        r->sound=toggle(window_sound(w));
        r->autopilot="OFF";
        r->diag=AV_BCSV_OFF;
        if(w->scene!=BENCH_REF) r->steps=suite_number(4*w->time.frames);
        r->frames=counted(small(w->time.frames));
        r->ticks=counted(small(w->time.ticks));
        r->total.sum=counted(small(w->time.forward));
        r->geometry.sum=counted(small(w->time.sent));
        r->audio.sum=counted(small(w->time.audio));
    } else {
        r->step_budget=suite_number(play_run.budget);
        if(session.starts) {
            r->steps=suite_number(session.steps);
            r->end_hash_kind="az_world_digest_v1";
            r->end_hash=suite_number(world_digest());
        }
        if(!nonzero(session.count) || run->saturated) return true;
        const PlayConfig *c=&session.config;
        r->seed=c->seed;
        r->seed_mixed=!c->seed;
        r->seed_mode="FIXED";
        r->renderer=c->path==MIXED?"MIXED":names[c->path/VARIANTS];
        static const char *const acks[]={"A","B","C","D"};
        r->ack=c->path==MIXED?"MIXED":acks[c->path%VARIANTS];
        r->sound=toggle(c->sound);
        r->autopilot=c->auto_play==1?"FULL":switch_name(c->auto_play);
        r->diag=toggle(c->diag);
        r->frames=counted(session.count);
        r->ticks=counted(session.ticks);
        r->window_rule="fixed_right";
        r->window_ticks=120;
        r->window_count=run->windows;
        if(run->windows) {
            r->fps_min=suite_number(session.min);
            r->fps_max=suite_number(session.max);
        }
        r->total.sum=counted(session.sum[TX_TOTAL]);
        r->geometry.sum=counted(session.sum[TX_GEOM]);
        r->audio.sum=counted(session.sum[TX_AUDIO]);
        r->total.max=suite_number(session.peak[TX_TOTAL]);
        r->geometry.max=suite_number(session.peak[TX_GEOM]);
        r->audio.max=suite_number(session.peak[TX_AUDIO]);
    }
    r->frame_basis="confirmed";
    r->fps_round=AV_CSV_NEAREST;
    return true;
}

static const char *pair_variant(const Window *w) {
    unsigned s=w->scene,on=w->leg^w->reverse;
    if(world_scene(s)) return on?"DYNAMIC":"STATIC";
    if(s==SUP || s==MSL) return !on?"TANK":s==SUP?"SUPER":"MISSILE";
    return !on?"OFF":options.benchmark==MOTOR_PAIR?"MOTOR":"ON";
}

static bool suite_logical(av_csv_writer *out,const Window *w) {
    av_csv_u48 frames=counted(w?small(w->time.frames):session.count).value;
    av_csv_u48 log=counted(w?small(w->time.logical):session.sum[TX_LOGICAL]).value;
    av_csv_u48 geo=counted(w?small(w->time.sent):session.sum[TX_GEOM]).value;
    bool negative=geo.hi>log.hi || (geo.hi==log.hi && geo.lo>log.lo);
    av_csv_u48 a=negative?geo:log,b=negative?log:geo;
    av_csv_u48 diff={a.lo-b.lo,a.hi-b.hi-(a.lo<b.lo)};
    return av_csv_wide(out,log) &&
           av_csv_ratio(out,log,frames,1,0,false,AV_CSV_NEAREST) &&
           (w?av_csv_empty(out):av_csv_uint(out,session.peak[TX_LOGICAL])) &&
           av_csv_ratio(out,diff,log,100,1,negative,AV_CSV_NEAREST);
}

/* Emit only the extension. Keep the grouping in suite_header order. */
static bool suite_extra(av_csv_writer *out,const void *ctx,uint8_t index) {
    const SuiteCsv *run=ctx;
    const ParsedOptions *q=run->request;
    const Window *w=index<=result_count?results+index-1:NULL;
    const WorldResult *world=w?w->world:NULL;
    unsigned s=w?w->scene:BENCH_PLAY;
    bool frames=w?w->time.frames!=0:nonzero(session.count) && !run->saturated;
#define TEXT(v) do { if(!av_csv_token(out,(v),32)) return false; } while(0)
#define NUM(v) do { if(!av_csv_uint(out,(v))) return false; } while(0)
#define EMPTY(n) do { for(unsigned j=0;j<(n);j++) if(!av_csv_empty(out)) return false; } while(0)
    TEXT(AGONZONE_VERSION);
    TEXT(options.benchmark==MOTOR_PAIR?"sound":q->suite->name);
    TEXT(scenes[s]);
    if(w && s!=BENCH_REF) {
        TEXT(pair_variant(w)); TEXT(w->reverse?"reverse":"forward"); NUM(w->leg+1);
    } else EMPTY(3);
    if(!w) { NUM(PLAY_RADIUS); NUM(0); NUM(session.starts); }
    else if(world_scene(s)) { NUM(ranges[w->range].radius); NUM(w->fade); EMPTY(1); }
    else EMPTY(3);
    if(frames && (w?window_sound(w):session.config.sound==1)) TEXT("SYNTH"); else EMPTY(1);
    if(q->specified.demo_sound) TEXT(switch_name(q->game.demo_sound)); else EMPTY(1);
    TEXT(switch_name(options.demo_sound));
    if(q->specified.statistics) TEXT("ON"); else EMPTY(1);
    TEXT("ON");
    if(q->specified.report) TEXT("ON"); else EMPTY(1);
    TEXT("OFF"); TEXT(w?"FIXTURE":"AUTOPILOT"); EMPTY(2);
    if(s==BENCH_REF) { NUM(WARMUP_TICKS); EMPTY(1); NUM(WINDOW_TICKS); EMPTY(2); }
    else if(w) { EMPTY(1); NUM(PAIR_WARM); EMPTY(1); NUM(PAIR_FRAMES); NUM(4); }
    else EMPTY(5);

    if(!w && frames) {
        for(unsigned i=0;i<4;i++) NUM(session.bins[i]);
        NUM(session.longest); EMPTY(1);
    } else if(world) { EMPTY(4); NUM(world->peak); NUM(world->longest); }
    else EMPTY(6);
    if(w) NUM(index==result_count && w->error && !strncmp(w->error,"GP_",3));
    else NUM(session.errors);
    if(w && frames) {
        if(s!=BENCH_REF) NUM(w->logic); else EMPTY(1);
        for(unsigned i=0;i<PARTS;i++) NUM(w->time.part[i]);
        NUM(w->wait); NUM(w->ready); NUM(w->blocked); NUM(w->time.audio_tx);
    } else EMPTY(14);

    if(frames) { if(!suite_logical(out,w)) return false; } else EMPTY(4);
    if(w && frames) {
        NUM(w->objects); NUM(w->vertices); NUM(w->lines);
        NUM(w->counts.normal); NUM(w->counts.boxes+w->counts.pyramids); NUM(w->counts.fallbacks);
        if(world || s==SUP || s==MSL || s==UFO) {
            NUM(w->model_bytes); NUM(w->model_vertices); NUM(w->model_lines); NUM(w->model_peak);
        } else EMPTY(4);
        NUM(w->time.bg_wire); NUM(w->time.bg_logical);
    } else EMPTY(12);
    if(world) {
        NUM(world->setup); NUM(world->cells);
        for(unsigned i=0;i<4;i++) NUM(world->sim[i]);
        for(unsigned i=0;i<4;i++) NUM(world->max_frame[i]);
    } else EMPTY(10);

    if(w && frames && (world || s==BENCH_REF)) NUM(w->signature); else EMPTY(1);
    if(w && frames && s!=BENCH_REF) NUM(w->state); else EMPTY(1);
    if(w && frames && (world || s==SUP || s==MSL)) NUM(w->motion); else EMPTY(1);
    if(!w && session.starts) NUM(bench.input); else EMPTY(1);
    if(w?frames:session.starts!=0) TEXT("az_suite_v1"); else EMPTY(1);
    if(!frames) EMPTY(6);
    else if(w) {
        for(unsigned i=0;i<2;i++) NUM(w->tanks[i]);
        for(unsigned i=0;i<2;i++) NUM(s==MSL?w->flight_paths[i]:0);
        for(unsigned i=0;i<2;i++) NUM(s==UFO?w->flight_paths[i]:0);
    } else for(unsigned i=0;i<6;i++) NUM(session.models[i]);
#undef TEXT
#undef NUM
#undef EMPTY
    return true;
}

static bool save_benchmark(const av_report_meta *meta,const av_benchmark_result *result,
                           const SuiteCsv *ctx,const av_cli_args *args) {
    const GameOptions *q=&ctx->request->game,*set=&ctx->request->specified;
    const av_bcsv_run run={
        .profile=result->profile->name,
        .reference=result->reference?"REFERENCE":result->modified?"MODIFIED":"CUSTOM",
        .status=measurement_status(suite_error),.reason=suite_error,
        .seed_req=args->seed,.aspect_req=args->config.aspect,
        .sound_req=set->mute?toggle(!q->mute):AV_BCSV_UNKNOWN,
        .diag_req=set->diag?toggle(q->diag):AV_BCSV_UNKNOWN,
        .highscore_req=set->no_scores?toggle(!q->no_scores):AV_BCSV_UNKNOWN,
        .auto_req=set->automatic?(q->automatic?"FULL":"OFF"):NULL
    };
    const av_bcsv_job job={
        "/","AGONZONE","agonzone-bench-v2",suite_header,meta,&run,suite_sample,
        82,result_count+(bench.scene==BENCH_PLAY),suite_extra,ctx
    };
    char path[sizeof "/agonzone-bench-v2-999999.csv"];
    av_csv_result file;
    /* run() has drained the last echo, released the VDP and returned to text. */
    if(gp_pending) { puts("CSV ERR: pending GP"); return false; }
    av_csv_status status=av_benchmark_csv_save(&job,path,sizeof path,(char *)cmd,sizeof cmd,&file);
    if(status!=AV_CSV_OK) {
        printf("CSV ERR %u %s (%u rows)\n",(unsigned)status,file.created?path:"",(unsigned)file.rows_written);
        if(file.fs_valid) printf("FatFS %u\n",(unsigned)file.fs_code);
        if(file.close_attempted && file.close_code) printf("Close ERR %u\n",(unsigned)file.close_code);
        return false;
    }
    printf("CSV %s (%u rows)\n",path,(unsigned)file.rows_written);
    return true;
}
