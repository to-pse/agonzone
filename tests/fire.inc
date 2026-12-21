/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
enum { F_P=1,F_R,F_ESC,F_INPUT };
static unsigned fire_case;

static uint8_t fire_key(void) {
    unsigned i=frame++;
    assert(i<100);
    if(fire_case==F_INPUT) {
        const char keys[]=".. g.gc c.c.c.q";
        assert(i<sizeof keys-1);
        return keys[i]=='.'?0:keys[i];
    }
    if(!i) return 0;
    if(i==1) return ' '; /* active before U; must be reset */
    if(i==2) { assert(shot.active); return 'U'; }
    if(fire_case==F_ESC && i==7) return 27;
    return "g TCw"[i%5];
}

static void fire_hud(const uint8_t *p,unsigned n) {
    unsigned i=frame-1;
    const uint8_t *pos=memchr(p+10,25,n-10);
    assert(pos && pos+15<=p+n);
    if(fire_case==F_INPUT && (i==6 || i==7 || i==10 || i==11)) {
        assert(!memcmp(pos+10,"REF ",4) && !shot.active && !shot.pending && !impacts.live);
        assert(uart_size==1245 && effective_size==1945);
        return;
    }
    if(shot_busy(&shot)) assert(!memcmp(p+n-9," SHOT",5));
    else assert(!memcmp(p+n-10," READY",6));
    if(fire_case!=F_INPUT) {
        if(i==1) return;
        assert(!enemy.mode && !tank_frame.bytes);
        assert(!memcmp(pos+10,"FIRE ",5));
        unsigned t=game_stats.steps;
        assert(t<=268 && shot_stats.launched==(unsigned)((t>0)+(t>29)+(t>94)+(t>178)));
        assert(player.yaw==(t<=30?0:t<=94?2*(t-30):t<=110?128:t<=142?128-2*(t-110):
                            t<=146?64:t<=178?64+2*(t-146):128));
        assert(!player.z && player.x==(t<=142?0:t<=146?6*(int)(t-142):24));
        assert(impacts.live==((t>=15 && t<30) || (t>=44 && t<59) || (t>=110 && t<125)));
        if(t>=15 && t<30) assert(!shot.active && shot.impact && shot.z==320);
        if(t>=110 && t<125) assert(!shot.active && impacts.slots[0].point.z2==-685);
        if(t>178) assert(shot.x==24 && shot.z==-24-20*(int)(t-178));
        return;
    }
    assert(!memcmp(pos+10,"PLAY ",5));
    const uint8_t *data=mode==FULL_P?effective:uart;
    unsigned size=mode==FULL_P?effective_size:uart_size;
    unsigned prefix=745+bg.logical+tank_frame.bytes+tank_saved;
    if(i==1) {
        assert(!shot.active && size==prefix+96+hud_logical && uart_size==494+bg.wire+tank_frame.bytes+hud_wire);
        memcpy(resident,data,size);
    } else if(i<=5) {
        unsigned extra=i<=3?42:108;
        if(i<=3) assert(shot.active && shot.z==184);
        else assert(!shot.active && shot.z==320 && impacts.live==1 && impacts.slots[0].left==14);
        unsigned shown=sight_visible()!=0;
        assert(size==prefix+extra+96*shown+hud_logical && uart_size==(mode==FULL_P?488:745)+bg.wire+tank_frame.bytes+extra+shown*(mode==FULL_P?6:96)+hud_wire);
        assert(visible==10 && transformed==(i<=3?66:64)+28 && lines==(i<=3?96:100)+40+12*shown+hud_lines+bg.lines);
        assert(!memcmp(data,resident,745+bg.logical)); /* fixed landscape, moving enemy */
        if(i==2 || i==4) memcpy(resident,data,size);
        else assert(!memcmp(data,resident,size)); /* G retains the entire pose */
    } else if(i==9) {
        assert(shot.active && shot.z==184 && player.z==48);
    } else if(i==13) {
        assert(shot.active && shot.z==184 && !shot.x && player.z<0 && player.yaw==16);
    } else assert(!shot.active && !shot.pending);
}

static void check_fire(unsigned scenario) {
    fire_case=scenario; hybrid=H_SCENES; vars[0x37]=254;
    int result=scenario==F_R?run(FULL,ACK_GP,1):start_game();
    assert(!result && !gp_pending && !live && released==OBJ_IDS*object_inits);
    if(scenario==F_INPUT) { assert(frame==15 && shot.active); return; }
    assert(game_window && !game_window->error && game_window->frames==game_window->flips);
    if(scenario==F_ESC) { assert(game_stats.steps==32 && shot.active); return; }
    assert(game_stats.steps==268 && shot_stats.requests==32 && shot_stats.launched==4);
    assert(shot_stats.rejected==28 && shot_stats.expired==1 && shot_stats.furthest==1800);
    assert(shot_stats.scanned==3360 && shot_stats.hits[0]==2 && shot_stats.hits[1]==1);
    assert(!shot_stats.last[0].x2 && shot_stats.last[0].z2==640);
    assert(!shot_stats.last[1].x2 && shot_stats.last[1].z2==-685);
    assert(shot_stats.created==3 && shot_stats.ended==3 && !shot_stats.replaced);
    assert(!impacts.live && !shot.active && shot.z==-1824 && shot.prev_z==-1804);
}

