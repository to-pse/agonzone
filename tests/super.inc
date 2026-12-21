/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static void super_selection(void) {
    static const uint8_t counts[]={4,5,127,128,255,0,5,5,6,5,6,5,5,5,0};
    static const uint8_t kinds[]={TANK,SUPER_TANK,SUPER_TANK,TANK,TANK,TANK,
        SUPER_TANK,SUPER_TANK,MISSILE,MISSILE,MISSILE,MISSILE,SUPER_TANK,SUPER_TANK,MISSILE};
    for(unsigned i=0;i<sizeof counts;i++) {
        sup_fixture('5');
        while(sup.left) sup_step(8,0,0,0);
        assert(sup.paused && enemy.mode==ENEMY_AI && enemy.kind==kinds[i] && waves.count==counts[i]);
        if(i<6 || i==12 || i==13) assert(waves.rng==MISSILE_SEED && waves.stage==1);
        if(i>=6 && i<=8) assert(waves.last==(i==6?10:i==7?138:109));
        if(i==13) assert(game.losses==1 && game.lives==2 && game.score==10000 && !battle.dead);
        assert(saucer.rng==SAUCER_SEED);
    }
    for(unsigned i=0;i<256;i++) {
        new_game();
        assert(enemy.kind==TANK && waves.count==255);
        waves.count=i;
        game.score=9999;
        battle.dead=ENEMY_DEAD;
        enemy.mode=ENEMY_OFF;
        fly(1,0,NULL,0);
        assert(enemy.kind==(i>=5 && i<128?SUPER_TANK:TANK));
        assert(waves.count==i && waves.rng==MISSILE_SEED);
    }
    sup_fixture('1');
    waves.stage=3; waves.clock=3; waves.frame=255;
    shot_launch(&battle.incoming,&(Player){.x=200,.z=112,.yaw=128},62);
    fly(1,0,NULL,0);
    assert(enemy.kind==MISSILE && battle.incoming.active && battle.incoming.z==30);
    fly(2,0,NULL,0);
    assert(battle.dead==PLAYER_DEAD && game.lives==2);
}

static void super_motion(void) {
    static const unsigned drives[]={16,8,0,8},turns[]={0,2,16,8};
    for(unsigned i=0;i<4;i++) {
        sup_fixture('2');
        sup_step(8,0,0,0); sup_step(8,0,0,0);
        assert(sup.paused && enemy_stats.driven==drives[i] && enemy_stats.turned==turns[i]);
        assert(enemy.ai.age==16 && enemy.ai.rng==AI_SEED);
        assert(enemy.body.yaw==(i==0?128:i==1?130:i==2?160:136));
        if(!i) assert(enemy.body.z==384 && enemy_stats.travel==128);
        if(i==1) assert(enemy.body.z>=543 && enemy.body.z<=544);
    }
    for(int dir=-1;dir<=1;dir+=2) {
        sup.motion=2;
        sup_fixture('2');
        enemy.body.yaw=dir<0?0:255;
        enemy.ai.target=dir*32;
        fly(1,0,NULL,0);
        assert(enemy.body.yaw==(dir<0?254:1));
    }
    for(unsigned i=0;i<3;i++) {
        sup_fixture('V');
        battle.sound=&sound_events;
        sup_step(8,0,0,0);
        assert(enemy.body.z==(i==0?62:i==1?69:52) && !enemy.ai.reverse);
        assert(!sound_events.events && !enemy_stats.motion.limited);
    }
    sup_fixture('V');
    enemy.ai.target=129;
    radar_move(1,0,1);
    assert(player.z==6 && enemy.body.z==70 && enemy.body.yaw==129 && !enemy.ai.reverse);
    for(unsigned n=0;n<=8;n++) {
        sup_fixture('B');
        radar_move(0,0,n);
        assert(enemy.body.z==(int)(n==8?432:495-8*n));
        radar_move(0,0,8-n);
        assert(enemy.body.z==432 && enemy.phase==AI_BACK && enemy.ai.reverse);
    }
    for(int i=0;i<2;i++) {
        sup_fixture('B');
        while(sup.left) sup_step(4,0,0,0);
        assert(enemy.body.z==432 && enemy_stats.forced==1 && enemy_stats.travel==63);
    }
    /* A reverse first pulse must still reserve eight units per remaining tick. */
    sup_fixture('B');
    enemy.ai.reverse=1;
    enemy.phase=2;
    const Obstacle dense[]={{0,360,0},{1,360,0},{2,360,0},{3,360,0},{4,360,0}};
    battle_play(&player,&shot,0,0,0,8,NULL,NULL,dense,5,&impacts,&enemy,&enemy_stats,&battle);
    assert(enemy_stats.candidates==5 && enemy_stats.motion.scanned==5 && enemy.body.z>=432);
    sup_fixture('B');
    battle_play(&player,&shot,0,0,0,8,NULL,NULL,dense,5,&impacts,&enemy,&enemy_stats,&battle);
    assert(enemy_stats.candidates==5 && enemy_stats.motion.hits==1 && enemy.body.z==432);
}

