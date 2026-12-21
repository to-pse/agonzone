/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
enum { SIGHT_STEPS=368 };
static struct {
    unsigned normal,target,hidden,phases,changes,failed,frames,wire;
    uint8_t form,blank;
} sight_test;

static void sight_start(void) {
    memset(&sight_test,0,sizeof sight_test);
    memset(comparison,0,sizeof comparison);
    enemy.mode=ENEMY_HOLD;
    enemy.body=(Player){.x=60,.z=200,.yaw=128};
}

static void sight_run(unsigned steps) {
    while(steps-- && game_stats.steps<SIGHT_STEPS) {
        unsigned t=game_stats.steps+1;
        switch(t) {
        case 65: enemy.body.x=0; break;
        case 97: player.yaw=255; break;
        case 113: player.yaw=1; break;
        case 129: player.yaw=254; break;
        case 145: player.yaw=2; break;
        case 161: player.yaw=0; enemy.body.z=-200; break;
        case 177: enemy.mode=ENEMY_OFF; enemy.body.z=200; break;
        case 193: enemy.mode=ENEMY_HOLD; enemy.body.z=512; break;
        case 225: player.yaw=64; enemy.body=(Player){.x=200,.yaw=192}; break;
        case 321: player.yaw=0; break;
        }
        game_play(&player,&shot,0,0,t==225 || t==329,1,&game_stats,&shot_stats,
                  landscape,landscape_count,&impacts,&enemy,NULL);
        sight_clock++;
        uint8_t form=sight_form(&player,enemy.mode?&enemy.body:NULL);
        int target=(t>64 && t<=128) || (t>192 && t<=320);
        int busy=(t>=225 && t<=313) || (t>=329 && t<=357);
        int blank=!sight_visible();
        if((target!=(form==RETICLE_TARGET) || busy!=shot_busy(&shot) ||
            blank!=(busy && t%16<8) || (t==343 && !impacts.live)) && !sight_test.failed)
            sight_test.failed=t;
        if(sight_test.form && sight_test.form!=form) sight_test.changes++;
        sight_test.form=form;
        if(blank && !sight_test.blank) sight_test.phases++;
        sight_test.blank=blank;
        if(t<=32) continue; /* control view without overlay */
        if(blank) sight_test.hidden++;
        else if(form==RETICLE_TARGET) sight_test.target++;
        else sight_test.normal++;
    }
}

static void sight_report(void) {
    int ok=!sync_error && !sight_test.failed && game_stats.steps==SIGHT_STEPS &&
        sight_test.normal==130 && sight_test.target==145 && sight_test.hidden==61 &&
        sight_test.phases==8 && sight_test.changes==4 && shot_stats.expired==1 &&
        shot_stats.hits[0]==1 && sight_test.wire==sight_test.frames*(mode==FULL_P?6:96);
    for(unsigned i=0;i<2;i++) {
        const Comparison *c=&comparison[i];
        if(!c->frames || !c->ticks) continue;
        unsigned fps=c->frames*1200UL/c->ticks;
        printf("H %s frames=%u FPS120=%u.%u B/f=%u\n",i?"ON":"OFF",c->frames,
               fps/10,fps%10,c->sent/c->frames);
    }
    printf("H normal=%u target=%u hidden=%u phases=%u changes=%u limits=+/-1,2\n",
           sight_test.normal,sight_test.target,sight_test.hidden,sight_test.phases,sight_test.changes);
    printf("H visible=%u calls=%u bytes=%u\n",sight_test.frames,
           mode==FULL_P?sight_test.frames:0,sight_test.wire);
    printf("H steps=%u failedAt=%u err=%u %s\n",game_stats.steps,sight_test.failed,
           (unsigned)sync_error,ok?"OK":game_stats.steps<SIGHT_STEPS && !sync_error?"STOP":"ERR");
}
