/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static void rocket_at(int z,unsigned h) {
    msl_fixture('1');
    enemy.body.x=player.x=0;
    enemy.body.z=z;
    enemy.flight.height=h;
    battle.sound=&sound_events;
}

static void fly(unsigned n,int fire,const Obstacle *world,unsigned count) {
    battle_play(&player,&shot,0,0,fire,n,NULL,NULL,world,count,&impacts,&enemy,NULL,&battle);
}

static void missile_motion_test(void) {
    new_game();
    assert(!enemy.kind && waves.count==255 && waves.stage==1);
    game.score=9999;
    for(unsigned i=0;i<4;i++) {
        enemy.mode=ENEMY_OFF;
        battle.dead=ENEMY_DEAD;
        fly(1,0,NULL,0);
        if(!i) {
            assert(waves.rng==MISSILE_SEED && !enemy.kind);
            game.score=10000;
        } else if(i<3) assert(waves.last==(i==1?10:138) && !enemy.kind);
        else {
            assert(waves.last==109 && waves.rng==0x0781 && !waves.count && waves.stage==2);
            assert(enemy.kind==MISSILE && enemy.body.x==300 && enemy.body.z==1506);
            assert(enemy.flight.height==96 && enemy.flight.course==136);
        }
    }
    new_game();
    battle.disabled=1;
    for(unsigned i=0;i<383;i++) fly(8,0,NULL,0);
    fly(7,0,NULL,0);
    assert(!enemy.kind && waves.frame==255 && waves.clock==3 && waves.stage==3);
    shot_launch(&battle.incoming,&(Player){.z=112,.yaw=128},62);
    fly(1,0,NULL,0);
    assert(enemy.kind==MISSILE && !waves.count && waves.stage==4 && !waves.frame);
    assert(battle.incoming.active && battle.incoming.z==30 && game.random==0xa537);
    fly(2,0,NULL,0);
    assert(battle.dead==PLAYER_DEAD && game.lives==2 && !game.score);
    for(int side=-1;side<=1;side+=2) {
        new_game();
        player.z=side*WORLD_LIMIT;
        player.yaw=side==1?0:128;
        waves.stage=3; waves.clock=3; waves.frame=255;
        fly(1,0,NULL,0);
        assert(!enemy.kind && waves.count==255 && waves.stage==1);
        rocket_at(-8,0);
        enemy.body.z=-WORLD_LIMIT+7; player.z=-WORLD_LIMIT+480;
        waves.stage=side<0?2:4;
        fly(1,0,NULL,0);
        assert(enemy.kind==(side<0?MISSILE:TANK));
        rocket_at(-2039,0);
        waves.stage=side<0?2:4;
        fly(1,0,NULL,0);
        assert(enemy.body.z==-2047 && enemy.kind==MISSILE && !waves.count);
        enemy.body.z=-2040;
        fly(1,0,NULL,0);
        assert(enemy.kind==(side<0?MISSILE:TANK) && waves.count==(side<0));
    }
    static const int errors[]={-128,-4,-3,-1,0,1,2,3,127};
    static const int corrections[]={-1,-1,-2,-2,0,1,1,2,2};
    for(unsigned i=0;i<sizeof errors/sizeof *errors;i++) {
        rocket_at(512,96);
        waves.clock=3;
        enemy.flight.course=128-errors[i];
        player.yaw=enemy.flight.course+128;
        fly(1,0,NULL,0);
        assert(enemy.body.yaw==(uint8_t)(128-errors[i]+corrections[i]));
    }
    for(int d=-64;d<=64;d++) {
        rocket_at(512,96);
        waves.clock=3; player.yaw=128-d;
        fly(1,0,NULL,0);
        assert(enemy.flight.course==128+(abs(d)==64?0:d<0?-2:2));
    }
    for(unsigned i=0;i<32;i++) {
        rocket_at(1200,96);
        waves.count=1; waves.frame=i-1; waves.clock=3;
        fly(1,0,NULL,0);
        assert(enemy.flight.course==128 && enemy.body.yaw==((i&8)?128+i:128-i));
    }
    static const unsigned score[]={9999,10000,19999,20000,29999,30000,100000};
    static const unsigned limit[]={44,37,28,21,12,8,8};
    for(unsigned i=0;i<7;i++) for(unsigned extra=0;extra<2;extra++) {
        rocket_at((limit[i]+1)*16-1+extra,96);
        waves.clock=3; waves.count=1; game.score=score[i];
        fly(1,0,NULL,0);
        assert(enemy.body.yaw==128-extra);
    }
    for(unsigned type=0;type<3;type++) {
        const Obstacle o={0,256,type};
        rocket_at(256+64+(type==0?69:type==1?85:80),0);
        enemy.body.rx=13; enemy.body.rz=-99;
        fly(8,0,&o,1);
        int z=enemy.body.z;
        assert(enemy.flight.hop && !enemy.flight.height && !sound_events.events);
        assert(enemy.body.rx==13 && enemy.body.rz==-99 && z==256+8+(type==0?69:type==1?85:80));
        for(unsigned j=1;j<=12;j++) {
            fly(1,0,&o,1);
            assert(enemy.body.z==z && enemy.flight.height==j);
        }
        fly(8,0,&o,1);
        assert(enemy.body.z==z-64 && enemy.flight.height==12 && !enemy.body.x);
        for(int j=0;j<16;j++) fly(1,0,&o,1);
        assert(enemy.flight.height<12 && !sound_events.events);
    }
    /* Real landscape, contact, carry, respawn and different camera bundles. */
    for(unsigned fixture=0;fixture<2;fixture++) {
        Enemy ref={0}; Waves clock={0};
        for(unsigned batch=1;batch<=8;batch++) {
            msl_fixture(fixture?'2':'1');
            for(unsigned t=0;t<196;) {
                unsigned n=t+batch>196?196-t:batch;
                msl_step(0,0,0,0);
                msl_step(n,0,0,0);
                t+=n;
            }
            if(batch==1) { ref=enemy; clock=waves; }
            assert(!battle.dead && !memcmp(&enemy.body,&ref.body,sizeof ref.body));
            assert(!memcmp(&enemy.flight,&ref.flight,sizeof ref.flight) && waves.frame==clock.frame);
            msl_step(fixture?3:1,0,0,0);
            assert(battle.dead==3 && game.lives==2 && game.losses==1 && battle.glass==92);
            assert(battle.debris==96 && game.score==(fixture?35000u:0u));
            for(int j=0;j<12;j++) msl_step(8,0,0,0);
            assert(!enemy.kind && enemy.mode==ENEMY_AI && !battle.dead && waves.stage==1);
        }
        msl_fixture('V');
        for(int j=0;j<38;j++) msl_step(8,0,0,0);
        assert(enemy.kind==(fixture?TANK:MISSILE) && !battle.dead && !game.losses);
        if(!fixture) assert(waves.count==1 && waves.stage==2 && enemy.flight.height==96);
    }
}

