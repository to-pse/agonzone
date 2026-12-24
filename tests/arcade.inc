/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static uint64_t value48(Total48 t) { return ((uint64_t)t.hi<<32)|t.lo; }

/* Independent wire capture, including expanded SET/CALLs. The fault
 * scripts reject the third send, even when its bytes reached MOS. */
static unsigned captured[1024][TX_FIELDS],captures,frame_audio;
static void check_uart(void) {
    unsigned n=session.count.lo;
    assert(captures==n+!!fault && !session.pending);
    for(unsigned j=0;j<TX_FIELDS;j++) {
        unsigned peak=0,sum=0;
        for(unsigned i=0;i<n;i++) {
            unsigned v=captured[i][j];
            sum+=v;
            if(v>peak) peak=v;
        }
        assert(value48(session.sum[j])==sum && session.peak[j]==peak);
    }
}

static void check_report(Total48 n,unsigned scale,Total48 divisor,unsigned places) {
    uint64_t d=value48(divisor),v=(value48(n)*scale+d/2)/d;
    unsigned unit=places==2?100:10;
    char expected[32],buf[20];
    if(places) snprintf(expected,sizeof expected,"%llu.%0*u",(unsigned long long)(v/unit),
                        (int)places,(unsigned)(v%unit));
    else snprintf(expected,sizeof expected,"%llu",(unsigned long long)v);
    assert(!strcmp(expected,report_number(buf,n,scale,divisor,places)));
}

