/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "gameplay.h"
#include "wireframe.h"

/* Intersect [enter,exit] with one slab. Denominators are
 * positive; keep fractions exact until the nearest obstacle is known. */
static int slab(int p,int d,int half,Fraction *enter,Fraction *exit) {
    if(!d) return p>=-half && p<=half;
    if(d<0) { d=-d; p=-p; }
    int lo=-half-p,hi=half-p;
    if((int32_t)lo*enter->den>(int32_t)enter->num*d) *enter=(Fraction){lo,d};
    if((int32_t)hi*exit->den<(int32_t)exit->num*d) *exit=(Fraction){hi,d};
    return (int32_t)enter->num*exit->den<=(int32_t)exit->num*enter->den;
}

static int earlier(const Obstacle *a,const Obstacle *b) {
    if(a->x!=b->x) return a->x<b->x;
    if(a->z!=b->z) return a->z<b->z;
    return a->type<b->type;
}

static int part(int delta,int num,int den) {
    if(!delta || !num) return 0;
    if(num==den) return delta;
    int n=delta*num;
    return (n+(n<0?-(den/2):den/2))/den;
}

const Obstacle *shot_trace(const Projectile *s,int y,const Obstacle *world,
                           unsigned count,ShotHit *hit,ShotStats *stats) {
    if(y<0 || (y>BOX_HEIGHT && y>PYRAMID_HEIGHT)) return 0;
    int x=s->prev_x,z=s->prev_z;
    int x0=(x<s->x?x:s->x)-MESH_HALF,x1=(x>s->x?x:s->x)+MESH_HALF;
    int z0=(z<s->z?z:s->z)-MESH_HALF,z1=(z>s->z?z:s->z)+MESH_HALF;
    int dx=2*(s->x-x),dz=2*(s->z-z);
    const Obstacle *best=0;
    Fraction first={1,1};
#ifndef AGONZONE_RELEASE_BUILD
    if(stats) stats->scanned+=count;
#else
    (void)stats;
#endif
    for(unsigned i=0;i<count;i++) {
        const Obstacle *o=world+i;
        if(o->x<x0 || o->x>x1 || o->z<z0 || o->z>z1) continue;
        int pyramid=o->type==PYRAMID;
        if(y>(pyramid?PYRAMID_HEIGHT:o->type==LOW_BOX?LOW_HEIGHT:BOX_HEIGHT)) continue;
#ifndef AGONZONE_RELEASE_BUILD
        if(stats) stats->tests++;
#endif
        int half=pyramid?2*MESH_HALF*(PYRAMID_HEIGHT-y)/PYRAMID_HEIGHT:2*MESH_HALF;
        Fraction enter={0,1},exit={1,1};
        if(!slab(2*(x-o->x),dx,half,&enter,&exit) ||
           !slab(2*(z-o->z),dz,half,&enter,&exit)) continue;
        int cmp=enter.num*first.den-first.num*enter.den;
        if(!best || cmp<0 || (!cmp && earlier(o,best))) {
            best=o;
            first=enter;
        }
    }
    if(best) {
        hit->num=first.num; hit->den=first.den;
        hit->point.x2=2*x+part(dx,first.num,first.den);
        hit->point.z2=2*z+part(dz,first.num,first.den);
    }
    return best;
}

void impact_tick(ImpactPool *pool,ShotStats *stats) {
    (void)stats;
    for(unsigned i=0;i<IMPACT_SLOTS;i++) {
        Impact *e=pool->slots+i;
        if(e->left && !--e->left) {
            pool->live--;
#ifndef AGONZONE_RELEASE_BUILD
            if(stats) stats->ended++;
#endif
        }
    }
}

static int nearer(Fraction a,Fraction b) {
    return !b.den || (int32_t)a.num*b.den<(int32_t)b.num*a.den;
}

/* max(|x|,|z|) + 3/8 min(|x|,|z|), without rounding intermediate
 * distances. Bound the relative displacement before scaling on ADL. */
static Fraction flight_contact(int x,int z,int dx,int dz,int radius) {
    Fraction a={0,1},b={1,1};
    int reach=radius+SHOT_STEP+MISSILE_STEP;
    if(x>=-reach && x<=reach && z>=-reach && z<=reach &&
       slab(8*x+3*z,8*dx+3*dz,8*radius,&a,&b) &&
       slab(8*x-3*z,8*dx-3*dz,8*radius,&a,&b) &&
       slab(3*x+8*z,3*dx+8*dz,8*radius,&a,&b) &&
       slab(3*x-8*z,3*dx-8*dz,8*radius,&a,&b)) return a;
    return (Fraction){0,0};
}

Fraction ram_contact(int x,int z,int dx,int dz) {
    return flight_contact(x,z,dx,dz,64);
}

/* Insert the missile between cover and the saucer. A prior ram removes
 * only this candidate; keep the other two for the two-shot contest. */
