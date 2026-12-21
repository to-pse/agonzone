/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * I: real combat and automatic transitions. The test only arranges each
 * opening position and the two short score fixtures. */
enum { CYCLE_STEPS=720 };
static struct {
    unsigned failed,kills,deaths,bonus,mutual,late,spawns,players,over,starts;
    unsigned updates,unchanged,over_frames;
    uint32_t previous[3];
    uint8_t seen,update_frame;
} cycle;

static void cycle_duel(int distance,int moving) {
    duel_start(distance,128,moving?ENEMY_AI:ENEMY_HOLD);
    battle.game=&game;
    battle.disabled=!moving;
}

static void cycle_start(void) {
    memset(&cycle,0,sizeof cycle);
    memset(comparison,0,sizeof comparison);
    game=(Game){0};
    game_start(&game);
    cycle_duel(200,0);
}

static int cycle_check(unsigned t) {
    unsigned lives=t<215?3:t<439?2:t<551?1:t<705?0:3;
    uint32_t score=t<65?0:t<81?1000:t<105?0:t<321?1000:
                   t<329?14000:t<440?15000:t<705?16000:0;
    uint32_t high=t<65?0:t<321?1000:t<329?14000:t<440?15000:16000;
    int spawned=t==201 || t==307 || t==425 || t==536;
    int destroying=(t>=105 && t<201) || (t>=215 && t<307) ||
                   (t>=329 && t<425) || (t>=439 && t<536) || (t>=551 && t<643);
    unsigned state=spawned?RESPAWN:destroying?DESTROYING:t>=643 && t<705?GAME_OVER:PLAYING;
    if(game.score!=score || game.high!=high || game.lives!=lives ||
       game.bonuses!=(t>=329 && t<705) || game.state!=state) return 0;
    if(spawned) {
        static const struct { int16_t px,pz,ex,ez; uint16_t seed; uint8_t yaw; } expected[]={
            {0,0,150,388,22748,0},{904,-288,1082,88,14138,8},
            {552,288,511,-543,54652,126},{-752,608,-224,1251,60220,55}
        };
        unsigned i=cycle.spawns;
        if(player.x!=expected[i].px || player.z!=expected[i].pz || player.yaw!=expected[i].yaw ||
           enemy.body.x!=expected[i].ex || enemy.body.z!=expected[i].ez ||
           enemy.ai.rng!=expected[i].seed || game.random!=expected[i].seed) return 0;
        cycle.spawns++;
        if(t!=201) cycle.players++;
        if(!spawn_clear(&player,TANK_RADIUS,&enemy.body) ||
           !spawn_clear(&enemy.body,ENEMY_RADIUS,&player) ||
           enemy.ai.age || enemy.phase || enemy.mode!=ENEMY_AI ||
           battle.dead || !battle.disabled || shot_busy(&shot) ||
           shot_busy(&battle.incoming) || impacts.live) return 0;
    }
    if(t==439 && (!shot.active || battle.dead!=PLAYER_DEAD)) return 0;
    if(t==705 && (!game.release || enemy.ai.age!=1)) return 0;
    return t<705 || (battle.disabled && !shot_busy(&shot) && !game.losses);
}

static void cycle_test(unsigned steps) {
    while(steps-- && game_stats.steps<CYCLE_STEPS) {
        unsigned t=game_stats.steps+1;
        switch(t) {
        case 65: game.score=game.high=1000; break; /* same camera, changed HUD */
        case 81: game.score=0; break;
        case 209: case 433: case 545: cycle_duel(200,1); break;
        case 321: cycle_duel(240,1); game.score=game.high=14000; break;
        case 210: case 322: case 434: case 546: battle.disabled=1; break;
        }
        int held=(t>=552 && t<697) || (t>=705 && t<710);
        unsigned old=game.state,dead=battle.dead,bonus=game.bonuses;
        int fire=game_fire(held || t==97 || t==321 || t==433);
        if(old==GAME_OVER && game.state==PLAYING) { cycle.starts++; dead=0; }
        battle_play(&player,&shot,0,0,fire,1,&game_stats,&shot_stats,
                    landscape,landscape_count,&impacts,&enemy,&enemy_stats,&battle);
        sight_clock++;
        unsigned hits=battle.dead&~dead;
        if(hits&PLAYER_DEAD) cycle.deaths++;
        if(hits&ENEMY_DEAD) {
            cycle.kills++;
            if(dead&PLAYER_DEAD) cycle.late++;
        }
        if(hits==(PLAYER_DEAD|ENEMY_DEAD)) cycle.mutual++;
        if(game.bonuses>bonus) cycle.bonus++;
        if(old!=GAME_OVER && game.state==GAME_OVER) cycle.over++;
        if(!cycle_check(t) && !cycle.failed) cycle.failed=t;
    }
}

static void cycle_board(void) {
    uint32_t now[]={game.score,game.high,game.lives};
    unsigned before=hud_updates,changed=0;
    for(unsigned i=0;i<3;i++) {
        if(now[i]!=cycle.previous[i]) changed++;
        cycle.previous[i]=now[i];
    }
    draw_board(&game);
    cycle.update_frame=changed && game_stats.steps>64 && game_stats.steps<=72;
    if(cycle.seen) {
        unsigned updates=hud_updates-before;
        if(updates!=(mode==FULL_P?changed:0) && !cycle.failed) cycle.failed=game_stats.steps;
        cycle.updates+=updates;
        if(!changed) cycle.unchanged++;
    }
    cycle.seen=1;
    if(game.state==GAME_OVER) cycle.over_frames++;
}

static void cycle_report(void) {
    int ok=!sync_error && !cycle.failed && game_stats.steps==CYCLE_STEPS &&
        cycle.kills==3 && cycle.deaths==4 && cycle.bonus==1 && cycle.mutual==1 &&
        cycle.late==1 && cycle.spawns==4 && cycle.players==3 &&
        cycle.over==1 && cycle.starts==1 && cycle.unchanged && cycle.over_frames &&
        cycle.updates==(mode==FULL_P?15:0);
    for(unsigned i=0;i<3;i++) {
        const Comparison *c=&comparison[i];
        if(c->frames && c->ticks) {
            unsigned fps=c->frames*1200UL/c->ticks;
            printf("I HUD %s frames=%u FPS120=%u.%u B/f=%u\n",i==2?"UPDATE":i?"ON":"OFF",
                   c->frames,fps/10,fps%10,c->sent/c->frames);
        }
    }
    printf("I kills=%u deaths=%u bonus=%u mutual=%u late=%u respawn E/P=%u/%u\n",
           cycle.kills,cycle.deaths,cycle.bonus,cycle.mutual,cycle.late,cycle.spawns,cycle.players);
    printf("I over=%u restart=%u score=%lu high=%lu lives=%u off=%u\n",
           cycle.over,cycle.starts,(unsigned long)game.score,(unsigned long)game.high,
           (unsigned)game.lives,(unsigned)battle.disabled);
    printf("I updates=%u unchanged=%u overFrames=%u\n",cycle.updates,cycle.unchanged,cycle.over_frames);
    printf("I steps=%u failedAt=%u err=%u %s\n",game_stats.steps,cycle.failed,(unsigned)sync_error,
           ok?"OK":game_stats.steps<CYCLE_STEPS && !sync_error?"STOP":"ERR");
}
