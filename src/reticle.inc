/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
enum { RETICLE_NORMAL=0x5d, RETICLE_TARGET, PLAYER_DESTROYED_OVERLAY,
       AIM_X=320, AIM_Y=240, AIM_SCALE=1 };

/* Compile the two mirrored halves straight into standalone PLOT streams.
 * The last world primitive leaves green selected. HUD always starts a MOVE. */
#define XY(v) ((v)&255),((v)>>8)
#define PT(op,x,y) 25,op,XY(AIM_X+(x)*AIM_SCALE),XY(AIM_Y+(y)*AIM_SCALE)
#define OPEN(s) PT(4,0,104*s),PT(5,0,46*s), \
    PT(4,-46,30*s),PT(5,-46,40*s),PT(5,-40,46*s), \
    PT(5,40,46*s),PT(5,46,40*s),PT(5,46,30*s)
#define LOCK(s) PT(4,0,104*s),PT(5,0,20*s), \
    PT(4,-20,20*s),PT(5,-46,46*s),PT(5,-8,46*s), \
    PT(4,8,46*s),PT(5,46,46*s),PT(5,20,20*s)
static const uint8_t sight_source[][96]={
    {OPEN(1),OPEN(-1)}, {LOCK(1),LOCK(-1)}
};
#undef LOCK
#undef OPEN
#undef PT
#define M(x,y) 25,4,XY(x),XY(y)
#define D(x,y) 25,5,XY(x),XY(y)
static const uint8_t glass_source[]={
    M(284,257),D(320,278),D(359,244),D(333,211),D(292,220),D(284,257),
    M(0,406),D(114,325),D(156,330),D(242,268),D(284,257),D(359,244),
    D(424,274),D(483,268),D(639,367),
    M(320,278),D(340,334),D(332,375),D(396,479),
    M(340,334),D(425,372),D(475,432),
    M(292,220),D(223,166),D(194,164),D(130,59),D(29,0),
    M(223,166),D(128,192),D(0,132),
    M(333,211),D(375,140),D(442,119),D(498,0),
    M(442,119),D(523,143),D(639,111),
    M(156,330),D(147,399),D(61,479)
};
#undef M
#undef D
#undef XY

static uint8_t sights[2][96],glass[sizeof glass_source];

/* Preserve the central impact geometry. Extend just the four outer
 * crack segments to the wider field, stopping at the first screen edge. */
static void compile_overlay(uint8_t *p,const uint8_t *src,unsigned n) {
    for(unsigned i=0;i<n;i+=6) {
        int x=src[i+2]+256*src[i+3],y=src[i+4]+256*src[i+5];
        if(widescreen && (x==0 || x==639)) {
            int j=src[i+1]==4?i+6:i-6;
            int ax=320+aspect_dx(src[j+2]+256*src[j+3]-320);
            int ay=src[j+4]+256*src[j+5];
            int dx=320+aspect_dx(x-320)-ax,dy=y-ay;
            y=ay+(x-ax)*dy/dx;
            if(y>479) { x=ax+(479-ay)*dx/dy; y=479; }
        } else x=320+aspect_dx(x-320);
        p=plot(p,src[i+1],x,y);
    }
}

static const uint8_t *overlay_data(unsigned id) {
    return id==PLAYER_DESTROYED_OVERLAY?glass:sights[id-RETICLE_NORMAL];
}
static unsigned overlay_size(unsigned id) {
    return id==PLAYER_DESTROYED_OVERLAY?sizeof glass:sizeof sights[0];
}

static uint8_t sight_clock;
static uint8_t sight_form(const Player *p,const Player *opponent) {
    if(opponent) {
        const Radar *r=battle.radar;
        int dx=opponent->x-p->x,dz=opponent->z-p->z;
        uint8_t delta=r && r->tracked && dx==r->dx && dz==r->dz && p->yaw==r->yaw?
                      r->angle:enemy_bearing(dx,dz,p->yaw)-p->yaw;
        if((uint8_t)(delta+1)<3) return RETICLE_TARGET;
    }
    return RETICLE_NORMAL;
}

static int sight_visible(void) {
    return !(battle.dead&PLAYER_DEAD) && (!shot_busy(&shot) || (sight_clock&8));
}

static unsigned draw_sight(uint8_t form) {
    unsigned n=mode==FULL_P?6:overlay_size(form);
    if(used+n>sizeof cmd) flush();
    if(sync_error) return 0;
    if(mode==FULL_P) {
        const uint8_t call[]={23,0,0xa0,form,'Z',1};
        memcpy(cmd+used,call,6);
    } else memcpy(cmd+used,overlay_data(form),n);
    used+=n;
    lines+=form==PLAYER_DESTROYED_OVERLAY?31:form==RETICLE_NORMAL?12:10;
    pen_valid=0;
    return n;
}