static void check_statistics(void) {
    /* The shared formatter must report the full length even on truncation. */
    char field[6];
    assert(rt_snprintf(NULL,0,"%lu %u",4294967295UL,7U)==12);
    field[5]='!';
    assert(rt_snprintf(field,5,"%lu %u",4294967295UL,7U)==12);
    assert(!strcmp(field,"4294") && field[5]=='!');
    const Total48 one={1,0},hz={120,0},max48={UINT32_MAX,UINT16_MAX};
    check_report((Total48){9892,0},100,hz,2);
    check_report((Total48){2250,0},1200,(Total48){9892,0},1);
    check_report(max48,1200,one,1);
    check_report(max48,1,one,0);
    check_report(max48,100,hz,2);
    check_report((Total48){UINT32_MAX,0},10000,hz,1);
    for(uint32_t i=1;i<=240;i++) {
        Total48 t={i,0};
        check_report(t,100,hz,2);
        check_report(t,10000,hz,1);
        check_report(one,1200,t,1);
        check_report(max48,1200,(Total48){world_mix(i),(uint16_t)world_mix(i+1)},1);
    }
    static const unsigned sequence[]={14,15,19,20,25,10};
    for(unsigned i=0;i<6;i++) {
        uint32_t base=session.last;
        for(unsigned j=1;j<=sequence[i];j++)
            session_confirm(base+(!i && j==1?11:(i==5?60:120)*j/sequence[i]));
    }
    assert(session.count.lo==103 && session.ticks.lo==660 && session.rest==60 && session.longest==11);
    assert(session.min==14 && session.max==25 && session.bins[0]==1 &&
           session.bins[1]==2 && session.bins[2]==1 && session.bins[3]==1);
    session_report();
    memset(&session,0,sizeof session);
    session.last=UINT32_MAX-7;
    static const unsigned rates[]={14,15,19,20,24,25,26};
    for(unsigned i=0;i<7;i++) {
        uint32_t base=session.last;
        for(unsigned j=1;j<=rates[i];j++) session_confirm(base+120*j/rates[i]);
    }
    assert(!session.rest && session.min==14 && session.max==26);
    assert(session.bins[0]==1 && session.bins[1]==2 && session.bins[2]==2 && session.bins[3]==2);
    assert(session.count.lo==143 && session.ticks.lo==840);
    memset(&session,0,sizeof session);
    session_report();
    session_confirm(0);
    session_confirm(119);
    session_report();
    assert(session.frames==2 && !session.bins[0]);
    session.last+=9999;
    session_confirm(session.last+1);
    assert(session.min==3 && !session.rest);
    session_confirm(session.last+121);
    assert(session.rest==1 && session.frames==1 && !session.min);
    /* Compare to independent absolute window indices for an irregular
     * sequence, including dropped seconds and repeated clock wrap. */
    memset(&session,0,sizeof session);
    unsigned bins[4]={0},min=UINT32_MAX,max=0,peak=0,f=0;
    uint64_t ticks=0,window=0;
    uint32_t rng=19;
    for(unsigned i=0;i<100000;i++) {
        rng=world_mix(rng);
        unsigned d=i%4001?1+rng%10:UINT32_MAX-i;
        if(d>peak) peak=d;
        ticks+=d;
        uint64_t next=(ticks-1)/120;
        if(next>window) {
            if(f<min) min=f;
            if(f>max) max=f;
            bins[(f>=15)+(f>=20)+(f>=25)]++;
            if(next>window+1) { min=0; bins[0]+=next-window-1; }
            f=0; window=next;
        }
        f++;
        session_confirm((uint32_t)ticks);
    }
    if(!(ticks%120)) bins[(f>=15)+(f>=20)+(f>=25)]++;
    for(int i=0;i<4;i++) assert(session.bins[i]==bins[i]);
    assert(session.min==min && session.max==max && session.rest==ticks%120);
    assert(session.longest==peak && value48(session.ticks)==ticks && value48(session.count)==100000);
    session.count=(Total48){UINT32_MAX,42};
    session_confirm(session.last+1);
    assert(!session.count.lo && session.count.hi==43 && !session.saturated);
    session.count=session.ticks=(Total48){UINT32_MAX,UINT16_MAX};
    session.bins[0]=UINT32_MAX;
    session_confirm(session.last+333);
    assert(session.saturated && session.bins[0]==UINT32_MAX);
    assert(value48(session.count)==(1ULL<<48)-1 && value48(session.ticks)==value48(session.count));
    session_report();
    memset(&session,0,sizeof session);
    session.sent=(PlayConfig){42,FULL_P*VARIANTS+ACK_ASYNC,1,1,0};
    sample.forward=812; sample.sent=742; sample.audio=10; sample.logical=3520;
    session_frame(1,1);
    session_report();
    session.sent=(PlayConfig){13,ACK_GP,0,0,1};
    session.sum[TX_AUDIO]=(Total48){UINT32_MAX,1};
    session.sum[TX_TOTAL]=(Total48){UINT32_MAX,UINT16_MAX};
    session_frame(2,1);
    assert(session.sum[TX_AUDIO].hi==2 && session.sum[TX_AUDIO].lo==9);
    assert(session.saturated && value48(session.sum[TX_TOTAL])==(1ULL<<48)-1);
    assert(!session.config.seed && session.config.path==MIXED && session.config.sound==MIXED &&
           session.config.auto_play==MIXED && session.config.diag==MIXED);
    session_report();
}

static void arcade_images(void) {
    static uint32_t hashes[2][256];
    static av_score_entry rows[HS_COUNT];
    av_scores_init(&highscores,rows,HS_COUNT);
    highscores.count=5;
    for(unsigned pass=0;pass<2;pass++) {
        select_mode(pass?FULL_P:FULL);
        unsigned n=title_text();
        for(int k=0;k<2;k++) for(unsigned i=0;i<256;i++) {
            title_frame(n,(156+i)&255,k);
            assert(menu_sync==title_frames);
            uint32_t hash=score_hash(n+480);
            /* Super tank over the same V0.2.0 caption as the first page. */
            if(k && !i) assert(hash==(widescreen?0xffaa9023U:0xa9abdb83U));
            if(pass) assert(hashes[k][i]==hash);
            else hashes[k][i]=hash;
            if(k) assert(hash!=hashes[0][i]);
            for(unsigned j=n;j<n+480;j+=6) {
                assert(replay[j]==25 && replay[j+1]==(j%12==n%12?4:5));
                unsigned x=coordinate(replay+j+2),y=coordinate(replay+j+4);
                assert(x>=117 && x<=523 && y>=128 && y<=339);
            }
        }
        for(unsigned j=0;j<5;j++) {
            rows[j].score=123456;
            for(unsigned k=0;k<j;k++) rows[j].score*=10;
            if(j==4) rows[j].score=UINT32_MAX;
        }
        unsigned size=show_scores(-1,0);
        unsigned origins[6]={0};
        for(unsigned j=0;j<size;) {
            if(replay[j]==18) { j+=3; continue; }
            assert(replay[j]==25);
            if(replay[j+1]==4) {
                int x=coordinate(replay+j+2),y=coordinate(replay+j+4);
                if(x>350 && y==65)
                    assert(x==320+aspect_dx(432+12*(int)origins[5]++-320));
                for(int row=0;row<5;row++) if(x>350 && y==92+28*row)
                    assert(x==320+aspect_dx(426-12*row+12*(int)origins[row]++-320));
            }
            j+=6;
        }
        assert(origins[5]==5);
        for(unsigned j=0;j<5;j++) assert(origins[j]==6+j);
    }
    select_mode(FULL);
}

