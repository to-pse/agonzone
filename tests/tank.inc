/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
enum { J_P=1,J_R,J_ESC,J_CONTROLS,K_P,K_R,L_P,L_R,L_ESC,AIM_P,AIM_R,M_P,M_R,M_KEYS,I_P,I_R,I_KEYS,Z_P,Z_R,Z_BUSY };
static unsigned tank_case;
static TankFrame observed_tank;

/* J's stationary landscape: 19 B setup/horizon, then MOVE + DRAW.
 * FULL-P replaces four boxes and three (wide: five) pyramids. */
static unsigned tank_landscape(int packed) {
    unsigned n=19+6*(widescreen?34+107:30+91);
    return packed?n-4*47-(widescreen?5:3)*23:n;
}

static uint8_t tank_key(void) {
    unsigned i=frame++;
    assert(i<100);
    if(tank_case>=Z_P) return i?'Z':0;
    if(tank_case==I_KEYS) {
        if(i>=4) assert(active_port==AV_JOY_2); /* Fire 1, then Space on the next table */
        if(i==1) return 'R';
        if(i==2 || i==6) {
            if(i==2) game.score=game.high=54000;
            game.lives=0;
            game.state=DESTROYING;
            battle.dead=PLAYER_DEAD;
            battle.glass=1;
        }
        if(i==5) return 'G';
        return i==10?'q':0;
    }
    if(tank_case==M_KEYS) {
        if(i==2 || i==3) return 'R';
        if(i==4) {
            assert(battle.disabled && enemy.ai.age==17 && enemy.ai.rng==0x20);
            cycle_duel(200,0);
            return ' ';
        }
        return i==19?'q':0;
    }
    if(tank_case==J_CONTROLS) {
        const char keys[]="..eeg.eg.e";
        if(i<sizeof keys-1) return keys[i]=='.'?0:keys[i];
        if(i==26 || i==28) return 'c';
        return i==29?'q':0;
    }
    if(!i) return 0;
    if(i==1) return tank_case>=I_P?'I':tank_case>=M_P?'M':tank_case>=AIM_P?'H':tank_case>=L_P?'L':tank_case>=K_P?'K':'j';
    if((tank_case==J_ESC || tank_case==L_ESC) && i==14) return 27;
    return "Egc UYT"[i%7];
}

