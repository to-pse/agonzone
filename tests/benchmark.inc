/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static unsigned abort_pair,fast_play;
static uint8_t suite_keys(void) {
    assert(++frame<40000 && !csv_len && !sd_opens);
    if(abort_pair && bench.scene==SUP && pair_leg==1 && pair_index==30) return 27;
    if(fast_play && bench.scene==BENCH_PLAY) player.clock=clock_ticks-10;
    return "aDG86+r "[frame%8];
}

/* Change the pose while the previous D echo is pending. The third
 * frame has two resident calls but its confirmation deliberately fails. */
static uint8_t flight_keys(void) {
    assert(++frame<=4);
    player=(Player){.clock=clock_ticks};
    enemy=(Enemy){.mode=ENEMY_HOLD,.kind=MISSILE,.body={.z=frame==2?96:512,.yaw=128}};
    disc_place(0,frame==2?37:512,0);
    battle.saucer=&saucer;
    return 0;
}

static void check_csv_path(const char *suffix) {
    char expected[80];
    snprintf(expected,sizeof expected,"/azsession-" AGONZONE_RELEASE "%s.csv",suffix);
    assert(!strcmp(csv_path,expected));
}

static void check_csv_names(void) {
    static const unsigned taken[]={0,1,2,10,999};
    static const char *suffixes[]={"","-001","-002","-010","-999"};
    char path[CSV_PATH_SIZE];
    for(unsigned j=0;j<sizeof taken/sizeof *taken;j++) {
        csv_path[0]=0;
        collision=taken[j];
        uint8_t f=csv_open(path);
        assert(f && !strcmp(path,csv_path));
        check_csv_path(suffixes[j]);
        mos_fclose(f);
    }
    csv_path[0]=0;
    collision=1000;
    assert(!csv_open(path) && !collision && !opened);
    stat_error=1;
    assert(!csv_open(path) && !opened);
    stat_error=0;
}

