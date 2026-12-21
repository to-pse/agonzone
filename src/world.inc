/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Only field numbers wrap. Coordinates within the simulation are local. */
uint32_t world_mix(uint32_t x) {
    /* MurmurHash3 fmix32 (Austin Appleby, public domain). */
    x^=x>>16; x*=0x85ebca6bUL;
    x^=x>>13; x*=0xc2b2ae35UL;
    return x^(x>>16);
}

uint16_t world_stream(uint16_t seed,unsigned domain) {
    uint32_t v=world_mix(((uint32_t)seed<<16)|domain);
    uint16_t s=v^(v>>16);
    return s?s:1;
}

static int cell_index(int x) {
    if(x<-CELL/2) return -1-((-1-CELL/2-x)/CELL);
    return ((unsigned)x+CELL/2)/CELL;
}

/* The nine local cells start at -4*CELL-CELL/2. Compare the biased
 * coordinate with their boundaries instead of dividing on the eZ80. */
static int local_index(int x) {
    x+=CELL/2;
    if(x<0) {
        if(x<-2*CELL) return x<-3*CELL?-4:-3;
        return x<-CELL?-2:-1;
    }
    if(x<2*CELL) return x<CELL?0:1;
    if(x<3*CELL) return 2;
    return x<4*CELL?3:4;
}

static void query_bounds(int lo,int hi,int *first,int *last) {
    const int edge=HALF_RING*CELL+CELL/2;
    if(lo>=-edge && hi<edge && lo<=hi) {
        int i=local_index(lo);
        /* A short closed interval can cross at most one boundary. */
        *first=i;
        *last=hi-lo<CELL?i+(hi>=i*CELL+CELL/2):local_index(hi);
    } else {
        *first=cell_index(lo);
        *last=cell_index(hi);
    }
}

static unsigned ring_slot(int i) {
    return i<0?i+RING:i>=RING?i-RING:i;
}

static int field_index(uint32_t *field,int i) {
    while(i<0) { i+=5; --*field; }
    while(i>=5) { i-=5; ++*field; }
    return i;
}

/* During a fill, index 0..4 plus ring offset -4..4 needs at most one
 * carry. Keep the general normalization for queries beyond the ring. */
static int ring_index(uint32_t *field,int i) {
    if(i<0) { --*field; return i+5; }
    if(i>=5) { ++*field; return i-5; }
    return i;
}

/* One strip belongs to a single world key. Empty cells leave the last
 * occupied field intact; a direct query has no strip and passes NULL. */
typedef struct {
    uint32_t x,z,value;
    uint8_t valid;
} StripField;

static Cell generate(const World *w,int x,int z,StripField *last) {
    static const uint8_t stride[]={1,5,7,11,13,17,19,23};
    uint32_t fx=w->x.field,fz=w->z.field;
    x+=w->x.index;
    z+=w->z.index;
    if(last) {
        x=ring_index(&fx,x);
        z=ring_index(&fz,z);
    } else {
        x=field_index(&fx,x);
        z=field_index(&fz,z);
    }
    int rank=5*z+x;
    if(rank==12) return (Cell){0,0,EMPTY_CELL};
    if(rank>12) --rank;
    uint32_t field;
    if(last && last->valid && last->x==fx && last->z==fz) field=last->value;
    else {
        field=world_mix(world_mix(w->key+fx)^fz);
        if(last) *last=(StripField){fx,fz,field,1};
    }
    unsigned t=((field&255)+stride[(field>>8)&7]*rank)%24;
    uint32_t pos=world_mix(field+rank+1);
    return (Cell){(int)(pos&255)-128,(int)((pos>>8)&255)-128,
                  t<8?HIGH_BOX:t<12?LOW_BOX:PYRAMID};
}

Cell world_cell(const World *w,int x,int z) {
    if(magnitude(x)>HALF_RING || magnitude(z)>HALF_RING) return generate(w,x,z,NULL);
    return w->ring[ring_slot(w->z.head+z)][ring_slot(w->x.head+x)];
}