static void tank_hud(const uint8_t *p,unsigned n) {
    unsigned i=frame-1;
    const uint8_t *pos=memchr(p+10,25,n-10);
    assert(pos && pos+15<=p+n);
    const uint8_t *data=mode==FULL_P?effective:uart;
    unsigned size=mode==FULL_P?effective_size:uart_size;
    if(tank_case==I_KEYS) {
        assert(!!bg.lines==(game.state!=GAME_OVER));
        assert(battle.disabled && !shot_busy(&shot));
        assert(mode==(i>=5?FULL:FULL_P));
        if(i>=2) {
            int over=i==2 || i==6;
            assert((game.state==GAME_OVER)==over && game.high==54000);
            assert(game.score==(i==2?54000:0) && game.lives==(over?0:3));
        }
        return;
    }
    if(tank_case==M_KEYS) {
        assert(bg.lines && game.state!=GAME_OVER);
        assert(battle.disabled==(i>=2));
        if(i==6) assert(battle.debris && battle.dead==ENEMY_DEAD);
        if(i==18) assert(!battle.dead && !shot_busy(&shot) && enemy.ai.age==15 && game.score==1000);
        return;
    }
    if(tank_case==J_CONTROLS) {
        if(i==26 || i==27) {
            assert(!enemy.mode && !memcmp(pos+10,"REF ",4) && size==1945);
            return;
        }
        assert(!memcmp(pos+10,"PLAY ",5));
        unsigned off=i>=6 && i<=8;
        assert(enemy.mode==(i==1 || i>=9?ENEMY_AI:off?ENEMY_OFF:ENEMY_HOLD));
        assert(p[n-11]==(off?'-':i>=2 && i<=5?'S':'M'));
        if(off) {
            assert(size==841+bg.logical+hud_logical && !tank_frame.bytes && !memcmp(data,resident,745+bg.logical));
            assert(!radar.tracked && !radar.shown);
        }
        else {
            assert(size==841+bg.logical+tank_frame.bytes+tank_saved+hud_logical && tank_frame.bytes);
            if(i==1) memcpy(resident,data,size);
            if(i<=5 || i==28) {
                /* Holding the tank doesn't freeze the sweep or the alerts. */
                assert(!memcmp(data,resident,size-hud_logical));
                if(i==28) assert(!memcmp(data,resident,size));
                if(i>=2 && i<=5) assert(radar.tracked && radar.sweep);
                if(i==28) assert(!enemy.ai.age && enemy.ai.rng==AI_SEED);
                else assert(enemy.ai.age==1 && enemy.ai.rng==0x3830 && enemy.phase==15);
            }
            if(i==9) assert(enemy.ai.age==8 && enemy.ai.rng==0x3830);
            if(i==25) assert(enemy.body.z<512 && memcmp(data+745+bg.logical,resident+745+bg.logical,300));
        }
        return;
    }
    unsigned t=game_stats.steps;
    if(tank_case>=I_P) {
        assert(!memcmp(pos+10,"CYCLE ",6) && !cycle.failed);
        if(t<=32) assert(!hud_wire && size==(widescreen?1273:1153));
        else {
            assert(hud_wire && size>=hud_logical);
            assert(!memcmp(data+size-hud_logical,"\x12\0\x01",3));
            if(mode==FULL_P) assert(uart_size+47*boxes+23*pyramids+tank_saved+hud_logical-hud_wire+
                (battle.glass?234:sight_visible()?90:0)==size);
        }
        uint32_t hash=2166136261U;
        for(unsigned j=0;j<size;j++) hash=(hash^data[j])*16777619U;
        printf("cycle %u %u %08x %d %d %u %d %d %u %u %u %u %u %u %u\n",t,size,hash,
               player.x,player.z,player.yaw,enemy.body.x,enemy.body.z,enemy.ai.rng,
               game.score,game.high,game.lives,game.state,game.random,battle.dead);
        return;
    }
    if(tank_case>=M_P) {
        assert(!memcmp(pos+10,"DUEL ",5) && !battle_failure);
        if(battle.glass) {
            assert(!sight_visible() && size>=sizeof glass && !memcmp(data+size-sizeof glass,glass,sizeof glass));
            if(mode==FULL_P) assert(!memcmp(uart+uart_size-6,"\x17\0\xa0\x5f\x5a\x01",6));
        }
        uint32_t hash=2166136261U;
        for(unsigned j=0;j<size;j++) hash=(hash^data[j])*16777619U;
        printf("duel %u %u %08x %d %d %d %d %u %u %u %u\n",t,size,hash,enemy.body.x,
               enemy.body.z,shot.x,battle.incoming.z,battle.dead,battle.glass,battle.debris,enemy.ai.rng);
        return;
    }
    if(tank_case>=AIM_P) {
        assert(!memcmp(pos+10,"AIM ",4) && !sight_test.failed);
        int shown=t>32 && !sight_test.blank;
        if(shown) assert(!memcmp(data+size-96,sights[sight_test.form-RETICLE_NORMAL],96));
        if(mode==FULL_P) assert(uart_size+47*boxes+23*pyramids+tank_saved+90*shown==size);
        uint32_t hash=2166136261U;
        for(unsigned j=0;j<size;j++) hash=(hash^data[j])*16777619U;
        printf("aim %u %u %08x\n",t,size,hash);
        return;
    }
    if(tank_case>=L_P) {
        assert(!memcmp(pos+10,"AI ",3) && t<=527 && !ai_failure);
        if(t==8 || t==16) {
            assert(tank_frame.bytes && size<1500);
            memcpy(resident+(t==16?1500:0),data,size);
        }
        if(t==24 || t==32) assert(!memcmp(resident+(t==32?1500:0),data,size));
        printf("trace %u %d %d %u %u %u %u %u %u\n",t,enemy.body.x,enemy.body.z,
               enemy.body.yaw,enemy.phase,enemy.ai.target,enemy.ai.rng,enemy.ai.age,enemy.ai.pause);
        return;
    }
    if(tank_case>=K_P) {
        assert(!memcmp(pos+10,"LOW ",4) && t<=162);
        assert(impacts.live==(t>=54 && t<69));
        if(t && t<54) assert(shot.active && shot.x==776-20*(int)t);
        if(t>=54 && t<=72) assert(!shot.active && shot.x==-300 && shot.z==-90);
        if(t>72) assert(shot.x==344+20*(int)(t-72) && shot.active==(t<162));
        return;
    }
    assert(!memcmp(pos+10,"TANK ",5) && t<=483 && !shot.active && !impacts.live);
    assert(recording && recording->play && recording->count==24);
    if(t<=120) {
        unsigned base=tank_landscape(0);
        assert(size==base+(t<=60?0:312));
        assert(tank_frame.bytes==(t<=60?0:mode==FULL_P?141:312));
        if(!t) memcpy(resident,data,base);
        assert(!memcmp(data,resident,base));
    }
    if(t>60 && t<=313) {
        assert(tank_frame.vertices==28 && tank_frame.edges==40);
        assert(enemy.body.yaw==(t<=120?128:t<248?128+t-120:0));
    }
    if(t>393) assert(player.yaw==(t<=423?64:t<=453?128:192));
    observed_tank.vertices+=tank_frame.vertices;
    observed_tank.edges+=tank_frame.edges;
    observed_tank.bytes+=tank_frame.bytes;
}

