/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static AutoPlayer driver;
static void auto_setup(unsigned seed) {
    seeded_game(seed);
    driver=(AutoPlayer){.helm.ai.rng=world_stream(seed,8)};
    battle.controller=&driver;
    battle.radar=&radar;
}

static void auto_batch(Control c,unsigned n) {
    battle_play(&player,&shot,c.drive,c.turn,c.fire,n,NULL,NULL,NULL,0,&impacts,&enemy,NULL,&battle);
    bg_advance(game.state==GAME_OVER?terrain.final_step:n,1);
}

static void auto_disc_setup(int x,int z) {
    auto_setup(42);
    enemy.mode=ENEMY_OFF;
    saucer=(Saucer){.x=x*32,.z=z*32,.state=SAUCER_FLY,.control=COURSE_PAUSED};
}

static void auto_disc_cases(void) {
    for(int side=-1;side<=1;side+=2) {
        for(int angle=21;angle<=22;angle++) {
            int x=sin_q14(angle)/32,z=sin_q14(angle+64)/32;
            assert(enemy_bearing(x,z,0)==angle);
            auto_disc_setup(side*x,z);
            auto_batch((Control){0},1);
            assert((driver.helm.phase==59)==(angle==21));
        }
        auto_disc_setup(side*80,320);
        for(int i=0;i<32 && !game.score;i++) auto_batch((Control){0},1);
        assert(game.score==5000 && saucer.state==SAUCER_FLASH);
    }
    for(int d=1199;d<=1200;d++) {
        auto_disc_setup(160,d-60);
        auto_batch((Control){0},1);
        assert((driver.helm.phase==59)==(d==1199));
    }
    for(int i=0;i<4;i++) {
        auto_disc_setup(120,400);
        auto_batch((Control){0},1);
        assert(driver.helm.phase==59);
        if(i==0) enemy=(Enemy){.mode=ENEMY_HOLD,.kind=MISSILE,.body={.z=160},
                               .flight={.height=RAM_HEIGHT}};
        if(i==1) enemy=(Enemy){.mode=ENEMY_HOLD,.body={.x=-160,.z=300}};
        if(i==2) saucer.state=SAUCER_WAIT;
        if(i==3) battle.incoming=(Projectile){.active=1,.x=400,.z=400};
        auto_batch((Control){0},1);
        assert(driver.helm.phase!=58 && !driver.input.fire);
        if(!i) assert(driver.input.drive==-1);
    }
    /* Keep a moving target just out of reach, including past timeout. */
    auto_disc_setup(0,0);
    battle.world=NULL;
    driver.helm.drive=1;
    for(int i=0;i<82;i++) {
        uint8_t angle=player.yaw+8;
        saucer.x=player.x*32+sin_q14(angle);
        saucer.z=player.z*32+sin_q14(angle+64);
        auto_batch((Control){0},1);
        assert(!driver.input.fire);
        if(i<60) assert(driver.helm.phase==59u-i);
        else assert(driver.helm.phase<16);
    }
    auto_disc_setup(120,400);
    automation(1);
    auto_batch((Control){0},1);
    assert(arcade.driver.helm.phase==59);
    automation(0);
    auto_batch((Control){.turn=-1},1);
    assert(!battle.controller && !player.yaw);
}

