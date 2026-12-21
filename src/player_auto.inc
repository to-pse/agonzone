/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Use G06 with the roles reversed. Only helm and the virtual buttons
 * belong to this controller. Neither the real enemy nor its RNG is writable. */
enum { AUTO_BACK=64, AUTO_BOUND=40, AUTO_OFFSET=48 };
/* The private helm needs no enemy mode. Use it for one short turn per
 * flight; phase is the remaining budget, never renewed by tracking. */
enum { DISC_FREE, DISC_AIM, DISC_DONE, DISC_LIMIT=60 };

static void auto_course(AutoPlayer *a,uint8_t target,unsigned duration) {
    Enemy *h=&a->helm;
    h->ai.target=target;
    h->ai.pause=h->ai.reverse=a->direct=0;
    h->phase=duration;
}

/* Return true only if this turn takes the place of the normal course.
 * A passing shot down the sights still needs no change of course. */
static int auto_disc(AutoPlayer *a,const Player *p,const Enemy *e,const Battle *b,
                     int contact) {
    Enemy *h=&a->helm;
    int aiming=h->mode==DISC_AIM;
    int x=(b->saucer->x>>5)-p->x,z=(b->saucer->z>>5)-p->z;
    if(ground_distance(x,z)>=1200) return 0;
    uint8_t bearing=enemy_bearing(x,z,p->yaw);
    int error=signed_angle(bearing-p->yaw);
    if(!aiming && magnitude(error)<=1) {
        a->input.fire=1;
        return 0;
    }
    if(h->mode==DISC_DONE || magnitude(error)>21 || a->spin>=60 ||
       h->ai.reverse || a->retry || a->pressure || b->incoming.active) return 0;
    /* A nearby tank outside the radar sweep also vetoes a diversion. */
    if(e->mode && (e->kind==MISSILE ||
       (!contact && ground_distance(e->body.x-p->x,e->body.z-p->z)<=512))) return 0;
    if(!aiming) {
        if((h->phase && !a->direct) || (h->turn && (error<0)!=(h->turn<0))) return 0;
        auto_course(a,bearing,DISC_LIMIT);
        h->mode=DISC_AIM;
    } else if(!h->phase) return 0;
    else if(magnitude(error)<=1) {
        a->input.fire=1;
        h->mode=DISC_DONE;
        auto_course(a,p->yaw,4);
    } else h->ai.target=bearing;
    return 1;
}

static void auto_observe(AutoPlayer *a,const Player *p,const Enemy *e,
                         const Projectile *shot,const Battle *b) {
    Enemy *h=&a->helm;
    const Radar *r=b->radar;
    int missile=e->mode && e->kind==MISSILE;
    int echo=r && r->tracked && r->shown;
    int angle=r && r->tracked?signed_angle(r->angle):0;
    if(e->mode && magnitude(angle)<22 && (!r || !r->tracked || r->yaw!=p->yaw ||
                 r->dx!=e->body.x-p->x || r->dz!=e->body.z-p->z))
        angle=signed_angle(enemy_bearing(e->body.x-p->x,e->body.z-p->z,p->yaw)-p->yaw);
    int front=e->mode && magnitude(angle)<22;
    int distance=front || echo?ground_distance(e->body.x-p->x,e->body.z-p->z):TANK_FAR;
    int danger=missile && (front || echo);
    int aiming=h->mode==DISC_AIM;
    int flying=b->saucer && b->saucer->state==SAUCER_FLY;
    if(!flying) h->mode=DISC_FREE;
    if(!shot_busy(shot) && !shot->pending && !a->cover) {
        if(front && magnitude(angle)<=1 && distance<=SHOT_RANGE &&
           (!missile || e->flight.height<RAM_HEIGHT)) a->input.fire=1;
        else if(!danger && distance>512 && flying && auto_disc(a,p,e,b,front || echo)) return;
    }
    if(aiming) {
        if(flying) h->mode=DISC_DONE;
        h->phase=0;
    }
    if(h->ai.reverse) return;
    if(danger) {
        if(distance<288 && e->flight.height>=RAM_HEIGHT) {
            auto_course(a,p->yaw,AUTO_BACK);
            h->ai.reverse=a->side;
        } else {
            auto_course(a,p->yaw+angle,4);
            a->direct=1;
        }
    } else if(a->cover) {
        auto_course(a,p->yaw+32*a->side,AUTO_OFFSET);
        if(!a->retry) a->side=-a->side;
        a->cover=0;
    } else if(a->input.fire && front && magnitude(angle)<=1) {
        /* Don't start a random offset while firing down the sights. */
        auto_course(a,p->yaw,AI_DIRECT);
        a->direct=1;
    } else if(!h->phase) {
        if(!echo && !front) {
            /* Outside the sweep only LEFT/RIGHT/REAR are known. */
            int side=magnitude(angle)>=108?a->side:angle<0?-1:1;
            auto_course(a,p->yaw+(e->mode?32*side:8*a->side),AI_DIRECT);
        } else {
            h->body.x=p->x; h->body.z=p->z;
            ai_choose(h,&e->body,NULL,NULL);
            a->direct=h->phase==AI_DIRECT;
            /* Keep the bearing: rounding to 4/8 units can miss the fire
             * window. Release steering briefly between turns, not drive. */
            h->ai.pause=h->turn && !h->ai.reverse?AI_PAUSE:0;
            if(h->ai.reverse) h->phase=AUTO_BACK;
            else if(!a->direct) h->phase=AUTO_OFFSET;
        }
    } else if(a->direct && front &&
              magnitude(signed_angle(h->ai.target-p->yaw))<=1 && magnitude(angle)>(shot_busy(shot)?3:1))
        h->ai.target=p->yaw+(angle<0?-TURN_STEP:TURN_STEP);
}