static void check_tank_run(unsigned scenario) {
    tank_case=scenario; hybrid=H_SCENES; vars[0x37]=254;
    if(scenario==Z_BUSY) length[OBJ_IDS]=9;
    int direct=scenario==I_P || scenario==M_P || scenario==I_R || scenario==M_R || scenario>=Z_P;
    int conventional=scenario==J_R || scenario==K_R || scenario==L_R || scenario==AIM_R ||
                     scenario==M_R || scenario==I_R || scenario==Z_R;
    int result=conventional?run(FULL,ACK_GP,direct?START_TITLE:START_PLAY):
                            direct?launch():start_game();
    assert(result==(scenario==Z_BUSY) && !gp_pending && !live);
    if(direct) assert(title_frames==1 && menu_sync==1);
    assert(released==OBJ_IDS*object_inits+(scenario==I_KEYS || (direct && mode==FULL_P)));
    if(scenario>=Z_P) {
        assert(!sd_writes && score_frames==5 && game.high==UINT32_MAX);
        if(scenario==Z_BUSY) assert(length[OBJ_IDS]==9 && object_failed==SCORE_PAGE && mode==FULL);
        return;
    }
    if(scenario==I_KEYS) {
        assert(frame==11 && !game.release && score_script==22 && sd_writes==1);
        assert(score_frames==10 && title_frames==2 && menu_sync==2);
        hs_load();
        assert(hs_best()==54000 && !memcmp(highscores.entries[0].initials,"B&B",3));
        return;
    }
    if(scenario==M_KEYS) { assert(frame==20 && battle.disabled && mode==FULL_P); return; }
    if(scenario==J_CONTROLS) { assert(frame==30 && !enemy.phase); return; }
    assert(game_window && !game_window->error && game_window->frames==game_window->flips);
    if(scenario>=I_P) {
        assert(game_stats.steps==720 && !cycle.failed && cycle.spawns==4 && cycle.players==3);
        assert(cycle.updates==(scenario==I_P?15:0) && cycle.over_frames && cycle.unchanged);
        assert(cycle.bonus==1 && cycle.starts==1 && game.high==16000 && game.lives==3);
        assert(comparison[2].frames==1 && comparison[2].sent==
               (widescreen?(scenario==I_P?779:2995):(scenario==I_P?705:2875)));
        return;
    }
    if(scenario>=M_P) {
        assert(game_stats.steps==712 && !battle_failure && duel.releases==10);
        assert(duel.kills[0]==4 && duel.kills[1]==3 && duel.ended==24 && duel.mutual==1);
        assert(glass_calls==(scenario==M_P?34:0));
        return;
    }
    if(scenario>=AIM_P) {
        assert(game_stats.steps==368 && !sight_test.failed && sight_test.normal==130);
        assert(sight_test.target==145 && sight_test.phases==8 && sight_test.hidden==61);
        assert(sight_test.changes==4 && shot_stats.expired==1 && shot_stats.hits[0]==1);
        return;
    }
    if(scenario>=L_P) {
        assert(!ai_failure);
        for(unsigned i=0;i<2;i++) {
            assert(ai_cost[i].steps==16 && ai_cost[i].sim==4 && comparison[i].frames==2);
            assert(comparison[i].sent==comparison[0].sent);
        }
        if(scenario==L_ESC) { assert(game_stats.steps==96); return; }
        assert(game_stats.steps==527 && enemy_stats.bearings==9 && enemy_stats.direct==8);
        assert(enemy_stats.forced==1 && enemy_stats.completed==1 && enemy_stats.offset==1);
        assert(enemy_stats.voluntary==1 && enemy_stats.contacts[0]==7 && enemy_stats.contacts[1]==4);
        return;
    }
    if(scenario>=K_P) {
        assert(game_stats.steps==162 && stopped_x==620 && enemy.body.x==632);
        assert(game_stats.limited==18 && enemy_stats.motion.limited==6);
        assert(cleared==2 && shot_stats.created==1 && shot_stats.ended==1);
        assert(shot_stats.hits[0]==1 && !shot_stats.hits[1] && shot_stats.expired==1);
        assert(shot.distance==1800 && !shot.active && !impacts.live);
        return;
    }
    assert(tank_sum.vertices==observed_tank.vertices && tank_sum.edges==observed_tank.edges);
    assert(tank_sum.bytes==observed_tank.bytes);
    if(scenario==J_ESC) { assert(game_stats.steps==96 && enemy.mode); return; }
    assert(mark_count==11 && game_stats.steps==483 && game_stats.limited==9);
    assert(enemy_stats.driven==100 && enemy_stats.turned==128);
    assert(enemy_stats.motion.hits==8 && enemy_stats.motion.limited==13);
    assert(enemy_stats.contacts[0]==9 && enemy_stats.contacts[1]==5);
    assert(player.x==160 && player.z==28 && player.yaw==192);
    assert(!enemy.body.x && enemy.body.z==28 && !enemy.body.yaw);
    for(unsigned i=0;i<2;i++) {
        unsigned sent=tank_landscape(scenario==J_P)+(scenario==J_R?312:141)*i;
        assert(comparison[i].frames && comparison[i].sent==sent*comparison[i].frames);
    }
}