static unsigned scenario,stage,age;
static uint32_t frozen;
/* One joystick word per key sample, including a zero-step frame.
 * A port already held on TITLE must not win against a fresh second port. */
static uint8_t port_keys(void) {
    static int z;
    assert(map_reads==1 && stick_reads==frame);
    memset(matrix,0,sizeof matrix);
    port=UINT16_MAX;
    if(frame>=2) assert(active_port==AV_JOY_2 && game.lives==START_LIVES);
    if(frame>=2 && frame<=6) assert(!shot_busy(&shot) && !shot.pending);
    switch(frame++) {
    case 0: port=0xdfff; break;
    case 1: assert(!game.lives); port=0xcfff; matrix[12]=4; break;
    case 2: port=0xefff; matrix[12]=4; break;
    case 3: port=0xcf7d; matrix[12]=4; break; /* port 1 moves and fires */
    case 4: assert(!player.z && !player.yaw); port=0xeffe; break;
    case 5: /* Port 2 up/right and keyboard down/left cancel. */
        assert(player.z>0 && !player.yaw); z=player.z;
        port=0xefbe; matrix[5]=matrix[3]=2; break;
    case 6: /* Space re-arms independently of the held joystick. */
        assert(player.z==z && !player.yaw); port=0xefff; matrix[12]=4;
        player.clock=clock_ticks; /* no simulation step due at this sample */
        break;
    case 7: assert(shot.pending && !shot.active); break;
    case 8: assert(shot.active && !shot.pending); return 'Q';
    default: assert(0);
    }
    return 0;
}

static void check_ports(void) {
    assert(active_port==AV_JOY_1);
    arcade_key=port_keys;
    char *args[]={"az","--statistics",option};
    assert(!az_main(option?3:2,args) && !gp_pending && frame==9 && stick_reads==8);
    assert(session.count.lo==6 && !session.errors);

    /* Initials: only the current port and keyboard count as activity. */
    Entry e;
    entry_init(&e);
    matrix[12]=0;
    port=0xdf7d;
    assert(!entry_tick(&e,read_buttons()) && av_scoreedit_remaining(&e.edit,e.now)==1798);
    port=0xfffe;
    assert(!entry_tick(&e,read_buttons()) && !memcmp(e.edit.initials,"BAA",3));
    port=0xefff;
    assert(!entry_tick(&e,read_buttons()) && e.edit.position==1);

    /* A Space start keeps port 2. Fire 2 cannot start or shoot. */
    port=0x3fff;
    assert(!start_pressed());
    matrix[12]=4;
    assert(start_pressed() && active_port==AV_JOY_2 && !read_buttons());
    matrix[12]=0;
    assert(!read_buttons());
    port=0xcfff;
    assert(start_pressed() && active_port==AV_JOY_1 && !read_buttons());
    port=0xefff;
    assert(!read_buttons());
    port=0xcfff;
    assert(read_buttons()==AV_INPUT_FIRE1 && active_port==AV_JOY_1);
}

