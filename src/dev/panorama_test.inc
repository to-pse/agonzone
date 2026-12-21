/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * A diagnostic burst supplies births only. Motion, clipping and retirement
 * always use the live particle code. */
static void bg_burst(unsigned age) {
    static const int8_t speed[BG_SLOTS][2]={{-4,9},{-2,11},{1,12},{2,10},{4,9}};
    unsigned i=age/2;
    if(!(age&1) && i<BG_SLOTS)
        volcano.slot[i]=(Ember){0,0,speed[i][0],speed[i][1],31};
}

static struct {
    uint8_t paused,hide,key,burst,turn;
} bg_view;

static void bg_preview_start(void) {
    memset(&bg_view,0,sizeof bg_view);
}

static unsigned bg_preview_input(unsigned key) {
    if(key>='a' && key<='z') key-='a'-'A';
    unsigned edge=key==bg_view.key?0:key;
    bg_view.key=key;
    switch(edge) {
    case 'P': bg_view.paused^=1; break;
    case 'A': player.yaw--; bg_view.paused=1; break;
    case 'D': player.yaw++; bg_view.paused=1; break;
    case '0': case '1': case '2':
        player.yaw=edge=='0'?0:edge=='1'?160:246;
        bg_view.paused=1;
        break;
    case 'V': bg_view.burst=1; break;
    case 'H': bg_view.hide^=1; break;
    case '6': case '7': return edge;
    }
    return key=='G' || key=='W' || key=='S'?key:0;
}

static void bg_preview_step(unsigned steps,int drive) {
    /* Never skip headings on a slow renderer. Pause freezes yaw only. */
    if(!bg_view.paused) {
        if(bg_view.turn>=4) { player.yaw++; bg_view.turn=0; }
        bg_view.turn+=steps;
    }
    if(drive) game_move(&player,drive,0,steps,landscape,landscape_count,NULL);
    if(bg_view.burst==1) {
        memset(volcano.slot,0,sizeof volcano.slot);
        volcano.rest=0;
        bg_burst(0);
        bg_view.burst++;
    } else if(bg_view.burst) {
        for(unsigned i=0;i<steps;i++) {
            if(bg_advance(1,!bg_view.burst) && bg_view.burst) {
                bg_burst(bg_view.burst-1);
                if(++bg_view.burst>40) bg_view.burst=0;
            }
        }
    } else bg_advance(steps,1);
    for(unsigned i=0;i<steps;i++) radar_step(&radar,&player,&enemy,0);
}
