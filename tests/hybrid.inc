/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Feed each actual FULL-P send separately through the V05 alias model. */
enum { H_ALL=1,H_ESC,H_TIMEOUT,H_BUSY,H_DRIVE,H_SCENES,H_START,H_FALLBACK,
       H_PLAY,H_TRIAL,H_TRIAL_R,H_TRIAL_ESC,H_TRIAL_A,H_TRIAL_B };
static unsigned hybrid, effective_size, hybrid_huds, ref_frames;
static uint8_t effective[sizeof replay];

/* Process the actual resident programs with one level of nested glyph calls. */
static void expand_text(unsigned id,unsigned depth) {
    assert(depth<=1 && id>=13 && length[id] && length[id]%6==0);
    for(unsigned i=0;i<length[id];i+=6) {
        const uint8_t *p=block[id]+i;
        if(p[0]==23) {
            assert(!memcmp(p,"\x17\x00\xa0",3) && p[5]==1);
            unsigned sub=az_id(p+3);
            assert(sub>=16 && sub<=36);
            expand_text(sub,depth+1);
        } else {
            assert(p[0]==25 && effective_size+6<=sizeof effective);
            memcpy(effective+effective_size,p,6);
            effective_size+=6;
        }
    }
}

static void expand_block(const uint8_t *p,unsigned n) {
    const uint8_t *end=p+n;
    assert(n<=sizeof cmd && (live==OBJ_IDS || live==OBJ_IDS+1));
    while(p<end) {
        if(*p==23) {
            assert(end-p>=6 && effective_size+96<=sizeof effective);
            if(p[5]==1) {
                unsigned id=az_id(p+3);
                assert(!memcmp(p,"\x17\x00\xa0",3));
                expand_text(id,0);
                p+=6;
                continue;
            }
            assert(end-p>=11);
            if(p[3]==TANK_XY) {
                unsigned len=p[9],calls=len==112?3:1;
                assert((len==112 || len==84 || len==68) && !p[10]);
                assert(end-p>=11+len+6*calls && tank_live==MODEL_IDS && !memcmp(p,"\x17\0\xa0",3));
                assert(p[4]=='Z' && !memcmp(p+5,"\x05\xc2\0\0",4));
                p+=11;
                for(unsigned i=0;i<len;i++) *view[TANK_XY-OBJ_FIRST][i]=*p++;
                assert(effective_size+312<=sizeof effective);
                for(unsigned k=0;k<calls;k++,p+=6) {
                    assert(!memcmp(p,"\x17\0\xa0",3) && p[5]==1);
                    unsigned id=az_id(p+3);
                    if(calls==1) assert(p[3]==(len==84?MISSILE_BODY:DISC_BODY));
                    else assert(!k?p[3]==TANK_BODY:k==1?(p[3]==TANK_ROOF || p[3]==TANK_ROOF_REV):
                                p[3]>=TANK_NORMAL && p[3]<=TANK_SUPER);
                    for(unsigned i=0;i<length[id];i++) effective[effective_size++]=*view[id][i];
                }
                continue;
            }
            if(p[3]>=HUD_FIRST) {
                unsigned id=az_id(p+3),off=p[7]+256*p[8],len=p[9]+256*p[10];
                assert(id>=38 && p[5]==5 && p[6]==0xc2 && off+len<=length[id]);
                assert(end-p>=11+(int)len && memcmp(block[id]+off,p+11,len));
                memcpy(block[id]+off,p+11,len);
                p+=11+len;
                continue;
            }
            unsigned type=p[9]==20;
            effective_size+=expand_pair(p,end,effective+effective_size,type);
            p+=type?37:49;
        } else {
            unsigned len=*p==16?1:*p==18?3:*p==25?6:0;
            assert(len && end-p>=len && effective_size+len<=sizeof effective);
            memcpy(effective+effective_size,p,len);
            p+=len; effective_size+=len;
        }
    }
}

static uint8_t hybrid_key(void) {
    /* Begin in a modified scene. T must reset it and ignore further input. */
    const char before[]="..w  dp";
    unsigned i=frame++;
    assert(i<400);
    if(hybrid>=H_TRIAL) {
        if(!i) return 0;
        if(i==1) return 'Y';
        if(hybrid==H_TRIAL_ESC && i==6) return 27;
        return "gCwT+"[i%5];
    }
    if(i<sizeof before-1) return before[i]=='.'?0:before[i];
    if(!running) { assert(shot.impact && !shot.active && impacts.live); running=1; return 'T'; }
    if(hybrid==H_ESC && observed==4 && recording && recording->frames==2) return 27;
    return "1gpo4Fw+"[i%8];
}