static void super_combat(void) {
    for(unsigned i=0;i<3;i++) {
        sup_fixture('T');
        BattleStats log={0};
        battle.log=&log;
        battle.sound=&sound_events;
        enemy.body.yaw=127-i;
        sup_step(8,0,0,0);
        battle.log=NULL;
        assert(enemy.body.yaw==129-i && log.bearings==(i?2:1));
        assert(log.fired==(i<2) && enemy.phase==AI_BOUND-1 && enemy.ai.rng==AI_SEED);
        if(i<2) assert(battle.incoming.active && battle.incoming.yaw==128 &&
                       battle.incoming.z==158 && sound_events.events==S_HOSTILE);
    }
    sup_fixture('V');
    enemy.body.z=69;
    enemy.ai.age=AI_MATURE;
    fly(1,0,NULL,0);
    assert(battle.dead==PLAYER_DEAD && enemy.body.z==69 && !enemy.ai.reverse);
    for(int x=14;x<=15;x++) {
        sup_fixture('B');
        shot_launch(&shot,&(Player){.x=x,.z=445},24);
        fly(1,0,NULL,0);
        assert(enemy.body.z==487 && shot.active==(x==15) && game.score==(x==14?3000u:0u));
    }
    /* Start the sweep inside all three contours: cover > turret > saucer. */
    for(int i=0;i<3;i++) {
        sup_fixture('4');
        enemy.body.x=player.x=0; enemy.body.z=100;
        game.score=0;
        const Obstacle box={0,140,HIGH_BOX};
        disc_place(0,160,0); battle.saucer=&saucer;
        shot_launch(&shot,&(Player){.z=76},24);
        if(i==2) enemy.body.z=120;
        fly(1,0,&box,!i);
        assert(game.score==(i==0?0u:i==1?3000u:5000u));
    }
    sup.bonus=0;
    for(int i=0;i<2;i++) {
        sup_fixture('4');
        battle.sound=&sound_events;
        sup_step(8,0,0,1);
        sup_step(3,0,0,0);
        assert(game.score==(i?100000u:15000u) && game.lives==4+i && game.bonuses==1+i);
        assert(sound_events.events==(S_FIRE|S_BONUS|S_KILL) && enemy.kind==SUPER_TANK);
    }
    for(int delay=0;delay<2;delay++) {
        sup_fixture('4');
        game.score=12000; game.lives=1; game.bonuses=0;
        enemy.body.z=28+delay*40;
        shot_launch(&battle.incoming,&(Player){.x=200,.z=80,.yaw=128},62);
        fly(1,1,NULL,0);
        if(delay) {
            assert(!game.lives && shot.active && battle.dead==PLAYER_DEAD);
            fly(1,0,NULL,0);
        }
        assert(game.lives==1 && game.losses==1 && game.score==15000 && battle.dead==3);
        assert(battle.debris==96 && shot.impact==36);
    }
}

static void super_geometry(void) {
    Point3 eye={0,45,0};
    sup_fixture('1');
    mode=FULL_P;
    assert(object_init());
    unsigned clipped=0,hidden=0;
    for(unsigned i=0;i<4;i++) for(int k=0;k<(i==3?96:256);k++) {
        enemy.body.x=i==2?10*k-1280:0;
        enemy.body.z=i==1?k-128:512;
        enemy.body.yaw=k;
        uint8_t ref[480];
        unsigned n=0;
        for(unsigned path=0;path<2;path++) {
            reset_scene();
            mode=path?FULL_P:FULL;
            tank_frame=(TankFrame){0};
            if(i==3) {
                battle.debris=k+1;
                draw_debris(eye,0);
                assert(lines==28 && transformed==28);
            } else {
                draw_tank(eye,0);
                assert(tank_frame.bytes==used && transformed<=28 && lines<=40);
                if(!i) assert(lines==40 && transformed==28 && used<=300);
                clipped+=lines && lines<40; hidden+=!lines;
            }
            assert(used<=sizeof ref);
            if(path) {
                expand_block(cmd,used);
                assert(n==effective_size && !memcmp(ref,effective,n));
            }
            else {
                n=used;
                memcpy(ref,cmd,n);
                for(unsigned j=0;j<n;j+=6)
                    assert(cmd[j]==25 && coordinate(cmd+j+2)<640 && coordinate(cmd+j+4)<480);
            }
        }
    }
    assert(hidden && clipped);
    geometry=phase=0;
    object_release(1);
    assert(!tank_live);
}

static void check_super(const char *test) {
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(!strcmp(test,"motion")) super_motion();
    else if(!strcmp(test,"combat")) super_combat();
    else if(!strcmp(test,"geometry")) super_geometry();
    else if(!strcmp(test,"selection")) super_selection();
    else if(!strcmp(test,"controls")) {
        script="41.2.v.b.t.5.r.p..p.r.g.g.4.    ....q";
        assert(!launch() && !gp_pending && !sd_writes && object_inits==2);
        assert(game.score==15000 && game.lives==4 && !battle.disabled && notes[8]==1 && notes[3]);
        check_audio_clean();
    } else if(!strcmp(test,"abort") || !strcmp(test,"fail")) {
        if(*test=='f') audio_fail=audio_calls+84;
        script=*test=='f'?"46":"47.............q";
        assert(launch()==1 && !pair_leg && !gp_pending && !sync_error);
        check_audio_clean();
    } else check_enemy_pair(test,SUPER_TANK);
}