void missile_contact(ShotContact *c,const Projectile *s,const Player *t,
                     int dx,int dz,const Fraction *ram) {
    int angle=(s->yaw-t->yaw)&127;
    if(angle>64) angle=128-angle;
    int u=24+angle/2,radius=(56+u+u/2)/4;
    Fraction entry=flight_contact(s->prev_x-t->x+dx,s->prev_z-t->z+dz,
                                  s->x-s->prev_x-dx,s->z-s->prev_z-dz,radius);
    if(!entry.den || (ram && ram->den && nearer(*ram,entry))) return;
    if(c->obstacle && !nearer(entry,(Fraction){c->wall.num,c->wall.den})) return;
    c->ordinary=UNIT;
    if(c->disc.den && !nearer(c->disc,entry)) c->disc.den=0;
}

/* Relative segment, target orientation after its discrete turn. Q8 local
 * coordinates; the coarse reject bounds both products even on ADL. */
static int turret(const Projectile *s,const Player *t,int dx,int dz,int hostile,
                  Fraction *first) {
    int x=s->prev_x-t->x+dx,z=s->prev_z-t->z+dz;
    if(x< -90 || x>90 || z< -90 || z>90) return 0;
    int u=s->x-s->prev_x-dx,v=s->z-s->prev_z-dz;
    int sn=(sin_q14(t->yaw)+32)>>6,cs=(sin_q14(t->yaw+64)+32)>>6;
    Fraction a={0,1},b={1,1};
    /* Full extents in world units: player 20x16, enemy 29x21, 6 aft. */
    if(!slab(x*cs-z*sn,u*cs-v*sn,(hostile?20:29)*128,&a,&b) ||
       !slab(x*sn+z*cs+(hostile?0:6*256),u*sn+v*cs,(hostile?16:21)*128,&a,&b)) return 0;
    if(!nearer(a,*first)) return 0;
    *first=a;
    return 1;
}

/* Keep the ordinary contact until both shots have competed for the disc.
 * Strict comparisons preserve cover > turret > disc at equal entry. */
void shot_probe(ShotContact *c,const Projectile *s,const Obstacle *world,unsigned count,
                ShotStats *stats,const Player *target,int dx,int dz,int hostile,
                const Saucer *u,int old_x,int old_z) {
    c->obstacle=shot_trace(s,SHOT_Y,world,count,&c->wall,stats);
    c->ordinary=c->obstacle?COVER:MISS;
    Fraction first=c->obstacle?(Fraction){c->wall.num,c->wall.den}:(Fraction){0,0};
    if(target && turret(s,target,dx,dz,hostile,&first)) c->ordinary=UNIT;
    c->disc=(Fraction){0,0};
    if(!u) return;
    int x=s->prev_x*32-old_x,z=s->prev_z*32-old_z;
    /* A muzzle segment is at most 62 units, a flight step at most 20+4. */
    if(x< -122*32 || x>122*32 || z< -122*32 || z>122*32) return;
    int a=s->x*32-u->x-x,b=s->z*32-u->z-z;
    Fraction enter={0,1},exit={1,1};
    if(slab(x,a,60*32,&enter,&exit) && slab(z,b,60*32,&enter,&exit) &&
       slab(x+z,a+b,84*32,&enter,&exit) && slab(x-z,a-b,84*32,&enter,&exit) &&
       nearer(enter,first)) c->disc=enter;
}

int shot_stop(Projectile *s,int muzzle,ImpactPool *pool,ShotStats *stats,const ShotContact *c) {
    if(c->disc.den || c->ordinary==UNIT) {
        s->active=0;
        s->impact=UNIT_IMPACT;
        return c->disc.den?DISC:UNIT;
    }
    if(!c->obstacle) return MISS;
    ShotHit hit=c->wall;
    /* Preserve the half-unit contact in the existing Q14 remainders. */
    s->x=(hit.point.x2+1)>>1; s->z=(hit.point.z2+1)>>1;
    s->rx=(hit.point.x2-2*s->x)*8192; s->rz=(hit.point.z2-2*s->z)*8192;
    if(muzzle) s->barrel=part(s->barrel,hit.num,hit.den);
    else s->distance+=part(SHOT_STEP,hit.num,hit.den);
    s->active=0;
    s->impact=IMPACT_LIFE;

    /* A free slot has the smallest lifetime; ties favour the lower index. */
    Impact *slot=pool->slots;
    for(unsigned i=1;i<IMPACT_SLOTS;i++)
        if(pool->slots[i].left<slot->left) slot=pool->slots+i;
    if(!slot->left) pool->live++;
#ifndef AGONZONE_RELEASE_BUILD
    else if(stats) stats->replaced++;
#endif
    *slot=(Impact){hit.point,IMPACT_LIFE};
#ifndef AGONZONE_RELEASE_BUILD
    if(stats) {
        const Obstacle *o=c->obstacle;
        stats->created++;
        stats->hits[o->type==PYRAMID]++;
        stats->last[o->type==PYRAMID]=hit.point;
        if(s->distance>stats->furthest) stats->furthest=s->distance;
    }
#else
    (void)stats;
#endif
    return COVER;
}