static void play_hud(const uint8_t *p,unsigned n) {
    unsigned i=frame-1;
    const uint8_t *pos=memchr(p+10,25,n-10);
    assert(pos && pos+16<=p+n);
    assert(!memcmp(p+10,mode==FULL?"FULL-R":"FULL-P",6));
    if(hybrid>=H_TRIAL) {
        unsigned t=game_stats.steps;
        assert(!enemy.mode && !tank_frame.bytes);
        int z=t<=50?6*(int)t:t<=60?300:t<160?300-6*(int)(t-60):
              t<=180?-300:-300+6*(int)(t-180);
        assert(!memcmp(pos+10,"DRIVE ",6) && !player.x && !player.yaw && player.z==z);
        assert(recording && recording->play && recording->count==24);
        assert(mode==(hybrid==H_TRIAL_R?FULL:FULL_P));
        return;
    }
    assert(!memcmp(pos+6,"[D] ",4));
    if(i>=17 && i<=19) {
        assert(!memcmp(pos+10,"REF ",4) && !player.x && !player.z && !player.yaw);
        assert(visible==26 && transformed==169 && lines==243 && uart_size==1245);
        uint32_t hash=2166136261U;
        for(unsigned j=0;j<effective_size;j++) hash=(hash^effective[j])*16777619U;
        assert(effective_size==1945 && hash==0xabfc2c34U);
        return;
    }
    assert(!memcmp(pos+10,"PLAY ",5));
    assert(mode==(i>=6 && i<=12?FULL:FULL_P));
    if(i==1 || i==20 || i==21) {
        assert(!player.z && !player.x && !player.yaw && !player.rz && !player.rx);
        if(i==1) {
            assert(visible<26);
            printf("PLAY spawn O=%u V=%u L=%u logical=%u TX=%u\n",
                   visible,transformed,lines,effective_size,uart_size);
            memcpy(resident,effective,effective_size);
            ref_frames=effective_size;
        } else if(i==20) assert(ref_frames==effective_size && !memcmp(resident,effective,effective_size));
        else assert(!memcmp(resident,effective,745+bg.logical) && enemy.ai.age==8 && enemy.body.yaw==132);
    }
    if(i==5 || i==6) assert(player.z==144);
    if(i==10 || i==11) assert(player.z==300);
    if(i==12 || i==13) assert(player.z==252);
    if(i==14) assert(player.z==204);
    if(i==15) assert(player.yaw==16);
    if(i==16) assert(player.yaw==32 && player.x>0 && player.z>204);
}

static void check_play(unsigned scenario) {
    hybrid=scenario; vars[0x37]=254;
    if(hybrid==H_PLAY) script="..bwwwgwwwwwsgsd.cC.c.wq";
    int result;
    if(hybrid==H_TRIAL_R) result=run(FULL,ACK_GP,1);
    else if(hybrid==H_TRIAL_A || hybrid==H_TRIAL_B)
        result=run(FULL_P,hybrid==H_TRIAL_A?ACK_FLUSH:ACK_PIXEL,1);
    else result=start_game();
    assert(!result && !gp_pending && !live && group_closed() && !recording);
    assert(released==OBJ_IDS*object_inits && game_window && game_window->play);
    assert(game_window->frames==game_window->flips && !game_window->error);
    uint32_t sum=0;
    for(unsigned k=0;k<PARTS;k++) sum+=game_window->part[k];
    assert(sum==game_window->ticks && game_ticks && game_ticks<=game_window->part[INPUT]);
    if(hybrid==H_PLAY) {
        assert(player.z==48 && !player.x && !player.yaw && object_inits==2);
        assert(game_stats.scanned==3*24 && game_window->frames==4);
    } else if(hybrid==H_TRIAL_ESC) assert(game_stats.steps==32);
    else {
        assert(game_stats.steps==240 && game_stats.limited==30 && game_stats.hits==30);
        assert(!player.x && player.z==60 && !player.yaw);
    }
}

