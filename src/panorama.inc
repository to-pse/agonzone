/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
enum { BG_FIRST=0x83, BG_MOON=8, BG_IDS=9, BG_SLOTS=5, BG_MAX=216 };
static unsigned bg_owned,bg_init_bytes;
static uint8_t bg_ink[50*6];
/* A starts at yaw 224. Each entry points at the first DRAW, never a MOVE. */
static const uint8_t bg_start[]={0,5,9,15,19,24,30,36,40,50};
static const uint8_t bg_height[]={0,0,10,5,0,8,49,4};
static int bg_width,moon_anchor,moon_radius;
static struct { uint8_t wire,logical,moon,lines,points; DEV_ONLY(uint8_t segments;) } bg;

static unsigned bg_edges(unsigned i) { return bg_start[i+1]-bg_start[i]; }
static const uint8_t *bg_data(unsigned i) { return bg_ink+6*bg_start[i]; }

static void bg_compile(void) {
    /* Absolute anchors, expressed in the 280 px design grid. Round once,
     * then take differences. The cone and crescent use local aspect_dx. */
    static const struct { uint16_t x; uint8_t h; } ridge[]={
        {44,20},{88,11},{142,26},{212,7},{280,0},
        {87,18},{118,29},{194,12},{280,10},
        {55,24},{83,16},{127,36},{150,26},{225,12},{280,5},
        {61,14},{132,24},{178,9},{280,0},
        {82,21},{140,11},{183,30},{232,18},{280,8},
        {56,22},{115,12},{216,18},{249,34},{272,54},{280,49},
        {8,54},{37,29},{64,12},{137,24},{190,15},{280,4},
        {73,14},{168,29},{219,9},{280,0}
    };
    static const int8_t moon[][2]={
        {-12,10},{-2,16},{10,12},{16,2},{12,-10},{3,-16},
        {6,-6},{1,3},{-7,5},{-16,-3}
    };
    bg_width=widescreen?244:280;
    moon_anchor=7*bg_width+strip_offset(22,bg_width,5);
    moon_radius=aspect_dx(16);
    uint8_t *p=bg_ink;
    for(unsigned i=0;i<8;i++) {
        int x=0,y=-bg_height[i];
        for(unsigned j=bg_start[i];j<bg_start[i+1];j++) {
            int u=ridge[j].x;
            int nx=i==5 && u>=216?bg_width+aspect_dx(u-280):
                   i==6 && u<=64?aspect_dx(u):(u*bg_width+140)/280;
            p=relative_draw(p,&x,&y,nx,-ridge[j].h);
        }
    }
    int x=-moon_radius,y=-3;
    for(unsigned i=0;i<10;i++)
        p=relative_draw(p,&x,&y,aspect_dx(moon[i][0]),moon[i][1]);
}

typedef struct { int8_t x,y,vx,vy; uint8_t ttl; } Ember;
static struct {
    Ember slot[BG_SLOTS];
    uint16_t rng;
    uint8_t rest;
} volcano;

static void bg_reset(void) {
    memset(&volcano,0,sizeof volcano);
    volcano.rng=0x4d35;
}

static unsigned bg_random(void) {
    unsigned x=volcano.rng;
    x^=(x<<7)&0xffff;
    x^=x>>9;
    x^=(x<<8)&0xffff;
    return volcano.rng=x;
}

/* Even the longest flight ends before x or y can exceed signed byte range. */
static void bg_tick(int natural) {
    for(unsigned i=0;i<BG_SLOTS;i++) {
        Ember *e=volcano.slot+i;
        if(e->ttl) {
            if(!--e->ttl) continue;
            e->y+=--e->vy;
            if(e->y<=-100) e->ttl=0;
            else e->x+=e->vx;
        } else if(natural && !(bg_random()&7)) {
            unsigned bits=bg_random();
            int vx=1+(bits&3);
            *e=(Ember){0,0,bits&4?-vx:vx,5+((bits>>3)&7),31};
        }
    }
}

static unsigned bg_advance(unsigned steps,int natural) {
    steps+=volcano.rest;
    volcano.rest=steps&3;
    unsigned ticks=steps>>2;
    for(unsigned i=0;i<ticks;i++) bg_tick(natural);
    return ticks;
}

static uint8_t *bg_program(uint8_t *p,unsigned i) {
    unsigned n=bg_edges(i);
    bg.lines+=n;
    return strip_program(p,bg_data(i),6*n,0x5a00+BG_FIRST+i,mode==FULL_P);
}

static int bg_round(int v,unsigned shift) {
    int half=1<<(shift-1);
    return v<0?-((-v+half)>>shift):(v+half)>>shift;
}

/* Called directly after the horizon, with green selected and bg zeroed. */
static void draw_panorama(uint8_t yaw) {
    if(used+BG_MAX>sizeof cmd) flush();
    if(sync_error) return;
    int offset=strip_offset(yaw&31,bg_width,5);
    int scroll=(yaw>>5)*bg_width+offset;
    StripStart s=strip_start(320-offset,((yaw>>5)+1)&7,bg_width,8);
    uint8_t *p=plot(cmd+used,4,s.x,240-bg_height[s.index]);
    while(s.x<640) {
        p=bg_program(p,s.index);
#ifndef AGONZONE_RELEASE_BUILD
        bg.segments++;
#endif
        s.index=(s.index+1)&7;
        s.x+=bg_width;
    }
    int x=320+strip_delta(moon_anchor,scroll,8*bg_width);
    if(x>=-moon_radius && x<=639+moon_radius) {
        p=bg_program(plot(p,4,x-moon_radius,142),BG_MOON);
        bg.moon=1;
    }
    x=320+strip_delta(5*bg_width,scroll,8*bg_width);
    if(x>=-46 && x<=639+46) for(unsigned i=0;i<BG_SLOTS;i++) {
        const Ember *e=volcano.slot+i;
        if(e->ttl<8) continue;
        int px=x+(widescreen?bg_round(3*e->x,3):bg_round(e->x,1));
        if((unsigned)px>=640) continue;
        p=plot(p,0x45,px,190-bg_round(e->y,1));
        bg.points++;
    }
    bg.wire=p-(cmd+used);
    bg.logical=6*(1+bg.lines+bg.moon+bg.points);
    used+=bg.wire;
    lines+=bg.lines+bg.points;
    pen_valid=0;
}