static void check_low_render(void) {
    hybrid=H_SCENES; mode=FULL_P;
    assert(object_init() && live==OBJ_IDS);
    geometry=1;
    const Point3 poses[]={{0,0,296},{0,0,48},{120,0,100},{-150,0,120},{0,0,-100}};
    for(unsigned i=0;i<5;i++) for(unsigned low=0;low<2;low++) {
        reset_scene(); mode=CPU;
        mesh_offsets(offsets,0);
        object(poses[i],low?LOW_BOX:HIGH_BOX,(Point3){0,45,0},0);
        flush();
        unsigned n=replay_size;
        if(!i) {
            assert(n==96 && lines==12 && transformed==8);
            assert(coordinate(replay+4)==285 && coordinate(replay+34)==(low?255:225));
        }
        reset_scene(); mode=FULL_P;
        object(poses[i],low?LOW_BOX:HIGH_BOX,(Point3){0,45,0},0);
        flush();
        assert(effective_size==n && !memcmp(replay,effective,n));
        if(!i) assert(boxes==1 && !pyramids && uart_size==49);
        else assert(!boxes && uart_size==n);
    }
    geometry=phase=0; object_release(0);
    assert(!live && released==OBJ_IDS);
}

/* Independent reference: transform local points with the general camera
 * routine, project each edge from scratch, never cull the whole object. */