/* Bounds span less than one cell per axis, hence at most four results. */
unsigned world_query(const World *w,Obstacle *out,int x0,int z0,int x1,int z1) {
    int left,top,right,bottom;
    query_bounds(x0,x1,&left,&right);
    query_bounds(z0,z1,&top,&bottom);
    unsigned n=0;
    for(int z=top;z<=bottom;z++) for(int x=left;x<=right;x++) {
        Cell c=world_cell(w,x,z);
        if(c.type!=EMPTY_CELL) out[n++]=(Obstacle){x*CELL+c.x,z*CELL+c.z,c.type};
    }
    return n;
}

static void shift_axis(Axis *a,int d) {
    a->index=field_index(&a->field,a->index+d);
    a->head=ring_slot(a->head+d);
}

static void fill_strip(World *w,int left,int right,int top,int bottom) {
    StripField last={0};
    for(int z=top;z<=bottom;z++) {
        Cell *row=w->ring[ring_slot(w->z.head+z)];
        for(int x=left;x<=right;x++) {
            row[ring_slot(w->x.head+x)]=generate(w,x,z,&last);
            DEV_ONLY(w->generated++;)
        }
    }
}

static void shift_ring(World *w,int x,int z) {
    shift_axis(&w->x,x);
    shift_axis(&w->z,z);
    int left=-HALF_RING,right=HALF_RING;
    if(x>0) {
        fill_strip(w,right-x+1,right,-HALF_RING,HALF_RING);
        right-=x;
    } else if(x<0) {
        fill_strip(w,left,left-x-1,-HALF_RING,HALF_RING);
        left-=x;
    }
    if(z>0) fill_strip(w,left,right,HALF_RING-z+1,HALF_RING);
    if(z<0) fill_strip(w,left,right,-HALF_RING,-HALF_RING-z-1);
    DEV_ONLY(w->changes++;)
}

void world_refill(World *w) {
    fill_strip(w,-HALF_RING,HALF_RING,-HALF_RING,HALF_RING);
}

void world_init(World *w,uint16_t seed) {
    *w=(World){.seed=seed,.key=world_mix(((uint32_t)seed<<16)|1),
               .opponent=world_stream(seed,3),.brain=world_stream(seed,4)};
    w->x.index=w->z.index=2;
    world_refill(w);
}

int world_clear(const World *w,const Player *p,int radius,const Player *other) {
#ifndef AGONZONE_RELEASE_BUILD
    if(!w) return spawn_clear(p,radius,other);
#endif
    if(other && too_close(p->x-other->x,p->z-other->z)) return 0;
    int r=MESH_HALF+radius;
    Obstacle o[4];
    unsigned n=world_query(w,o,p->x-r,p->z-r,p->x+r,p->z+r);
    for(unsigned i=0;i<n;i++)
        if(overlaps(p->x-o[i].x,p->z-o[i].z,radius,0)) return 0;
    return 1;
}

static int junction(int x) {
    return cell_index(x-CELL/2)*CELL+CELL/2;
}

/* Test the rays to all four corners of each enlarged base by signed
 * cross product. A separating line suffices; no long projectile slab. */
static int start_lane(const World *w,int dx,int dz) {
    for(int z=1;z<=2;z++) for(int x=-1;x<=1;x++) {
        Cell c=world_cell(w,x,z);
        int cx=x*CELL+c.x,cz=z*CELL+c.z;
        if(c.type==EMPTY_CELL || cz>dz+56) continue;
        if(magnitude(cx*dz-cz*dx)<=56*(dz+magnitude(dx))) return 0;
    }
    return 1;
}

static void tank_brain(World *w,Enemy *e) {
    random_byte(&w->brain);
    e->ai.rng=w->brain;
    e->ai.target=random_byte(&e->ai.rng);
    w->far=0;
}

