/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static void world_repeat(void) {
    static uint32_t ref[4801];
    object_routes();
    for(int pass=0;pass<=20;pass++) {
        world_defaults();
        seeded_game(42);
        battle.radar=&radar;
        if(pass&1) battle.sound=&sound_events;
        battle.disabled=1;
        game.score=12000;
        wld.range=pass%5; wld.fade=pass/5%2;
        mode=pass%2?FULL:FULL_P;
        widescreen=pass/10%2;
        for(unsigned t=0;t<4800;) {
            unsigned n=pass?1+(pass+t/29)%8:1;
            if(n>48-t%48) n=48-t%48;
            int drive=t/48%5==4?-1:1,turn=t/48%3==2?1:0,fire=t/48%4==2;
            if(pass) {
                world_cell(&terrain,11+t%7,-6);
                battle_play(&player,&shot,0,0,0,0,NULL,NULL,NULL,0,&impacts,&enemy,NULL,&battle);
            }
            battle_play(&player,&shot,drive,turn,fire,n,NULL,NULL,NULL,0,&impacts,&enemy,NULL,&battle);
            bg_advance(n,1);
            t+=n;
            if(pass && !(t%48)) {
                reset_scene();
                mesh_offsets(offsets,player.yaw);
                draw_world((Point3){player.x,45,player.z},player.yaw);
            }
            uint32_t state=world_digest();
            if(!pass) ref[t]=state; else assert(ref[t]==state);
        }
        assert(terrain.changes && !sync_error && !sd_writes);
    }
    printf("world 0..8: %08x\n",ref[4800]);
    seeded_game(42);
    uint16_t brain=terrain.brain,spawn=terrain.opponent,ai=enemy.ai.rng;
    uint16_t life=game.random,missile=waves.rng,disc=saucer.rng;
    for(unsigned i=0;i<500;i++) bg_random();
    assert(brain==terrain.brain && spawn==terrain.opponent && life==game.random);
    assert(ai==enemy.ai.rng && disc==saucer.rng && missile==waves.rng);
    uint16_t lava=volcano.rng;
    terrain.opponent++;
    world_opponent(&terrain,&enemy,&player);
    assert(life==game.random && disc==saucer.rng && missile==waves.rng && lava==volcano.rng);
    ai=enemy.ai.rng;
    seeded_game(42);
    world_opponent(&terrain,&enemy,&player);
    assert(ai==enemy.ai.rng);

    /* A folded zero is normalized at derivation, never during a draw. */
    assert(world_stream(9428,2)==1); /* world_mix yields 0xa048a048 */
    volcano.rng=0;
    assert(!bg_random() && !volcano.rng);
}

static unsigned world_image(void) {
    reset_scene();
    Point3 eye={player.x,45,player.z};
    mesh_offsets(offsets,0);
    draw_world(eye,0);
    if(battle.debris) draw_debris(eye,0); else draw_missile(eye,0);
    draw_shot(&shot,eye,0); draw_shot(&battle.incoming,eye,0);
    draw_saucer(&saucer,eye,0);
    draw_impact(&impacts.slots[0],eye,0);
    assert(!sync_error && used && !bytes);
    return used;
}

/* The same sparse scene must produce the same ordered commands at every
 * physical seam. The last centre is exactly at radius 1500 for eye.z=0. */
static void world_ring_order(void) {
    uint8_t ref[sizeof cmd];
    world_defaults();
    mesh_offsets(offsets,0);
    for(int z=0;z<=240;z+=240) {
        Point3 eye={0,45,z};
        reset_scene();
        object_mesh((Point3){-608,0,1087},HIGH_BOX,eye,0,256);
        object_mesh((Point3){607,0,832},PYRAMID,eye,0,256);
        if(z) object_mesh((Point3){0,0,1500},LOW_BOX,eye,0,256);
        unsigned n=used;
        assert(n && !bytes && !sync_error);
        memcpy(ref,cmd,n);
        for(int iz=0;iz<RING;iz++) for(int ix=0;ix<RING;ix++) {
            memset(terrain.ring,EMPTY_CELL,sizeof terrain.ring);
            terrain.x.head=ix; terrain.z.head=iz;
            Cell *row=terrain.ring[(iz+2)%RING];
            row[(ix+RING-1)%RING]=(Cell){-128,127,HIGH_BOX};
            row[(ix+1)%RING]=(Cell){127,-128,PYRAMID};
            terrain.ring[(iz+3)%RING][ix]=(Cell){0,60,LOW_BOX};
            reset_scene();
            draw_world(eye,0);
            assert(!sync_error && !bytes && used==n && !memcmp(cmd,ref,n));
        }
    }
}

static void world_geometry(void) {
    mode=FULL;
    world_ring_order();
    for(int kind=0;kind<3;kind++) for(int range=0;range<5;range++) for(int fade=0;fade<2;fade++) {
        static uint8_t ref[sizeof cmd];
        world_defaults();
        wld.range=range; wld.fade=fade; wld.objects=kind;
        world_fixture('3');
        /* Freeze the scene; the single real step changes only its origin
         * and timers. Reproduce the same timers in the reference image. */
        player.z=337;
        enemy.mode=kind==2?ENEMY_OFF:ENEMY_HOLD;
        saucer.control=COURSE_PAUSED;
        battle.radar=&radar;
        shot.vx=shot.vz=battle.incoming.vx=battle.incoming.vz=0;
        if(kind==2) battle.debris--;
        if(kind==1) saucer.timer--;
        impacts.slots[0].left--;
        unsigned n=world_image();
        memcpy(ref,cmd,n);
        if(kind==2) battle.debris++;
        if(kind==1) saucer.timer++;
        impacts.slots[0].left++;
        battle_play(&player,&shot,0,0,0,1,NULL,NULL,NULL,0,&impacts,&enemy,NULL,&battle);
        assert(terrain.changes==1 && n==world_image() && !memcmp(ref,cmd,n));
    }
    for(int kind=0;kind<2;kind++) for(int d=TANK_FADE;d<=TANK_FAR;d++) {
        enemy.kind=kind?SUPER_TANK:TANK;
        enemy.body=(Player){.z=d};
        reset_scene(); draw_tank((Point3){0,45,0},0);
        if(d==TANK_FADE) assert(lines==40);
        if(d==TANK_FAR) assert(!lines && !used);
    }
}