static uint8_t input_keys(void) {
    memset(matrix,0,sizeof matrix);
    port=UINT16_MAX;
    switch(frame++) {
    case 0: break;
    case 1: case 2: matrix[12]=4; break; /* start, held */
    case 3: assert(!shot_busy(&shot)); return 'w';
    case 4: return 's';
    case 5: assert(!player.z && !player.yaw); matrix[6]=4; return 'd';
    case 6: assert(options.diag && !player.yaw); matrix[6]=4; break;
    case 7: assert(options.diag && !player.yaw); matrix[7]=2; break;
    case 8: assert(player.z>0); matrix[5]=2; break;
    case 9: assert(!player.z); matrix[3]=2; break;
    case 10: assert(player.yaw==240); matrix[15]=2; break;
    case 11: assert(!player.yaw); enemy.mode=ENEMY_OFF; matrix[8]=2; return 'a';
    case 12: assert(arcade.active && arcade.used && player.yaw==8); return 'g';
    case 13: assert(arcade.active && mode==FULL); matrix[12]=1; break;
    case 14:
        assert(arcade.paused && arcade.active && !gp_pending && !running_mask);
        frozen=world_digest(); clock_ticks+=12000;
        break;
    case 15: assert(world_digest()==frozen); matrix[12]=5; break;
    case 16: assert(!arcade.paused && arcade.active && world_digest()==frozen); matrix[12]=4; break;
    case 17: assert(arcade.active); break;
    case 18: port=0xff7d; break;
    case 19: assert(!arcade.active && arcade.used && !battle.controller); matrix[8]=2; break;
    case 20: assert(arcade.active); port=0xefbe; break; /* inactive joystick */
    case 21: assert(arcade.active); matrix[8]=2; matrix[3]=2; break;
    case 22: assert(!arcade.active); break;
    case 23: matrix[8]=2; break;
    case 24: assert(arcade.active); matrix[12]=4; break;
    case 25: assert(!arcade.active && arcade.used); matrix[6]=4; break;
    case 26: assert(!options.diag); return 'q';
    default: assert(0);
    }
    return 0;
}

static uint8_t demo_keys(void) {
    assert(frame++<600);
    if(!arcade.demo) {
        if(stage==3) {
            assert(!arcade.super_title); /* Start interrupted the third demo. */
            assert(terrain.seed==230 && !arcade.active && !arcade.used && !games_started);
            assert(!shot_busy(&shot) && !game.score && game.high==hs_best());
            assert(!player.x && !player.z && !player.yaw && !impacts.live && !battle.dead);
            assert(active_port==(scenario==2?AV_JOY_2:AV_JOY_1));
            if(!age++) return 0; /* keep the original start source down */
            assert(arcade.start_fire && !shot_busy(&shot));
            return 'q';
        }
        assert(!session.count.lo && !sd_writes);
        clock_ticks+=1200;
        return 0;
    }
    assert(battle.controller && !games_started && !session.count.lo);
    if(!age++) {
        assert(terrain.seed==(stage==0?42:stage==1?1:65535));
        assert(arcade.super_title==(stage==1));
        if(stage<2) return 0;
        return 'G';
    }
    if(stage<2) {
        if(scenario==1) assert(battle.sound);
        else assert(!battle.sound && !sound_setup.tried);
        if(clock_ticks-arcade.start>=3600 || (stage==1 && age==4)) {
            if(stage) game.state=GAME_OVER;
            stage++; age=0;
        }
        return 0;
    }
    if(age<4) return 0;
    if(scenario==5 && !shot.active) return 0;
    game.score=game.high=130000;
    if(scenario==1) { battle.dead=PLAYER_DEAD; battle.glass=80; game.state=DESTROYING; }
    if(scenario==2) game.state=RESPAWN;
    if(scenario==3) arcade.start=clock_ticks-3600;
    if(scenario==4) game.state=GAME_OVER;
    port=scenario==1?0xdfff:scenario==2?0xefff:UINT16_MAX;
    if(port==UINT16_MAX) matrix[12]=4;
    stage=3; age=0;
    return 0;
}

static uint8_t restart_keys(void) {
    assert(frame++<300);
    if(game.state==GAME_OVER) {
        assert(arcade.used && !sd_writes);
        age++;
        return 0;
    }
    if(age) {
        assert(age>=120 && (!fixed_seed || terrain.seed==42) && !game.score && !player.z);
        assert(arcade.active && arcade.used && !shot_busy(&shot));
        if(!fixed_seed && !stage++) {
            assert(session.config.seed && session.config.seed!=terrain.seed);
            return 0;
        }
        return 'q';
    }
    if(frame==8) {
        game.score=120000; game.lives=0;
        game.state=DESTROYING; battle.dead=PLAYER_DEAD; battle.glass=1;
    }
    return 0;
}

