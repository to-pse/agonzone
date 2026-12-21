/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Only the flight slot consumes this random stream. */
static inline unsigned preview_course(const Saucer *u) {
#ifdef AGONZONE_RELEASE_BUILD
    (void)u;
    return COURSE_RANDOM;
#else
    return u->control;
#endif
}

static void saucer_wait(Saucer *u) {
    u->state=SAUCER_WAIT;
    u->clock=0;
    if(!preview_course(u)) u->timer=random_byte(&u->rng);
}

void saucer_flash(Saucer *u) {
    u->state=SAUCER_FLASH;
    u->timer=FLASH_STEPS;
}

static void saucer_course(Saucer *u) {
    u->vx=(int8_t)random_byte(&u->rng);
    u->vz=(int8_t)random_byte(&u->rng);
    u->timer=random_byte(&u->rng)>>1;
}

static int spawn_axis(int pos,int offset,int dynamic) {
    if(!dynamic && magnitude(pos+offset)>WORLD_LIMIT) offset=-offset;
    return (pos+offset)*32;
}

static void saucer_move(Saucer *u,const Player *p,uint32_t score,int dynamic) {
    if(u->state==SAUCER_FLASH) {
        if(!--u->timer) saucer_wait(u);
        return;
    }
    if(u->state==SAUCER_WAIT) {
        if(preview_course(u) || score<2000 || ++u->clock<4) return;
        u->clock=0;
        if(u->timer) { u->timer--; return; }
        uint8_t angle=random_byte(&u->rng);
        int d=(random_byte(&u->rng)&1)?768:1280;
        u->x=spawn_axis(p->x,spawn_offset(d,angle),dynamic);
        u->z=spawn_axis(p->z,spawn_offset(d,angle+64),dynamic);
        u->state=SAUCER_FLY;
        saucer_course(u);
        return;
    }
    if(preview_course(u)==COURSE_PAUSED) return;
    u->yaw-=2;
    /* A zero timer spends the next four steps turning in place. */
    if(u->timer || preview_course(u)) {
        u->x+=u->vx;
        u->z+=u->vz;
    }
    if(!preview_course(u) && ++u->clock==4) {
        u->clock=0;
        if(u->timer) u->timer--;
        else saucer_course(u);
    }
    int x=magnitude(u->x-p->x*32),z=magnitude(u->z-p->z*32);
    int hi=x>z?x:z,lo=x>z?z:x;
    if(hi+(lo>>2)+(lo>>3)>2048*32 ||
       (!dynamic && (magnitude(u->x)>WORLD_LIMIT*32 || magnitude(u->z)>WORLD_LIMIT*32)))
        saucer_wait(u);
}

#ifndef AGONZONE_RELEASE_BUILD
void saucer_step(Saucer *u,const Player *p,uint32_t score) {
    saucer_move(u,p,score,0);
}
#endif