static void check_bench(const char *test) {
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(!strcmp(test,"names")) {
        check_csv_names();
        return;
    } else if(!strcmp(test,"invalid")) {
        char *args[]={"az","--benchmark=slow","--no-sound"};
        assert(az_main(2,args)==1 && !frame && !csv_len && !sd_opens);
        args[1]="--seed=65536";
        assert(az_main(2,args)==1 && !frame && !csv_len && !sd_opens);
        args[1]="--benchmark";
        assert(az_main(3,args)==1 && !audio_calls && !csv_len && !sd_opens);
    } else if(!strcmp(test,"flight")) {
        char *args[]={"az","--auto=full","--seed=42","--no-sound","--report",
                      widescreen?"--aspect=16:9":"--aspect=4:3"};
        arcade_key=flight_keys;
        fault=WRONG;
        assert(az_main(6,args)==GP_MISMATCH);
        assert(session.count.lo==2 && session.errors==1 && !session.pending);
        assert(!audio_calls && !sound_setup.tried && strstr(csv_data,",ERR,SESSION_ERROR,0,0,1,1,1,1,\n"));
        check_uart();
    } else if(!strcmp(test,"report") || !strcmp(test,"plain") ||
              !strcmp(test,"statistics") || !strcmp(test,"diag")) {
        int report=!strcmp(test,"report");
        int diag=!strcmp(test,"diag");
        int stats=report || !strcmp(test,"statistics");
        char *args[]={"az","--auto=full","--seed=42",widescreen?"--aspect=16:9":"--aspect=4:3",
                      report?"--report":diag?"--diag":"--statistics"};
        arcade_key=fixed_keys;
        assert(!az_main(4+(stats || diag),args));
        assert(session.count.lo==(stats?48:0) && !gp_pending && !sd_writes);
        assert(!!raster==diag && !!session.have_min==(diag || stats));
        if(!stats) {
            assert(!session.ticks.lo && !session.longest && !session.sum[TX_TOTAL].lo);
            for(unsigned k=0;k<4;k++) assert(!session.bins[k]);
        } else check_uart();
        if(report) check_csv_path("");
        else assert(!csv_len);
        if(report) assert(!metadata_reads && !strncmp(csv_data,csv_header,strlen(csv_header)) &&
                          strstr(csv_data,",session,SESSION,") && strstr(csv_data,",SYNTH\n"));
    } else if(!strcmp(test,"sound") || !strcmp(test,"motor")) {
        int motors=test[0]=='m';
        char *args[]={"az",motors?"--benchmark=motor":"--benchmark=sound",
                      widescreen?"--aspect=16:9":"--aspect=4:3"};
        arcade_key=suite_keys;
        declare_platform=motors;
        assert(!az_main(widescreen?3:2,args) && result_count==2 && !gp_pending && !session.count.lo);
        assert(results[0].scene==AUDIO && !results[0].time.audio && results[1].time.audio==(motors?0:480));
        assert(results[0].setup.audio_bytes==(motors?56:692));
        assert(notes[0]==1 && notes[1]==1 && notes[2]==(motors?0:16) && notes[3]==(motors?0:12));
        assert(!motors || (!notes[6] && strstr(csv_data,",SOUND,MOTOR,")));
        assert(!strcmp(csv_path,"/agonzone-bench-v2-000001.csv"));
        assert(strstr(csv_data,motors?",motor,REFERENCE,OK,":",sound,REFERENCE,OK,"));
        if(motors) assert(strstr(csv_data,",emulator,fab,test-fab,linux,aarch64,test-mos,test-vdp,test-id,"));
        check_audio_clean();
    } else {
        arcade_key=suite_keys;
        abort_pair=!strcmp(test,"abort");
        fast_play=!strncmp(test,"fast",4);
        collision=!strcmp(test,"collision");
        deny_create=!strcmp(test,"create");
        short_write=!strcmp(test,"short");
        int full=!strcmp(test,"full"),restart=strstr(test,"restart")!=NULL;
        if(!strcmp(test,"gp")) fault=WRONG;
        if(!strcmp(test,"audio")) audio_fail=1;
        int busy=!strcmp(test,"busy");
        if(busy) length[BG_INDEX+5]=9;
        char *args[]={"az",full?"--benchmark=full":fast_play?"--benchmark=quick":"--benchmark",
                      widescreen?"--aspect=16:9":"--aspect=4:3","--auto=off","--report",
                      "--diag","--sound","--highscore","--seed=1"};
        active_port=AV_JOY_2;
        int status=az_main(8+restart,args);
        assert(active_port==AV_JOY_2 && !stick_reads);
        assert(!gp_pending && !opened && !sd_opens && !sd_writes && !live && !bg_live && !radar_live && !tank_live);
        if(deny_create) assert(status && !csv_len);
        else if(short_write) assert(status && csv_len>sizeof suite_header && csv_data[csv_len-1]!='\n');
        else if(abort_pair) assert(status && strstr(csv_data,",ABORTED,USER") && result_count==3);
        else if(busy) assert(status && length[BG_INDEX+5]==9 && strstr(csv_data,",ERR,RENDERER"));
        else if(fault || audio_fail) assert(status && strstr(csv_data,",ERR,"));
        else {
            assert(!status && result_count==(full?84:15));
            assert(!strncmp(csv_data,suite_header,strlen(suite_header)));
            assert(strstr(csv_data,",SYNTH,"));
            assert(results[1].setup.audio_bytes==692);
            assert(!strcmp(csv_path,!strcmp(test,"collision")?"/agonzone-bench-v2-000002.csv":
                                                             "/agonzone-bench-v2-000001.csv"));
            assert(session.steps==3600 && session.config.seed==(restart?1:42));
            assert(session.starts==(restart?2:1));
            if(restart) assert(world_digest()==4187382426U && bench.input==484537432);
            else assert(world_digest()==1385505737 && bench.input==2754501346U);
            assert(session.config.sound && !session.config.diag && session.config.auto_play);
            assert(!session.errors && session.longest<240 && !title_frames);
            for(unsigned k=0;k<result_count;k++) {
                const Window *w=results+k;
                assert(w->scene==BENCH_REF || w->time.frames==256);
                if(w->renderer==FULL) assert(!w->tanks[1]);
                if(w->scene==SUP) {
                    int super=w->leg^w->reverse;
                    assert(w->tanks[0]+w->tanks[1]==(widescreen?173:167));
                    if(w->renderer==FULL_P)
                        assert(w->tanks[1]==(super?(widescreen?167:163):(widescreen?154:152)));
                }
                if(w->scene==MSL && (w->leg^w->reverse)) assert(!w->tanks[0] && !w->tanks[1]);
                if(w->scene==MSL || w->scene==UFO) {
                    unsigned shown=w->scene==MSL?(widescreen?171:166):(widescreen?126:119);
                    assert(w->flight_paths[0]+w->flight_paths[1]==((w->leg^w->reverse)?shown:0));
                    if(w->renderer==FULL || !(w->leg^w->reverse)) assert(!w->flight_paths[1]);
                    else assert(w->flight_paths[1]==(w->scene==MSL?(widescreen?165:159):(widescreen?117:111)));
                }
            }
        }
    }
    if(arcade_key==suite_keys) assert(metadata_reads==8 && !aspect_reads && !suite_file);
    fputs(csv_data,stdout);
}
