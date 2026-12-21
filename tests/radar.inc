/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static int radar_run;
static unsigned radar_sent[2],radar_logical[2];
static void radar_capture(void) {
    static uint8_t reference[PAIR_FRAMES][sizeof replay];
    static unsigned size[PAIR_FRAMES];
    if(!recording) return;
    const uint8_t *p=mode==FULL_P?effective:uart;
    unsigned n=mode==FULL_P?effective_size:uart_size;
    assert(n==uart_size+47*boxes+23*pyramids+hud_logical-hud_wire+(mode==FULL_P?90:0)+
           bg.logical-bg.wire+tank_saved+missile_saved+disc_saved);
    assert(!memcmp(p+n-hud_logical,"\x12\0\x01",3) && !memcmp(p+n-3,"\x12\0\x02",3));
    radar_sent[pair_on()]+=uart_size;
    radar_logical[pair_on()]+=n;
    if(pair_sound) {
        unsigned i=pair_index-PAIR_WARM;
        assert(i<PAIR_FRAMES && n<=sizeof reference[0]);
        assert(!bg.logical || (pair_bg && (pair_on() || pair_disc || pair_kind || pair_wld)));
        unsigned skip=pair_kind?tank_frame.bytes+tank_saved+missile_saved:pair_disc?disc_frame.bytes+disc_saved:bg.logical;
        unsigned at=pair_disc || pair_kind?n-hud_logical-sizeof sights[0]-skip:16;
        if(pair_wld) {
            at=19+bg.logical;
            skip=wld.profile==1?n-at-hud_logical-sizeof sights[0]-tank_frame.bytes-tank_saved:0;
        }
        assert(n>=at+skip);
        if(pair_disc) {
            assert(bg.lines && !game.score && game.lives==START_LIVES && !shot_busy(&shot));
            if(!pair_on()) assert(!battle.saucer && !skip);
            else if(i<216) {
                assert(saucer.state==SAUCER_FLY && saucer.x==(-508+4*(int)i)*32);
                assert(saucer.yaw==(uint8_t)(-8*(i+1)) && saucer.z==640*32);
            } else if(i<220) {
                assert(saucer.state==SAUCER_FLASH && saucer.timer==(220-i)*4);
                assert(saucer.x==356*32 && saucer.z==640*32 && saucer.yaw==(uint8_t)(-8*217));
                assert(skip==222 && !memcmp(p+at,"\x12\0\3",3) && !memcmp(p+at+219,"\x12\0\2",3));
            } else if(i<240) assert(saucer.state==SAUCER_WAIT && !skip);
            else assert(saucer.state==SAUCER_FLY && !saucer.x && saucer.z==-640*32 && !skip);
        }
        if(!pair_leg) {
            size[i]=n-skip;
            memcpy(reference[i],p,at);
            memcpy(reference[i]+at,p+at+skip,n-at-skip);
        } else {
            assert(size[i]==n-skip && !memcmp(reference[i],p,at));
            assert(!memcmp(reference[i]+at,p+at+skip,n-at-skip));
        }
    }
    uint32_t hash=2166136261U;
    for(unsigned i=0;i<n;i++) hash=(hash^p[i])*16777619U;
    printf("radar %u %u %u %08x bytes=%u hud=%u mask=%u light=%u\n",
           pair_on(),pair_index-PAIR_WARM,n,hash,uart_size,hud_wire,radar_mask(battle.radar),radar.shown);
}

static void check_radar_pair(int resident,int reverse) {
    static char keys[2*PAIR_END+4];
    memset(keys,'.',sizeof keys);
    int busy=length[RADAR_INDEX+PREFIX_INK]!=0;
    int toggle=!resident && !busy;
    if(toggle) keys[0]='G';
    keys[toggle]=reverse?'9':'N';
    script=keys;
    hybrid=H_SCENES;
    vars[0x37]=254;
    radar_run=1;
    /* A fallback still draws correctly, but isn't a valid benchmark. */
    assert(launch()==busy && pair_leg==2 && !live && !radar_live && !gp_pending);
    assert(variant==ACK_ASYNC && mode==(resident?FULL_P:FULL));
    assert(pair_reverse==(unsigned)reverse);
    if(busy) {
        assert(!object_inits && object_failed==RADAR_FIRST+PREFIX_INK);
        assert(length[RADAR_INDEX+PREFIX_INK]==9);
    } else assert(radar_init_bytes==RADAR_BYTES && object_inits==1);
    for(unsigned i=0;i<2;i++) {
        const PairResult *r=pair_result+i;
        assert(r->time.frames==256 && r->time.flips==256);
        assert(r->time.sent==radar_sent[i] && r->time.logical==radar_logical[i]);
        assert(r->contact==64*i && r->direction==64*i);
    }
    assert(radar_sent[1]-radar_sent[0]==(resident?6966:179382));
    assert(radar_logical[1]-radar_logical[0]==179382);
}

