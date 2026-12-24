/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Only after the last fence and return to text mode. All string fields
 * are controlled ASCII tokens. The retired command buffer holds one row. */
/* Schema 1 is now solely the interactive SESSION report. */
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

static const char *csv_config(void) {
    int have=nonzero(session.count);
    PlayConfig c=session.config;
    text_begin(&csv,(char *)cmd,sizeof cmd);
    text_add(&csv,"1,AGONZONE," AGONZONE_RELEASE "," AGONZONE_VERSION);
    field("session"); field("SESSION"); blanks(3);
    if(c.seed) number_field(c.seed); else field(have?"MIXED":"");
    field(fixed_seed?"FIXED":"VARIABLE");
    field(widescreen?"16:9":"4:3");
    if(!have) blanks(2);
    else if(c.path==MIXED) { field("MIXED"); field("MIXED"); }
    else {
        unsigned path=c.path;
        field(names[path/VARIANTS]);
        char ack[]={(char)('A'+path%VARIANTS),0};
        field(ack);
    }
    unsigned audio=have?c.sound:0;
    field(have?switch_name(audio):"");
    field(have?switch_name(c.diag):"");
    number_field(PLAY_RADIUS); number_field(0);
    field(!have?"":c.auto_play==1?"FULL":switch_name(c.auto_play));
    number_field(session.starts);
    return audio==1?"SYNTH":"";
}

static void csv_performance(void) {
    Total48 count=session.count,ticks=session.ticks;
    wide_field(count);
    number_field(session.steps);
    wide_field(ticks);
    ratio_field(count,1200,ticks,1,0);
    if(session.bins[0] || session.bins[1] || session.bins[2] || session.bins[3]) {
        number_field(session.min); number_field(session.max);
    } else blanks(2);
    for(unsigned i=0;i<4;i++) number_field(session.bins[i]);
    if(nonzero(count)) { number_field(session.longest); field(""); }
    else blanks(2);
    number_field(session.errors); blanks(14);
}

static void csv_uart(void) {
    Total48 count=session.count;
    Total48 sum[TX_FIELDS];
    memcpy(sum,session.sum,sizeof sum);
    for(unsigned i=0;i<TX_FIELDS;i++) {
        wide_field(sum[i]);
        ratio_field(sum[i],1,count,0,0);
        if(!nonzero(count)) field(""); else number_field(session.peak[i]);
    }
    Total48 log=sum[TX_LOGICAL],geo=sum[TX_GEOM];
    int negative=geo.hi>log.hi || (geo.hi==log.hi && geo.lo>log.lo);
    Total48 a=negative?geo:log,b=negative?log:geo;
    Total48 diff={a.lo-b.lo,a.hi-b.hi-(a.lo<b.lo)};
    ratio_field(diff,1000,log,1,negative);
    blanks(12);
}

static void csv_details(void) {
    field("");
    number_field(object_init_ticks);
    number_field((uint32_t)object_inits*object_init_bytes+
                 (uint32_t)radar_inits*(radar_init_bytes+bg_init_bytes+model_init_bytes));
    number_field(sound_setup.ticks); number_field(sound_setup.tried?audio.setup_bytes:0);
    blanks(15); /* world timings and hashes are suite-only */
}

enum { CSV_PATH_SIZE=sizeof("/azbench-" AGONZONE_RELEASE "-quick-16x9-999.csv") };

static uint8_t csv_open(char *path) {
    FILINFO info;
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

static __attribute__((noinline)) int export_csv(const char *error) {
    char path[CSV_PATH_SIZE];
    unsigned rows=1;
    uint8_t f=csv_open(path);
    if(!f) { puts("CSV ERR: cannot create new file"); return 0; }
    unsigned size=sizeof csv_header-1;
    int ok=mos_fwrite(f,(char *)csv_header,size)==size;
    for(unsigned i=0;ok && i<rows;i++) {
        const char *reason=error;
        const char *audio_mode=csv_config();
        csv_performance();
        csv_uart();
        csv_details();
        field(reason?"ERR":"OK");
        field(reason?reason:"");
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
    return export_csv(session.saturated?"SATURATED":status?"SESSION_ERROR":NULL);
}
