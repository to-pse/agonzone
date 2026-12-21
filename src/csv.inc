/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Only after the last fence and return to text mode. All string fields
 * are controlled ASCII tokens. The retired command buffer holds one row. */
#ifdef AGONZONE_RELEASE_BUILD
/* There is only a session row. No benchmark window storage or contents. */
typedef struct Window Window;
#endif
static const char csv_header[]=
    "schema,game,version,build,profile,scene,variant,order,leg,seed,seed_mode,aspect,"
    "renderer,ack,sound,diag,radius,fade,auto,starts,frames,steps,ticks,fps,"
    "fps_min,fps_max,lt15,lt20,lt25,ge25,longest_ticks,slow_run,gp_errors,"
    "sim_ticks,input_ticks,geom_ticks,geom_tx_ticks,hud_ticks,hud_tx_ticks,fence_ticks,"
    "admin_ticks,report_ticks,loop_ticks,wait_ticks,ready,blocked,audio_tx_ticks,"
    "total_sum,total_avg,total_max,geometry_sum,geometry_avg,geometry_max,"
    "audio_sum,audio_avg,audio_max,logical_sum,logical_avg,logical_max,reduction_pct,"
    "objects,vertices,lines,direct,resident,fallback,model_bytes,model_vertices,model_lines,"
    "model_peak,bg_bytes,bg_logical,init_ticks,renderer_init_ticks,"
    "renderer_upload_bytes,sound_init_ticks,sound_upload_bytes,world_init_ticks,"
    "cells,base_ticks,axis_ticks,diag_ticks,life_ticks,base_max,axis_max,diag_max,life_max,"
    "geometry_hash,state_hash,motion_hash,gameplay_hash,input_hash,status,reason,tank_direct,tank_resident,"
    "missile_direct,missile_resident,saucer_direct,saucer_resident,sound_mode\n";
static TextFormat csv;
static void field(const char *s) {
    text_add(&csv,",");
    text_add(&csv,s);
}
static void blanks(unsigned n) { while(n--) field(""); }
static void number_field(uint32_t n) {
    field("");
    text_uint(&csv,n,0,' ');
}
static Total48 small(uint32_t n) { return (Total48){n,0}; }
static int nonzero(Total48 n) { return n.lo || n.hi; }
static void ratio_field(Total48 value,unsigned scale,Total48 divisor,unsigned places,int negative) {
    char buf[20];
    field("");
    if(!nonzero(divisor)) return;
    if(negative) text_add(&csv,"-");
    text_add(&csv,report_number(buf,value,scale,divisor,places));
}
static void wide_field(Total48 n) { ratio_field(n,1,small(1),0,0); }

static const char *csv_config(const Window *w) {
#ifndef AGONZONE_RELEASE_BUILD
    unsigned s=w?w->scene:bench.scene;
    int pair=w && s!=BENCH_REF,world=s>=WLD_A && s<=WLD_C;
    int on=pair && (w->leg^w->reverse);
#endif
    int have=nonzero(session.count);
    PlayConfig c=session.config;
    text_begin(&csv,(char *)cmd,sizeof cmd);
    text_add(&csv,"1,AGONZONE," AGONZONE_RELEASE "," AGONZONE_VERSION);
#ifndef AGONZONE_RELEASE_BUILD
    field(options.benchmark==FULL_SUITE?"full":options.benchmark==QUICK_SUITE?"quick":
          options.benchmark?"sound":"session");
    field(scenes[s]);
    field(!pair?"":world?(on?"DYNAMIC":"STATIC"):s==SUP || s==MSL?
          (on?(s==SUP?"SUPER":"MISSILE"):"TANK"):!on?"OFF":options.benchmark==MOTOR_PAIR?"MOTOR":"ON");
    field(pair?(w->reverse?"reverse":"forward"):"");
    if(pair) number_field(w->leg+1); else field("");
    if(world && on) { number_field(42); field("FIXTURE"); }
    else if(w) blanks(2);
    else
#else
    field("session"); field("SESSION"); blanks(3);
#endif
    {
        if(c.seed) number_field(c.seed); else field(have?"MIXED":"");
        field(fixed_seed?"FIXED":"VARIABLE");
    }
    field(widescreen?"16:9":"4:3");
    if(!w && !have) blanks(2);
    else if(!w && c.path==MIXED) { field("MIXED"); field("MIXED"); }
    else {
        unsigned path=c.path;
        DEV_ONLY(if(w) path=w->renderer*VARIANTS+ACK_ASYNC;)
        field(names[path/VARIANTS]);
        char ack[]={(char)('A'+path%VARIANTS),0};
        field(ack);
    }
    unsigned audio=have?c.sound:0;
    DEV_ONLY(if(w) audio=s!=BENCH_REF && s!=RADAR && (s!=AUDIO || on);)
    field(w || have?switch_name(audio):"");
    field(w?"OFF":have?switch_name(c.diag):"");
    if(!w) { number_field(PLAY_RADIUS); number_field(0); }
#ifndef AGONZONE_RELEASE_BUILD
    else if(world) { number_field(ranges[w->range].radius); number_field(w->fade); }
    else blanks(2);
#endif
    field(w?"OFF":!have?"":c.auto_play==1?"FULL":switch_name(c.auto_play));
    if(!w) number_field(session.starts); else field("");
    return audio==1?"SYNTH":"";
}