static void radar_move(int drive,int turn,unsigned steps) {
    battle_play(&player,&shot,drive,turn,0,steps,NULL,NULL,landscape,landscape_count,
                &impacts,&enemy,NULL,&battle);
}

static void check_radar(void) {
    new_game();
    battle.radar=&radar;
    enemy.mode=ENEMY_HOLD;
    enemy.body=(Player){.z=1109};
    for(unsigned k=0;k<256;k++) {
        Radar r={.clock=3,.sweep=k-11};
        radar_step(&r,&player,&enemy,0);
        assert(r.sweep==k && r.shown==(k<=11?240:0));
        if(r.shown) assert(r.range_bin==127);
        r.angle=k; r.clock=8; r.shown=0;
        unsigned direction=k<22 || k>234?0:k<108?RIGHT_INK:k<=148?REAR_INK:LEFT_INK;
        assert(radar_mask(&r)==(1u|(direction?(1u<<direction)|(1u<<PREFIX_INK):0)));
    }
    enemy.body.z=1110;
    radar_move(0,0,4);
    assert(!radar.shown && radar.echo==232); /* refresh even out of range */
    enemy.body=(Player){.x=800,.z=808};
    radar_move(0,0,4);
    assert(radar.shown==232 && radar.range_bin==127 && radar.angle==32);
    enemy.body.z+=2;
    radar_move(0,0,4);
    assert(!radar.shown && radar.echo==232 && (radar_mask(&radar)&(1<<RIGHT_INK)));
    enemy.body=(Player){.z=512};
    radar_move(0,1,4);
    assert(radar.angle==248 && radar.shown==232);
    enemy.body.x=216;
    radar_move(0,0,4);
    assert(radar.angle==8 && radar.shown==224);
    /* Avoid any new intersection during the decay. */
    for(int light=216;light>=0;light-=8) {
        radar.sweep=90;
        radar_move(0,0,4);
        assert(radar.shown==light);
        assert(!!(radar_mask(&radar)&(1<<RANGE_INK))==(light && (radar.clock&8)));
    }
    player=(Player){.z=299};
    enemy.body=(Player){.x=400};
    radar_move(1,0,1); assert(radar.blocked);
    radar_move(0,0,1); assert(radar.blocked);
    radar_move(0,1,1); assert(!radar.blocked);
    radar_move(1,0,1); assert(radar.blocked);
    radar_move(-1,0,1); assert(!radar.blocked);
    player=(Player){0}; enemy.body=(Player){.z=52};
    radar_move(1,0,1); assert(radar.blocked);
    player.z=-WORLD_LIMIT;
    radar_move(-1,0,1); assert(!radar.blocked);
    /* Drive the actual impact/respawn state machine from a short duel. */
    cycle_duel(200,0); battle.radar=&radar;
    radar=(Radar){.shown=216,.echo=208,.tracked=1,.blocked=1};
    shot.pending=1;
    for(int i=0;i<16 && !battle.dead;i++) radar_move(0,0,1);
    assert(battle.dead==ENEMY_DEAD && !radar.shown && !radar.tracked);
    unsigned echo=radar.echo,sweep=radar.sweep;
    radar_move(0,0,8);
    assert(radar.echo==echo && radar.sweep==(uint8_t)(sweep+22));
    for(int i=0;i<100 && battle.dead;i++) radar_move(0,0,1);
    assert(!battle.dead && radar.tracked && !radar.blocked);
    assert(radar.dx==enemy.body.x-player.x && radar.dz==enemy.body.z-player.z);
    battle.dead=PLAYER_DEAD; battle.glass=9;
    sweep=radar.sweep; echo=radar.echo;
    radar_move(0,0,8);
    assert(!radar_mask(&radar) && radar.echo==echo && radar.sweep==sweep);
    radar_move(0,0,1);
    assert(!battle.dead && radar.tracked && !radar.blocked);
    game.state=GAME_OVER;
    assert(!radar_mask(&radar));
    Radar reference={0};
    for(unsigned batch=1;batch<=MAX_STEPS;batch++) {
        new_game(); battle.radar=&radar; enemy.mode=ENEMY_HOLD;
        assert(!radar.clock && !radar.echo && !radar.sweep && !radar.tracked);
        for(unsigned t=0;t<320;) {
            unsigned n=batch<320-t?batch:320-t;
            radar_move(0,1,n); t+=n;
            radar_move(0,1,0);
        }
        if(batch==1) reference=radar;
        assert(radar.clock==reference.clock && radar.sweep==reference.sweep &&
               radar.echo==reference.echo && radar.shown==reference.shown &&
               radar.angle==reference.angle && radar.range_bin==reference.range_bin);
    }
}