static void missile_combat_test(void) {
    for(unsigned h=7;h<=9;h++) {
        rocket_at(47,h);
        fly(1,1,NULL,0);
        assert(battle.dead==(h==7?ENEMY_DEAD:h==8?3:0));
        assert(game.score==(h==7?2000u:0u) && game.lives==(h==8?2:3));
        assert(shot.active==(h!=7) && !impacts.live);
        if(h==7) assert(shot.impact==36 && enemy.body.z==47 && sound_events.events==(S_FIRE|S_MISSILE));
    }
    for(int x=23;x<=24;x++) {
        rocket_at(100,0);
        shot_launch(&shot,&(Player){.x=x,.z=62},24);
        player.yaw=64;
        fly(1,0,NULL,0);
        assert(shot.active==(x>23) && game.score==(x==23?2000u:0u));
    }
    for(int x=35;x<=36;x++) {
        rocket_at(100,0);
        enemy.body.yaw=64; enemy.mode=ENEMY_HOLD;
        shot_launch(&shot,&(Player){.x=x,.z=66},24);
        fly(1,0,NULL,0);
        assert(shot.active==(x>35));
    }
    rocket_at(78,8);
    radar_move(1,0,1);
    assert(player.z==6 && enemy.body.z==70 && battle.dead==3);
    /* Ram at 4/8. Projectile entry (68-23-z)/28. */
    for(int z=30;z<=32;z++) {
        rocket_at(68,0);
        shot_launch(&shot,&(Player){.z=z-24},24);
        fly(1,0,NULL,0);
        assert(battle.dead==(z<31?3:ENEMY_DEAD) && shot.active==(z<31));
        assert(game.score==(z<31?0u:2000u) && game.lives==(z<31?2:3));
        assert(sound_events.events==(z<31?S_RAM:S_MISSILE));
    }
    for(int bonus=0;bonus<2;bonus++) for(int delay=0;delay<2;delay++) {
        rocket_at(68,0);
        game.lives=1;
        game.score=bonus?95000:10000;
        game.bonuses=bonus;
        disc_place(0,108+delay*20,0);
        battle.saucer=&saucer;
        shot_launch(&shot,&(Player){.z=6},24);
        fly(1,0,NULL,0);
        if(delay) {
            assert(!game.lives && shot.active && battle.dead==3);
            fly(1,0,NULL,0);
        }
        assert(game.lives==1 && game.losses==1 && game.bonuses==bonus+1);
        assert(game.score==(bonus?100000u:15000u) && !shot.active && shot.impact==36);
        assert(sound_events.events==(S_RAM|S_BONUS|S_DISINT));
        for(int i=0;i<12;i++) fly(8,0,NULL,0);
        assert(!battle.dead && !enemy.kind && game.state!=GAME_OVER);
    }
    rocket_at(68,0);
    game.lives=1;
    shot_launch(&battle.incoming,&(Player){.z=80,.yaw=128},62);
    fly(1,0,NULL,0);
    assert(battle.dead==3 && game.losses==1 && !game.lives && (sound_events.events&S_LOSS));
    for(int i=0;i<12;i++) fly(8,0,NULL,0);
    assert(game.state==GAME_OVER);
    /* A stationary test target, box and disc all start at projectile Z=80. */
    for(int i=0;i<3;i++) {
        rocket_at(103,0);
        enemy.mode=ENEMY_HOLD;
        const Obstacle box={0,80+MESH_HALF,HIGH_BOX};
        disc_place(0,i==2?139:140,0);
        battle.saucer=&saucer;
        shot_launch(&shot,&(Player){.z=46},24);
        fly(1,0,&box,!i);
        assert(!shot.active && game.score==(!i?0u:i==1?2000u:5000u));
        assert(impacts.live==(!i) && (saucer.state==SAUCER_FLASH)==(i==2));
    }
    rocket_at(64,0);
    enemy.mode=ENEMY_HOLD;
    const Obstacle wall={0,45+MESH_HALF,HIGH_BOX};
    shot_launch(&shot,&(Player){.z=6},24);
    fly(1,0,&wall,1);
    assert(battle.dead==3 && impacts.live && !shot.active && !game.score);
    /* The other round wins the disc, exposing the player's later missile
     * hit in the same step. No second world scan or second award. */
    rocket_at(169,0);
    disc_place(0,200,0);
    battle.saucer=&saucer;
    shot=round_at(0,130,1);
    battle.incoming=round_at(0,263,-1);
    fly(1,0,NULL,0);
    assert(game.score==2000 && battle.dead==ENEMY_DEAD && saucer.state==SAUCER_FLASH);
    assert(shot.impact==36 && battle.incoming.impact==36 && sound_events.events==(S_DISINT|S_MISSILE));
    rocket_at(108,0);
    enemy.flight.hop=1;
    shot_launch(&shot,&(Player){.z=46},24);
    fly(1,0,NULL,0);
    assert(game.score==2000 && enemy.body.z==108 && enemy.flight.height==1);
    for(unsigned i=0;i<2;i++) {
        msl_fixture('4');
        msl_step(8,0,0,1);
        assert(game.score==(i?100000u:15000u) && game.lives==4+i && game.bonuses==i+1);
    }
}