static Control auto_input(AutoPlayer *a,const Player *p,const Enemy *e,
                          const Projectile *s,const Battle *b) {
    Enemy *h=&a->helm;
    a->input=(Control){0};
    if(b->dead) return a->input;
    if(!a->side) a->side=1;
    h->body.yaw=p->yaw;
    if(!a->clock || !h->phase || a->kind!=e->kind || h->mode==DISC_AIM) {
        auto_observe(a,p,e,s,b);
        a->kind=e->kind;
        a->clock=4;
    }
    a->clock--;
    if(a->spin>=60) auto_course(a,p->yaw,AUTO_BOUND);
    /* Hold the virtual drive key instead of pulsing it like the enemy.
     * Pivot for large errors, resume travel only near the course. */
    if(h->ai.reverse) {
        h->drive=-1;
        h->turn=(h->phase&7)==1?h->ai.reverse:0;
    } else if(h->ai.pause) {
        h->ai.pause--;
        h->turn=0;
    } else {
        int delta=signed_angle(h->ai.target-p->yaw);
        int error=magnitude(delta);
        h->drive=error<=(h->drive>0?AI_WIDE:2*TURN_STEP);
        /* With two units per turn an odd bearing may be unreachable. */
        h->turn=error<=1?0:delta<0?-1:1;
    }
    a->input.drive=h->drive;
    a->input.turn=h->turn;
    return a->input;
}

static void auto_feedback(AutoPlayer *a,uint8_t yaw,int moved,unsigned contact) {
    Enemy *h=&a->helm;
    h->body.yaw=yaw;
    if(h->drive) a->spin=0;
    else if(h->turn) a->spin++;
    if(h->drive>0 && !moved && (contact&BLOCK_TANK)) {
        if(++a->pressure==16) contact|=BLOCK_STATIC;
    } else if(moved || h->drive<0 || h->turn) a->pressure=0;
    int reverse=h->ai.reverse;
    ai_finish(h,contact,NULL);
    if(!reverse && h->ai.reverse) {
        if(h->mode==DISC_AIM) h->mode=DISC_DONE;
        /* A second contact before clearing the obstacle extends the
         * same manoeuvre instead of undoing the previous turn. */
        if(a->retry) h->ai.reverse=a->side;
        h->ai.pause=0;
        a->side=h->ai.reverse;
        h->phase=a->retry?96:AUTO_BACK;
        a->retry=60;
        a->direct=0;
    } else if(reverse && !h->ai.reverse) h->phase=AUTO_BOUND;
    else if(a->retry && h->drive>0 && moved) a->retry--;
}
