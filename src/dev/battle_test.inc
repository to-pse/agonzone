/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * M: independent duels, actual projectiles and terrain throughout. */
static int restart_ready(void) {
    return battle.dead && !battle.glass && !battle.debris &&
           !shot_busy(&shot) && !shot_busy(&battle.incoming);
}

enum { BATTLE_STEPS=712 };
static BattleStats duel;
static unsigned battle_failure,glass_calls;

static void duel_start(int z,int yaw,int mode) {
    restart_battle();
    enemy.body=(Player){.z=z,.yaw=yaw};
    enemy.mode=mode;
    enemy.ai.age=AI_MATURE;
    enemy.ai.target=yaw;
    enemy.phase=120;
}

static void battle_test_start(void) {
    duel=(BattleStats){0};
    battle_failure=glass_calls=0;
    battle.log=&duel;
    battle.disabled=0;
    duel_start(200,128,ENEMY_AI);
    enemy.ai.age=FIRE_GRACE-1;
}

static int duel_check(unsigned t) {
    switch(t) {
    case 1: case 2: case 3: case 4: return !duel.fired;
    case 5: return duel.fired==1 && battle.incoming.active && sight_visible();
    case 6: return battle.disabled && battle.incoming.distance==40;
    case 16: return battle.glass && !sight_visible() && battle.dead==PLAYER_DEAD;
    case 104: return restart_ready() && !player.z && !player.yaw;
    case 113: case 225: return battle.dead==ENEMY_DEAD && battle.debris && !enemy.mode;
    case 216: case 328: return restart_ready();
    case 424: return !battle.dead && shot_stats.expired==1 && !shot_busy(&shot);
    case 440: return !battle.dead && shot.impact && battle.incoming.impact && !sight_visible();
    case 448: return shot.impact && sight_visible();
    case 454: return !shot_busy(&shot) && sight_visible() && !impacts.live;
    case 491: return battle.debris && battle.incoming.active;
    case 496: return battle.dead==(PLAYER_DEAD|ENEMY_DEAD) && battle.glass;
    case 599: case 711: return restart_ready();
    case 601: return battle.incoming.active && battle.incoming.vx<0;
    case 608: return !battle.dead && shot.active && battle.incoming.active;
    case 609: return duel.mutual==1 && battle.glass && battle.debris &&
                     shot.impact==UNIT_IMPACT && battle.incoming.impact==UNIT_IMPACT;
    default: return 1;
    }
}

static void battle_test(unsigned steps) {
    while(steps-- && game_stats.steps<BATTLE_STEPS) {
        unsigned t=game_stats.steps+1;
        switch(t) {
        case 2: enemy.body.yaw=enemy.ai.target=125; break;
        case 3: enemy.body.yaw=enemy.ai.target=128; enemy.ai.reverse=1; break;
        case 4: enemy.ai.reverse=0; battle.disabled=1; break;
        case 5: battle.disabled=0; break;
        case 6: case 426: case 474: case 602: battle.disabled=1; break;
        case 105: case 217: duel_start(200,t==105?128:64,ENEMY_HOLD); break;
        case 329:
            duel_start(40,128,ENEMY_HOLD);
            player.yaw=64; enemy.body.x=200;
            break;
        case 425: duel_start(512,128,ENEMY_AI); battle.disabled=0; break;
        case 473:
            duel_start(-60,192,ENEMY_AI);
            player.x=320; player.z=-60; player.yaw=64; enemy.body.x=800;
            battle.disabled=0;
            break;
        case 601: duel_start(240,129,ENEMY_AI); battle.disabled=0; break;
        }
        int locked=t>=16 && t<=104;
        int fire=locked || t==105 || t==217 || t==329 || t==425 || t==440 || t==473 || t==601;
        battle_play(&player,&shot,locked,locked,fire,1,&game_stats,&shot_stats,
                    landscape,landscape_count,&impacts,&enemy,&enemy_stats,&battle);
        sight_clock++;
        if(!duel_check(t) && !battle_failure) battle_failure=t;
        if(t==BATTLE_STEPS) {
            restart_battle();
            if(!battle_failure && (battle.dead || battle.glass || battle.debris ||
               !battle.disabled || shot_busy(&shot) || shot_busy(&battle.incoming) ||
               impacts.live || sight_clock || player.x || player.z || player.yaw ||
               enemy.mode!=ENEMY_AI || enemy.ai.age || enemy.ai.rng!=AI_SEED))
                battle_failure=t;
        }
    }
}

static void battle_report(void) {
    unsigned cover=shot_stats.hits[0]+shot_stats.hits[1]-duel.cover;
    int ok=!sync_error && !battle_failure && game_stats.steps==BATTLE_STEPS &&
        shot_stats.launched==6 && duel.fired==4 && shot_stats.rejected==1 &&
        duel.suppressed==176 && duel.bearings==5 &&
        cover==1 && duel.cover==1 && duel.kills[0]==4 && duel.kills[1]==3 &&
        duel.mutual==1 && shot_stats.expired==1 && shot_stats.created==2 &&
        shot_stats.ended==2 && !shot_stats.replaced && duel.releases==10 &&
        duel.ended==24 && (mode==FULL_P?glass_calls!=0:!glass_calls);
    printf("M shots=%u/%u rejected=%u suppressed=%u bearings=%u cover=%u/%u\n",
           shot_stats.launched,duel.fired,shot_stats.rejected,duel.suppressed,duel.bearings,cover,duel.cover);
    printf("M hits=%u/%u mutual=%u expired=%u FX=%u/%u free=%u\n",duel.kills[0],
           duel.kills[1],duel.mutual,shot_stats.expired,shot_stats.created,
           shot_stats.ended,duel.releases);
    printf("M dead E/P=%u/%u fragments=%u/%u glassCalls=%u\n",duel.kills[0],duel.kills[1],
           duel.kills[0]*FRAGMENTS,duel.ended,glass_calls);
    printf("M steps=%u failedAt=%u err=%u %s\n",game_stats.steps,battle_failure,(unsigned)sync_error,
           ok?"OK":game_stats.steps<BATTLE_STEPS && !sync_error?"STOP":"ERR");
}