static void missile_geometry_test(void) {
    uint8_t seen[21][21]={0};
    for(unsigned r=0;r<6;r++) {
        for(unsigned j=missile_breaks[r]+1;j<missile_breaks[r+1];j++) {
            unsigned a=missile_runs[j-1],b=missile_runs[j];
            assert(a<21 && b<21 && a!=b && !seen[a][b]);
            seen[a][b]=seen[b][a]=1;
        }
    }
    Point3 eye={0,45,0};
    unsigned clipped=0,hidden=0;
    rocket_at(512,0);
    mode=FULL_P;
    assert(object_init());
    for(int k=0;k<256;k++) for(unsigned scene=0;scene<4;scene++) {
        enemy.body.x=scene==2?10*k-1280:0;
        enemy.body.z=scene==1?k-128:512;
        enemy.body.yaw=k;
        enemy.flight.thrust=k&7;
        enemy.flight.height=scene==3?96:0;
        uint8_t ref[408];
        MeshPoint end={0};
        unsigned n=0;
        for(unsigned path=0;path<2;path++) {
            reset_scene();
            thrust_points=thrust_projected=0;
            tank_frame=(TankFrame){0};
            mode=path?FULL_P:FULL;
            if(path && !scene) {
                const uint8_t *xy=ref+2+6*(k&1);
                pen=(MeshPoint){coordinate(xy),coordinate(xy+2)};
                pen_valid=1;
            }
            draw_missile(eye,0);
            assert(!pen_valid && tank_frame.bytes==used && used<=408 && transformed<=25);
            assert(tank_frame.edges<=32 && thrust_points<=4 && lines==tank_frame.edges+thrust_points);
            if(!scene) assert(lines==36 && transformed==25 && used==(path?125:252) && thrust_points==4);
            if(scene==3) assert(thrust_points==4 && used==24);
            if(!path) {
                n=used;
                end=pen;
                memcpy(ref,cmd,n);
                for(unsigned j=0;j<n;j+=6) {
                    assert(cmd[j]==25 && (cmd[j+1]==4 || cmd[j+1]==5 || cmd[j+1]==0x45));
                    assert(coordinate(cmd+j+2)<640 && coordinate(cmd+j+4)<480);
                }
                clipped+=lines && lines<36;
                hidden+=!lines;
            } else {
                expand_block(cmd,used);
                assert(!tank_frame.edges || same_xy(&pen,&end));
                assert(n==used+missile_saved && n==effective_size && !memcmp(ref,effective,n));
            }
        }
    }
    assert(hidden && clipped);
    object_release(1);
    rocket_at(512,7);
    for(unsigned t=1;t<=96;t++) {
        reset_scene(); battle.debris=t;
        draw_debris(eye,0);
        assert(lines==18 && transformed==18 && used<=144);
    }
    geometry=1; mode=CPU;
    for(unsigned j=0;j<252;j++) {
        reset_scene(); used=sizeof cmd-j;
        thrust_points=thrust_projected=0;
        draw_missile(eye,0); flush();
        assert(!sync_error && chunk_count==2 && replay_size==sizeof cmd-j+252 && tank_frame.bytes==252);
    }
    for(int j=0;j<2;j++) {
        reset_scene();
        if(j) chunk_count=8; else replay_size=sizeof replay-251;
        draw_missile(eye,0); flush();
        assert(sync_error==REPLAY_LIMIT);
        sync_error=0;
    }
    geometry=0;
}