static uint8_t live_keys(void) {
    assert(frame++<1000);
    if(game.state==GAME_OVER) {
        assert(!game.lives && arcade.active && !sd_writes);
        age++;
    } else if(age) {
        assert(terrain.seed==42 && !game.score && game.lives==START_LIVES);
        assert(arcade.active && !arcade.driver.helm.ai.age && !shot_busy(&shot));
        assert(!gp_pending && !running_mask);
        return 'Q';
    }
    return 0;
}

static uint8_t fault_keys(void) {
    assert(frame++<20);
    return 0;
}

static uint8_t score_exit(void) {
    /* Only leave after the result screen; save initials via idle timeout. */
    assert(frame++<1200);
    return score_frames && (arcade.used || arcade.diagnostic || arcade.demo ||
                            fixed_seed || options.no_scores || sd_writes)?'Q':0;
}

static void eligibility(void) {
    mode=FULL;
    keymap=av_mos_input_init();
    hs_load();
    arcade_key=score_exit;
    for(unsigned k=0;k<6;k++) {
        frame=score_frames=0;
        fixed_seed=k==2?42:0;
        options.no_scores=k==1;
        begin_play(0);
        assert(!arcade.used && !arcade.diagnostic && !game.high);
        if(k==3) arcade.diagnostic=1;
        arcade.demo=k==4;
        if(!k) {
            automation(1); automation(0);
            assert(arcade.used && !battle.controller);
        }
        game.score=game.high=54000;
        game.state=GAME_OVER;
        assert(post_game()=='Q');
        if(k<5) assert(score_frames==1 && !sd_writes);
        else assert(sd_writes==1 && hs_best()==54000 &&
                    !memcmp(highscores.entries[0].initials,"AAA",3));
    }
}

static uint8_t fixed_keys(void) {
    return frame++==48?'q':0;
}

static uint8_t cancel_keys(void) {
    assert(frame++<300);
    if(game.state==GAME_OVER) {
        assert(!gp_pending && arcade.used && !sd_writes);
        matrix[8]=++age==10?2:0;
        if(score_frames) {
            assert(age>=120 && !arcade.active);
            return 27;
        }
    } else if(frame==4) {
        assert(arcade.active);
        game.score=120000;
        game.state=GAME_OVER;
    }
    return 0;
}

static uint8_t paused_keys(void) {
    assert(frame++<6);
    matrix[12]=frame==2?1:0;
    if(frame>2) {
        assert(arcade.paused && !gp_pending && !running_mask);
        assert(session.count.lo==1 && arcade.active);
        return scenario?27:'Q';
    }
    return 0;
}

static uint8_t measure_keys(void) {
    assert(frame++<100);
    if(frame==4) return 'B';
    if(recording) {
        assert(!session.active && !session.pending && session.count.lo==3);
        stage++;
    } else if(stage && frame>stage+8) return 'q';
    return 0;
}

static uint8_t held_keys(void) {
    assert(frame++<12);
    if(frame==3) {
        assert(arcade.active && !arcade.paused);
        matrix[12]=matrix[7]=matrix[8]=0;
    }
    if(frame==4) {
        assert(arcade.active);
        enemy.mode=ENEMY_OFF;
        shot=(Projectile){0};
        matrix[8]=2;
        matrix[12]=4;
    }
    if(frame==5) {
        assert(!arcade.active && arcade.used && shot.active);
        return 'Q';
    }
    return 0;
}

static uint8_t quit_keys(void) {
    assert(frame++<10);
    if(arcade.demo) {
        if(scenario==3 || scenario==4) {
            game.state=GAME_OVER; /* Reach the next title or scores. */
            return 0;
        }
        assert(scenario==5);
        if(!age++) return 0;
        assert(gp_pending);
        return 27;
    }
    if(score_frames==scenario) return scenario%2?'Q':27;
    clock_ticks+=1198;
    return 0;
}