static unsigned tank_view(Point3 camera,uint8_t yaw,int x,int z,uint8_t heading) {
    reset_scene();
    mode=CPU; geometry=1;
    enemy.body=(Player){.x=x,.z=z,.yaw=heading};
    tank_frame=(TankFrame){0};
    draw_tank(camera,yaw);
    unsigned size=used,drawn=lines;
    assert(tank_frame.bytes==size && tank_frame.edges==lines && tank_frame.vertices==transformed);
    memcpy(resident,cmd,size);
    MeshPoint end=pen;
    int valid=pen_valid;
    for(unsigned i=0;i<size;i+=6) {
        assert(i+6<=size && cmd[i]==25 && (cmd[i+1]==4 || cmd[i+1]==5));
        assert(coordinate(cmd+i+2)<640 && coordinate(cmd+i+4)<480);
    }
    reset_scene();
    Point3 vertices[28];
    Point3 origin=camera_raw((Point3){x,0,z},camera,yaw);
    for(unsigned i=0;i<28;i++) {
        const int8_t *v=tank_model[i];
        Point3 a=camera_raw((Point3){v[0],v[1],v[2]},(Point3){0},yaw-heading);
        vertices[i]=camera_finish((Point3){a.x+origin.x,a.y+origin.y,a.z+origin.z});
    }
    for(unsigned i=0;i<40;i++) {
        Point2 a,b;
        if(project_edge(vertices[tank_edges[i][0]],vertices[tank_edges[i][1]],&a,&b)) line(a,b);
    }
    assert(used==size && lines==drawn && !memcmp(cmd,resident,size));
    assert(valid==pen_valid && (!valid || (pen.x==end.x && pen.y==end.y)));
    return drawn;
}

/* Feed the transmitted alias views, including the selected reverse
 * routes, through the same parser as gameplay. Also compare the pen
 * consumed by the next object, not just the visible line count. */
static void check_tank_programs(void) {
    const Point3 eye={0,45,0};
    hybrid=H_SCENES; mode=FULL;
    length[TANK_INDEX+7]=9;
    select_mode(FULL_P);
    assert(mode==FULL && object_failed==TANK_FIRST+7);
    assert(length[TANK_INDEX+7]==9 && !live && !tank_live && !bg_live && !radar_live);
    length[TANK_INDEX+7]=object_failed=0;
    tank_short=TANK_SUPER-OBJ_FIRST;
    select_mode(FULL_P);
    assert(mode==FULL && object_failed==TANK_SUPER);
    assert(!live && !tank_live && !bg_live && !radar_live);
    tank_short=object_failed=init_wire=0;
    select_mode(FULL_P);
    assert(mode==FULL_P && tank_live==MODEL_IDS && model_init_bytes==MODEL_SETUP);
    assert(init_wire==INITIAL_BYTES+RADAR_BYTES+BG_BYTES+MODEL_SETUP);
    geometry=1;
    for(unsigned super=0;super<2;super++) {
        enemy.kind=super?SUPER_TANK:TANK;
        unsigned accepted=0,rejected=0,partial=0,hidden=0;
        static const int poses[][2]={
            {0,200},{0,37},{0,16},{0,-46},{0,-100},{640,512},{-640,512},
            {850,512},{-850,512},{0,512},{216,512},{0,1088},{0,2000}
        };
        battle.world=&terrain;
        for(unsigned j=0;j<=sizeof poses/sizeof *poses;j++) for(unsigned a=0;a<256;a++) {
            int fade=j==sizeof poses/sizeof *poses;
            enemy.body=(Player){.x=fade?0:poses[j][0],.z=fade?TANK_FADE+(int)a:poses[j][1],.yaw=a};
            MeshPoint end={0};
            unsigned valid=0,size=0,l=0,v=0;
            for(unsigned pass=0;pass<2;pass++) {
                reset_scene(); mode=pass?FULL_P:FULL; tank_frame=(TankFrame){0};
                emit(18); emit(0); emit(2);
                draw_tank(eye,0);
                assert(used==3+tank_frame.bytes);
                if(!pass) {
                    end=pen; valid=pen_valid; size=used; l=lines; v=transformed;
                    memcpy(resident,cmd,size);
                } else {
                    expand_block(cmd,used);
                    assert(effective_size==size && !memcmp(effective,resident,size));
                    assert(used+tank_saved==size && lines==l && transformed==v && valid==(unsigned)pen_valid);
                    assert(!valid || (end.x==pen.x && end.y==pen.y));
                    if(tank_saved) {
                        assert(tank_frame.bytes==141 && lines==40 && transformed==28);
                        accepted++;
                    } else if(!lines) hidden++;
                    else { rejected++; partial+=lines<40; }
                }
            }
        }
        enemy.body=(Player){.z=TANK_FAR};
        reset_scene(); draw_tank(eye,0);
        assert(!used && !lines);
        assert(accepted && rejected && partial && hidden);
        printf("tank %u resident=%u direct=%u partial=%u hidden=%u\n",super,accepted,rejected,partial,hidden);
        /* Collapse each pair of vertices or put the pen on either end of
         * the first edge. A rejected route must not touch the command buffer. */
        for(unsigned a=0;a<28;a++) for(unsigned b=a+1;b<=29;b++) {
            MeshPoint p[28]; uint8_t codes[28]={0};
            for(unsigned i=0;i<28;i++) p[i]=(MeshPoint){3*i,4*i};
            if(b<28) p[b]=p[a];
            reset_scene();
            pen_valid=b>=28; pen=p[b>=28?b-28:0];
            MeshPoint initial=pen;
            int valid=pen_valid;
            int hit=emit_tank(p,codes,super);
            if(!hit) {
                assert(!used && !tank_saved && !lines && pen_valid==valid && !memcmp(&pen,&initial,sizeof pen));
                continue;
            }
            assert(b<28 && used==141 && lines==40);
            expand_block(cmd,used);
            MeshPoint end=pen;
            pen=initial; pen_valid=valid; used=0;
            for(unsigned i=0;i<40;i++) {
                const uint8_t *e=super && i>=32?super_gun[i-32]:tank_edges[i];
                emit_line(p+e[0],p+e[1]);
            }
            assert(used==effective_size && used==141+tank_saved && !memcmp(cmd,effective,used));
            assert(end.x==pen.x && end.y==pen.y);
        }
    }
    geometry=phase=0; select_mode(FULL);
    assert(!live && !tank_live && !bg_live && !radar_live && !sync_error);
}