/* Consecutive SETs share live aliases. Compare against direct PLOTs with
 * either enemy, both saucer colours and splits throughout the sequence. */
static void flight_programs(void) {
    const Point3 eye={0,45,0};
    mode=FULL;
    length[MISSILE_BODY-OBJ_FIRST]=7;
    select_mode(FULL_P);
    assert(mode==FULL && object_failed==MISSILE_BODY && length[MISSILE_BODY-OBJ_FIRST]==7);
    assert(!live && !tank_live && !bg_live && !radar_live);
    length[MISSILE_BODY-OBJ_FIRST]=object_failed=0;
    tank_short=DISC_BODY-OBJ_FIRST;
    select_mode(FULL_P);
    assert(mode==FULL && object_failed==DISC_BODY && !live && !tank_live && !bg_live && !radar_live);
    tank_short=object_failed=init_wire=0;
    select_mode(FULL_P);
    assert(mode==FULL_P && tank_live==MODEL_IDS && init_wire==INITIAL_BYTES+RADAR_BYTES+BG_BYTES+MODEL_SETUP);
    geometry=1;
    for(unsigned j=0;j<320;j++) {
        unsigned rocket=j&1,flash=(j>>1)&1;
        enemy=(Enemy){.kind=rocket?MISSILE:TANK,.body={.z=512,.yaw=128}};
        enemy.flight.thrust=(j>>2)&7;
        disc_place(-92,320,0);
        saucer.yaw=j;
        if(flash) saucer_flash(&saucer);
        unsigned size=0,l=0,v=0;
        for(unsigned pass=0;pass<2;pass++) {
            reset_scene(); mode=pass?FULL_P:FULL;
            tank_frame=disc_frame=(TankFrame){0};
            thrust_points=thrust_projected=0;
            /* Leave j bytes free, or keep the entire sequence together. */
            if(j<300) while(used<sizeof cmd-j) emit(16);
            mesh_offsets(offsets,0);
            object((Point3){120,0,500},HIGH_BOX,eye,0);
            if(rocket) draw_missile(eye,0); else draw_tank(eye,0);
            draw_saucer(&saucer,eye,0);
            assert(!pen_valid);
            object((Point3){-120,0,500},PYRAMID,eye,0);
            flush();
            if(!pass) {
                size=uart_size; l=lines; v=transformed;
                memcpy(resident,uart,size);
            } else {
                assert(boxes==1 && pyramids==1 && disc_saved==131);
                assert(rocket?missile_saved==127 && !tank_saved:tank_saved && !missile_saved);
                assert(size==effective_size && !memcmp(resident,effective,size));
                assert(lines==l && transformed==v && !sync_error);
                assert(size==uart_size+47+23+tank_saved+missile_saved+disc_saved);
            }
        }
    }
    /* Each run forces a MOVE, even when the incoming pen and every
     * projected point coincide. Reject any off-screen or near point. */
    for(unsigned disc=0;disc<2;disc++) {
        unsigned count=disc?17:21;
        MeshPoint p[21]={{0}};
        uint8_t codes[21]={0};
        for(unsigned i=0;i<count;i++) {
            reset_scene(); codes[i]=i%2?16:1;
            assert(!emit_flight(p,codes,count,disc) && !used && !lines && !uart_size);
            codes[i]=0;
        }
        reset_scene(); pen=p[0]; pen_valid=1;
        assert(emit_flight(p,codes,count,0));
        expand_block(cmd,used);
        assert(effective_size==(disc?216:228));
        unsigned moves=0;
        for(unsigned i=0;i<effective_size;i+=6) {
            assert(effective[i]==25 && !memcmp(effective+i+2,"\0\0\0\0",4));
            moves+=effective[i+1]==4;
        }
        assert(moves==(disc?4:6));
    }
    geometry=phase=0; select_mode(FULL);
    assert(!live && !tank_live && !bg_live && !radar_live);
}