static void csv_performance(const Window *w) {
    Total48 count=session.count,ticks=session.ticks;
#ifndef AGONZONE_RELEASE_BUILD
    int pair=w && w->scene!=BENCH_REF;
    if(w) { count=small(w->time.frames); ticks=small(w->time.ticks); }
#endif
    wide_field(count);
    if(!w) number_field(session.steps);
#ifndef AGONZONE_RELEASE_BUILD
    else if(pair && w->time.frames) number_field(4*w->time.frames);
    else field("");
#endif
    wide_field(ticks);
    ratio_field(count,1200,ticks,1,0);
    if(w) blanks(6);
    else {
        if(session.bins[0] || session.bins[1] || session.bins[2] || session.bins[3]) {
            number_field(session.min); number_field(session.max);
        } else blanks(2);
        for(unsigned i=0;i<4;i++) number_field(session.bins[i]);
    }
    if(!w && nonzero(count)) { number_field(session.longest); field(""); }
    DEV_ONLY(else if(w && w->world) { number_field(w->world->peak); number_field(w->world->longest); })
    else blanks(2);
    if(!w) { number_field(session.errors); blanks(14); return; }
#ifndef AGONZONE_RELEASE_BUILD
    number_field(w->error && !strncmp(w->error,"GP_",3) && w==results+result_count-1);
    if(!w->time.frames) { blanks(14); return; }
    if(pair) number_field(w->logic); else field("");
    for(unsigned i=0;i<PARTS;i++) number_field(w->time.part[i]);
    number_field(w->wait); number_field(w->ready); number_field(w->blocked);
    number_field(w->time.audio_tx);
#endif
}

static void csv_uart(const Window *w) {
    Total48 count=session.count;
    Total48 sum[TX_FIELDS];
    if(!w) memcpy(sum,session.sum,sizeof sum);
#ifndef AGONZONE_RELEASE_BUILD
    else {
        if(!w->time.frames) { blanks(25); return; }
        count=small(w->time.frames);
        sum[TX_TOTAL]=small(w->time.forward); sum[TX_GEOM]=small(w->time.sent);
        sum[TX_AUDIO]=small(w->time.audio); sum[TX_LOGICAL]=small(w->time.logical);
    }
#endif
    for(unsigned i=0;i<TX_FIELDS;i++) {
        wide_field(sum[i]);
        ratio_field(sum[i],1,count,0,0);
        if(w || !nonzero(count)) field(""); else number_field(session.peak[i]);
    }
    Total48 log=sum[TX_LOGICAL],geo=sum[TX_GEOM];
    int negative=geo.hi>log.hi || (geo.hi==log.hi && geo.lo>log.lo);
    Total48 a=negative?geo:log,b=negative?log:geo;
    Total48 diff={a.lo-b.lo,a.hi-b.hi-(a.lo<b.lo)};
    ratio_field(diff,1000,log,1,negative);
#ifndef AGONZONE_RELEASE_BUILD
    if(w) {
        number_field(w->objects); number_field(w->vertices); number_field(w->lines);
        number_field(w->counts.normal); number_field(w->counts.boxes+w->counts.pyramids);
        number_field(w->counts.fallbacks);
        if(w->world || w->scene==SUP || w->scene==MSL || w->scene==UFO) {
            number_field(w->model_bytes); number_field(w->model_vertices);
            number_field(w->model_lines); number_field(w->model_peak);
        } else blanks(4);
        number_field(w->time.bg_wire); number_field(w->time.bg_logical);
        return;
    }
#endif
    blanks(12);
}

