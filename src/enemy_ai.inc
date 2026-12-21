/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifdef AGONZONE_USE_EZ80MATH_MUL16
#include "ez80math.h"
#endif

/* First octant: compare a/b to tan(k). Each product is at most 2^28. */
static int32_t bearing_error(int a,int b,uint8_t k) {
    int c=sin_q14(k+64),s=sin_q14(k);
#ifdef AGONZONE_USE_EZ80MATH_MUL16
    return ezm_mul16(a,c)-ezm_mul16(b,s);
#else
    return (int32_t)a*c-(int32_t)b*s;
#endif
}

uint8_t enemy_bearing(int dx,int dz,uint8_t current) {
    if(!dx && !dz) return current;
    int x=magnitude(dx),z=magnitude(dz);
    int a=x<z?x:z,b=x<z?z:x;
    unsigned k=0;
    if(a==b) k=32;
    else if(a) {
        unsigned hi=32;
        int32_t left=(int32_t)a<<14,right=(int32_t)(b-a)*sin_q14(32);
        while(hi-k>1) {
            unsigned mid=(hi+k)>>1;
            int32_t err=bearing_error(a,b,mid);
            if(err>0) { k=mid; left=err; }
            else { hi=mid; right=-err; }
        }
        if(right<left) k=hi;
    }
    if(x>z) k=64-k;
    if(dz<0) k=128-k;
    return (uint8_t)(dx<0?0-k:k);
}

/* xorshift16 (7,9,8), high byte after all three 16-bit updates. */
static uint8_t random_byte(uint16_t *seed) {
    unsigned v=*seed;
    v^=(v<<7)&65535u;
    v^=v>>9;
    *seed=(uint16_t)(v^(v<<8));
    return *seed>>8;
}

static void ai_choose(Enemy *e,const Player *p,EnemyStats *stats,const Game *g) {
    EnemyAI *a=&e->ai;
    uint8_t choice=a->age>=AI_MATURE?0:random_byte(&a->rng);
    a->pause=AI_PAUSE;
    if(g && (choice&1)) {
        unsigned enemy_score=g->losses*TANK_POINTS;
        if(g->score>enemy_score) choice=0;
        else if(g->score<enemy_score) {
            /* Mild course relative to the old target, not a new bearing. */
            uint8_t offset=random_byte(&a->rng)&31;
            a->target=(choice&2)?a->target+offset:offset-a->target;
            e->phase=AI_OFFSET;
            if(stats) stats->offset++;
            return;
        }
    }
    if((choice&15)==1) {
        a->reverse=1;
        e->phase=AI_PAUSE+AI_VOLUNTARY;
        if(stats) stats->voluntary++;
        return;
    }
    a->target=enemy_bearing(p->x-e->body.x,p->z-e->body.z,e->body.yaw);
    if(stats) stats->bearings++;
    if(choice&1) {
        a->target^=64;
        e->phase=AI_OFFSET;
        if(stats) stats->offset++;
    } else {
        a->threshold=a->threshold==AI_FINE?AI_WIDE:AI_FINE;
        e->phase=AI_DIRECT;
        if(stats) stats->direct++;
    }
}

/* phase includes the current step. Even-length manoeuvres start with a
 * drive pulse; the reverse turn is on step 8, not on the drive pulse. */
static void ai_command(Enemy *e,const Player *p,EnemyStats *stats,const Game *g) {
    EnemyAI *a=&e->ai;
    e->drive=e->turn=0;
    if(!e->phase) ai_choose(e,p,stats,g);
    if(a->pause) {
        a->pause--;
    } else if(a->reverse) {
        if(!(e->phase&1)) e->drive=-1;
        if((e->phase&7)==1) e->turn=a->reverse;
    } else {
        int delta=(uint8_t)(a->target-e->body.yaw);
        if(delta>=128) delta-=256;
        int threshold=a->threshold?a->threshold:AI_FINE;
        if(!delta) e->drive=1;
        else if(magnitude(delta)>=threshold) e->turn=delta<0?-1:1;
        else if(!(e->phase&1)) {
            e->drive=1;
            e->turn=delta<0?-1:1;
        }
    }
}

static void ai_finish(Enemy *e,unsigned blocked,EnemyStats *stats) {
    EnemyAI *a=&e->ai;
    if(a->age<AI_MATURE) a->age++;
    e->phase--;
    if(e->drive>0 && (blocked&(BLOCK_STATIC|BLOCK_WORLD))) {
        a->reverse=(random_byte(&a->rng)&1)?1:-1;
        e->phase=AI_BACK;
        if(stats) stats->forced++;
    } else if(!e->phase && a->reverse) {
        a->reverse=0;
        a->target=e->body.yaw;
        e->phase=AI_BOUND;
        if(stats) stats->completed++;
    }
}
