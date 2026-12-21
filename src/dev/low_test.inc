/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * K: approach the low box at (560,-60) on two parallel tracks. */
enum { LOW_STEPS=72+SHOT_LIFE };
static int stopped_x;
static unsigned cleared;

static void low_test_start(void) {
    player.x=800; player.z=-90; player.yaw=192;
    enemy=(Enemy){.body={.x=800,.z=-30,.yaw=192},.mode=ENEMY_TEST};
    stopped_x=cleared=0;
}

static void low_test(unsigned steps) {
    static const unsigned ends[]={1,13,48,54,72,73,85,LOW_STEPS};
    while(steps && game_stats.steps<LOW_STEPS) {
        unsigned t=game_stats.steps,i=0;
        while(t>=ends[i]) i++;
        unsigned n=ends[i]-t;
        if(n>steps) n=steps;
        if(t==72) {
            player.x=320; player.yaw=64;
            enemy.mode=ENEMY_OFF;
        }
        enemy.drive=t<48;
        game_play(&player,&shot,t<48,0,t==0 || t==72,n,&game_stats,&shot_stats,
                  landscape,landscape_count,&impacts,&enemy,&enemy_stats);
        t=game_stats.steps;
        if(t==48) stopped_x=player.x;
        if((t==13 || t==85) && shot.active && shot.z==-90 && shot.distance==260 &&
           shot.x==(t==13?516:604) && !impacts.live && shot_stats.created==(unsigned)(t==85))
            cleared++;
        steps-=n;
    }
}

static void low_test_report(void) {
    HitPoint hit=shot_stats.last[0];
    int ok=!sync_error && game_stats.steps==LOW_STEPS && stopped_x==620 &&
           player.z==-90 && enemy.body.x==632 && enemy.body.z==-30 &&
           game_stats.hits==18 && game_stats.limited==18 &&
           enemy_stats.motion.hits==6 && enemy_stats.motion.limited==6 &&
           cleared==2 && shot_stats.launched==2 && shot_stats.hits[0]==1 &&
           !shot_stats.hits[1] && hit.x2==-600 && hit.z2==-180 &&
           shot_stats.created==1 && shot_stats.ended==1 && !impacts.live &&
           shot_stats.expired==1 && !shot.active && shot.distance==SHOT_RANGE &&
           shot.x==2144 && shot.z==-90;
    printf("LOW playerX=%d enemyX=%d cleared=%u hitX2=%d hitZ2=%d\n",
           stopped_x,enemy.body.x,cleared,hit.x2,hit.z2);
    printf("K steps=%u shots=%u expired=%u range=%u err=%u %s\n",game_stats.steps,
           shot_stats.launched,shot_stats.expired,shot.distance,(unsigned)sync_error,
           ok?"OK":game_stats.steps<LOW_STEPS && !sync_error?"STOP":"ERR");
}