static void csv_details(const Window *w) {
    if(!w && !BENCH_ACTIVE) {
        field("");
        number_field(object_init_ticks);
        number_field((uint32_t)object_inits*object_init_bytes+
                     (uint32_t)radar_inits*(radar_init_bytes+bg_init_bytes+model_init_bytes));
        number_field(sound_setup.ticks); number_field(sound_setup.bytes);
        blanks(15); /* world timings and hashes are suite-only */
        return;
    }
#ifndef AGONZONE_RELEASE_BUILD
    Setup live;
    if(!w) save_setup(&live);
    const Setup *setup=w?&w->setup:&live;
    if(w && w->leg) blanks(5);
    else {
        number_field(setup->init);
        number_field(setup->renderer_ticks); number_field(setup->renderer_bytes);
        number_field(setup->audio_ticks); number_field(setup->audio_bytes);
    }
    const WorldResult *world=w?w->world:NULL;
    if(world) {
        number_field(world->setup); number_field(world->cells);
        for(unsigned i=0;i<4;i++) number_field(world->sim[i]);
        for(unsigned i=0;i<4;i++) number_field(world->max_frame[i]);
    } else blanks(10);
    if(w && (world || w->scene==BENCH_REF) && w->time.frames) number_field(w->signature);
    else field("");
    if(w && w->scene!=BENCH_REF && w->time.frames) number_field(w->state); else field("");
    if(w && (world || w->scene==SUP || w->scene==MSL) && w->time.frames) number_field(w->motion);
    else field("");
    if(!w && bench.scene) { number_field(world_digest()); number_field(bench.input); }
    else blanks(2);
#endif
}

enum { CSV_PATH_SIZE=sizeof("/azbench-" AGONZONE_RELEASE "-quick-16x9-999.csv") };

static uint8_t csv_open(char *path,int suite) {
    FILINFO info;
#ifndef AGONZONE_RELEASE_BUILD
    if(suite) {
        const char *profile=options.benchmark==FULL_SUITE?"full":options.benchmark==MOTOR_PAIR?"motor":
                            options.benchmark==SOUND_PAIR?"sound":"quick";
        TextFormat name;
        text_begin(&name,path,CSV_PATH_SIZE);
        text_add(&name,"/azbench-" AGONZONE_RELEASE "-");
        text_add(&name,profile);
        text_add(&name,widescreen?"-16x9":"-4x3");
        if(name.remaining<sizeof("-999.csv")) return 0;
    } else
#else
    (void)suite;
#endif
        strcpy(path,"/azsession-" AGONZONE_RELEASE);
    char *suffix=path+strlen(path);
    for(unsigned i=0;i<=999;i++) {
        if(!i) strcpy(suffix,".csv");
        else {
            TextFormat name;
            text_begin(&name,suffix,sizeof("-999.csv"));
            text_add(&name,"-");
            text_uint(&name,i,3,'0');
            text_add(&name,".csv");
        }
        uint8_t rc=ffs_stat(&info,path);
        if(rc==FR_NO_FILE) return mos_fopen(path,FA_WRITE|FA_CREATE_NEW);
        if(rc!=FR_OK) break;
    }
    return 0;
}

static __attribute__((noinline)) int export_csv(int suite,const char *error) {
    char path[CSV_PATH_SIZE];
#ifndef AGONZONE_RELEASE_BUILD
    unsigned rows=suite?result_count+(bench.scene==BENCH_PLAY):1;
#else
    unsigned rows=1;
#endif
    uint8_t f=csv_open(path,suite);
    if(!f) { puts("CSV ERR: cannot create new file"); return 0; }
    unsigned size=sizeof csv_header-1;
    int ok=mos_fwrite(f,(char *)csv_header,size)==size;
    for(unsigned i=0;ok && i<rows;i++) {
#ifndef AGONZONE_RELEASE_BUILD
        const Window *w=suite && i<result_count?results+i:NULL;
        const char *reason=w?w->error:error;
#else
        const Window *w=NULL;
        const char *reason=error;
#endif
        const char *audio_mode=csv_config(w);
        csv_performance(w);
        csv_uart(w);
        csv_details(w);
#ifndef AGONZONE_RELEASE_BUILD
        field(!reason?"OK":bench.aborted?"ABORTED":"ERR");
#else
        field(reason?"ERR":"OK");
#endif
        field(reason?reason:"");
#ifndef AGONZONE_RELEASE_BUILD
        if(w && !w->time.frames) blanks(6);
        else if(w) {
            for(unsigned k=0;k<2;k++) number_field(w->tanks[k]);
            for(unsigned k=0;k<2;k++) number_field(w->scene==MSL?w->flight_paths[k]:0);
            for(unsigned k=0;k<2;k++) number_field(w->scene==UFO?w->flight_paths[k]:0);
        } else
#endif
            for(unsigned k=0;k<6;k++) number_field(session.models[k]);
        field(audio_mode);
        text_add(&csv,"\n");
        unsigned n=csv.next-(char *)cmd;
        ok=csv.remaining>1 && mos_fwrite(f,(char *)cmd,n)==n;
        size+=n;
    }
    mos_fclose(f);
    FILINFO info;
    if(!ok || ffs_stat(&info,path)!=FR_OK || info.fsize!=size) {
        printf("CSV ERR: incomplete %s\n",path);
        return 0;
    }
    printf("CSV %s (%u rows)\n",path,rows);
    return 1;
}

static int session_export(int status) {
    if(!nonzero(session.count) && !session.errors) { puts("No PLAY frames; no CSV"); return 1; }
    return export_csv(0,session.saturated?"SATURATED":status?"SESSION_ERROR":NULL);
}
