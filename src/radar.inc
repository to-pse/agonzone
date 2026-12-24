/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * The last sector line ends at the origin of the next (dynamic) DRAW. */
enum { RADAR_FIRST=0x7a, FRAME_INK=0, RANGE_INK, BLOCK_INK, PREFIX_INK,
       LEFT_INK, RIGHT_INK, REAR_INK, RADAR_IDS };
static Radar radar;
static uint8_t radar_ink[2382];
static Ink radar_piece[RADAR_IDS];

static void radar_compile(void) {
    static const char *const text[]={NULL,"ENEMY IN RANGE","MOTION BLOCKED BY OBJECT",
                                    "ENEMY TO ","LEFT","RIGHT","REAR"};
    uint8_t *p=radar_ink;
    for(unsigned i=0;i<RADAR_IDS;i++) {
        uint8_t *start=p;
        if(i==FRAME_INK) {
            int x=widescreen?26:31,y=widescreen?21:25;
            int outer=aspect_dx(43),inner=aspect_dx(38);
            const int ends[][2]={{outer,0},{inner,0},{-outer,0},{-inner,0},
                                 {0,-43},{0,-38},{0,43},{0,38},
                                 {0,0},{-x,-y},{x,-y},{0,0}};
            for(unsigned k=0;k<12;k++) p=plot(p,4+(k&1),320+ends[k][0],43+ends[k][1]);
        } else {
            int x=i>PREFIX_INK?8+9*11:8;
            p=caption_at(p,radar_ink+sizeof radar_ink,text[i],x,
                         i==RANGE_INK?12:i==BLOCK_INK?32:52,11,8,AV_ANCHOR_START);
        }
        Ink *part=radar_piece+i;
        *part=(Ink){start-radar_ink,p-start,0};
        for(;start<p;start+=6) if(start[1]&1) part->lines++;
    }
}

/* The direction is independent of range and of the 3D viewing angle. */
static unsigned radar_mask(const Radar *r) {
    if(!r || (battle.dead&PLAYER_DEAD) || game.state==GAME_OVER) return 0;
    unsigned mask=1<<FRAME_INK;
    if(r->blocked && !(r->clock&16)) mask|=1<<BLOCK_INK;
    if(r->tracked && (r->clock&8)) {
        if(r->shown) mask|=1<<RANGE_INK;
        unsigned a=r->angle<128?r->angle:256-r->angle;
        if(a>=22) {
            unsigned word=a>=108?REAR_INK:r->angle<128?RIGHT_INK:LEFT_INK;
            mask|=(1<<PREFIX_INK)|(1<<word);
        }
    }
    return mask;
}

static uint8_t *radar_copy(uint8_t *p,unsigned id) {
    const Ink *part=radar_piece+id;
    memcpy(p,radar_ink+part->start,part->size);
    return p+part->size;
}

static int radar_offset(uint8_t angle,int h) {
    /* 40 * h/128 * sin(angle), h=128 for the sweep. */
    int32_t q=(int32_t)sin_q14(angle)*(5*h);
    return (q+(1L<<17)-(q<0))>>18;
}

/* radar_offset(angle,128) before aspect correction. Regenerate with
 * the frame_balance host fixture: radar-table. */
static const int8_t sweep_offset[256]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,13,14,
    15,16,17,18,19,20,21,21,22,23,24,25,25,26,27,28,
    28,29,30,30,31,32,32,33,33,34,34,35,35,36,36,37,
    37,37,38,38,38,39,39,39,39,39,40,40,40,40,40,40,
    40,40,40,40,40,40,40,39,39,39,39,39,38,38,38,37,
    37,37,36,36,35,35,34,34,33,33,32,32,31,30,30,29,
    28,28,27,26,25,25,24,23,22,21,21,20,19,18,17,16,
    15,14,13,13,12,11,10,9,8,7,6,5,4,3,2,1,
    0,-1,-2,-3,-4,-5,-6,-7,-8,-9,-10,-11,-12,-13,-13,-14,
    -15,-16,-17,-18,-19,-20,-21,-21,-22,-23,-24,-25,-25,-26,-27,-28,
    -28,-29,-30,-30,-31,-32,-32,-33,-33,-34,-34,-35,-35,-36,-36,-37,
    -37,-37,-38,-38,-38,-39,-39,-39,-39,-39,-40,-40,-40,-40,-40,-40,
    -40,-40,-40,-40,-40,-40,-40,-39,-39,-39,-39,-39,-38,-38,-38,-37,
    -37,-37,-36,-36,-35,-35,-34,-34,-33,-33,-32,-32,-31,-30,-30,-29,
    -28,-28,-27,-26,-25,-25,-24,-23,-22,-21,-21,-20,-19,-18,-17,-16,
    -15,-14,-13,-13,-12,-11,-10,-9,-8,-7,-6,-5,-4,-3,-2,-1,
};

static uint8_t *draw_radar(uint8_t *p,const Radar *r,unsigned mask) {
    for(unsigned i=0;i<RADAR_IDS;i++) if(mask&(1<<i)) {
        p=mode==FULL_P?hud_call(p,RADAR_FIRST+i-HUD_FIRST):radar_copy(p,i);
        hud_logical+=radar_piece[i].size;
        hud_lines+=radar_piece[i].lines;
        if(i!=FRAME_INK) continue;
        uint8_t *start=p;
        p=plot(p,5,320+aspect_dx(sweep_offset[r->sweep]),43-sweep_offset[(uint8_t)(r->sweep+64)]);
        hud_lines++;
        if(r->shown>=0x40) {
            int x=320+aspect_dx(radar_offset(r->angle,r->range_bin));
            int y=43-radar_offset(r->angle+64,r->range_bin);
            if(r->shown>=0xc0) p=plot(plot(p,4,x-1,y-1),0x61,widescreen?1:2,2);
            else p=plot(p,0x45,x,y);
        }
        hud_logical+=p-start;
    }
    return p;
}