static void hybrid_hud(const uint8_t *p,unsigned n) {
    if(hybrid>=H_PLAY) { play_hud(p,n); return; }
    if(!running) {
        if(mode==FULL_P) hybrid_huds++;
        if(hybrid==H_START || hybrid==H_FALLBACK) {
            int param=hybrid==H_START;
            assert(mode==(param?FULL_P:FULL) && variant==ACK_ASYNC && !detailed);
            assert(!memcmp(p+10,param?"FULL-P":"FULL-R",6));
            const uint8_t *pos=memchr(p+10,25,n-10);
            assert(pos && pos+9<=p+n && !memcmp(pos+6,"[D]",3));
            if(!requests) {
                assert(!memcmp(pos+10,"PLAY ",5));
                if(!param) assert(!memcmp(pos+15,"P unavailable",13));
                assert(enemy.mode==ENEMY_AI && tank_frame.edges==40 && tank_frame.vertices==28);
                assert(bg.wire==(param?42:186));
                unsigned base=widescreen?(param?568:961):(param?494:841);
                assert(visible==(widescreen?11:10) && uart_size==base+tank_frame.bytes+hud_wire+bg.wire);
                return;
            }
            assert(!memcmp(pos+10,"REF ",4));
            const char *tx=widescreen?(param?" TX 1291":" TX 2131"):(param?" TX 1245":" TX 1945");
            if(requests>=9) assert(!memcmp(pos-8,tx,8));
            assert(visible==(widescreen?28:26) && transformed==(widescreen?182:169) &&
                   lines==(widescreen?268:243) && !fallbacks);
            assert(uart_size==(param?(widescreen?1291:1245):ref_bytes()));
            assert(param?(live==OBJ_IDS && effective_size==ref_bytes() && init_wire==INITIAL_BYTES+RADAR_BYTES+BG_BYTES+MODEL_SETUP):!live);
            const uint8_t *data=param?effective:uart;
            uint32_t hash=2166136261U;
            for(unsigned i=0;i<ref_bytes();i++) hash=(hash^data[i])*16777619U;
            assert(hash==(widescreen?0x9b86098cU:0xabfc2c34U));
        }
        return;
    }
    unsigned step=1+(mode==FULL_P)+2*(variant==ACK_ASYNC);
    unsigned logical=widescreen?2131:1945,packed=widescreen?1291:1245;
    assert(!shot.active && !shot.pending && !impacts.live && !enemy.mode);
    assert((variant==ACK_GP || variant==ACK_ASYNC) && !detailed);
    assert(!memcmp(p+10,mode==FULL?"FULL-R":"FULL-P",6));
    assert(!memcmp(p+n-12,"Test ",5) && p[n-7]=='0'+step && p[n-5]=='4');
    if(observed!=step) {
        assert(step==observed+1 && !recording);
        observed=step; warm_frames=deferred=0;
    }
    if(!recording) warm_frames++;
    else {
        assert(warm_frames==(variant==ACK_GP?15:17));
        assert(strstr((const char *)p+10,widescreen?(mode==FULL?" TX 2131\x19":" TX 1291\x19"):
                                                   (mode==FULL?" TX 1945\x19":" TX 1245\x19")));
    }
    assert(visible==(widescreen?28:26) && lines==(widescreen?268:243) &&
           transformed==(widescreen?182:169) && !fallbacks);
    if(mode==FULL) {
        assert(!live && uart_size==logical && !boxes && !pyramids);
        uint32_t hash=2166136261U;
        for(unsigned i=0;i<uart_size;i++) hash=(hash^uart[i])*16777619U;
        assert(hash==(widescreen?0x9b86098cU:0xabfc2c34U));
        memcpy(resident,uart,logical); ref_frames++;
    } else {
        assert(ref_frames && boxes==(widescreen?12:10) && pyramids==boxes && uart_size==packed);
        assert(effective_size==logical && !memcmp(effective,resident,logical));
    }
}

