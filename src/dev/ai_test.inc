/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * L: exact one-step probes, including a scripted/AI pair with identical poses. */
enum { AI_STEPS=527 };
static unsigned ai_failure;
static struct { unsigned steps,sim; } ai_cost[2];

static void ai_test_start(void) {
    ai_failure=0;
    memset(comparison,0,sizeof comparison);
    memset(ai_cost,0,sizeof ai_cost);
    enemy=(Enemy){.body={.x=216,.z=512,.yaw=144},.mode=ENEMY_TEST,.ai={.rng=8}};
}

static int ai_checkpoint(unsigned t) {
    const EnemyAI *a=&enemy.ai;
    int x=enemy.body.x,z=enemy.body.z,yaw=enemy.body.yaw;
    if(t==16 || t==32) return x==198 && z==468 && yaw==144 && !enemy.phase;
    if(t>32 && t<=72) {
        unsigned n=t>52?t-52:t-32;
        int px=t>52?(n>12?-76:58):n<=8?52:52+6*(int)(n<12?n-8:4);
        return player.x==px && !player.z && player.yaw==192 && !x && !z && !a->reverse && a->rng==8 &&
               yaw==(n<=4?0:n<=16?(int)n-4:12) &&
               a->target==(t>68?192:64) && a->pause==(n<=4?4-n:n>16?20-n:0) &&
               enemy.phase==((16-n)&15) && enemy_stats.contacts[0]==(n<8 && t<=52?n-1:7);
    }
    switch(t) {
    case 80: return a->target==64 && yaw==4 && enemy.phase==248;
    case 92: return a->reverse==1 && yaw==1 && z==184 && enemy.phase==248;
    case 122: return z==288 && !enemy_stats.motion.hits;
    case 123: return z==288 && a->reverse==1 && enemy.phase==192;
    case 131: return z==288 && yaw==1 && enemy_stats.contacts[1]==4 && enemy.phase==184;
    case 152: return a->age==1020 && a->reverse==1 && enemy.phase==163;
    case 315: return !a->reverse && yaw==24 && a->target==24 && x==-105 && z==-60 && enemy.phase==204;
    case 519: return yaw==24 && a->target==24 && x==348 && z==619 && !enemy.phase;
    case AI_STEPS: return yaw==20 && a->target==190 && enemy.phase==8 && a->rng==0x8d8e;
    default: return 1;
    }
}

static void ai_test(unsigned steps) {
    while(steps-- && game_stats.steps<AI_STEPS) {
        unsigned t=game_stats.steps;
        int drive=0;
        if(t<16) enemy.drive=t>=4;
        if(t==16) {
            enemy.body=(Player){.x=216,.z=512,.yaw=144};
            enemy.mode=ENEMY_AI;
            enemy.ai.age=AI_MATURE;
        }
        if(t==32 || t==52) {
            player.x=58; player.yaw=192;
            enemy=(Enemy){.mode=ENEMY_AI,.ai={.age=AI_MATURE,.rng=8}};
        }
        if(t>=32 && t<44) drive=t<40?1:-1;
        if(t==64) player.x=-76; /* cross to the other side before re-selection */
        if(t==72 || t==80 || t==92) {
            player.x=0; player.z=600; player.yaw=128;
            enemy=(Enemy){.mode=ENEMY_AI,.body={.z=200},
                          .ai={.rng=t==72?0xace1:t==80?1:8,.age=t==92?960:0}};
        }
        if(t==123) player.z=236; /* block the first four reverse pulses */
        if(t==131) player.z=600;
        game_play(&player,&shot,drive,0,0,1,&game_stats,NULL,landscape,landscape_count,
                  &impacts,&enemy,&enemy_stats);
        if(!ai_checkpoint(t+1) && !ai_failure) ai_failure=t+1;
    }
}

static void ai_test_report(void) {
    const EnemyStats *s=&enemy_stats;
    int ok=!sync_error && !ai_failure && game_stats.steps==AI_STEPS &&
           s->direct==8 && s->offset==1 && s->voluntary==1 && s->forced==1 &&
           s->completed==1 && s->bearings==9 && s->motion.hits==1 &&
           s->contacts[0]==7 && s->contacts[1]==4 && !game_stats.hits;
    if(!sync_error) for(unsigned i=0;i<2;i++) {
        const Comparison *c=&comparison[i];
        if(!c->frames || !c->ticks) continue;
        unsigned fps=c->frames*1200UL/c->ticks;
        printf("L %s steps=%u simTicks=%u frames=%u FPS120=%u.%u B/f=%u\n",
               i?"AI":"SCRIPT",ai_cost[i].steps,ai_cost[i].sim,c->frames,
               fps/10,fps%10,c->sent/c->frames);
    }
    printf("AI direct=%u offset=%u voluntary=%u forced=%u ended=%u bearings=%u\n",
           s->direct,s->offset,s->voluntary,s->forced,s->completed,s->bearings);
    printf("L steps=%u failedAt=%u err=%u %s\n",game_stats.steps,ai_failure,(unsigned)sync_error,
           ok?"OK":game_stats.steps<AI_STEPS && !sync_error?"STOP":"ERR");
}
