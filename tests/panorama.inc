/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static void sky_draw(unsigned path,unsigned yaw) {
    reset_scene();
    mode=path;
    memset(&bg,0,sizeof bg);
    draw_panorama(yaw);
    assert(!pen_valid && used==bg.wire && lines==bg.lines+bg.points);
}

/* Decode actual uploads/commands, including signed coordinates, independently
 * of strip_start(). Inspect the uncut pen at every CALL boundary. */
static void sky_geometry(void) {
    mode=FULL_P;
    assert(object_init() && bg_live==9 && bg_init_bytes==750);
    assert(init_wire==INITIAL_BYTES+RADAR_BYTES+BG_BYTES+MODEL_SETUP);
    const unsigned heights[]={0,10,5,0,8,49,4,0},edges[]={4,6,4,5,6,6,4,5};
    int w=widescreen?244:280,r=widescreen?12:16;
    unsigned left=0,right=0,moons=0,negative=0;
    uint8_t first[BG_MAX];
    for(int q=0;q<=256;q++) {
        int d=(q*w+16)/32;
        int lo=(d-320+8*w)/w-8;
        int x=320+lo*w-d,y=240-heights[(lo+8)%8];
        sky_draw(FULL_P,q);
        assert(cmd[0]==25 && cmd[1]==4 && (int16_t)coordinate(cmd+2)==x && coordinate(cmd+4)==y);
        assert(x<=0 && x> -w);
        negative+=x<0;
        unsigned off=6;
        for(int j=lo;x<640;j++,off+=6) {
            unsigned k=(j+8)%8;
            assert(off+6<=used && cmd[off]==23 && cmd[off+5]==1);
            unsigned id=az_id(cmd+off+3);
            assert(id==BG_INDEX+(k+1)%8 && length[id]==edges[k]*6);
            int start=x;
            for(unsigned t=0;t<length[id];t+=6) {
                const uint8_t *p=block[id]+t;
                int dx=(int16_t)coordinate(p+2);
                assert(p[0]==25 && p[1]==1 && dx>0);
                x+=dx; y+=(int16_t)coordinate(p+4);
                assert(y>=186 && y<=240);
                if(y==186) assert(x==start+(k==4?w-r/2:r/2) && (k==4 || k==5));
            }
            assert(x==start+w && y==240-(int)heights[(k+1)%8]);
        }
        assert(off==6u*(1+bg.segments) && (bg.segments==3 || bg.segments==4));
        int mx=(widescreen?244:233)-d;
        if(mx< -r) mx+=8*w;
        assert(bg.moon==(mx>=-r && mx<=639+r));
        if(bg.moon) {
            assert(used==off+12 && cmd[off+1]==4 && cmd[off+9]==0x8b);
            x=(int16_t)coordinate(cmd+off+2); y=coordinate(cmd+off+4);
            assert(x==mx-r && y==142);
            left+=x<0; right+=mx+r>639; moons+=q<256;
            int xmax=x,ymin=y,ymax=y;
            for(unsigned i=0;i<60;i+=6) {
                const uint8_t *p=block[BG_INDEX+8]+i;
                assert(p[0]==25 && p[1]==1);
                x+=(int16_t)coordinate(p+2); y+=(int16_t)coordinate(p+4);
                assert(x>=mx-r);
                if(x>xmax) xmax=x;
                if(y<ymin) ymin=y;
                if(y>ymax) ymax=y;
            }
            assert(x==mx-r && y==142 && xmax==mx+r && ymin==129 && ymax==161);
        } else assert(used==off);
        expand_block(cmd,used);
        unsigned n=effective_size;
        assert(n==bg.logical);
        sky_draw(FULL,q);
        assert(used==n && !memcmp(cmd,effective,n));
        if(!q) memcpy(first,cmd,n);
        if(q==256) assert(n==186 && !memcmp(first,cmd,n));
    }
    assert(left && right && negative && moons==(widescreen?87:77));

    /* A complete panorama goes into a fresh chunk. Follow it with the
     * longest board and alerts, then test both hard replay limits. */
    reset_scene();
    mode=CPU; geometry=1;
    for(unsigned i=0;i<680;i++) used=plot(cmd+used,4,0,0)-cmd;
    memset(&bg,0,sizeof bg);
    draw_panorama(0);
    assert(chunk_count==1 && chunks[0]==4080 && used==186);
    game.score=game.high=3888888888U; game.lives=5;
    radar=(Radar){.tracked=1,.angle=64,.clock=8,.blocked=1,.shown=240};
    battle.radar=&radar;
    draw_board(&game); flush();
    assert(!sync_error && hud_logical==5388 && replay_size==4080+186+5388);
    assert(!memcmp(first,replay+4080,186));
    for(unsigned i=0;i<chunk_count;i++) assert(chunks[i]<=sizeof cmd);
    for(int k=0;k<2;k++) {
        sky_draw(CPU,0);
        if(k) chunk_count=8;
        else replay_size=sizeof replay-used+1;
        flush();
        assert(sync_error==REPLAY_LIMIT && !used);
        sync_error=0;
    }
    geometry=0; mode=FULL_P;
    object_release(1);
    assert(!live && !bg_live && !radar_live);
}