static uint8_t cycle_keys(void) {
    static const uint16_t seeds[]={42,1,65535};
    assert(frame++<900);
    if(!arcade.demo) {
        assert(!gp_pending && !running_mask && !sd_writes);
        assert(title_frames==stage+1 && arcade.index==stage%3);
        if(score_frames==2*stage+1) {
            uint32_t tank=widescreen?0x717b0adfU:0xf6112bd3U;
            uint32_t super=widescreen?0xffaa9023U:0xa9abdb83U;
            assert(score_hash(2931)==(stage&1?super:tank));
            if(stage==3) return 27;
        } else {
            assert(score_frames==2*stage+2);
        }
        clock_ticks+=1198;
    } else {
        assert(arcade.start_fire==START_SPACE && !games_started && !previous_seed && !fixed_seed);
        assert(stage<3 && score_frames==2*stage+2 && terrain.seed==seeds[stage]);
        if(clock_ticks-arcade.start>=3600) stage++;
    }
    return 0;
}

static void seed_isolation(void) {
    hs_load();
    assert(av_scores_insert(&highscores,1234,"ABC")==0);
    for(unsigned seed=0;seed<=42;seed+=42) {
        uint32_t expected=0;
        for(int pass=0;pass<2;pass++) {
            games_started=7;
            previous_seed=321;
            fixed_seed=seed;
            if(pass) {
                begin_play(DEMO_START);
                battle.radar=&radar;
                for(int j=0;j<20;j++) auto_batch((Control){0},8);
                game.high=99999;
                arcade.demo=0;
            }
            clock_ticks=123456;
            begin_play(0);
            assert(game.high==1234 && !battle.controller && !game.score && !shot_busy(&shot));
            assert(games_started==(seed?7:8) && fixed_seed==seed && !sight_clock);
            if(pass) assert(expected==world_digest());
            else expected=world_digest();
        }
    }
}

