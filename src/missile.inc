/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
int ground_distance(int x,int z) {
    x=magnitude(x); z=magnitude(z);
    int lo=x<z?x:z,hi=x<z?z:x;
    return hi+(lo>>2)+(lo>>3);
}

static int choose_missile(Waves *w,uint32_t score) {
    if(score<10000) return 0;
    uint8_t next=random_byte(&w->rng);
    unsigned choice=(next^w->last)&1;
    w->last=next;
    return choice;
}

/* Preserve the free-running frame and retry deadline across a fly-by.
 * The sign comes from simulation time, never from a display timestamp. */
static int spawn_missile(Waves *w,const Player *p,Enemy *e,int dynamic) {
    unsigned m=random_byte(&w->rng)&15;
    m&=random_byte(&w->rng);
    int offset=w->frame&4?-(int)m:(int)m+1;
    for(unsigned i=0;i<3;i++) {
        uint8_t a=p->yaw+(i==2?0:i?-offset:offset);
        int x=p->x+spawn_offset(1536,a),z=p->z+spawn_offset(1536,a+64);
        if(!dynamic && (magnitude(x)>WORLD_LIMIT || magnitude(z)>WORLD_LIMIT)) continue;
        uint8_t yaw=enemy_bearing(p->x-x,p->z-z,p->yaw+128);
        *e=(Enemy){.body={.x=x,.z=z,.yaw=yaw},.mode=ENEMY_AI,.kind=MISSILE,
                   .flight={.course=yaw,.height=FLIGHT_HEIGHT}};
        w->count++;
        return 1;
    }
    return 0;
}

static void replace_enemy(Battle *b,const Player *p,Enemy *e,int missile) {
    if(!missile || !spawn_missile(b->waves,p,e,b->world!=NULL)) {
        spawn_tank(b->game,p,e,b->world);
        if(b->waves) {
            b->waves->stage=1;
            if(b->waves->count>=5 && b->waves->count<128) e->kind=SUPER_TANK;
        }
    }
    if(b->radar) b->radar->tracked=0;
    if(b->sound) b->sound->known=0;
}

static int signed_angle(uint8_t angle) {
    return angle<128?angle:(int)angle-256;
}

static void missile_steer(Enemy *e,const Player *p,const Waves *w,uint32_t score,EnemyStats *es) {
    Missile *f=&e->flight;
    int d=signed_angle(f->course-p->yaw);
    if(magnitude(d)<64) f->course+=d<0?-2:2;
    else {
        if(es) es->bearings++;
        d=signed_angle(enemy_bearing(p->x-e->body.x,p->z-e->body.z,f->course)-f->course);
        /* Mirror Atari's asymmetric turn branches for clockwise yaw. */
        if(d) f->course+=d< -3?-1:d<0?-2:d<3?1:2;
    }
    e->body.yaw=f->course;
    if(!w->count) return;
    int limit=8;
    if(score<30000) {
        int k=(int)(score/1000);
        limit=0x35-(k/10*16+k%10); /* binary subtraction of BCD thousands */
        if(limit<8) limit=8;
    }
    if((ground_distance(p->x-e->body.x,p->z-e->body.z)>>4)>limit) {
        int j=w->frame&31;
        e->body.yaw+=j&8?j:-j;
    }
}

/* Return true for a static contact, which takes precedence over ramming.
 * Compute both coordinates and remainders speculatively before committing. */
static int missile_move(Enemy *e,const Player *p,const Battle *b,const Candidates *near,EnemyStats *es) {
    Missile *f=&e->flight;
    int tick=b && b->waves && !b->waves->clock;
    if(tick) f->thrust=(f->thrust+1)&7;
    if(f->hop) {
        if(++f->height==HOP_HEIGHT) f->hop=0;
        if(es) es->lift++;
        return 0;
    }
    if(tick) missile_steer(e,p,b->waves,b->game->score,es);
    Player *t=&e->body;
    int rx=t->rx,rz=t->rz;
    int x=t->x+component(&rx,MISSILE_STEP*sin_q14(t->yaw));
    int z=t->z+component(&rz,MISSILE_STEP*sin_q14(t->yaw+64));
    unsigned i;
    for(i=0;i<near->n;i++) {
        const Obstacle *o=near->all?near->all+i:near->nearby[i];
        int radius=o->type==HIGH_BOX?69:o->type==LOW_BOX?80:MISSILE_MAX_RADIUS;
        if(es) es->motion.tests++;
        if(ground_distance(x-o->x,z-o->z)<=radius) break;
    }
    int contact=i<near->n;
    if(contact) {
        if(es) es->motion.hits++;
        if(f->height<=RAM_HEIGHT) {
            f->hop=1;
            return 1;
        }
    } else if(f->height && (!b || (b->dead&PLAYER_DEAD) || f->height<=RAM_HEIGHT ||
                            ground_distance(x-p->x,z-p->z)>64)) f->height--;
    t->x=x; t->z=z; t->rx=rx; t->rz=rz;
    return contact;
}
