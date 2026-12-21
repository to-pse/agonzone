/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * J: shared PLAY world, fixed input intervals and three camera cuts. */
enum { TANK_STEPS=483 };
static const struct {
    uint16_t end;
    int8_t drive,turn,player_drive;
    int16_t z,player_z;
    uint8_t yaw;
} tank_script[]={
    {60,0,0,0,200,0,128}, {120,0,0,0,200,0,128},
    {248,0,1,0,200,0,0}, {278,1,0,0,288,0,0}, {313,-1,0,0,148,0,0},
    {338,0,0,1,148,96,0}, {358,0,0,-1,148,-24,0}, {393,-1,0,0,28,-24,0},
    {423,0,0,0,28,28,0}, {453,0,0,0,28,188,0}, {TANK_STEPS,0,0,0,28,28,0}
};
static struct { int16_t x,z,player_z; uint8_t yaw; } marks[sizeof tank_script/sizeof *tank_script];
static unsigned mark_count;

static void tank_test_start(void) {
    mark_count=0;
    memset(comparison,0,sizeof comparison);
    enemy.body.z=200;
    enemy.body.yaw=128;
}

static void tank_test(unsigned steps) {
    while(steps && game_stats.steps<TANK_STEPS) {
        unsigned i=mark_count,t=game_stats.steps;
        if(t==60) enemy.mode=ENEMY_TEST;
        if(t==393 || t==423 || t==453) {
            player.x=t==393?-160:t==423?0:160;
            player.z=enemy.body.z+(t==423?160:0);
            player.yaw=t==393?64:t==423?128:192;
        }
        unsigned n=tank_script[i].end-t;
        if(n>steps) n=steps;
        enemy.drive=tank_script[i].drive;
        enemy.turn=tank_script[i].turn;
        game_play(&player,&shot,tank_script[i].player_drive,0,0,n,&game_stats,NULL,
                  landscape,landscape_count,&impacts,&enemy,&enemy_stats);
        if(game_stats.steps==tank_script[i].end) {
            marks[i].x=enemy.body.x; marks[i].z=enemy.body.z;
            marks[i].yaw=enemy.body.yaw; marks[i].player_z=player.z;
            mark_count++;
        }
        steps-=n;
    }
}

static void tank_test_report(void) {
    int ok=!sync_error && game_stats.steps==TANK_STEPS &&
           enemy_stats.driven==100 && enemy_stats.turned==128 &&
           enemy_stats.motion.hits==8 && enemy_stats.motion.limited==13 &&
           enemy_stats.contacts[0]==9 && enemy_stats.contacts[1]==5 && game_stats.limited==9;
    for(unsigned i=0;i<2;i++) {
        const Comparison *c=&comparison[i];
        if(!c->frames || !c->ticks) { ok=0; continue; }
        unsigned base=mode==FULL_P?(widescreen?562:488):(widescreen?865:745);
        unsigned expected=base+(i?(mode==FULL_P?TANK_WIRE:312):0);
        if(c->sent!=expected*c->frames) ok=0;
        unsigned fps=c->frames*1200UL/c->ticks;
        printf("AB %s frames=%u ticks=%u FPS120=%u.%u I=%u G=%u GT=%u B/f=%u\n",
               i?"ON":"OFF",c->frames,c->ticks,fps/10,fps%10,c->input,c->geom,c->tx,c->sent/c->frames);
    }
    for(unsigned i=0;i<mark_count;i++) {
        if(marks[i].x || marks[i].z!=tank_script[i].z || marks[i].yaw!=tank_script[i].yaw ||
           marks[i].player_z!=tank_script[i].player_z) ok=0;
        printf("J %u X=%d Z=%d Yaw=%u playerZ=%d\n",(unsigned)tank_script[i].end,
               (int)marks[i].x,(int)marks[i].z,(unsigned)marks[i].yaw,(int)marks[i].player_z);
    }
    printf("J steps=%u err=%u %s\n",game_stats.steps,(unsigned)sync_error,
           ok?"OK":game_stats.steps<TANK_STEPS && !sync_error?"STOP":"ERR");
}
