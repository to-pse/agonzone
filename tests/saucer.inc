/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdlib.h>
#include <math.h>
static void disc_motion_test(void) {
    new_game();
    assert(saucer.rng==0x6b39 && battle.saucer==&saucer);
    for(unsigned i=0;i<512;i++) saucer_step(&saucer,&player,1999);
    assert(!saucer.state && !saucer.clock && saucer.rng==0x6b39);
    unsigned ranges=0;
    for(int k=0;k<256;k++) {
        Player p={.x=k&1?8192:-8192,.z=k&2?-8192:8192};
        saucer.timer=k;
        for(int i=0;i<4*(k+1)-1;i++) {
            saucer_step(&saucer,&p,100000);
            assert(!saucer.state);
        }
        saucer_step(&saucer,&p,100000);
        assert(saucer.state==SAUCER_FLY && saucer.timer<=127 && !saucer.clock);
        int x=saucer.x/32,z=saucer.z/32;
        assert(abs(x)<=8192 && abs(z)<=8192);
        double d=hypot(x-p.x,z-p.z);
        assert(fabs(d-768)<1 || fabs(d-1280)<1);
        ranges|=d>1000?2:1;
        saucer.x=p.x*32; saucer.z=p.z*32;
        saucer.vx=p.x>0?1:-1; saucer.timer=1;
        saucer_step(&saucer,&p,2000);
        assert(saucer.state==SAUCER_WAIT);
    }
    assert(ranges==3);
    new_game(); battle.radar=&radar; battle.sound=&sound_events;
    disc_place(0,240,0); enemy.mode=ENEMY_OFF;
    radar_move(0,0,8);
    assert(!radar.tracked && !radar.shown && !sound_events.events);
    assert(sight_form(&player,NULL)==RETICLE_NORMAL);
    /* A fixed sight line must not turn a rotating target into an aim lock. */
    enemy.mode=ENEMY_HOLD;
    radar_move(0,0,4);
    assert(sight_form(&player,&enemy.body)==RETICLE_NORMAL && radar.dx==enemy.body.x);
    disc_place(0,-512,0);
    saucer.control=COURSE_RANDOM;
    saucer.timer=1; saucer.vx=-128; saucer.vz=127;
    for(int i=0;i<8;i++) saucer_step(&saucer,&player,2000);
    assert(saucer.x==-512 && saucer.z==-512*32+508 && saucer.yaw==240);
    assert(saucer.rng!=SAUCER_SEED && saucer.timer<=127);
    disc_place(0,-2048,0);
    saucer_step(&saucer,&player,0);
    assert(saucer.state==SAUCER_FLY);
    saucer.vz=-1;
    saucer_step(&saucer,&player,0);
    assert(saucer.state==SAUCER_WAIT);
    /* No shot can alter the scripted respawns. Compare the three existing
     * random streams with and without a fourth independent stream. */
    static struct { uint16_t spawn,ai,sky; int x,z; } ref[512];
    for(int pass=0;pass<2;pass++) {
        new_game(); game.score=2000; battle.disabled=1;
        if(!pass) battle.saucer=NULL;
        for(unsigned i=0;i<512;i++) {
            if(i%80==10) battle.dead=PLAYER_DEAD;
            radar_move(0,1,i%9);
            bg_advance(i%9,1);
            if(pass) {
                assert(game.random==ref[i].spawn && enemy.ai.rng==ref[i].ai && volcano.rng==ref[i].sky);
                assert(player.x==ref[i].x && player.z==ref[i].z);
            } else {
                ref[i].spawn=game.random; ref[i].ai=enemy.ai.rng; ref[i].sky=volcano.rng;
                ref[i].x=player.x; ref[i].z=player.z;
            }
        }
    }
    assert(saucer.rng!=SAUCER_SEED);
    disc_place(0,240,1);
    battle.dead=PLAYER_DEAD; battle.glass=2;
    radar_move(0,0,2);
    assert(saucer.x==64 && game.state==RESPAWN);
    game.lives=0; battle.dead=PLAYER_DEAD;
    radar_move(0,0,1);
    assert(game.state==GAME_OVER && !saucer.state);
}

static void disc_setup(int x,int z) {
    new_game();
    enemy.mode=ENEMY_OFF;
    battle.sound=&sound_events;
    sound_events=(SoundEvents){0};
    disc_place(x,z,0);
}

static void disc_step(int fire,unsigned steps,const Obstacle *wall) {
    battle_play(&player,&shot,0,0,fire,steps,NULL,NULL,wall,!!wall,&impacts,&enemy,NULL,&battle);
}