static void check_hybrid(unsigned scenario) {
    hybrid=scenario; vars[0x37]=254;
    if(scenario==H_TIMEOUT) { fault=MISSING; fail_at=3; }
    if(scenario==H_BUSY) length[11]=9;
    if(scenario==H_FALLBACK) length[OBJ_IDS-1]=9;
    if(scenario==H_START || scenario==H_FALLBACK) script="..cb........q";
    if(scenario==H_DRIVE) {
        /* Held G, blocked replay while P, capture in R, both replays, CPU,
         * then driving and D transitions with an outstanding poll. */
        script=".c.34g.34.1g2.1f.f.f.f.gwd+g.gq";
    }
    slow=1;
    int result=start_game();
    assert(!live && group_closed() && !gp_pending);
    if(scenario==H_START || scenario==H_FALLBACK) {
        int param=scenario==H_START;
        const Balance *b=&windows[ACK_ASYNC][param?FULL_P:FULL];
        assert(!sync_error && !b->error && b->count==32 && !b->detail);
        assert(b->frames==9 && b->flips==9 && requests==11);
        assert(b->logical==9*ref_bytes() && b->sent==9*(param?(widescreen?1291:1245):ref_bytes()));
        if(param) assert(!result && object_inits==1 && released==OBJ_IDS);
        else assert(object_failed==HUD_LAST && !object_inits && released==OBJ_IDS-1 && length[OBJ_IDS-1]==9);
        return;
    }
    if(scenario==H_BUSY) {
        assert(result && object_failed==0x5b && length[11]==9 && released==11);
        assert(observed==1 && !object_inits && windows[ACK_GP][FULL].ticks>=1200);
        return;
    }
    assert(result==(scenario==H_TIMEOUT?GP_TIMEOUT:SYNC_OK));
    assert(init_wire==(INITIAL_BYTES+RADAR_BYTES+BG_BYTES+MODEL_SETUP)*object_inits && released==OBJ_IDS*object_inits);
    assert(object_init_ticks==1202*object_inits);
    if(scenario==H_DRIVE) {
        assert(object_inits==4 && uploads==1 && calls==2 && hybrid_huds==10);
        return;
    }
    assert(observed==4 && object_inits==3); /* startup and two P steps */
    for(unsigned v=ACK_GP;v<=ACK_ASYNC;v++) for(unsigned i=0;i<2;i++) {
        unsigned m=i?FULL_P:FULL;
        const Balance *b=&windows[v][m];
        const ObjectCounts *c=&full_counts[v][i];
        int last=v==ACK_ASYNC && i;
        if(last && scenario==H_TIMEOUT) assert(b->error==GP_TIMEOUT && b->frames==2);
        else {
            assert(!b->error && b->forward==wire[v][m]);
            if(last && scenario==H_ESC) assert(b->frames==3);
            else assert(b->ticks>=1200 && b->ticks<1240);
        }
        assert(b->frames==b->flips && b->count==32 && !b->detail);
        unsigned logical=widescreen?2131:1945,packed=widescreen?1291:1245;
        assert(b->logical==logical*b->frames && b->sent==(i?packed:logical)*b->frames);
        assert(c->boxes==(widescreen?12:10)*i*b->frames && c->pyramids==c->boxes);
        assert(c->normal==(widescreen?(i?4:28):(i?6:26))*b->frames && !c->fallbacks);
        uint32_t sum=0;
        for(unsigned k=0;k<PARTS;k++) sum+=b->part[k];
        assert(sum==b->ticks);
        if(v==ACK_ASYNC) {
            assert(overlap[m].blocked==b->frames && overlap[m].wait);
            assert(b->part[FENCE]==2*b->frames+overlap[m].wait);
        }
    }
}

static void reset_scene(void) {
    pen_valid=used=lines=visible=transformed=bytes=0;
    boxes=pyramids=fallbacks=tank_saved=0;
    missile_saved=disc_saved=0;
    replay_size=chunk_count=uart_size=effective_size=phase=0;
}

static unsigned compare_scene(unsigned count,Point3 camera,unsigned yaw) {
    unsigned size=0,l=0,o=0,v=0;
    MeshPoint end={0,0};
    int valid=0;
    for(unsigned pass=0;pass<2;pass++) {
        reset_scene();
        mode=pass?FULL_P:CPU; /* CPU captures the unmodified R geometry. */
        emit(16); emit(18); emit(0); emit(1);
        line((Point2){0,240},(Point2){639,240});
        emit(18); emit(0); emit(2); pen_valid=0;
        mesh_offsets(offsets,yaw);
        for(unsigned i=0;i<count;i++) {
            int x=((int)(i%8)-4)*220+110, z=(int)(i/8)*220+220;
            object((Point3){x,0,z},i&1,camera,yaw);
        }
        flush();
        if(!pass) {
            size=replay_size; l=lines; o=visible; v=transformed;
            valid=pen_valid; end=pen;
        } else {
            assert(size==effective_size && !memcmp(replay,effective,size));
            if(count==32 && !yaw && !camera.x && (camera.z==0 || camera.z==-700)) {
                uint32_t hash=2166136261U;
                for(unsigned j=0;j<size;j++) hash=(hash^effective[j])*16777619U;
                printf("camera Z=%d O/V/L=%u/%u/%u R=%u P=%u boxes=%u pyr=%u hash=%08x\n",
                       (int)camera.z,o,v,l,size,uart_size,boxes,pyramids,hash);
            }
            assert(size==uart_size+47*boxes+23*pyramids);
            assert(lines==l && visible==o && transformed==v && valid==pen_valid);
            assert(!valid || (pen.x==end.x && pen.y==end.y));
        }
    }
    return fallbacks;
}

/* Cross byte boundaries in both coordinates, including the last point.
 * The entire SET/CALL must fit exactly or move to the next block. */
