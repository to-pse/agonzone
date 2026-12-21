/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

enum { SKY_VIEW=1, DISC_VIEW, MSL_VIEW, SUP_VIEW, WLD_VIEW };
enum { DRIVE_TEST=1, FIRE_TEST, TANK_TEST, LOW_TEST, AI_TEST, SIGHT_TEST, BATTLE_TEST,
       CYCLE_TEST, RADAR_TEST };

/* Capture the direct PLOT reference before warming up the selected path. */
static int ref_check(Point3 camera) {
    unsigned saved=mode;
    mode=CPU;
    geometry=1;
    used=lines=visible=transformed=replay_size=chunk_count=pen_valid=0;
    emit(16); emit(18); emit(0); emit(1);
    line((Point2){0,240},(Point2){639,240});
    emit(18); emit(0); emit(2); pen_valid=0;
    mesh_offsets(offsets,0);
    draw_reference(32,camera,0);
    flush();
    mode=saved;
    geometry=0;
    bench.ref=score_hash(replay_size);
    return bench.ref==(widescreen?0x9b86098cUL:0xabfc2c34UL);
}

static int prepare_pairs(void) {
    pair_leg=pair_index=pair_sound=pair_bg=pair_disc=pair_kind=pair_error=0;
    pair_wld=0;
    world_defaults();
    int start_pair=bench.scene>BENCH_REF && bench.scene<BENCH_PLAY;
    if(start_pair) {
        pair_sound=bench.scene!=RADAR;
        pair_bg=pair_sound && bench.scene!=AUDIO;
        pair_reverse=bench.reverse;
        pair_kind=bench.scene==SUP?SUPER_TANK:bench.scene==MSL?MISSILE:0;
        pair_disc=bench.scene==UFO;
        pair_wld=bench.scene>=WLD_A && bench.scene<=WLD_C;
        if(pair_wld) {
            wld.profile=bench.scene-WLD_A;
            wld.range=bench.range;
            wld.fade=bench.fade;
        }
    }
    return start_pair;
}

static int start_preview(unsigned menu_key) {
    int preview=0;
    if(menu_key=='W') {
        preview=WLD_VIEW;
        world_defaults();
        wld.entry=1;
        world_fixture('1');
    } else if(menu_key=='4') {
        preview=SUP_VIEW;
        memset(&sup,0,sizeof sup);
        sup.key='4';
        sup_fixture('1');
    } else if(menu_key=='3') {
        preview=MSL_VIEW;
        memset(&msl_view,0,sizeof msl_view);
        msl_fixture('1');
    } else if(menu_key=='0') {
        preview=DISC_VIEW;
        memset(&disc_view,0,sizeof disc_view);
        disc_fixture('V');
    } else if(menu_key=='8') {
        preview=SKY_VIEW;
        bg_preview_start();
        enemy.mode=ENEMY_HOLD;
    }
    return preview;
}

static unsigned trial_key(unsigned key,int start_pair) {
    int start_trial=start_pair?RADAR_TEST:0;
    if(full_mode(mode)) {
        if(key=='y'||key=='Y') start_trial=DRIVE_TEST;
        if(key=='u'||key=='U') start_trial=FIRE_TEST;
        if(key=='j'||key=='J') start_trial=TANK_TEST;
        if(key=='k'||key=='K') start_trial=LOW_TEST;
        if(key=='l'||key=='L') start_trial=AI_TEST;
        if(key=='h'||key=='H') start_trial=SIGHT_TEST;
        if(key=='m'||key=='M') start_trial=BATTLE_TEST;
        if(key=='i'||key=='I') start_trial=CYCLE_TEST;
        if(key=='n'||key=='N'||key=='9'||key=='6'||key=='7') {
            start_trial=RADAR_TEST;
            pair_sound=key=='6'||key=='7';
            pair_reverse=key=='9'||key=='7';
        }
    }
    return start_trial;
}

/* Read the legacy WASD camera and preview bindings only outside real PLAY. */
static Control test_control(unsigned key,int locked) {
    int left,right,forward,backward;
    uint16_t j=getJoystickButtons();
    if(locked) j=UINT16_MAX;
    uint16_t j2=(uint16_t)((j<<1)|0x5555u);
    left=joystick1_LEFT(j)||joystick1_LEFT(j2)||key=='a'||key=='A';
    right=joystick1_RIGHT(j)||joystick1_RIGHT(j2)||key=='d'||key=='D';
    forward=joystick1_UP(j)||joystick1_UP(j2)||key=='w'||key=='W';
    backward=joystick1_DOWN(j)||joystick1_DOWN(j2)||key=='s'||key=='S';
    return (Control){forward-backward,right-left,
                     joystick1_BUTTON1(j)||joystick2_BUTTON1(j)||key==' '};
}