static Projectile round_at(int x,int z,int direction) {
    return (Projectile){.x=x,.z=z,.active=1,.vz=direction*20*16384};
}

static void disc_shots_test(void) {
    /* Both muzzles enter halfway. The hostile shot wins, and the player's
     * shot can still fly in this very step. */
    disc_setup(0,72);
    enemy=(Enemy){.body={.z=163,.yaw=128},.phase=204,.mode=ENEMY_AI,
                  .ai={.age=1020,.target=128,.rng=8}};
    disc_step(1,1,NULL);
    assert(!game.score && shot.active && shot.z==44 && battle.incoming.impact==36);
    assert(saucer.state==SAUCER_FLASH && saucer.timer==16 && !saucer.yaw);
    for(unsigned n=1;n<=16;n++) {
        disc_setup(0,84); /* exact end of the player muzzle */
        game.score=10000;
        disc_step(1,n,NULL);
        assert(saucer.state==SAUCER_FLASH && saucer.timer==17-n && !saucer.yaw);
        assert(game.score==15000 && game.lives==4 && game.bonuses==1 && !battle.dead);
        assert(sound_events.events==(S_FIRE|S_DISINT|S_BONUS) && !impacts.live);
        assert(!shot.active && shot.impact==UNIT_IMPACT+1-n);
        sound_events.events=0;
        disc_step(1,0,NULL);
        assert(saucer.timer==17-n);
        shot=round_at(0,64,1);
        disc_step(1,16-n,NULL);
        assert(saucer.timer==1 && saucer.state==SAUCER_FLASH);
        disc_step(1,1,NULL);
        assert(shot.active && !sound_events.events && !saucer.state && game.score==15000);
    }
    disc_setup(0,78);
    enemy=(Enemy){.body={.z=200,.yaw=128},.phase=204,.mode=ENEMY_AI,
                  .ai={.age=1020,.target=128,.rng=8}};
    disc_step(0,1,NULL);
    assert(!saucer.yaw && battle.incoming.impact==36 && !game.score && !battle.dead);
    assert(sound_events.events==(S_HOSTILE|S_DISINT));
    for(int x=-61;x<=61;x++) {
        disc_setup(x,200);
        shot=round_at(0,156,1);
        disc_step(0,1,NULL);
        assert((saucer.state==SAUCER_FLASH)==(abs(x)<=60));
    }
    disc_setup(60,200);
    shot=round_at(0,155,1);
    disc_step(0,1,NULL);
    assert(shot.active); /* 60+25 > 84 */
    disc_setup(61,200);
    saucer.vx=-32;
    shot=round_at(0,156,1);
    disc_step(0,1,NULL);
    assert(game.score==5000 && saucer.x==60*32);
    for(int z=179;z<=181;z++) {
        Obstacle wall={0,z,HIGH_BOX};
        disc_setup(0,200);
        shot=round_at(0,130,1);
        disc_step(0,1,&wall);
        assert(impacts.live==(z<=180) && game.score==(z>180?5000:0));
    }
    /* Turret entry 156-6-10.5 = 139.5, compared to the moving Q5 disc. */
    for(int delta=-1;delta<=1;delta++) {
        disc_setup(0,200); saucer.z+=delta-16;
        enemy.mode=ENEMY_HOLD; enemy.body=(Player){.z=156};
        shot=round_at(0,130,1);
        disc_step(0,1,NULL);
        assert(game.score==(delta<0?5000:1000) && !!battle.dead==(delta>=0));
    }
    for(int delta=-1;delta<=1;delta++) {
        disc_setup(0,200);
        shot=round_at(0,130+delta,1);
        battle.incoming=round_at(0,270,-1);
        disc_step(0,1,NULL);
        assert(game.score==(delta>0?5000:0) && shot.active==(delta<=0));
        assert(battle.incoming.active==(delta>0) && !battle.dead && sound_events.events==S_DISINT);
    }
    disc_setup(0,200);
    Obstacle wall={0,185,HIGH_BOX};
    shot=round_at(0,130,1); battle.incoming=round_at(0,270,-1);
    disc_step(0,1,&wall);
    assert(!game.score && impacts.live && shot.impact==IMPACT_LIFE && battle.incoming.impact==36);
    disc_setup(0,200);
    game.score=10000;
    shot=round_at(0,130,1); battle.incoming=round_at(0,20,-1);
    disc_step(0,1,NULL);
    assert(game.score==15000 && game.lives==3 && battle.dead==PLAYER_DEAD);
    assert(sound_events.events==(S_BONUS|S_LOSS|S_DISINT));
    disc_setup(0,200);
    enemy.mode=ENEMY_HOLD; enemy.body=(Player){.z=100};
    shot=round_at(0,70,1); battle.incoming=round_at(0,270,-1);
    disc_step(0,1,NULL);
    assert(game.score==1000 && battle.dead==ENEMY_DEAD && sound_events.events==(S_KILL|S_DISINT));
}