static void print_radar_table(void) {
    for(unsigned a=0;a<256;a++) {
        if(!(a%16)) printf("    ");
        printf("%d,",radar_offset(a,128));
        if(a%16==15) putchar('\n');
    }
}

static void check_radar_size(void) {
    mode=FULL_P; hybrid=H_SCENES;
    assert(object_init());
    for(unsigned a=0;a<256;a++) {
        Radar r={.sweep=a};
        uint8_t actual[12],expected[12];
        int dx=radar_offset(a,128),dy=radar_offset(a+64,128);
        assert(sweep_offset[a]==dx && sweep_offset[(uint8_t)(a+64)]==dy);
        uint8_t *p=hud_call(expected,RADAR_FIRST+FRAME_INK-HUD_FIRST);
        plot(p,5,320+aspect_dx(dx),43-dy);
        assert(draw_radar(actual,&r,1u<<FRAME_INK)==actual+sizeof actual);
        assert(!memcmp(actual,expected,sizeof actual));
    }
    assert(radar_piece[REAR_INK].start+radar_piece[REAR_INK].size==sizeof radar_ink);
    game.score=game.high=3888888888U; game.lives=5;
    radar=(Radar){.tracked=1,.angle=64,.range_bin=64,.clock=8,.blocked=1,.sweep=64};
    for(unsigned t=0;t<32;t++) {
        radar.clock=t;
        radar.shown=128;
        unsigned mask=radar_mask(&radar);
        assert(!!(mask&(1<<BLOCK_INK))==(t<16));
        assert(!!(mask&(1<<RANGE_INK))==!!(t&8));
        assert(!!(mask&(1<<RIGHT_INK))==!!(t&8));
    }
    radar.clock=8;
    assert(radar_offset(0,128)==0 && radar_offset(64,128)==40 &&
           radar_offset(128,128)==0 && radar_offset(192,128)==-40);
    battle.radar=&radar;
    for(unsigned h=0;h<=240;h+=8) {
        radar.shown=h;
        mode=FULL_P;
        used=effective_size=0;
        draw_board(&game);
        expand_block(cmd,used);
        assert(effective_size==hud_logical);
        if(h>=0xc0) assert(used==24+48 && effective_size==5388);
        unsigned i=effective_size-3-996-504-(h?480:0);
        const uint8_t *end=effective+i;
        if(h>=0xc0) {
            assert(end[-5]==0x61 && end[-4]==(widescreen?1:2) && end[-2]==2);
            assert(coordinate(end-10)==(widescreen?334:339) && coordinate(end-8)==42);
            end-=12;
        } else if(h>=0x40) {
            assert(end[-5]==0x45 && coordinate(end-4)==(widescreen?335:340) && coordinate(end-2)==43);
            end-=6;
        }
        assert(end[-5]==5 && coordinate(end-4)==(widescreen?350:360) && coordinate(end-2)==43);
        assert(coordinate(end-16)==(widescreen?346:351) && coordinate(end-14)==(widescreen?22:18));
        mode=FULL; used=uart_size=replay_size=chunk_count=phase=0;
        geometry=1;
        draw_board(&game); flush();
        assert(!sync_error && chunk_count==2 && replay_size==effective_size);
        assert(!memcmp(replay,effective,effective_size));
        geometry=phase=uart_size=0;
    }
    mode=FULL_P;
    object_release(1);
    assert(!live && !radar_live);
}
