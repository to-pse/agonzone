/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * AGONOIDS vectorfont.c (f522c674) paths and relative PLOT conversion
 * are now supplied by AGONVEC. The game owns the layout and programs. */
static av_display display;
enum { HUD_FIRST=PLAYER_DESTROYED_OVERLAY+1, LIFE_ICON=20, OVER_TEXT,
       SCORE_TEXT, HIGH_TEXT, LIFE_ROW, HUD_LAST=HUD_FIRST+LIFE_ROW,
       DIGITS=10, HUD_ROWS=3 };
typedef struct { unsigned start,size,lines; } Ink;
typedef struct {
    uint32_t value;
    uint8_t cell[DIGITS]; /* relative program index + 1, zero for blank */
    unsigned size,lines;
} HudRow;
/* 2 x 84 digit points, 59 + 45 + 75 caption points, 17 icon points. */
static uint8_t ink[6*(168+59+45+75+17)];
static Ink piece[LIFE_ROW+1];
static HudRow board[HUD_ROWS];
static uint16_t cell_x[HUD_ROWS][DIGITS];
static unsigned hud_wire,hud_logical,hud_lines;
DEV_ONLY(static unsigned hud_updates;)

/* Each visible cell starts with its own MOVE. No drawing pen is shared
 * between independent programs or with the live geometry stream. */
static uint8_t *caption_at(uint8_t *p,uint8_t *end,const char *s,int x,int y,
                           unsigned height,int anchor,av_anchor align) {
    av_text_size size;
    av_plot_writer w;
    av_text_layout at={anchor,y,x-anchor,align,AV_ANCHOR_START,AV_TEXT_SKIP_EXTRA};
    if(!av_text_prepare(&size,&display,height) || !av_plot_init(&w,p,end-p) ||
       av_text_write_relative(&w,&size,&at,s,strlen(s))!=AV_TEXT_OK) {
        sync_error=REPLAY_LIMIT;
        return p;
    }
    return w.next;
}

static unsigned cell_count(unsigned row) { return row==2?MAX_LIVES:DIGITS; }

/* A fixed 12-byte slot is MOVE + CALL or MOVE + relative MOVE(0,0).
 * FULL-R emits the very same stream with the inner CALL expanded. */
static uint8_t *hud_call(uint8_t *p,unsigned id) {
    *p++=23; *p++=0; *p++=0xa0; *p++=HUD_FIRST+id; *p++='Z'; *p++=1;
    return p;
}
static uint8_t *copy_ink(uint8_t *p,unsigned id) {
    memcpy(p,ink+piece[id].start,piece[id].size);
    return p+piece[id].size;
}
static uint8_t *cells(uint8_t *p,unsigned row,unsigned first,unsigned end,int resident) {
    static const unsigned y[]={36,66,12};
    for(unsigned i=first;i<end;i++) {
        unsigned c=board[row].cell[i];
        p=plot(p,4,cell_x[row][i],y[row]);
        if(!c) p=plot(p,0,0,0);
        else p=resident?hud_call(p,c-1):copy_ink(p,c-1);
    }
    return p;
}

/* Integer formatting from AGONOIDS textformat.c, directly into the
 * right-aligned cell indices. No formatting on unchanged frames. */
static uint8_t *change_row(uint8_t *p,unsigned row,uint32_t value) {
    HudRow *r=board+row;
    uint8_t next[DIGITS]={0};
    unsigned n=cell_count(row);
    r->value=value;
    if(row==2) {
        for(unsigned i=0;i<value;i++) next[i]=LIFE_ICON+1;
    } else {
        unsigned i=n;
        do {
            next[--i]=row*10+1+value%10;
            value/=10;
        } while(value || i>n-3);
    }
    unsigned first=n,end=0;
    const Ink *label=piece+SCORE_TEXT+row;
    r->size=label->size+6*n;
    r->lines=label->lines;
    for(unsigned i=0;i<n;i++) {
        if(next[i]!=r->cell[i]) {
            if(first==n) first=i;
            end=i+1;
            r->cell[i]=next[i];
        }
        if(next[i]) {
            const Ink *part=piece+next[i]-1;
            r->size+=part->size;
            r->lines+=part->lines;
        } else r->size+=6;
    }
    if(!p || first==n || mode!=FULL_P) return p;
    unsigned offset=label->size+12*first;
    uint8_t set[]={23,0,0xa0,HUD_FIRST+SCORE_TEXT+row,'Z',5,0xc2,
                   offset,offset>>8,12*(end-first),0};
    memcpy(p,set,sizeof set);
#ifndef AGONZONE_RELEASE_BUILD
    hud_updates++;
#endif
    return cells(p+sizeof set,row,first,end,1);
}

#include "radar.inc"