static void missile_sound_test(void) {
    assert(sound_init() && setup_wire==692 && sound_setup.channels==14);
    rocket_at(1536,96);
    unsigned n=sound_frame(0);
    assert(n==40 && sound.buzz==2 && audio_packet(sound_wire,n));
    for(int d=2048;d>=0;d--) {
        enemy.body.z=-d;
        int old=sound.buzz,level=d>=1920?0:(15-d/128+1)/2;
        n=sound_frame(1);
        assert(sound.buzz==level && n==(old==level?0u:!level?10u:!old?20u:12u));
        if(n) assert(audio_packet(sound_wire,n));
        assert(!sound_frame(2));
    }
    for(int ram=0;ram<2;ram++) {
        enemy.mode=ENEMY_OFF;
        sound_events.events=(ram?S_RAM:S_MISSILE)|S_COVER;
        n=sound_frame(1000*ram+10);
        assert(n==25 && word_le(sound_wire+23)==(ram?732:151));
        assert(audio_packet(sound_wire,n) && !sound.buzz && !notes[3]);
        enemy.mode=ENEMY_AI;
        n=sound_frame(1000*ram+200);
        assert(n==25 && audio_packet(sound_wire,n));
    }
    enemy.kind=TANK;
    sound_events.events=S_RAM|S_LOSS;
    n=sound_frame(2000);
    assert(n==25 && audio_packet(sound_wire,n) && notes[3]==1 && notes[13]==2 && !sound.buzz);
    sound_stop();
    /* Force all replacements together, even though a fresh motor start
     * normally finds the other groups empty. */
    sound.contact=5; sound.message=6; sound.disc=FLIGHT; sound.crash=1;
    enemy.kind=MISSILE;
    sound_events.events=S_FIRE|S_LOSS|S_BUMP|S_BONUS|S_DISINT;
    n=sound_frame(3000);
    assert(n==135 && n<=sizeof sound_wire && audio_packet(sound_wire,n));
    assert(__builtin_popcount(running_mask)==9);
    sound_release();
    check_audio_clean();
}