static void test_step(int preview,int trial,unsigned steps,Control input) {
    if(preview==WLD_VIEW) world_step(steps,input.drive,input.turn,input.fire);
    else if(preview==SUP_VIEW) sup_step(steps,input.drive,input.turn,input.fire);
    else if(preview==MSL_VIEW) msl_step(steps,input.drive,input.turn,input.fire);
    else if(preview==DISC_VIEW) disc_preview_step(steps,input.turn,input.fire);
    else if(preview) bg_preview_step(steps,input.drive);
    else if(trial==DRIVE_TEST) drive_test(steps);
    else if(trial==FIRE_TEST) fire_test(steps);
    else if(trial==TANK_TEST) tank_test(steps);
    else if(trial==LOW_TEST) low_test(steps);
    else if(trial==AI_TEST) ai_test(steps);
    else if(trial==SIGHT_TEST) sight_run(steps);
    else if(trial==BATTLE_TEST) battle_test(steps);
    else if(trial==CYCLE_TEST) cycle_test(steps);
}

static int test_report(int trial,int score_result,int listen_result) {
    if(listen_result) printf("Sound test %s\n",listen_result>0?"OK":"ERR");
    if(trial!=RADAR_TEST) balance_print();
    if(score_result) {
        printf("Z entryHash=%lu tableHash=%lu\n",(unsigned long)entry_hash,(unsigned long)table_hash);
        printf("Z capacity=%u high=%lu lives=%u err=%u %s\n",HS_COUNT,
               (unsigned long)game.high,(unsigned)game.lives,(unsigned)(score_result<0),
               score_result>0?"OK":"ERR");
    }
    if(trial==TANK_TEST) tank_test_report();
    if(trial==LOW_TEST) low_test_report();
    if(trial==AI_TEST) ai_test_report();
    if(trial==SIGHT_TEST) sight_report();
    if(trial==BATTLE_TEST) battle_report();
    if(trial==CYCLE_TEST) cycle_report();
    if(trial==RADAR_TEST && !pair_report()) return 1;
    if(trial==FIRE_TEST) {
        HitPoint box=shot_stats.last[0],pyr=shot_stats.last[1];
        int ok=!sync_error && !shot.active && game_stats.steps==FIRE_STEPS &&
               shot_stats.requests==32 && shot_stats.launched==4 &&
               shot_stats.rejected==28 && shot_stats.expired==1 &&
               shot_stats.hits[0]==2 && shot_stats.hits[1]==1 &&
               !box.x2 && box.z2==640 && !pyr.x2 && pyr.z2==-685 &&
               shot_stats.created==3 && shot_stats.ended==3 && !shot_stats.replaced &&
               !impacts.live && shot_stats.furthest==SHOT_RANGE && shot.x==24 && shot.z==-1824;
        printf("FIRE steps=%u requests=%u launched=%u rejected=%u expired=%u\n",
               game_stats.steps,shot_stats.requests,shot_stats.launched,
               shot_stats.rejected,shot_stats.expired);
        printf("HIT x2,z2 box=%d,%d pyr=%d,%d\n",box.x2,box.z2,pyr.x2,pyr.z2);
        printf("FIRE maxRange=%u err=%u %s\n",shot_stats.furthest,(unsigned)sync_error,
               ok?"OK":game_stats.steps<FIRE_STEPS && !sync_error?"STOP":"ERR");
    }
    return sync_error?sync_error:object_failed!=0 || score_result<0 || listen_result<0;
}

static int setup_trial(int play,int trial,int title) {
    int red=play && (!trial || trial==CYCLE_TEST || trial==RADAR_TEST);
    vdp_define_colour(1,255,red?255:0,red?0:100,0);
    player=(Player){0};
    enemy=(Enemy){0};
    battle=(Battle){.disabled=battle.disabled};
    if(trial==BATTLE_TEST) battle_test_start();
    if(trial==CYCLE_TEST) cycle_start();
    if(trial==RADAR_TEST) {
        memset(pair_result,0,sizeof pair_result);
        game=(Game){0};
        new_game();
        battle.saucer=NULL;
        battle.waves=NULL;
        if(pair_kind || pair_wld) player.x=200;
        enemy.mode=ENEMY_HOLD;
        battle.disabled=1;
        if(pair_sound) {
            if(!sound_init()) return 0;
            sound_stop();
            if(!audio_stopped(sound_setup.channels)) { pair_error=1; return 0; }
        }
    }
    sight_clock=0;
    if(trial==SIGHT_TEST) sight_start();
    if(play && !trial) {
        if(title) play_start(); else new_game();
    }
    if(trial==TANK_TEST) tank_test_start();
    if(trial==AI_TEST) ai_test_start();
    shot=(Projectile){0};
    impacts=(ImpactPool){0};
    return 1;
}