static void sky_motion(void) {
    bg_compile(); bg_reset();
    const uint16_t seq[]={0x09de,0x4bad,0xfe63,0x4b84,0x49c0,0x3d94,0x18ef,0x3758};
    for(unsigned i=0;i<8;i++) assert(bg_random()==seq[i]);
    for(int vy=5;vy<=12;vy++) {
        bg_reset();
        volcano.slot[0]=(Ember){0,0,-4,vy,31};
        for(int t=0;t<32;t++) {
            int y=t*vy-t*(t+1)/2;
            Ember e=volcano.slot[0];
            if(y<=-100 || t==31) { assert(!e.ttl); break; }
            assert(e.ttl==31-t && e.x==-4*t && e.y==y && e.vy==vy-t);
            sky_draw(FULL_P,0);
            assert(!bg.points);
            sky_draw(FULL_P,160);
            assert(bg.points==(t<24));
            if(bg.points) {
                assert(cmd[used-5]==0x45);
                assert(coordinate(cmd+used-4)==320-(widescreen?(3*t+1)/2:2*t));
                assert(coordinate(cmd+used-2)==190-(y+(y<0?-1:1))/2);
            }
            expand_block(cmd,used);
            unsigned n=effective_size;
            sky_draw(FULL,160);
            assert(n==used && !memcmp(cmd,effective,n));
            bg_advance(4,0);
        }
    }
    volcano.slot[0]=(Ember){.ttl=1,.vy=5};
    bg_advance(4,0);
    assert(!volcano.slot[0].ttl);
    /* Same gameplay, spawn and AI sequences under different render cadences. */
    static struct { unsigned spawn,ai,yaw; int x,z; } ref[512];
    uint8_t snapshot[sizeof volcano];
    for(unsigned pass=0;pass<3;pass++) {
        game=(Game){0}; battle=(Battle){0};
        new_game();
        assert(volcano.rng==0x4d35);
        for(unsigned i=0;i<512;i++) {
            unsigned steps=i%9;
            if(i%80==0) battle.dead=PLAYER_DEAD;
            radar_move((int)(i%3)-1,1,steps);
            if(pass==1) bg_advance(steps,1);
            if(pass==2) for(unsigned j=0;j<steps;j++) bg_advance(1,1);
            if(pass) {
                sky_draw(FULL,pass==1?0:player.yaw);
                assert(game.random==ref[i].spawn && enemy.ai.rng==ref[i].ai);
                assert(player.x==ref[i].x && player.z==ref[i].z && player.yaw==ref[i].yaw);
            } else {
                ref[i].spawn=game.random; ref[i].ai=enemy.ai.rng;
                ref[i].x=player.x; ref[i].z=player.z; ref[i].yaw=player.yaw;
            }
        }
        assert(game.random!=0xa537);
        if(pass==1) memcpy(snapshot,&volcano,sizeof volcano);
        if(pass==2) assert(!memcmp(snapshot,&volcano,sizeof volcano) && volcano.rng!=0x4d35);
    }
}

static void check_panorama(const char *test) {
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(!strcmp(test,"unit")) { sky_geometry(); return; }
    if(!strcmp(test,"motion")) {
        mode=FULL_P;
        assert(object_init());
        sky_motion();
        mode=FULL_P;
        object_release(1);
        return;
    }
    if(!strcmp(test,"short") || !strcmp(test,"busy")) {
        unsigned idx=BG_INDEX+5;
        if(test[0]=='s') bg_short=idx;
        else length[idx]=9;
        script="8..q";
        assert(launch()==1 && mode==FULL && object_failed==OBJ_FIRST+idx);
        assert(!live && !radar_live && !bg_live && group_closed() && !gp_pending);
        assert(length[idx]==(bg_short?0:9) && bg.logical==bg.wire && bg.wire);
        return;
    }
    if(!strcmp(test,"controls")) {
        new_game();
        bg_preview_start();
        for(unsigned i=0;i<=256;i++) {
            bg_preview_step(4,0);
            assert(player.yaw==(i&255));
        }
        bg_preview_input('a');
        bg_preview_input('A');
        assert(bg_view.paused && player.yaw==255);
        bg_preview_input('D');
        assert(!player.yaw);
        bg_preview_input('1');
        bg_preview_input('V');
        bg_preview_step(0,0);
        assert(player.yaw==160 && volcano.slot[0].ttl==31);
        bg_preview_input('2');
        for(unsigned i=0;i<4;i++) bg_preview_step(8,0);
        assert(player.yaw==246 && volcano.slot[0].ttl==23 && volcano.slot[4].ttl==31);
        bg_preview_input('1');
        assert(player.yaw==160 && volcano.slot[0].x==-32);
        bg_preview_input('P');
        assert(!bg_view.paused);
        script="8.0a.ad.2.1v.h.g.g.0wq";
        assert(!launch() && !sync_error && !gp_pending && !bg_live);
        assert(bg_view.paused && bg_view.hide && player.z>0 && !player.yaw);
        assert(!visible && !tank_frame.bytes && !sound_setup.tried && object_inits==2);
        return;
    }
    assert(!strcmp(test,"p6") || !strcmp(test,"p7") || !strcmp(test,"r6") || !strcmp(test,"r7"));
    static char keys[2*PAIR_END+8];
    memset(keys,'.',sizeof keys);
    int toggle=test[0]=='r';
    keys[0]='8';
    if(toggle) keys[1]='G';
    keys[toggle+1]=test[1];
    script=keys;
    radar_run=1;
    assert(!launch() && pair_leg==2 && pair_bg && !pair_error && !gp_pending);
    assert(!live && !bg_live && !radar_live && group_closed());
    assert(mode==(toggle?FULL:FULL_P) && pair_reverse==(unsigned)(test[1]=='7'));
    assert(notes[0]==2 && notes[1]==2 && notes[2]==32 && notes[3]==24 && notes[6]==8);
    for(unsigned i=0;i<2;i++) {
        assert(pair_result[i].time.sent==radar_sent[i] && pair_result[i].time.logical==radar_logical[i]);
        assert(pair_result[i].time.audio==480);
    }
    check_audio_clean();
}