static void check_object_xy(void) {
    static const MeshPoint p[]={
        {0,0},{255,256},{256,255},{511,479},{639,0},{512,1},{1,478},{639,479}
    };
    static const uint8_t xy[]={
        0,0,0,0, 255,0,0,1, 0,1,255,0, 255,1,223,1,
        127,2,0,0, 0,2,1,0, 1,0,222,1, 127,2,223,1
    };
    for(unsigned t=0;t<2;t++) for(unsigned short_by=0;short_by<=1;short_by++) {
        unsigned len=t?20:32,size=11+len+6;
        uint8_t set[]={23,0,0xa0,OBJ_XY,'Z',5,0xc2,0,0,len,0};
        uint8_t call[]={23,0,0xa0,t?OBJ_PYR:OBJ_BOX,'Z',1};
        reset_scene();
        unsigned prefix=sizeof cmd-size+short_by;
        memset(cmd,16,prefix);
        used=prefix;
        assert(emit_program(p,t));
        assert(!sync_error && uart_size==(short_by?prefix:0));
        assert(used==(short_by?size:sizeof cmd));
        const uint8_t *block=cmd+used-size;
        assert(!memcmp(block,set,sizeof set) && !memcmp(block+11,xy,len));
        assert(!memcmp(block+11+len,call,sizeof call));
        assert(pen_valid && same_xy(&pen,p+route[t].index[route[t].count-1]));
        assert(lines==(t?8u:12u) && boxes==1-t && pyramids==t);
    }
}

static void check_scenes(void) {
    hybrid=H_SCENES; mode=FULL_P;
    vars[sysvar_gp]=254;
    av_vdp_init(&transport);
    assert(object_init());
    geometry=1;
    compare_scene(32,(Point3){0,45,-700},0);
    static const int camera[][2]={
        {0,0},{110,200},{-110,220},{-500,360},{0,1000},{0,1800},
        {400,-400},{-770,204},{2500,-2500},{-2500,2500}
    };
    unsigned fb=0, mixed=0;
    for(unsigned n=32;n<=128;n*=2) {
        for(unsigned i=0;i<10;i++) for(unsigned a=0;a<256;a+=8) {
            fb+=compare_scene(n,(Point3){camera[i][0],45,camera[i][1]},a);
            if(boxes+pyramids && boxes+pyramids<visible) mixed++;
        }
    }
    printf("960 R/P pairs, mixed=%u fallback=%u\n",mixed,fb);
    assert(mixed && fb);
    check_object_xy();
    /* Force all vertex coincidences and pen matches. A rejected route
     * must leave the pen/stream untouched; otherwise compare every PLOT. */
    for(unsigned t=0;t<2;t++) for(unsigned a=0;a<8;a++) for(unsigned b=0;b<=a;b++)
    for(int h=-1;h<8;h++) {
        MeshPoint p[8];
        for(unsigned i=0;i<8;i++) p[i]=(MeshPoint){10+i,20+i};
        p[a]=p[b];
        reset_scene(); pen_valid=h>=0; if(pen_valid) pen=p[h];
        MeshPoint old=pen;
        if(!emit_program(p,t)) {
            assert(!used && pen_valid==(h>=0) && old.x==pen.x && old.y==pen.y);
            continue;
        }
        MeshPoint result=pen;
        expand_block(cmd,used);
        used=0; pen=old; pen_valid=h>=0;
        const uint8_t (*tab)[4]=t?pyramid_edges:edges;
        for(unsigned i=0;i<(t?8:12);i++) emit_line(&p[tab[i][0]],&p[tab[i][1]]);
        assert(effective_size==used && !memcmp(cmd,effective,used));
        assert(result.x==pen.x && result.y==pen.y);
    }
    /* A SET/CALL must fit together, even if a pending D echo gates an
     * early automatic flush. Repeat with a missing echo. */
    variant=ACK_ASYNC;
    for(int fail=0;fail<=1;fail++) {
        reset_scene();
        for(unsigned i=0;i<675;i++) used=plot(cmd+used,4,0,0)-cmd;
        phase=2; fault=fail?MISSING:NORMAL; failed=fail;
        ack.start=clock_ticks;
        assert(av_vdp_request_measured(&transport,&ack));
        MeshPoint p[8];
        for(unsigned i=0;i<8;i++) p[i]=(MeshPoint){10+i,20+i};
        int ok=emit_program(p,0);
        assert(!gp_pending && ok==!fail);
        if(fail) assert(sync_error==GP_TIMEOUT && !used && !uart_size && !effective_size);
        else {
            assert(used==49 && uart_size==4050 && wait_ticks);
            flush();
            assert(uart_size==4099 && effective_size==4146);
        }
    }
    geometry=0; object_release(0);
    assert(!live && released==OBJ_IDS);
}