static void move_reference(Point3 *camera,uint8_t *yaw,Control input,uint32_t dt) {
    /* Positive yaw faces world +X (right). Opposite inputs cancel. */
    *yaw=(uint8_t)(*yaw+input.turn*(int)(dt?dt:1));
    if(!input.drive) return;
    int32_t distance=(int32_t)(dt?dt:1)*3*input.drive;
    Point3 move=camera_transform((Point3){0,0,distance},(Point3){0,0,0},(uint8_t)(0-*yaw));
    camera->x+=move.x; camera->z+=move.z;
    if(camera->x>2500) camera->x=2500;
    if(camera->x< -2500) camera->x=-2500;
    if(camera->z>2500) camera->z=2500;
    if(camera->z< -2500) camera->z=-2500;
}

static unsigned preview_key(int *view,unsigned key) {
    int preview=*view;
    key=preview==WLD_VIEW?world_input(key):preview==SUP_VIEW?sup_input(key):preview==MSL_VIEW?msl_input(key):
        preview==DISC_VIEW?disc_input(key):bg_preview_input(key);
    if(key=='6' || key=='7') {
        pair_disc=preview==DISC_VIEW;
        pair_wld=preview==WLD_VIEW;
        pair_kind=preview==SUP_VIEW?SUPER_TANK:preview==MSL_VIEW?MISSILE:0;
        pair_bg=1;
        *view=0;
    }
    return key;
}

/* For asynchronous GP the sample remains private until the next send
 * or an explicit drain at a transition. */
static int finish_window_frame(int trial,uint32_t now) {
    sample.part[LOOP]=now-tail;
    sample.elapsed=now-window_start;
    int end_window;
    if(trial==RADAR_TEST) end_window=pair_index==PAIR_END;
    else if(trial) {
        unsigned limit=trial==CYCLE_TEST?CYCLE_STEPS:trial==BATTLE_TEST?BATTLE_STEPS:
                       trial==SIGHT_TEST?SIGHT_STEPS:trial==AI_TEST?AI_STEPS:
                       trial==LOW_TEST?LOW_STEPS:trial==TANK_TEST?TANK_STEPS:
                       trial==FIRE_TEST?FIRE_STEPS:240;
        end_window=game_stats.steps>=limit;
    } else end_window=sample.elapsed>=WINDOW_TICKS;
    if(!gp_pending) commit_sample(0);
    return end_window;
}

static void start_window(unsigned count,int play,int preview) {
    recording=&windows[variant][mode];
    memset(recording,0,sizeof *recording);
    if(variant==ACK_ASYNC) memset(&overlap[mode],0,sizeof overlap[mode]);
    if(full_mode(mode)) memset(&full_counts[variant][mode==FULL_P],0,sizeof(ObjectCounts));
    if(mode>=OBJ_R) object_xy_ticks[mode-OBJ_R]=0;
    recording->count=count;
    recording->detail=detailed;
    recording->play=play;
    if(game_window==recording) game_window=NULL;
    if(play && live_mode(mode)) {
        game_stats=(GameStats){0};
        shot_stats=(ShotStats){0};
        if(preview!=SUP_VIEW) enemy_stats=(EnemyStats){0};
        tank_sum=(TankFrame){0};
        game_ticks=0;
        game_window=recording;
    }
}

static unsigned record_simulation(int trial,unsigned steps,uint32_t elapsed) {
    game_ticks+=elapsed;
    /* Only whole frames inside one comparison leg. Leave the
     * simulation cadence intact even across the camera reset. */
    if(trial==AI_TEST && steps && game_stats.steps<=32) {
        unsigned t=game_stats.steps;
        if(t<=16 || t-steps>=16) {
            unsigned i=t>16;
            ai_cost[i].steps+=steps;
            ai_cost[i].sim+=elapsed;
            return i+1;
        }
    }
    return 0;
}
