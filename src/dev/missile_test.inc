/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static struct {
    uint8_t key,paused,obstacle,retry,bonus,tone,disc,burst;
} msl_view;

static void msl_fixture(unsigned key) {
    new_game();
    msl_view.paused=0;
    msl_view.burst=key=='1'?1:0;
    sound_events=(SoundEvents){0};
    waves.count=0;
    waves.stage=2;
    player.x=200;
    enemy=(Enemy){.kind=MISSILE,.mode=ENEMY_AI,.body={.x=200,.z=1536,.yaw=128},
                  .flight={.course=128,.height=FLIGHT_HEIGHT}};
    if(key=='2') {
        waves.count=1;
        game.score=35000;
    } else if(key=='B') {
        static const uint8_t sites[]={9,16,6};
        unsigned i=msl_view.obstacle++%6;
        const Obstacle *o=landscape+sites[i%3];
        enemy.body.x=player.x=o->x;
        player.z=o->z-240; enemy.body.z=o->z+240;
        enemy.flight.height=i<3?0:16;
    } else if(key=='V') {
        enemy.body.x=296; enemy.body.z=96;
        enemy.flight.height=0;
        if(msl_view.retry++&1) waves.stage=4;
    } else if(key=='4') {
        enemy.body.z=240;
        enemy.flight.height=0;
        game.score=13000;
        if(msl_view.bonus++&1) {
            game.score=98000;
            game.bonuses=1;
            game.lives++;
        }
    } else if(key=='T') {
        static const int distances[]={64,512,1536,1920,-512};
        enemy.mode=ENEMY_HOLD;
        enemy.body.z=distances[msl_view.tone++%5];
        enemy.flight.height=9;
    }
    if(game.high<game.score) game.high=game.score;
    if(msl_view.disc) disc_place(player.x-160,player.z+640,1);
    else battle.saucer=NULL;
}

static unsigned msl_input(unsigned key) {
    if(key>='a' && key<='z') key-='a'-'A';
    unsigned edge=key==msl_view.key?0:key;
    msl_view.key=key;
    switch(edge) {
    case '1': case '2': case '4': case 'B': case 'V': case 'T': msl_fixture(edge); break;
    case 'P': msl_view.paused^=1; break;
    case 'U':
        msl_view.disc^=1;
        if(msl_view.disc) {
            disc_place(player.x-160,player.z+640,1);
            battle.saucer=&saucer;
        } else {
            battle.saucer=NULL;
            saucer.state=SAUCER_WAIT;
        }
        break;
    case '6': case '7': return edge;
    }
    return key && strchr("WASDG ",key)?key:0;
}

static void msl_step(unsigned steps,int drive,int turn,int fire) {
    if(msl_view.paused || game.state==GAME_OVER) return;
    sight_clock+=steps;
    battle_play(&player,&shot,drive,turn,fire,steps,NULL,NULL,landscape,landscape_count,
                &impacts,&enemy,NULL,&battle);
    /* Reproducible combined load: a burst at simulation step 80. */
    if(!msl_view.burst) bg_advance(steps,1);
    else for(unsigned i=0;i<steps;i++) {
        if(bg_advance(1,0) && msl_view.burst) {
            if(msl_view.burst>=20 && msl_view.disc) bg_burst(msl_view.burst-20);
            if(++msl_view.burst>28) msl_view.burst=0;
        }
    }
}