static void check_tank_render(void) {
    assert(TANK_VERTICES==28 && TANK_EDGES==40);
    unsigned degree[28]={0};
    for(unsigned i=0;i<40;i++) {
        unsigned a=tank_edges[i][0],b=tank_edges[i][1];
        assert(a<28 && b<28 && a!=b);
        degree[a]++; degree[b]++;
        for(unsigned j=0;j<i;j++) {
            unsigned x=tank_edges[j][0],y=tank_edges[j][1];
            assert(!(a==x && b==y) && !(b==x && a==y));
        }
    }
    for(unsigned i=0;i<28;i++) {
        const int8_t *v=tank_model[i];
        assert(degree[i] && v[0]>=-28 && v[0]<=28 && v[1]>=0 && v[1]<=46);
        assert((v[1]==0)==(i<4) && (v[2]==62)==(i>=24));
        if(i>=16 && i<20) assert(v[1]>SHOT_Y);
        assert(v[0]*v[0]+v[2]*v[2]<(TANK_BOUND-1)*(TANK_BOUND-1));
        for(unsigned j=0;j<i;j++) assert(memcmp(v,tank_model[j],3));
    }
    Point3 eye={0,45,0};
    const int poses[][2]={{0,52},{0,16},{0,-46},{0,-47},{56,25},{-64,35},{124,100},{-127,100},
                          {290,192},{-290,192},{0,1600},{216,512}};
    unsigned partial=0;
    for(unsigned a=0;a<256;a++) {
        assert(tank_view(eye,0,0,200,a)==40);
        assert(!tank_view(eye,0,0,-200,a));
        for(unsigned j=0;j<sizeof poses/sizeof *poses;j++) {
            unsigned n=tank_view(eye,0,poses[j][0],poses[j][1],a);
            if(n && n<40) partial++;
        }
        tank_view((Point3){-520,45,-660},a,-460,-490,37);
        tank_view((Point3){8192,45,8192},a,-8192,-8192,a);
    }
    assert(partial>256);
    /* A full tank straddles the 4096-byte block boundary. */
    geometry=0; hybrid=H_SCENES; mode=FULL_P; assert(object_init());
    geometry=1;
    for(unsigned pass=0;pass<2;pass++) {
        reset_scene(); mode=pass?FULL_P:FULL;
        for(unsigned i=0;i<681;i++) used=plot(cmd+used,4,0,0)-cmd;
        enemy.body=(Player){.z=200,.yaw=128};
        draw_tank(eye,0);
        assert(tank_frame.bytes==(pass?141:312) && lines==40 && uart_size==4086);
        flush();
        if(!pass) assert(chunk_count==2 && replay_size==4398);
        else assert(effective_size==4398 && !memcmp(replay,effective,4398));
    }
    geometry=phase=0; object_release(0);
    assert(!live && released==OBJ_IDS);
}
