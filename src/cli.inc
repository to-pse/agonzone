/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/cli.h>
#include <agonvec/config.h>
#include <agonvec/mos_env.h>

/* The resolver also requests platform metadata. Only read the display setting. */
static av_env_status aspect_env(void *ctx,const char *name,char *dst,size_t capacity) {
    if(strcmp(name,"AgonVec$Aspect")) return AV_ENV_UNSUPPORTED;
    return av_mos_env_read(ctx,name,dst,capacity);
}

/* All handlers update the caller's scratch copy, never the running game. */
#define CLI_FLAG(handler,name,field,enabled) \
    static av_cli_status handler(av_cli_args *args,void *ctx,const char *value) { \
        (void)args; (void)value; \
        GameOptions *o=ctx; \
        o->field=enabled; \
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
    GameOptions *o=ctx;
    o->report=o->statistics=1;
    return AV_CLI_OK;
}

static av_cli_status cli_auto(av_cli_args *args,void *ctx,const char *value) {
    (void)args;
    GameOptions *o=ctx;
    if(!strcmp(value,"off")) o->automatic=0;
    else if(!strcmp(value,"full")) o->automatic=1;
    else return AV_CLI_INVALID;
    return AV_CLI_OK;
}

#ifndef AGONZONE_RELEASE_BUILD
static av_cli_status cli_benchmark(av_cli_args *args,void *ctx,const char *value) {
    (void)args;
    GameOptions *o=ctx;
    if(!value || !strcmp(value,"quick")) o->benchmark=QUICK_SUITE;
    else if(!strcmp(value,"full")) o->benchmark=FULL_SUITE;
    else if(!strcmp(value,"sound")) o->benchmark=SOUND_PAIR;
    else if(!strcmp(value,"motor")) o->benchmark=MOTOR_PAIR;
    else return AV_CLI_INVALID;
    return AV_CLI_OK;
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