static void auto_cases(void) {
    auto_disc_cases();
    /* No forced pose changes at the wrap, nor oscillation around odd yaw. */
    for(unsigned i=0;i<4;i++) {
        auto_setup(42);
        enemy.mode=ENEMY_OFF;
        driver.helm.phase=8;
        driver.helm.ai.target=(uint8_t[]){255,1,254,128}[i];
        auto_batch((Control){0},1);
        assert(player.yaw==(i<2?0:254));
        if(i<3) {
            auto_batch((Control){0},7);
            assert(player.yaw==(i<2?0:254));
        }
    }
    /* A small correction keeps forward drive. After a pivot, resume
     * only once the remaining error is within two turn steps. */
    auto_setup(42);
    enemy.mode=ENEMY_OFF;
    driver.helm.phase=16;
    auto_batch((Control){0},1);
    driver.helm.ai.target=12;
    for(unsigned i=0;i<6;i++) {
        auto_batch((Control){0},1);
        assert(driver.input.drive==1 && driver.input.turn==1);
    }
    driver.helm.ai.target=32;
    auto_batch((Control){0},8);
    assert(!driver.input.drive && player.yaw==28);
    auto_batch((Control){0},1);
    assert(driver.input.drive==1 && player.yaw==30);
    /* A firing opportunity supersedes an old offset. Minor corrections
     * can wait while the round is in flight. */
    auto_setup(42);
    enemy=(Enemy){.body={.z=600},.mode=ENEMY_HOLD};
    driver.helm.phase=8;
    driver.helm.ai.target=64;
    auto_batch((Control){0},1);
    assert(driver.input.fire && !driver.input.turn && shot.active);
    enemy.body.x=30;
    auto_batch((Control){0},4);
    assert(!player.yaw && driver.input.drive==1);
    /* Encounters are set up in a clear central cell. */
    for(unsigned kind=0;kind<3;kind++) {
        auto_setup(42);
        enemy=(Enemy){.body={.z=160},.kind=kind,.mode=ENEMY_HOLD};
        driver.helm.phase=8;
        driver.helm.ai.target=1;
        if(kind==MISSILE) enemy.flight.height=RAM_HEIGHT;
        auto_batch((Control){0},1);
        if(kind==MISSILE) {
            assert(!shot_busy(&shot) && driver.helm.ai.reverse);
            enemy.flight.height--;
            auto_batch((Control){0},4);
            assert(shot.active);
        } else {
            assert(shot.active && !player.yaw && driver.input.drive==1);
            auto_batch((Control){0},7);
            assert(battle.dead&ENEMY_DEAD);
        }
    }
    auto_setup(42);
    enemy.mode=ENEMY_OFF;
    saucer=(Saucer){.z=220*32,.state=SAUCER_FLY,.control=COURSE_PAUSED};
    auto_batch((Control){0},1);
    assert(shot.active && driver.input.fire);
    auto_setup(42);
    enemy=(Enemy){.mode=ENEMY_HOLD,.body={.z=TANK_GAP}};
    driver.helm.phase=80;
    shot.impact=32;
    for(int i=0;i<2;i++) auto_batch((Control){0},8);
    assert(driver.helm.ai.reverse && driver.helm.phase==64 && !player.z);
    int side=driver.helm.ai.reverse;
    enemy.mode=ENEMY_OFF;
    terrain.ring[terrain.z.head][terrain.x.head]=(Cell){0,-60,HIGH_BOX};
    for(unsigned i=0;i<8;i++) {
        auto_batch((Control){0},1);
        assert(driver.input.drive==-1);
    }
    assert(!player.z && driver.helm.phase==56 && driver.helm.ai.reverse==side);
    for(int i=0;i<7;i++) auto_batch((Control){0},8);
    assert(driver.helm.phase==40);
    /* Continuous reverse can slide past the first box. Put the retry
     * contact ahead of the actual exit position. */
    terrain.ring[terrain.z.head][terrain.x.head]=(Cell){player.x,player.z+60,HIGH_BOX};
    auto_batch((Control){0},1);
    assert(driver.helm.phase==96 && driver.helm.ai.reverse==side);
    auto_setup(42);
    enemy=(Enemy){.mode=ENEMY_HOLD,.body={.z=200}};
    terrain.ring[terrain.z.head][terrain.x.head]=(Cell){0,100,HIGH_BOX};
    driver.helm.phase=80;
    auto_batch((Control){0},2);
    assert(driver.cover && shot.impact);
    auto_batch((Control){0},3);
    assert(!driver.cover && driver.input.turn && !driver.input.fire);
    for(unsigned kind=0;kind<3;kind++) {
        auto_setup(42);
        enemy.mode=ENEMY_OFF;
        terrain.ring[terrain.z.head][terrain.x.head]=(Cell){0,60,kind};
        driver.helm.phase=20;
        auto_batch((Control){0},1);
        assert(driver.helm.ai.reverse && driver.helm.phase==64 && !player.z);
        for(unsigned j=0;j<8;j++) auto_batch((Control){0},8);
        assert(!driver.helm.ai.reverse && driver.helm.phase==40);
        /* Sustained reverse crosses the recenter threshold. */
        assert(player.z+(terrain.z.index-2)*CELL < -RECENTER);
    }
}