static int coordinate(const uint8_t *p) { return p[0]+256*p[1]; }
static unsigned diamond(int x,int z,uint8_t yaw,int valid) {
    reset_scene();
    shot=(Projectile){.x=x,.z=z,.active=1};
    pen=(MeshPoint){7,13}; pen_valid=valid;
    draw_shot(&shot,(Point3){0,45,0},yaw);
    assert(pen.x==7 && pen.y==13 && pen_valid==valid);
    if(!lines) { assert(!used); return 0; }
    assert(transformed==4 && lines<=4 && used<=60);
    assert(!memcmp(cmd,"\x12\0\x03\x19\x04",5));
    unsigned end=used-(valid?9:3);
    assert(!memcmp(cmd+end,"\x12\0\x02",3));
    if(valid) assert(!memcmp(cmd+end+3,"\x19\x04\x07\0\x0d\0",6));
    unsigned lo=480,hi=0;
    for(unsigned i=3;i<end;i+=6) {
        assert(i+6<=end && cmd[i]==25 && (cmd[i+1]==4 || cmd[i+1]==5));
        unsigned u=coordinate(cmd+i+2),v=coordinate(cmd+i+4);
        assert(u<640 && v<480);
        if(v<lo) lo=v;
        if(v>hi) hi=v;
    }
    return hi-lo;
}
static void check_shot_render(void) {
    assert(diamond(0,44,0,1)==92 && used==42 && lines==4);
    assert(diamond(0,256,0,0)==16 && used==36);
    assert(coordinate(cmd+11)==320+(widescreen?6:8));
    assert(coordinate(cmd+23)==320-(widescreen?6:8));
    assert(diamond(0,1800,0,1)==2 && lines==4);
    assert(diamond(0,2300,0,1)==2 && lines==4);
    assert(diamond(0,16,0,1)==256);
    assert(!diamond(0,15,0,1) && !transformed);
    assert(!diamond(0,-50,0,0) && !diamond(0,100,128,1));
    assert(diamond(-100,0,192,1)>0);
    assert(diamond(widescreen?167:125,100,0,1) && lines==2);
    assert(diamond(widescreen?-168:-126,100,0,1) && lines==2);
    assert(!diamond(200,100,0,1));
}

static unsigned star(int x2,int z2,int yaw,unsigned age,int valid) {
    reset_scene();
    Impact e={{x2,z2},IMPACT_LIFE-age};
    pen=(MeshPoint){7,13}; pen_valid=valid;
    draw_impact(&e,(Point3){0,45,0},yaw);
    assert(pen.x==7 && pen.y==13 && pen_valid==valid);
    if(!lines) { assert(!used); return 0; }
    assert(transformed==2 && lines<=8 && used<=108);
    unsigned end=used-(valid?9:3);
    assert(!memcmp(cmd,"\x12\0\x03\x19\x04",5) && !memcmp(cmd+end,"\x12\0\x02",3));
    if(valid) assert(!memcmp(cmd+end+3,"\x19\x04\x07\0\x0d\0",6));
    unsigned lo=480,hi=0;
    for(unsigned i=3;i<end;i+=6) {
        assert(i+6<=end && cmd[i]==25 && (cmd[i+1]==4 || cmd[i+1]==5));
        unsigned u=coordinate(cmd+i+2),v=coordinate(cmd+i+4);
        assert(u<640 && v<480);
        if(v<lo) lo=v;
        if(v>hi) hi=v;
    }
    return hi-lo;
}
static void check_star(void) {
    for(unsigned age=0;age<15;age++) {
        assert(star(0,512,0,age,1)==2*(4+5*(age/3)) && lines==8 && used==108);
        int r=4+5*(age/3);
        assert(coordinate(cmd+11)==320+(widescreen?(3*r+2)/4:r));
    }
    assert(star(0,1024,0,14,0)==24 && used==102);
    assert(star(0,32,0,14,1)==112 && lines==8);
    assert(!star(0,31,0,14,1) && !star(0,640,128,0,1));
    assert(star(-685,0,192,14,1)>0);
    assert(star(widescreen?334:250,200,0,14,1) && lines<8);
    assert(star(widescreen?-336:-252,200,0,14,0) && lines<8);
    assert(!star(400,200,0,14,1));
}
