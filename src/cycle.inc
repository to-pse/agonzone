/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

void game_start(Game *g) {
    *g=(Game){.high=g->high,.lives=START_LIVES,.random=0xa537};
}

static void award(Game *g,unsigned points) {
    uint32_t before=g->score;
    if(UINT32_MAX-before>=points) g->score+=points;
    if(g->score>g->high) g->high=g->score;
    if((before<FIRST_BONUS && g->score>=FIRST_BONUS) ||
       (before<LAST_BONUS && g->score>=LAST_BONUS)) {
        g->bonuses++;
        g->lives++;
    }
}

#ifndef AGONZONE_RELEASE_BUILD
int spawn_clear(const Player *p,int radius,const Player *other) {
    if(magnitude(p->x)>WORLD_LIMIT || magnitude(p->z)>WORLD_LIMIT ||
       (other && too_close(p->x-other->x,p->z-other->z))) return 0;
    for(unsigned i=0;i<landscape_count;i++)
        if(overlaps(p->x-landscape[i].x,p->z-landscape[i].z,radius,0)) return 0;
    return 1;
}
#endif

static int spawn_offset(int distance,uint8_t angle) {
    return ((int32_t)distance*sin_q14(angle)+8192)>>14;
}
#include "world.inc"

/* Use a separate deterministic spawn stream, independent of drive decisions.
 * The fixed G06 start sites are clear even when all random attempts fail. */
static void respawn_player(Game *g,Player *p,Enemy *e,unsigned dead,World *w) {
    if(dead&PLAYER_DEAD) {
        int x=w?p->x:0,z=w?p->z:0;
        *p=(Player){.clock=p->clock};
        if(w) {
            p->x=junction(x); p->z=junction(z);
            if(too_close(p->x-e->body.x,p->z-e->body.z)) p->x+=p->x>x?-CELL:CELL;
        }
        for(unsigned i=0;i<16;i++) {
            Player next={.clock=p->clock};
            next.x=x+((int)random_byte(&g->random)-128)*8;
            next.z=z+((int)random_byte(&g->random)-128)*8;
            if(world_clear(w,&next,TANK_RADIUS,&e->body)) { *p=next; break; }
        }
        p->yaw=random_byte(&g->random);
    }
}

static void spawn_tank(Game *g,const Player *p,Enemy *e,World *w) {
    uint16_t *rng=w?&w->opponent:&g->random;
    uint8_t yaw=e->body.yaw;
    int lead=(int)(g->score>=LAST_BONUS?100:g->score/TANK_POINTS)-g->losses;
    unsigned mask=lead<2?15:lead<4?31:lead<6?63:127;
    enemy_start(e,p);
    for(unsigned i=0;i<16;i++) {
        unsigned offset=random_byte(rng)&mask;
        unsigned bits=random_byte(rng);
        uint8_t angle=p->yaw+((bits&1)?offset:255-offset);
        int distance=(bits&2)?416:832;
        Player next={.x=p->x+spawn_offset(distance,angle),
                     .z=p->z+spawn_offset(distance,angle+64)};
        if(world_clear(w,&next,ENEMY_RADIUS,p)) { e->body=next; break; }
        if(w && i==15) {
            e->body.x=junction(next.x);
            e->body.z=junction(next.z);
        }
    }
    e->body.yaw=yaw;
    if(w) { tank_brain(w,e); return; }
    e->ai.target=random_byte(&g->random);
    e->ai.rng=g->random;
}