static void check_arcade(const char *test) {
    options.statistics=1;
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(!strcmp(test,"stats")) { check_statistics(); return; }
    if(!strcmp(test,"ports")) { check_ports(); return; }
    if(!strcmp(test,"targets")) { auto_cases(); return; }
    if(!strcmp(test,"routes")) { auto_routes(); return; }
    if(!strcmp(test,"scores")) { eligibility(); return; }
    if(!strcmp(test,"seeds")) { seed_isolation(); return; }
    if(!strcmp(test,"images")) { arcade_images(); return; }
    if(!strcmp(test,"options")) {
        char *bad[]={"--auto=fire","--auto=evade","--auto-timing=fast","--Auto=full","--no-auto"};
        for(unsigned j=0;j<sizeof bad/sizeof *bad;j++) {
            char *args[]={"az",bad[j],"--help"};
            assert(az_main(3,args)==1 && !object_inits);
        }
        char *args[]={"az","--diag","--no-diag","--no-sound","--sound","--auto=full","--auto=off",
                      "--demo-sound","--no-demo-sound","--no-highscore","--highscore","--version"};
        assert(!az_main(12,args) && !options.automatic && !options.mute && !options.diag &&
               !options.demo_sound && !options.no_scores && !object_inits);
    } else if(!strncmp(test,"quit",4)) {
        scenario=test[4]-'0';
        arcade_key=quit_keys;
        assert(!launch() && !gp_pending && !session.count.lo && !sd_writes);
    } else if(!strcmp(test,"held")) {
        arcade_key=held_keys;
        matrix[7]=matrix[8]=2;
        matrix[12]=5;
        options.automatic=1;
        assert(!run(FULL_P,ACK_ASYNC,START_TITLE) && session.count.lo==4);
    } else if(!strcmp(test,"window")) {
        arcade_key=measure_keys;
        options.automatic=options.mute=1;
        assert(!run(FULL,ACK_ASYNC,START_TITLE));
        assert(stage>30 && game_window->frames==stage && session.count.lo==flips-stage);
        assert(session.longest<120 && arcade.diagnostic);
    } else if(!strncmp(test,"ack",3)) {
        unsigned ack=test[3]-'0';
        slow=ack==ACK_ASYNC;
        options.automatic=options.mute=1;
        fixed_seed=42;
        arcade_key=fixed_keys;
        assert(!run(FULL,ack,START_TITLE) && session.count.lo==48 && flips==48);
        assert(!session.pending && !gp_pending && !session.errors);
    } else if(!strncmp(test,"cycles",6)) {
        arcade_key=cycle_keys;
        active_port=AV_JOY_2;
        matrix[12]=4;
        clock_ticks=UINT32_MAX-2500;
        int fallback=test[6]=='r';
        if(fallback) length[OBJ_IDS]=9;
        assert(launch()==fallback && !session.count.lo && !sd_writes && !live);
        assert(active_port==AV_JOY_2);
        assert(!gp_pending && !sound_setup.tried && mode==(fallback?FULL:FULL_P));
    } else if(!strncmp(test,"fixed",5)) {
        int diag=test[5]=='d',resident=test[5]=='p';
        options.automatic=1;
        options.diag=diag || resident;
        options.mute=diag;
        fixed_seed=42;
        arcade_key=fixed_keys;
        assert(!run(diag?FULL:FULL_P,diag?ACK_GP:ACK_ASYNC,START_TITLE));
        assert(session.count.lo==48 && plain+raster==48 && (raster>0)==options.diag);
        assert(session.config.seed==42 && session.config.diag==options.diag);
        assert(session.config.sound==!diag && session.config.auto_play==1);
        assert(world_digest()==0x45399bb7 && requests==48);
    } else if(!strcmp(test,"variable")) {
        arcade_key=restart_keys;
        options.automatic=options.mute=1;
        assert(!run(FULL_P,ACK_ASYNC,START_TITLE));
        assert(games_started==2 && !session.config.seed && stage==2);
    } else if(!strcmp(test,"input")) {
        arcade_key=input_keys;
        char *args[]={"az","--statistics",option};
        assert(!az_main(option?3:2,args) && raster && plain && !sd_writes && !gp_pending);
        assert(session.count.lo==flips && session.longest<120 && !session.errors);
        assert(session.config.path==MIXED && session.config.diag==MIXED &&
               session.config.auto_play==MIXED && session.config.seed && !fixed_seed);
        check_audio_clean();
    } else if(!strncmp(test,"demo",4)) {
        scenario=test[4]-'0';
        arcade_key=demo_keys;
        char *args[]={"az","--seed=230","--demo-sound",scenario==1?"--sound":
                      scenario==2?"--no-sound":"--no-demo-sound","--statistics",option};
        assert(!az_main(option?6:5,args) && stage==3 && !sd_writes);
        assert(session.count.lo==1 && !session.pending);
        check_audio_clean();
    } else {
        char *args[]={"az","--auto=off","--auto=full","--no-sound","--seed=42","--highscore","--statistics",option};
        if(!strcmp(test,"cancel")) {
            arcade_key=cancel_keys;
            assert(!az_main(option?8:7,args) && age>=120 && !sd_writes);
        } else if(!strncmp(test,"pause",5)) {
            scenario=test[5]=='e';
            options.automatic=1;
            arcade_key=paused_keys;
            assert(!run(FULL_P,ACK_ASYNC,START_TITLE));
            check_audio_clean();
        } else if(!strcmp(test,"restart") || !strcmp(test,"live")) {
            int live_game=!strcmp(test,"live");
            if(live_game) args[3]="--sound";
            arcade_key=live_game?live_keys:restart_keys;
            active_port=AV_JOY_2;
            assert(!az_main(option?8:7,args) && age>=120 && !sd_writes);
            assert(active_port==AV_JOY_2);
            assert(session.count.lo==flips && session.longest<120);
            if(live_game) { assert(flips>450); check_audio_clean(); }
        } else {
            assert(strstr(test,"timeout") || strstr(test,"mismatch"));
            arcade_key=fault_keys;
            fault=strstr(test,"timeout")?MISSING:WRONG;
            options.automatic=options.mute=1;
            int result=!strncmp(test,"sync",4)?run(FULL,ACK_GP,START_TITLE):az_main(option?8:7,args);
            assert(result==(fault==MISSING?GP_TIMEOUT:GP_MISMATCH));
            assert(session.count.lo==2 && session.errors==1 && !session.pending);
        }
    }
    check_uart();
}