static void auto_routes(void) {
    static const unsigned seeds[]={42,1,65535};
    for(unsigned i=0;i<3;i++) {
        unsigned shots=0,turns=0,moves=0,t=0;
        auto_setup(seeds[i]);
        while(t<36000 && game.state!=GAME_OVER) {
            auto_batch((Control){0},1);
            if(t<1800) {
                shots+=driver.input.fire;
                turns+=!!driver.input.turn;
                moves+=!!driver.input.drive;
            }
            t++;
        }
        printf("demo=%u shots=%u turns=%u moves=%u game=%u lives=%u\n",
               seeds[i],shots,turns,moves,t,game.lives);
        assert(shots && turns && moves);
    }
}

static void auto_replay(void) {
    enum { LENGTH=36000 };
    static Control input[LENGTH];
    static uint32_t hashes[LENGTH];
    unsigned games=0,shots=0,back=0,travel=0,turns=0,worst=0,stuck=0;
    object_routes();
    for(unsigned seed=1;seed<=32;seed++) {
        unsigned peak=0,wall=0,moves=0,changes=0,kills=0,losses=0;
        int direction=0;
        for(unsigned pass=0;pass<3;pass++) {
            unsigned spin=0,blocked=0;
            mode=pass?FULL_P:FULL;
            widescreen=pass==2;
            for(unsigned t=0;t<LENGTH;) {
                if(!t || game.state==GAME_OVER) {
                    auto_setup(seed);
                    if(pass==1) battle.controller=NULL;
                    if(pass==2) battle.sound=&sound_events;
                    if(!pass) games++;
                    blocked=spin=0;
                    direction=0;
                }
                unsigned n=pass==2?1+t/31%8:1;
                if(t+n>LENGTH) n=LENGTH-t;
                int x=player.x,z=player.z;
                unsigned dead=battle.dead;
                if(pass==2) auto_batch((Control){0},0);
                auto_batch(pass==1?input[t]:(Control){0},n);
                if(game.state==GAME_OVER) n=terrain.final_step;
                if(!pass) {
                    Control c=input[t]=driver.input;
                    hashes[t]=world_digest();
                    if(c.drive || battle.dead || game.state==RESPAWN) spin=0;
                    else if(c.turn) spin++;
                    if(c.drive>0 && player.x==x && player.z==z) blocked++; else blocked=0;
                    if(spin>worst) worst=spin;
                    if(blocked>stuck) stuck=blocked;
                    if(spin>peak) peak=spin;
                    if(blocked>wall) wall=blocked;
                    if(c.drive && (player.x!=x || player.z!=z)) moves++;
                    if(c.turn && c.turn!=direction) { changes++; direction=c.turn; }
                    kills+=!!(battle.dead&~dead&ENEMY_DEAD);
                    losses+=!!(battle.dead&~dead&PLAYER_DEAD);
                    if(spin>60 || blocked>16)
                        fprintf(stderr,"seed=%u step=%u spin=%u blocked=%u phase=%u pressure=%u\n",
                                seed,t,spin,blocked,driver.helm.phase,driver.pressure);
                    assert(spin<=60 && blocked<=16);
                    shots+=c.fire; back+=c.drive<0; travel+=c.drive>0; turns+=c.turn!=0;
                } else {
                    if(pass==2) assert(!memcmp(&driver.input,&input[t+n-1],sizeof(Control)));
                    assert(world_digest()==hashes[t+n-1]);
                }
                t+=n;
                if(!(t%256)) {
                    reset_scene();
                    mesh_offsets(offsets,player.yaw);
                    draw_world((Point3){player.x,45,player.z},player.yaw);
                }
            }
        }
        printf("seed=%u spin=%u blocked=%u moves=%u turns=%u kills=%u losses=%u\n",
               seed,peak,wall,moves,changes,kills,losses);
        assert(moves && changes);
    }
    printf("32 x %d replay + batches: games=%u fire=%u fwd=%u back=%u turn=%u spin=%u blocked=%u\n",
           LENGTH,games,shots,travel,back,turns,worst,stuck);
    assert(shots && travel && turns && back && !sync_error);
}
