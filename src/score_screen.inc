/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONOIDS f522c674: arcade_tick, keyboard_buttons, center and menu_render.
 * The two post-game screens use the idle replay buffer, never a play frame. */
static const char initials_charset[]=AV_SCORES_ALPHABET;
enum { initials_charset_count=sizeof initials_charset-1,
       INITIALS_TIMEOUT=15*60, SCORE_PAGE=HUD_LAST+1,
       NAME_BYTES=3+18*6+4*6, CLOCK_BYTES=18*6 };
typedef struct {
    char name[4];
    unsigned position,previous,repeat_dir,repeat_age,idle;
} Entry;

static int entry_tick(Entry *e,unsigned b) {
    unsigned edge=b&~e->previous,dir=b&15;
    e->previous=b;
    if(dir!=e->repeat_dir) { e->repeat_dir=dir; e->repeat_age=0; }
    else if(dir && ++e->repeat_age==18) {
        edge|=dir;
        e->repeat_age-=5;
    }
    if(b) e->idle=0;
    else if(++e->idle>=INITIALS_TIMEOUT) return 1;
    if(edge&4) e->position=(e->position+2)%3;
    if(edge&8) e->position=(e->position+1)%3;
    if(edge&3) {
        unsigned k=strchr(initials_charset,e->name[e->position])-initials_charset;
        k=(k+((edge&1)?1:initials_charset_count-1))%initials_charset_count;
        e->name[e->position]=initials_charset[k];
    }
    if(edge&16) {
        if(e->position==2) return 1;
        e->position++;
    }
    return 0;
}

static uint8_t *score_colour(uint8_t *p,unsigned colour) {
    *p++=18; *p++=0; *p++=colour;
    return p;
}

static uint8_t *column(uint8_t *p,int x,int y,int size,const char *s) {
    int width=((int)strlen(s)-1)*(size*5/6+2)+size*4/6;
    return caption(p,s,x-width/2,y,size);
}

static void number(char *line,uint32_t value,unsigned width) {
    TextFormat tf;
    text_begin(&tf,line,11);
    text_uint(&tf,value,width,'0');
}

/* One additional ID on first use, released in reverse order with the HUD.
 * Probe the whole page once, never during a cursor or countdown update. */
static void score_upload(unsigned n) {
    if(mode!=FULL_P) return;
    if(object_owned==OBJ_IDS) {
        if(!buffer_claim(SCORE_PAGE)) goto fail;
        object_owned++;
    }
    uint8_t header[]={23,0,0xa0,SCORE_PAGE,'Z',2,23,0,0xa0,SCORE_PAGE,'Z',0,n,n>>8};
    mos_puts((const char *)header,sizeof header,0);
    mos_puts((const char *)replay,n,0);
    if(buffer_probe(SCORE_PAGE,n)) { vdp_cursor_home(); return; }
fail:
    object_failed=SCORE_PAGE;
    select_mode(FULL);
}

/* Only a changed display gets a clear and a swap. The front page itself
 * retains the complete table while we wait for a fresh start press. */
static void score_present(unsigned n,unsigned tail) {
    static const char swap[]={23,0,(char)0xc3};
    cmd[0]=16;
    if(mode==FULL_P) {
        hud_call(cmd+1,SCORE_PAGE-HUD_FIRST);
        mos_puts((const char *)cmd,7,0);
        if(tail) mos_puts((const char *)replay+n,tail,0);
    } else {
        mos_puts((const char *)cmd,1,0);
        mos_puts((const char *)replay,n+tail,0);
    }
    mos_puts(swap,sizeof swap,0);
    pen_valid=0;
}

static unsigned show_scores(int highlight,int failed) {
    char line[11];
    uint8_t *p=score_colour(replay,2);
    p=column(p,320,18,32,"HIGH SCORES");
    p=column(p,158,65,12,"RANK");
    p=column(p,270,65,12,"NAME");
    p=column(p,460,65,12,"SCORE");
    p=column(p,320,398,20,"FIRE OR SPACE TO START");
    unsigned n=p-replay;
    score_upload(n);
    /* At most 141 glyphs at 108 B plus colours, headings and failure text. */
    for(int i=0;i<HS_COUNT;i++) {
        int y=92+i*28;
        p=score_colour(p,i==highlight?1:2);
        number(line,i+1,0);
        p=column(p,158,y,12,line);
        const av_score_entry *h=av_scores_at(&highscores,i);
        if(h) {
            memcpy(line,h->initials,3);
            line[3]=0;
        }
        p=column(p,270,y,12,h?line:"---");
        if(h) number(line,h->score,6);
        else strcpy(line,"------");
        p=caption(p,line,498-12*(int)strlen(line),y,12);
    }
    if(failed) p=column(score_colour(p,1),320,448,12,"SD SAVE FAILED - SCORE IN MEMORY ONLY");
    p=score_colour(p,2);
    score_present(n,p-replay-n);
    return p-replay;
}

/* Fixed slots: the longest glyph is '8' (MOVE + 17 PLOTs). The active
 * initial also has the AGONOIDS ^ mark. Pad with harmless relative MOVEs. */
static uint8_t *entry_cell(uint8_t *p,unsigned i,char c,int active) {
    char text[]={c,0};
    uint8_t *end=p+(i<3?NAME_BYTES:CLOCK_BYTES);
    if(i<3) {
        int x=244+60*i;
        p=caption(score_colour(p,active?1:2),text,x,205,48);
        if(active) p=caption(p,"^",x+12,264,12);
    } else p=caption(p,text,344+12*(i-3),425,12);
    while(p<end) p=plot(p,0,0,0);
    return p;
}

typedef struct { unsigned slots,size,position; char chars[5]; } EntryPage;

static void draw_entry(EntryPage *page,const Entry *e,uint32_t score) {
    int first=!page->size;
    if(first) {
        char line[11];
        number(line,score,6);
        uint8_t *p=score_colour(replay,2);
        p=column(p,320,25,32,"NEW HIGH SCORE!");
        p=column(p,320,85,20,line);
        p=column(p,320,135,20,"YOUR INITIALS");
        p=column(p,320,320,12,"UP/DOWN: CHAR   LEFT/RIGHT: MOVE");
        p=column(p,320,365,20,"FIRE: NEXT / SAVE");
        p=column(p,320,425,12,"SAVE IN    S");
        page->slots=p-replay;
    }
    unsigned seconds=(INITIALS_TIMEOUT-e->idle+59)/60;
    char chars[]={e->name[0],e->name[1],e->name[2],'0'+seconds/10,'0'+seconds%10};
    unsigned offset=page->slots,changed=0;
    for(unsigned i=0;i<5;i++) {
        if(i==3) {
            score_colour(replay+offset,2);
            offset+=3;
        }
        unsigned len=i<3?NAME_BYTES:CLOCK_BYTES;
        if(first || page->chars[i]!=chars[i] || (i==page->position)!=(i==e->position)) {
            entry_cell(replay+offset,i,chars[i],i==e->position);
            page->chars[i]=chars[i];
            changed++;
            if(!first && mode==FULL_P) {
                uint8_t set[]={23,0,0xa0,SCORE_PAGE,'Z',5,0xc2,offset,offset>>8,len,0};
                memcpy(cmd,set,sizeof set);
                memcpy(cmd+sizeof set,replay+offset,len);
                mos_puts((const char *)cmd,sizeof set+len,0);
            }
        }
        offset+=len;
    }
    page->position=e->position;
    page->size=offset;
    if(first) score_upload(offset);
    if(changed) score_present(offset,0);
}