static void check_enemy_pair(const char *test,unsigned kind);

static void check_missile(const char *test) {
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(!strcmp(test,"motion")) { missile_motion_test(); return; }
    if(!strcmp(test,"combat")) { missile_combat_test(); return; }
    if(!strcmp(test,"geometry")) { missile_geometry_test(); return; }
    if(!strcmp(test,"programs")) { flight_programs(); return; }
    if(!strcmp(test,"sound")) { missile_sound_test(); return; }
    if(!strcmp(test,"controls")) {
        for(int i=0;i<6;i++) {
            msl_fixture('B');
            assert(player.x==(i%3==2?420:0) && player.z==(i%3==2?420:i%3==1?-600:120));
            assert(enemy.body.z==player.z+480 && enemy.flight.height==(i<3?0:16));
        }
        static const int levels[]={8,6,2,0,6};
        for(unsigned i=0;i<5;i++) {
            msl_fixture('T');
            msl_step(8,0,0,0);
            assert(missile_level()==(unsigned)levels[i] && !battle.dead);
        }
        msl_fixture('1');
        msl_input('U'); msl_input('P');
        msl_step(8,1,1,1);
        assert(!player.yaw && !shot.active && enemy.body.z==1536 && saucer.x==40*32);
        msl_input(0); msl_input('p');
        for(int i=0;i<10;i++) msl_step(8,0,0,0);
        assert(volcano.slot[0].ttl && saucer.x==120*32 && enemy.body.z==896);
        script="31.2.b.v.t.u.p..p.g.g.u.4.    ....q";
        assert(!launch() && !gp_pending && !sd_writes && object_inits==2);
        assert(game.score==15000 && game.lives==4 && notes[13]==1 && notes[8]==1 && !notes[3]);
        check_audio_clean();
        return;
    }
    if(!strcmp(test,"abort")) {
        script="37.............q";
        assert(launch()==1 && !pair_leg && !gp_pending && !sync_error);
        check_audio_clean();
        return;
    }
    if(!strcmp(test,"fail")) {
        for(unsigned i=60;i<=84;i++) {
            if(i>74 && i<82) continue;
            memset(&sound_setup,0,sizeof sound_setup);
            audio_fail=audio_calls+i;
            assert(!sound_init() && !sound_setup.ready);
            check_audio_clean();
        }
        audio_fail=audio_calls+84;
        script="36";
        assert(launch()==1 && !pair_leg && !sound_setup.ready);
        check_audio_clean();
        return;
    }
    check_enemy_pair(test,MISSILE);
}

static void check_enemy_pair(const char *test,unsigned kind) {
    assert(!strcmp(test,"p6") || !strcmp(test,"p7") || !strcmp(test,"r6") || !strcmp(test,"r7"));
    static char keys[2*PAIR_END+8];
    memset(keys,'.',sizeof keys);
    int toggle=test[0]=='r';
    keys[0]=kind==SUPER_TANK?'4':'3';
    if(toggle) keys[1]='G';
    keys[toggle+1]=test[1];
    script=keys;
    radar_run=1;
    assert(!launch() && pair_leg==2 && pair_kind==kind && !pair_error && !gp_pending);
    assert(mode==(toggle?FULL:FULL_P) && pair_reverse==(unsigned)(test[1]=='7'));
    for(unsigned i=0;i<2;i++) {
        assert(pair_result[i].time.sent==radar_sent[i] && pair_result[i].time.logical==radar_logical[i]);
        assert(pair_result[i].steps==1024 && pair_result[i].time.flips==256);
    }
    check_audio_clean();
}
