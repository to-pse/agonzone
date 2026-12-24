/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/cli.h>
#include <agonvec/config.h>
#include <agonvec/mos_env.h>

/* Interactive runs only read the display setting. */
static av_env_status aspect_env(void *ctx,const char *name,char *dst,size_t capacity) {
    if(strcmp(name,"AgonVec$Aspect")) return AV_ENV_UNSUPPORTED;
    return av_mos_env_read(ctx,name,dst,capacity);
}

typedef struct {
    GameOptions game;
    DEV_ONLY(const av_benchmark_profile *suite; GameOptions specified;)
} ParsedOptions;

/* All handlers update the caller's scratch copy, never the running game. */
#define CLI_FLAG(handler,name,field,enabled) \
    static av_cli_status handler(av_cli_args *args,void *ctx,const char *value) { \
        (void)args; (void)value; \
        ParsedOptions *o=ctx; \
        o->game.field=enabled; \
        DEV_ONLY(o->specified.field=1;) \
        return AV_CLI_OK; \
    } \
    static const av_cli_option handler##_option={name,NULL,"",handler}

CLI_FLAG(cli_diag,"diag",diag,1);
CLI_FLAG(cli_no_diag,"no-diag",diag,0);
CLI_FLAG(cli_sound,"sound",mute,0);
CLI_FLAG(cli_no_sound,"no-sound",mute,1);
CLI_FLAG(cli_demo_sound,"demo-sound",demo_sound,1);
CLI_FLAG(cli_no_demo_sound,"no-demo-sound",demo_sound,0);
CLI_FLAG(cli_highscore,"highscore",no_scores,0);
CLI_FLAG(cli_no_highscore,"no-highscore",no_scores,1);
CLI_FLAG(cli_statistics,"statistics",statistics,1);
#undef CLI_FLAG

static av_cli_status cli_report(av_cli_args *args,void *ctx,const char *value) {
    (void)args; (void)value;
    ParsedOptions *o=ctx;
    o->game.report=o->game.statistics=1;
    DEV_ONLY(o->specified.report=1;)
    return AV_CLI_OK;
}

static av_cli_status cli_auto(av_cli_args *args,void *ctx,const char *value) {
    (void)args;
    ParsedOptions *o=ctx;
    if(!strcmp(value,"off")) o->game.automatic=0;
    else if(!strcmp(value,"full")) o->game.automatic=1;
    else return AV_CLI_INVALID;
    DEV_ONLY(o->specified.automatic=1;)
    return AV_CLI_OK;
}

#ifndef AGONZONE_RELEASE_BUILD
/* Both aspects are reference settings. Only PLAY accepts a seed override. */
static const av_benchmark_profile suites[]={
    {"quick",QUICK_SUITE,3600,42,true,AV_BENCHMARK_SEED},
    {"full",FULL_SUITE,3600,42,true,AV_BENCHMARK_SEED},
    {"sound",SOUND_PAIR,0,0,true,0},
    {"motor",MOTOR_PAIR,0,0,true,0},
    {0}
};

static av_cli_status cli_benchmark(av_cli_args *args,void *ctx,const char *value) {
    (void)args;
    ParsedOptions *o=ctx;
    /* Reject unknown names here, before a later option can mask the error. */
    for(const av_benchmark_profile *p=suites;p->name;p++) {
        if(!value || !strcmp(value,p->name)) {
            o->suite=p;
            return AV_CLI_OK;
        }
    }
    return AV_CLI_INVALID;
}

static av_benchmark_status resolve_suite(av_benchmark_result *result,
                                         const av_benchmark_profile *suite,uint16_t seed) {
    av_benchmark_cli request={.requested=true,.name=suite->name};
    /* A validated seed is legal but has no effect on the two audio pairs. */
    av_cli_args effective={.seed=suite->seed?seed:0};
    return av_benchmark_resolve(result,suites,&request,&effective);
}
#endif

static const av_cli_option *const cli_options[]={
    &av_cli_help,&av_cli_version,&av_cli_aspect,&av_cli_seed,
    &(const av_cli_option){"auto","off|full","",cli_auto},
    &cli_diag_option,&cli_no_diag_option,&cli_sound_option,&cli_no_sound_option,
    &cli_demo_sound_option,&cli_no_demo_sound_option,
    &cli_highscore_option,&cli_no_highscore_option,&cli_statistics_option,
    &(const av_cli_option){"report",NULL,"",cli_report},
#ifndef AGONZONE_RELEASE_BUILD
    &(const av_cli_option){"benchmark",AV_CLI_OPTIONAL("quick|full|sound|motor"),"",cli_benchmark},
#endif
    NULL
};
