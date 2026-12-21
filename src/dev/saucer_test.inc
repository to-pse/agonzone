/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static struct {
    uint8_t key,fixture,delay;
} disc_view;

static void disc_place(int x,int z,int vx) {
    saucer=(Saucer){.state=SAUCER_FLY,.control=COURSE_FIXED,.rng=SAUCER_SEED,
                     .x=x*32,.z=z*32,.vx=vx*32};
}

static void disc_fixture(unsigned key) {
    disc_view.fixture=key;
    disc_view.delay=0;
    new_game();
    battle.waves=NULL;
    game.score=10000;
    if(game.high<game.score) game.high=game.score;
    enemy.mode=ENEMY_HOLD;
    if(key=='V') disc_place(-320,512,2);
    else {
        disc_place(0,240,0);
        if(key=='2') {
            /* Clear muzzle path, then use the live incoming round. */
            enemy.body=(Player){.x=-240,.z=240,.yaw=64};
            shot_launch(&battle.incoming,&enemy.body,ENEMY_MUZZLE);
            sound_events.events|=S_HOSTILE;
        }
    }
}

static unsigned disc_input(unsigned key) {
    if(key>='a' && key<='z') key-='a'-'A';
    unsigned edge=key==disc_view.key?0:key;
    disc_view.key=key;
    switch(edge) {
    case 'V': case '1': case '2': disc_fixture(edge); break;
    case 'P': saucer.control=saucer.control==COURSE_PAUSED?COURSE_FIXED:COURSE_PAUSED; break;
    case '6': case '7': return edge;
    }
    return key=='A' || key=='D' || key=='G' || key==' '?key:0;
}

static void disc_preview_step(unsigned steps,int turn,int fire) {
    fire=fire && disc_view.fixture!='2';
    sight_clock+=steps;
    bg_advance(steps,1);
    if(!steps && fire && !shot_busy(&shot)) shot.pending=1;
    while(steps--) {
        int waiting=saucer.state==SAUCER_WAIT;
        battle_play(&player,&shot,0,turn,fire,1,NULL,NULL,landscape,landscape_count,
                    &impacts,&enemy,NULL,&battle);
        if(waiting && ++disc_view.delay==120) {
            disc_place(-320,512,2);
            disc_view.fixture='V';
            disc_view.delay=0;
        }
    }
}