static void world_controls(void) {
    world_defaults();
    world_fixture('2');
    while(!wld.paused) world_step(8,0,0,0);
    assert(terrain.changes==102 && !player.z && player.x==240);
    for(unsigned j=0;j<3;j++) {
        world_fixture('B');
        while(!wld.paused) world_step(8,0,0,0);
        if(j<2) assert(wld.hits && world_clear(&terrain,&player,20,NULL));
        else assert(impacts.live && shot.distance==1547 && impacts.slots[0].point.z2/2-player.z==2039);
    }
    for(unsigned j=0;j<4;j++) {
        world_fixture('4');
        world_step(8,0,0,0); world_step(8,0,0,0);
        assert(terrain.returns==1 && enemy.kind==(j&1?SUPER_TANK:TANK));
        world_step(8,0,0,0); world_step(8,0,0,0);
        assert(wld.paused && enemy.kind==MISSILE);
    }
    for(unsigned j=0;j<3;j++) {
        world_fixture('5');
        while(!wld.paused) world_step(8,0,0,0);
        if(j==2) assert(!terrain.x.field && !terrain.x.index);
    }
    script="Ww.1.2.b.3.4.5.v.f.t.p.g.g.q";
    assert(!launch() && !sd_writes && !gp_pending && object_inits==2);
    assert(wld.range==3 && wld.fade && wld.profile==1);
    check_audio_clean();
}

static void world_options(void) {
    char *bad[]={"--seed=","--seed=0","--seed=65536","--seed=999999999999999999",
                 "--seed=-1","--seed=+1","--seed=0x10","--seed= 1","--seed=1 ","--seed=1x","--seed"};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
        char *args[]={"az",bad[i],"--seed=42",NULL};
        assert(az_main(3,args)==1 && !frame && !object_inits);
    }
    char *args[]={"az","--seed=1","--aspect=16:9","--seed=65535","--seed=00000000042",NULL};
    menu_case=1;
    assert(!az_main(5,args) && widescreen && fixed_seed==42 && terrain.seed==42 && !games_started);
    menu_case=0;
    play_start();
    uint32_t first=world_digest();
    game.score=500000; game.state=GAME_OVER;
    static char keys[152];
    memset(keys,'.',sizeof keys); keys[125]='Q'; script=keys;
    frame=0; mode=FULL;
    unsigned before=score_frames;
    assert(post_game()=='Q' && !sd_writes && score_frames==before+1);
    play_start();
    assert(first==world_digest());
    fixed_seed=0;
    play_start();
    unsigned a=terrain.seed;
    play_start();
    assert(a && terrain.seed && a!=terrain.seed && games_started==2);

    /* Next sample and start counter are both 1: the mix input is zero. */
    clock_ticks=UINT32_MAX;
    games_started=0;
    previous_seed=65535;
    play_start();
    assert(terrain.seed==1 && previous_seed==1 && games_started==1);
}

static void check_world(const char *test) {
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(!strcmp(test,"repeat")) { world_repeat(); return; }
    if(!strcmp(test,"geometry")) { world_geometry(); return; }
    if(!strcmp(test,"controls")) { world_controls(); return; }
    if(!strcmp(test,"options")) { world_options(); return; }
    if(!strcmp(test,"abort")) {
        script="W7..............q";
        assert(launch()==1 && !pair_leg && !gp_pending && !sync_error);
        return;
    }
    assert(strlen(test)>=4 && strlen(test)<=5 && strchr("pr",test[0]) && strchr("67",test[1]));
    assert(strchr("ABC",test[2]) && strchr("12345",test[3]));
    static char keys[2*PAIR_END+32];
    memset(keys,'.',sizeof keys);
    unsigned n=0;
    keys[n++]='W';
    if(test[0]=='r') keys[n++]='G';
    for(int i='A';i<test[2];i++) { keys[n++]='T'; n++; }
    for(int i=(test[3]-'1'+3)%5;i;i--) { keys[n++]='V'; n++; }
    if(test[4]=='f') keys[n++]='F';
    keys[n]=test[1];
    script=keys;
    radar_run=1;
    int result=launch();
    assert(!result && pair_leg==2 && pair_wld && !pair_error && !gp_pending);
    assert(mode==(test[0]=='r'?FULL:FULL_P) && pair_reverse==(unsigned)(test[1]=='7'));
    assert(wld.profile==test[2]-'A' && wld.range==test[3]-'1' && wld.fade==(test[4]=='f'));
    for(unsigned i=0;i<2;i++) {
        assert(pair_result[i].time.sent==radar_sent[i] && pair_result[i].time.logical==radar_logical[i]);
        assert(pair_result[i].steps==1024 && pair_result[i].time.flips==256);
    }
    check_audio_clean();
}