static void hud_compile(void) {
    if(piece[0].size) return;
    av_display_init(&display,widescreen?AV_ASPECT_16_9:AV_ASPECT_4_3);
    radar_compile();
    for(unsigned i=0;i<2;i++) compile_overlay(sights[i],sight_source[i],sizeof sights[i]);
    compile_overlay(glass,glass_source,sizeof glass);
    enum { RIGHT=632 };
    static const int x[]={484,508,376},advance[]={15,12,35};
    for(unsigned row=0;row<HUD_ROWS;row++)
        for(int i=0;i<(int)cell_count(row);i++)
            cell_x[row][i]=av_display_x(&display,RIGHT,x[row]+i*advance[row]-RIGHT);
    uint8_t *p=ink;
    av_text_size digits;
    for(unsigned i=0;i<=HIGH_TEXT;i++) {
        uint8_t *start=p;
        if(i<LIFE_ICON) {
            av_plot_writer w;
            if((!(i%10) && !av_text_prepare(&digits,&display,i?12:20)) ||
               !av_plot_init(&w,p,ink+sizeof ink-p) ||
               av_text_glyph_relative(&w,&digits,av_font_lookup('0'+i%10))!=AV_TEXT_OK) {
                sync_error=REPLAY_LIMIT;
                return;
            }
            p=w.next;
        } else if(i==LIFE_ICON) {
            /* Own side view: track, hull, turret, barrel. */
            static const int8_t tank[][2]={
                {0,9},{4,5},{19,5},{23,9},{19,13},{4,13},{0,9},{23,9},
                {6,5},{8,0},{15,0},{17,5},{16,2},{27,2},{27,3},{16,3},{16,2}
            };
            int prev=0,y=0;
            for(unsigned j=0;j<sizeof tank/sizeof *tank;j++) {
                int nx=av_display_dx(&display,tank[j][0]);
                p=plot(p,j!=0 && j!=8 && j!=12,nx-prev,tank[j][1]-y);
                prev=nx; y=tank[j][1];
            }
        } else if(i==OVER_TEXT) p=caption_at(p,ink+sizeof ink,"GAME OVER",320,164,32,320,AV_ANCHOR_CENTER);
        else if(i==SCORE_TEXT) p=caption_at(p,ink+sizeof ink,"SCORE",376,36,20,RIGHT,AV_ANCHOR_START);
        else p=caption_at(p,ink+sizeof ink,"HIGH SCORE",376,66,12,RIGHT,AV_ANCHOR_START);
        piece[i].start=start-ink;
        piece[i].size=p-start;
        for(;start<p;start+=6) if(start[1]==1) piece[i].lines++;
    }
    change_row(NULL,0,0);
    change_row(NULL,1,0);
    change_row(NULL,2,START_LIVES);
}

static unsigned hud_program(uint8_t *p,unsigned id) {
    unsigned i=id-HUD_FIRST;
    uint8_t *end=copy_ink(p,i);
    if(i>=SCORE_TEXT) end=cells(end,i-SCORE_TEXT,0,cell_count(i-SCORE_TEXT),1);
    return end-p;
}

static void draw_board(const Game *g) {
    /* P: three complete SETs plus four CALLs and two GCOLs. R: reserve
     * the actual expanded length so normal scenes fit in one send. */
    unsigned reserve=3*11+12*(2*DIGITS+MAX_LIVES)+4*6+6;
    if(mode!=FULL_P) {
        reserve=6+(g->state==GAME_OVER?piece[OVER_TEXT].size:0);
        for(unsigned row=0;row<HUD_ROWS;row++) {
            uint32_t v=row==0?g->score:row==1?g->high:g->lives;
            if(board[row].value!=v) change_row(NULL,row,v);
            reserve+=board[row].size;
        }
    }
    unsigned mask=radar_mask(battle.radar);
    if(used+reserve>sizeof cmd) flush();
    if(sync_error) return;
    uint8_t *start=cmd+used,*p=start;
    *p++=18; *p++=0; *p++=1;
    hud_logical=6; hud_lines=0;
    for(unsigned row=0;row<HUD_ROWS;row++) {
        if(mode==FULL_P) {
            uint32_t v=row==0?g->score:row==1?g->high:g->lives;
            if(board[row].value!=v) p=change_row(p,row,v);
            p=hud_call(p,SCORE_TEXT+row);
        } else p=cells(copy_ink(p,SCORE_TEXT+row),row,0,cell_count(row),0);
        hud_logical+=board[row].size;
        hud_lines+=board[row].lines;
    }
    hud_wire=0;
    if(mask) {
        /* Ten-digit rows plus all three alerts can exceed one chunk.
         * Split only between complete blocks, with red still selected. */
        unsigned extra=18+3;
        for(unsigned i=0;i<RADAR_IDS;i++) if(mask&(1<<i))
            extra+=mode==FULL_P?6:radar_piece[i].size;
        if((unsigned)(p-cmd)+extra>sizeof cmd) {
            hud_wire=p-start;
            used+=hud_wire;
            flush();
            if(sync_error) return;
            p=start=cmd;
        }
        p=draw_radar(p,battle.radar,mask);
    }
    *p++=18; *p++=0; *p++=2;
    if(g->state==GAME_OVER) {
        p=mode==FULL_P?hud_call(p,OVER_TEXT):copy_ink(p,OVER_TEXT);
        hud_logical+=piece[OVER_TEXT].size;
        hud_lines+=piece[OVER_TEXT].lines;
    }
    hud_wire+=p-start;
    used+=p-start;
    lines+=hud_lines;
    pen_valid=0;
}