void world_opponent(World *w,Enemy *e,const Player *p) {
    enemy_start(e,p);
    for(unsigned i=0;i<=8;i++) {
        int angle=i<8?(int)(random_byte(&w->opponent)&31)-16:
                      world_cell(w,0,1).x<0?12:-12;
        int x=spawn_offset(832,p->yaw+angle),z=spawn_offset(832,p->yaw+angle+64);
        Player t={.x=p->x+x,.z=p->z+z};
        if(world_clear(w,&t,ENEMY_RADIUS,p) && (p->x || p->z || p->yaw || start_lane(w,x,z))) {
            e->body=t;
            break;
        }
        /* Manual E may be anywhere, unlike the guaranteed central start. */
        if(i==8) {
            e->body.x=junction(t.x);
            e->body.z=junction(t.z);
        }
    }
    e->body.yaw=random_byte(&w->opponent);
    tank_brain(w,e);
}

static void shift_round(Projectile *s,int x,int z) {
    if(!shot_busy(s)) return;
    s->x-=x; s->z-=z; s->prev_x-=x; s->prev_z-=z;
}

static void shift_hit(HitPoint *p,int x,int z) {
    p->x2-=2*x; p->z2-=2*z;
}

static void recenter(World *w,Player *p,Enemy *e,Battle *b,Projectile *s,
                     ImpactPool *pool,ShotStats *stats) {
    int x=magnitude(p->x)>RECENTER?cell_index(p->x):0;
    int z=magnitude(p->z)>RECENTER?cell_index(p->z):0;
    shift_ring(w,x,z);
    x*=CELL; z*=CELL;
    p->x-=x; p->z-=z;
    if(e->mode || b->debris) { e->body.x-=x; e->body.z-=z; }
    shift_round(s,x,z);
    shift_round(&b->incoming,x,z);
    Saucer *u=b->saucer;
    if(u && u->state!=SAUCER_WAIT) { u->x-=32*x; u->z-=32*z; }
    for(unsigned i=0;i<IMPACT_SLOTS;i++) if(pool->slots[i].left) shift_hit(&pool->slots[i].point,x,z);
    if(stats) for(unsigned i=0;i<2;i++) if(stats->hits[i]) shift_hit(stats->last+i,x,z);
}

static int round_near(const Projectile *s,const Player *t) {
    return s->active && magnitude(s->x-t->x)<=ENEMY_MUZZLE+72 &&
                        magnitude(s->z-t->z)<=ENEMY_MUZZLE+72;
}

static int behind(const Player *p,int x,int z) {
    return (int32_t)x*sin_q14(p->yaw)+(int32_t)z*sin_q14(p->yaw+64)<-49L*16384;
}

static int recall(World *w,const Player *p,Enemy *e,Battle *b,const Projectile *s) {
    if(b->dead || !e->mode || e->kind==MISSILE) { w->far=0; return 0; }
    int x=e->body.x-p->x,z=e->body.z-p->z;
    int d=ground_distance(x,z);
    if(e->mode==ENEMY_HOLD && d>=TANK_FAR) e->mode=ENEMY_OFF;
    if(e->mode!=ENEMY_AI || d<TANK_FADE || (d<TANK_FAR && !behind(p,x,z))) {
        w->far=0;
        return 0;
    }
    if(w->far<16 && ++w->far<16) return 0;
    static const uint8_t angles[]={128,96,160};
    for(unsigned i=0;i<3;i++) {
        uint8_t a=p->yaw+angles[i];
        Player next={.x=junction(p->x+spawn_offset(1216,a)),
                     .z=junction(p->z+spawn_offset(1216,a+64)),.yaw=e->body.yaw};
        if(!behind(p,next.x-p->x,next.z-p->z) || !world_clear(w,&next,ENEMY_RADIUS,p) ||
           round_near(s,&next) || round_near(&b->incoming,&next)) continue;
        e->body=next;
        e->phase=e->ai.pause=e->ai.reverse=e->drive=e->turn=0;
        w->far=0; DEV_ONLY(w->returns++;)
        if(b->radar) b->radar->tracked=b->radar->shown=b->radar->echo=0;
        if(b->sound) b->sound->known=0;
        return 1;
    }
    return 0;
}