static void disc_geometry_test(void) {
    uint8_t seen[17][17]={0};
    for(unsigned i=0;i<4;i++) for(unsigned j=0;j<8;j++) {
        int a=disc_runs[i][j],b=disc_runs[i][j+1];
        assert(a<17 && b<17 && a!=b && !seen[a][b]);
        seen[a][b]=seen[b][a]=1;
    }
    for(int i=0;i<8;i++) {
        assert(seen[i][(i+1)%8] && seen[i+8][8+(i+1)%8]);
        assert(seen[i][i+8] && seen[i+8][16]);
    }
    Point3 eye={0,45,0};
    unsigned cut=0,hidden=0;
    mode=FULL_P;
    assert(object_init());
    for(int k=0;k<256;k++) {
        uint8_t ref[390];
        for(int scene=0;scene<3;scene++) {
            disc_place(scene==2?k*10-1280:0,scene==1?k-128:512,0);
            saucer.yaw=k;
            MeshPoint end={0};
            unsigned n=0;
            for(int path=0;path<3;path++) {
                reset_scene(); mode=path?FULL_P:FULL;
                if(path==2) saucer_flash(&saucer);
                disc_frame=(TankFrame){0};
                if(path && !scene) {
                    const uint8_t *xy=ref+2+6*(k&1);
                    pen=(MeshPoint){coordinate(xy),coordinate(xy+2)};
                    pen_valid=1;
                }
                draw_saucer(&saucer,eye,0);
                assert(disc_frame.bytes==used && used<=390 && lines<=32 && transformed<=17);
                if(!scene) assert(lines==32 && transformed==17 && used==(!path?216:path==2?91:85));
                if(!path) {
                    end=pen;
                    n=used; memcpy(ref,cmd,n);
                    for(unsigned i=0;i<n;i+=6) {
                        assert(cmd[i]==25 && (cmd[i+1]==4 || cmd[i+1]==5));
                        assert(coordinate(cmd+i+2)<640 && coordinate(cmd+i+4)<480);
                    }
                    cut+=lines>0 && lines<32;
                    hidden+=!lines;
                } else {
                    expand_block(cmd,used);
                    assert(!n || same_xy(&pen,&end));
                    assert(effective_size==used+disc_saved && !pen_valid);
                    if(path==2 && n) {
                        assert(n+6==effective_size && !memcmp(effective,"\x12\0\3",3));
                        assert(!memcmp(effective+3,ref,n) && !memcmp(effective+n+3,"\x12\0\2",3));
                    } else assert(n==effective_size && !memcmp(effective,ref,n));
                }
            }
        }
    }
    assert(cut && hidden);
    object_release(1);
    geometry=1; mode=CPU;
    disc_place(0,240,0); saucer_flash(&saucer);
    for(unsigned i=0;i<222;i++) {
        reset_scene(); disc_frame=(TankFrame){0}; used=sizeof cmd-i;
        draw_saucer(&saucer,eye,0);
        flush();
        assert(!sync_error && chunk_count==2 && replay_size==sizeof cmd-i+222);
        assert(disc_frame.bytes==222 && !memcmp(replay+replay_size-3,"\x12\0\2",3));
    }
    for(int i=0;i<2;i++) {
        reset_scene(); disc_frame=(TankFrame){0};
        if(i) chunk_count=8; else replay_size=sizeof replay-221;
        draw_saucer(&saucer,eye,0); flush();
        assert(sync_error==REPLAY_LIMIT);
        sync_error=0;
    }
    geometry=0;
}

