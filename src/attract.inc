/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * TITLE/SCORES, fire edge and centred layout from AGONOIDS f522c674.
 * The static page shares the score program and the idle replay buffer. */
enum { PAGE_TICKS=1200, TURN_TICKS=10 };

static unsigned title_text(void) {
    uint8_t *p=column(score_colour(replay,2),320,32,72,"AGONZONE");
    p=column(score_colour(p,1),320,356,24,"PRESS FIRE TO START");
    p=column(score_colour(p,2),320,428,12,"TOBIAS ERICHSEN & LLM - 2026");
    p=caption_at(p,replay+sizeof replay,"V" AGONZONE_RELEASE,546,456,12,628,AV_ANCHOR_START);
    unsigned n=p-replay;
    score_upload(n);
    return n;
}

/* Four camera units per model unit. At depth 400 the whole model fits
 * at every heading, including the muzzle nearest the viewer. */
static void title_frame(unsigned n,uint8_t angle,int super) {
    const int8_t (*model)[3]=super?super_model:tank_model;
    MeshPoint points[TANK_VERTICES];
    int s=sin_q14(angle),c=sin_q14(angle+64);
    for(unsigned i=0;i<TANK_VERTICES;i++) {
        const int8_t *q=model[i];
        MeshVertex v={(q[0]*c+q[2]*s)/4096,4*(q[1]-23),
                      400+(q[2]*c-q[0]*s)/4096};
        mesh_project(points+i,&v,NULL);
    }
    uint8_t *p=replay+n;
    for(unsigned i=0;i<TANK_EDGES;i++) {
        const uint8_t *edge=super && i>=32?super_gun[i-32]:tank_edges[i];
        const MeshPoint *a=points+edge[0],*b=points+edge[1];
        p=plot(plot(p,4,a->x,a->y),5,b->x,b->y);
    }
    score_present(n,p-replay-n);
    pixel_sync();
}

/* Return zero for a fresh start press, or forward a diagnostic/quit key.
 * A held button stays disarmed across page changes and renderer switches. */
static unsigned attract(int title,int rank,int failed) {
    if(!title) arcade.start_fire=START_ALL; /* Ignore the initials confirmation. */
    /* A post-game result precedes the regular title and scores. */
    enum { RESULT_PAGE, TITLE_PAGE, SCORES_PAGE };
    unsigned previous=0;
#ifndef AGONZONE_RELEASE_BUILD
    replay_size=chunk_count=0;
#endif
    for(int page=title?TITLE_PAGE:RESULT_PAGE;page<=SCORES_PAGE;page++) {
        title=page==TITLE_PAGE;
        unsigned n=title?title_text():0;
        if(title) title_frame(n,156,arcade.super_title);
        else show_scores(rank,failed);
        uint32_t start=title?ack.end:av_vdp_now();
        unsigned turn=0;
        for(;;) {
            if(sync_error) return 'Q';
            unsigned k=vdp_getKeyCode();
            if(k>='a' && k<='z') k-='a'-'A';
            unsigned edge=k!=previous?k:0;
            previous=k;
            button_edges();
            if(k==27 || k=='Q') return k;
            if(start_pressed()) return 0;
            DEV_ONLY(if(k && strchr("WCYUJKLHMIZXN9TOVBP02345678",k)) return k;)
            if(edge=='F') variant=(variant+1)%VARIANTS;
            if(edge=='R') battle.disabled^=1;
            if((edge=='G' && !object_failed) || (edge=='1' && mode!=FULL)) {
                select_mode(edge=='1' || mode==FULL_P?FULL:FULL_P);
                if(sync_error) return 'Q';
                n=title?title_text():0;
                if(title) title_frame(n,156+2*turn,arcade.super_title);
                else show_scores(rank,failed);
                continue;
            }
            uint32_t age=av_vdp_now()-start;
            if(age>=PAGE_TICKS) {
                rank=-1;
                failed=0;
                break;
            }
            if(title && age>=(turn+1)*TURN_TICKS) {
                turn=(unsigned)age/TURN_TICKS;
                title_frame(n,156+2*turn,arcade.super_title);
            }
        }
    }
    return DEMO_START;
}