static void disc_sound_test(void) {
    assert(sound_init() && setup_wire==692 && sound_setup.channels==14);
    disc_frame.edges=1;
    disc_place(0,240,0);
    unsigned n=sound_frame(0);
    assert(n==30 && sound_wire[23]==9);
    assert(audio_packet(sound_wire,n) && !sound_frame(100));
    disc_frame.edges=0;
    n=sound_frame(101);
    assert(n==5 && sound_wire[3]==9 && sound_wire[4]==9);
    assert(audio_packet(sound_wire,n) && !sound_frame(102));
    sound_events.events=S_DISINT;
    n=sound_frame(103);
    assert(n==15 && sound_wire[3]==10 && audio_packet(sound_wire,n));
    disc_frame.edges=1;
    n=sound_frame(104);
    assert(n==15 && sound_wire[3]==10 && sound_wire[8]==9 && audio_packet(sound_wire,n));
    saucer_flash(&saucer);
    sound_events.events=S_FIRE|S_LOSS|S_BUMP|S_BONUS|S_DISINT;
    n=sound_frame(105);
    assert(n==80 && sound_wire[63]==9 && sound_wire[68]==10);
    assert(audio_packet(sound_wire,n) && __builtin_popcount(running_mask)==7);
    for(unsigned i=1;i<=16;i++) {
        saucer_step(&saucer,&player,game.score);
        assert(!sound_frame(105+2*i) && !(running_mask&(1u<<9)));
    }
    assert(notes[9]==2 && notes[10]==2 && !notes[6]);
    sound_release();
    check_audio_clean();
}

static void check_saucer(const char *test) {
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(!strcmp(test,"motion")) { disc_motion_test(); return; }
    if(!strcmp(test,"shots")) { disc_shots_test(); return; }
    if(!strcmp(test,"geometry")) { disc_geometry_test(); return; }
    if(!strcmp(test,"sound")) { disc_sound_test(); return; }
    if(!strcmp(test,"fail")) {
        audio_fail=81; /* saucer disintegration ADSR */
        script="06";
        assert(launch()==1 && !sound_setup.ready && !pair_leg);
        check_audio_clean();
        return;
    }
    if(!strcmp(test,"abort")) {
        script="07.............q";
        assert(launch()==1 && !pair_leg && !gp_pending && !sync_error);
        check_audio_clean();
        return;
    }
    if(!strcmp(test,"player") || !strcmp(test,"enemy") || !strcmp(test,"controls") || !strcmp(test,"mute")) {
        int controls=test[0]=='c',mute=test[0]=='m',own=test[0]=='p' || mute;
        if(controls) {
            disc_fixture('V');
            disc_input('p'); disc_preview_step(8,1,0);
            assert(player.yaw==16 && saucer.x==-320*32 && !saucer.yaw);
            disc_input(0); disc_input('P'); disc_preview_step(8,-1,0);
            assert(!player.yaw && saucer.x==-304*32 && saucer.yaw==240);
            saucer_flash(&saucer);
            disc_preview_step(16,0,0);
            for(unsigned i=0;i<119;i++) disc_preview_step(1,0,0);
            assert(!saucer.state);
            disc_preview_step(1,0,0);
            assert(saucer.state==SAUCER_FLY && saucer.x==-320*32);
        }
        script=controls?"0a.d.v.p..p..g.g.q":own?"01.    ..................q":"02.......................q";
        char *args[]={"az","--no-sound",option};
        assert(!(mute?az_main(option?3:2,args):launch()) && !gp_pending && !sd_writes);
        assert(saucer.state==SAUCER_FLY && disc_view.fixture=='V');
        if(controls) assert(object_inits==2 && notes[9] && !notes[10]);
        else {
            assert(game.score==(own?15000:10000) && game.lives==(own?4:3));
            assert(!battle.dead && !game.losses);
            if(mute) assert(!sound_setup.tried && !audio_calls);
            else {
                assert(notes[10]==1 && notes[8]==(unsigned)own && notes[2]==1 && !notes[3]);
                assert(notes[9]>=2);
            }
        }
        check_audio_clean();
        return;
    }
    assert(!strcmp(test,"p6") || !strcmp(test,"p7") || !strcmp(test,"r6") || !strcmp(test,"r7"));
    static char keys[2*PAIR_END+8];
    memset(keys,'.',sizeof keys);
    int toggle=test[0]=='r';
    keys[0]='0';
    if(toggle) keys[1]='G';
    keys[toggle+1]=test[1];
    script=keys;
    radar_run=1;
    assert(!launch() && pair_leg==2 && pair_disc && !pair_error && !gp_pending);
    assert(mode==(toggle?FULL:FULL_P) && pair_reverse==(unsigned)(test[1]=='7'));
    for(unsigned i=0;i<2;i++) {
        assert(pair_result[i].time.sent==radar_sent[i] && pair_result[i].time.logical==radar_logical[i]);
        assert(pair_result[i].steps==1024 && pair_result[i].time.flips==256);
    }
    check_audio_clean();
}
