/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "gameplay.h"
#include "wireframe.h"
#include <agonvec/clock.h>
#include <agonvec/rng16.h>
#include <stddef.h>

#ifndef AGONZONE_RELEASE_BUILD
/* +Z ahead at spawn. Keep both straight contact runs on X=0 clear. */
const Obstacle landscape[]={
    {-720,1020,1},{-460,960,LOW_BOX},{120,1100,1},{740,980,0},
    {-960,620,0},{-180,700,1},{420,660,LOW_BOX},{620,540,1},
    {-500,360,1},{0,360,0},{280,280,1},{940,180,0},
    {-820,0,1},{-340,-80,0},{560,-60,LOW_BOX},
    {-640,-420,LOW_BOX},{0,-360,1},{780,-300,1},
    {-980,-740,1},{-380,-680,1},{280,-620,0},{520,-760,1},
    {-100,-1040,0},{880,-1020,0}
};
const unsigned landscape_count=sizeof landscape/sizeof *landscape;
#endif

unsigned game_steps(Player *p,uint32_t now) {
    /* Keep the full-width anchor (including any odd tick) as the sole
     * persistent state. Advance a relative clock from that anchor. */
    uint32_t ticks=now-p->clock;
    /* A gap too long for av_tick always exceeds the catch-up limit.
     * Preserve its parity and let the clock discard excess whole steps. */
    if(ticks>AV_TICK_MAX) ticks=2*(MAX_STEPS+1)+(ticks&1);
    av_clock clock;
    av_clock_init(&clock,0,2,MAX_STEPS);
    unsigned steps=av_clock_advance(&clock,(av_tick)ticks);
    p->clock=now-clock.phase;
    return steps;
}

enum { NEIGHBORS=4 };
static int magnitude(int x) { return x<0?-x:x; }

/* One conservative scan per moving batch. A component cannot advance
 * more than the step length, even with a carried rounding remainder.
 * Dense/custom worlds fall back to scanning the entire input span. */
typedef struct {
    const Obstacle *nearby[NEIGHBORS], *all;
    unsigned n;
    const Player *other;
    DEV_ONLY(unsigned *contacts;)
    int radius;
    uint8_t blocked,dynamic;
} Candidates;
static void select_near(Candidates *c,const Obstacle *world,unsigned count,
                        const Player *p,unsigned steps,int radius,int speed,GameStats *stats,World *map) {
    /* A zero tank radius selects the missile's inclusive centre test. */
    int reach=(radius?MESH_HALF+radius-1:MISSILE_MAX_RADIUS)+speed*(int)steps;
    c->dynamic=map!=NULL;
    if(map) {
        Obstacle *local=map->local[radius==TANK_RADIUS?0:1];
        count=world_query(map,local,p->x-reach,p->z-reach,p->x+reach,p->z+reach);
        world=local;
    }
    c->radius=radius;
    c->n=0; c->all=0; c->other=0;
    for(unsigned i=0;i<count;i++) {
        const Obstacle *o=world+i;
        if(magnitude(p->x-o->x)>reach || magnitude(p->z-o->z)>reach) continue;
        if(c->n==NEIGHBORS) {
            if(stats) stats->scanned+=i+1;
            c->all=world; c->n=count;
            return;
        }
        c->nearby[c->n++]=o;
    }
    if(stats) stats->scanned+=count;
}

/* Nearest point on the base rectangle. Touching is legal.
 * After the AABB test the two nonnegative gaps are at most 31. */
static int overlaps(int along,int across,int radius,GameStats *stats) {
    int a=magnitude(along), b=magnitude(across);
    if(a>=MESH_HALF+radius || b>=MESH_HALF+radius) return 0;
    if(stats) stats->tests++;
    if(a<=MESH_HALF || b<=MESH_HALF) return 1;
    a-=MESH_HALF; b-=MESH_HALF;
    return a*a+b*b<radius*radius;
}

static int too_close(int x,int z) {
    return magnitude(x)<TANK_GAP && magnitude(z)<TANK_GAP &&
           x*x+z*z<TANK_GAP*TANK_GAP;
}

void enemy_start(Enemy *e,const Player *p) {
    /* Two clear sites farther apart than twice the minimum separation. */
    int x=too_close(p->x-216,p->z-512)?104:216;
    *e=(Enemy){.body={.x=x,.z=512,.yaw=128},.mode=ENEMY_AI,.ai={.rng=AI_SEED}};
}

enum { BLOCK_WORLD=1, BLOCK_STATIC=2, BLOCK_TANK=4 };
/* Resolve a whole axis segment, not a diagonal endpoint. Each forbidden
 * interval has width >= 2*MESH_HALF. Shortening a legal segment therefore
 * cannot invalidate an earlier obstacle. Never push the player outward. */
static int slide(Candidates *c,int x_axis,int pos,int other,int delta,GameStats *stats) {
    int to=pos+delta;
    if(!c->dynamic) {
        if(to>WORLD_LIMIT) { to=WORLD_LIMIT; c->blocked|=BLOCK_WORLD; }
        if(to< -WORLD_LIMIT) { to=-WORLD_LIMIT; c->blocked|=BLOCK_WORLD; }
    }
    for(unsigned i=0;to!=pos && i<c->n;i++) {
        const Obstacle *o=c->all?c->all+i:c->nearby[i];
        int center=x_axis?o->x:o->z;
        int across=other-(x_axis?o->z:o->x);
        if(!overlaps(to-center,across,c->radius,stats)) continue;
        c->blocked|=BLOCK_STATIC;
        if(stats) stats->hits++;
        if(magnitude(across)<=MESH_HALF)
            to=center+(delta>0?-1:1)*(MESH_HALF+c->radius);
        else do {
            to+=delta>0?-1:1;
        } while(to!=pos && overlaps(to-center,across,c->radius,stats));
    }
    if(c->other && to!=pos) {
        int center=x_axis?c->other->x:c->other->z;
        int across=other-(x_axis?c->other->z:c->other->x);
        /* Even at |across|=51 the excluded chord is wider than a step.
         * Shorten only the current axis, never push the other tank. */
        if(too_close(to-center,across)) {
            c->blocked|=BLOCK_TANK;
            DEV_ONLY(if(c->contacts) ++*c->contacts;)
            do { to+=delta>0?-1:1; } while(to!=pos && too_close(to-center,across));
        }
    }
    return to;
}

/* Round to nearest, carrying the fraction across steps. The existing
 * toolchains use arithmetic signed right shifts (as in wireframe.c). */
static int component(int *rest,int q14) {
    int value=*rest+q14;
    int whole=(value+8192)>>14;
    *rest=value-whole*16384;
    return whole;
}

static unsigned move_tank(Player *p,int drive,int turn,unsigned steps,int speed,
                          Candidates *c,GameStats *stats) {
    if(!steps) return 0;
    if(stats) stats->steps+=steps;
    if(!drive) {
        p->yaw=(uint8_t)(p->yaw+turn*(int)steps);
        return 0;
    }
    c->blocked=0;
    int vx=0,vz=0;
    for(unsigned i=0;i<steps;i++) {
        p->yaw=(uint8_t)(p->yaw+turn);
        if(!i || turn) {
            vx=speed*sin_q14(p->yaw);
            vz=speed*sin_q14((uint8_t)(p->yaw+64));
            if(drive<0) { vx=-vx; vz=-vz; }
        }
        int dx=component(&p->rx,vx), dz=component(&p->rz,vz);
        int x=p->x,z=p->z;
        /* Dominant component first; deterministic X tie-break at 45 degrees. */
        if(magnitude(dx)>=magnitude(dz)) {
            x=slide(c,1,x,z,dx,stats);
            z=slide(c,0,z,x,dz,stats);
        } else {
            z=slide(c,0,z,x,dz,stats);
            x=slide(c,1,x,z,dx,stats);
        }
        if(x!=p->x+dx || z!=p->z+dz) {
            if(stats) stats->limited++;
            if(x!=p->x+dx) p->rx=0;
            if(z!=p->z+dz) p->rz=0;
        }
        p->x=x; p->z=z;
    }
    return c->blocked;
}

#ifndef AGONZONE_RELEASE_BUILD
void game_move(Player *p,int drive,int turn,unsigned steps,
               const Obstacle *world,unsigned count,GameStats *stats) {
    Candidates c;
    if(steps && drive) select_near(&c,world,count,p,steps,TANK_RADIUS,DRIVE_STEP,stats,NULL);
    move_tank(p,drive,turn*TURN_STEP,steps,DRIVE_STEP,&c,stats);
}

/* One input for a fixed number of ticks; no steering from world state. */
static void patrol(Enemy *e) {
    unsigned t=e->phase;
    e->drive=e->turn=0;
    if((t>=90 && t<128) || (t>=192 && t<228)) e->drive=1;
    else if(t>=128 && t<192) e->turn=1;
    else if((t>=258 && t<294) || t>=358) e->drive=-1;
    else if(t>=294 && t<358) e->turn=-1;
    if(++e->phase==396) e->phase=0;
}
#endif

#include "enemy_ai.inc"
#include "cycle.inc"
#include "saucer.inc"
#include "missile.inc"
#include "player_auto.inc"

void shot_launch(Projectile *s,const Player *p,int barrel) {
    s->yaw=p->yaw;
    int x=sin_q14(p->yaw),z=sin_q14((uint8_t)(p->yaw+64));
    s->vx=x*SHOT_STEP; s->vz=z*SHOT_STEP;
    s->rx=s->rz=0;
    s->prev_x=p->x; s->prev_z=p->z;
    s->barrel=barrel;
    s->x=p->x+component(&s->rx,x*barrel);
    s->z=p->z+component(&s->rz,z*barrel);
    s->distance=0;
    s->active=1;
}

static void advance_shot(Projectile *s) {
    s->prev_x=s->x; s->prev_z=s->z;
    s->x+=component(&s->rx,s->vx);
    s->z+=component(&s->rz,s->vz);
}

static int finish_shot(Projectile *s,const ShotContact *c,ImpactPool *pool,ShotStats *stats,BattleStats *log) {
    int hit=shot_stop(s,0,pool,stats,c);
    if(hit) return hit;
    s->distance+=SHOT_STEP;
    if(stats && s->distance>stats->furthest) stats->furthest=s->distance;
    if(s->distance>=SHOT_RANGE) {
        s->active=0;
        if(stats) stats->expired++;
        if(log) log->releases++;
    }
    return MISS;
}

/* Muzzles compete before flight. Equal times go to the enemy; removing
 * the other candidate exposes its next contact without a second sweep. */
static void contest(ShotContact *out,ShotContact *in) {
    Fraction a=out->disc,b=in->disc;
    if(a.den && b.den) {
        if((int32_t)a.num*b.den<(int32_t)b.num*a.den) in->disc.den=0;
        else out->disc.den=0;
    }
}

static int can_fire(const Enemy *e,const Player *p,Battle *b) {
    if(b->disabled || b->dead || shot_busy(&b->incoming) || e->ai.age<FIRE_GRACE) return 0;
    int x=p->x-e->body.x,z=p->z-e->body.z;
    int early=e->ai.age<AI_MATURE && (!b->game || b->game->score<2000);
    if(early && (magnitude(x)>=FIRE_CLOSE || magnitude(z)>=FIRE_CLOSE ||
                 x*x+z*z>=FIRE_CLOSE*FIRE_CLOSE)) return 0;
    DEV_ONLY(if(b->log) b->log->bearings++;)
    uint8_t bearing=enemy_bearing(x,z,e->body.yaw);
    if(early && (uint8_t)(bearing+128-p->yaw+FIRE_VIEW-1)>=2*FIRE_VIEW-1) return 0;
    /* Reversed yaw convention: bearing - yaw must be 0 or -1. */
    return (uint8_t)(e->body.yaw-bearing)<=FIRE_YAW_TOLERANCE;
}

/* One radar tick per four simulation steps, including intermediate poses
 * in a catch-up batch. Only intensity persists, never a last contact point. */
static void radar_update(Radar *r,const Player *p,const Enemy *e,unsigned dead,SoundEvents *s) {
    int tick=!(++r->clock&3);
    if(dead&PLAYER_DEAD) return;
    if(tick) r->sweep+=11;
    if(!e || !e->mode || (dead&ENEMY_DEAD)) {
        r->tracked=r->shown=0;
        if(s) s->known=0;
        return;
    }
    if(!tick && r->tracked) return;
    int dx=e->body.x-p->x,dz=e->body.z-p->z;
    r->dx=dx; r->dz=dz; r->yaw=p->yaw;
    r->tracked=1;
    r->angle=enemy_bearing(dx,dz,p->yaw)-p->yaw;
    if(tick && (uint8_t)(r->sweep-r->angle)<12) r->echo=0xf0;
    int distance=ground_distance(dx,dz);
    r->shown=distance<=1109?r->echo:0;
    if(s && tick) {
        if(distance>1109) s->known=0;
        else if(r->shown) {
            if(r->shown==0xf0) s->events|=S_PING;
            if(!s->known) s->events|=S_ALARM;
            s->known=1;
        }
    }
    if(r->shown) r->range_bin=3*distance/26;
    if(tick && r->echo) r->echo-=8;
}

#ifndef AGONZONE_RELEASE_BUILD
void radar_step(Radar *r,const Player *p,const Enemy *e,unsigned dead) {
    radar_update(r,p,e,dead,0);
}
#endif

static void resolve(Battle *b,int out,int in,Enemy *e,int ram) {
    DEV_ONLY(BattleStats *log=b->log;)
    Game *g=b->game;
    SoundEvents *sound=b->sound;
    if(sound) {
        if(out==COVER || in==COVER) sound->events|=S_COVER;
        if(out==UNIT) sound->events|=e->kind==MISSILE?S_MISSILE:S_KILL;
        if(ram) sound->events|=S_RAM;
        if(in==UNIT) sound->events|=S_LOSS;
    }
    if(g && (in==UNIT || ram)) {
        g->lives--;
        g->losses++;
        g->state=DESTROYING;
    }
    DEV_ONLY(if(in==COVER && log) log->cover++;)
    if(out==DISC || in==DISC) {
        saucer_flash(b->saucer);
        if(sound) sound->events|=S_DISINT;
    }
    if(g && (out==UNIT || out==DISC)) {
        unsigned before=g->bonuses;
        award(g,out==DISC?SAUCER_POINTS:e->kind==MISSILE?MISSILE_POINTS:
                e->kind==SUPER_TANK?SUPER_POINTS:TANK_POINTS);
        if(sound && g->bonuses!=before) sound->events|=S_BONUS;
    }
    if(out==UNIT || ram) {
        if(g) g->state=DESTROYING;
        e->mode=ENEMY_OFF;
        b->dead|=ENEMY_DEAD;
        b->debris=DEBRIS_TIME;
        DEV_ONLY(if(log && !ram) log->kills[0]++;)
    }
    if(in==UNIT || ram) {
        if(sound) sound->events&=~(S_BUMP|S_PING|S_ALARM);
        b->dead|=PLAYER_DEAD;
        b->glass=GLASS_TIME;
#ifndef AGONZONE_RELEASE_BUILD
        if(log) {
            log->kills[1]++;
            if(out==UNIT) log->mutual++;
        }
#endif
    }
}

static void probe(World *map,ShotContact *c,const Projectile *s,const Obstacle *world,
                  unsigned count,ShotStats *stats,const Player *target,int dx,int dz,int hostile,
                  const Saucer *u,int sx,int sz) {
    if(map) {
        int x=s->prev_x,z=s->prev_z;
        Obstacle *local=map->local[2+hostile];
        count=world_query(map,local,(x<s->x?x:s->x)-MESH_HALF,(z<s->z?z:s->z)-MESH_HALF,
                          (x>s->x?x:s->x)+MESH_HALF,(z>s->z?z:s->z)+MESH_HALF);
        world=local;
    }
    shot_probe(c,s,world,count,stats,target,dx,dz,hostile,u,sx,sz);
}

void battle_play(Player *p,Projectile *s,int drive,int turn,int fire,
                 unsigned steps,GameStats *stats,ShotStats *shots,
                 const Obstacle *world,unsigned count,ImpactPool *pool,
                 Enemy *e,EnemyStats *es,Battle *battle) {
#ifdef AGONZONE_RELEASE_BUILD
    /* No observers in the public stepper. Keep the shared simulation ABI. */
    stats=NULL;
    shots=NULL;
    es=NULL;
    BattleStats *log=NULL;
#else
    BattleStats *log=battle?battle->log:0;
#endif
    Game *g=battle?battle->game:0;
    Projectile *in=battle?&battle->incoming:0;
    SoundEvents *sound=battle?battle->sound:0;
    Saucer *slot=battle?battle->saucer:0;
    Waves *w=battle?battle->waves:0;
    World *map=battle?battle->world:NULL;
    AutoPlayer *controller=battle?battle->controller:NULL;
    if(!steps) {
        if(!controller && fire && !shot_busy(s) && (!battle || !battle->dead)) s->pending=1;
        return;
    }
    Candidates a,b;
    GameStats *motion=es?&es->motion:0;
    int selected=0,player_selected=0;
    for(unsigned i=0;i<steps;i++) {
        if(g && g->state==GAME_OVER) {
            if(stats) stats->steps+=steps-i;
            break;
        }
        if(g && g->state==RESPAWN) g->state=PLAYING;
        if(w && ++w->clock==4) {
            w->clock=0;
            if(!++w->frame && w->stage<4 && ++w->stage==4 &&
               !battle->dead && e->mode==ENEMY_AI && e->kind!=MISSILE) {
                replace_enemy(battle,p,e,1);
                selected=0;
            }
        }
        int out=MISS,hit=MISS,new_in=0,new_out=0;
        ShotContact a_out,a_in;
        Saucer *u=slot && slot->state==SAUCER_FLY?slot:0;
        int sx=u?u->x:0,sz=u?u->z:0;
        int locked=battle && (battle->dead&PLAYER_DEAD);
        if(battle) {
            if(battle->glass) battle->glass--;
            if(battle->debris && !--battle->debris && log) log->ended+=FRAGMENTS;
            if(in->impact && !--in->impact && log) log->releases++;
        }
        if(s->impact && !--s->impact && log) log->releases++;
        if(pool->live) impact_tick(pool,shots);
        const Player *body=e && e->mode?&e->body:0;
        int missile=body && e->kind==MISSILE;
        int height=missile?e->flight.height:0;
        Fraction ram={0,0};
        int px=p->x,pz=p->z,ex=body?body->x:0,ez=body?body->z:0;
        if(controller) {
            Control input=auto_input(controller,p,e,s,battle);
            drive=input.drive; turn=input.turn; fire=input.fire;
#ifndef AGONZONE_RELEASE_BUILD
            if(battle->input_hash)
                *battle->input_hash=*battle->input_hash*33+(drive+1)*6+(turn+1)*2+fire;
#endif
        }
        if((fire || s->pending) && (!battle || !battle->dead)) {
            s->pending=0;
            if(shots) shots->requests++;
            if(shot_busy(s)) {
                if(shots) shots->rejected++;
            } else {
                shot_launch(s,p,MUZZLE);
                if(sound) sound->events|=S_FIRE;
                if(shots) shots->launched++;
                new_out=1;
                probe(map,&a_out,s,world,count,shots,battle && !missile?body:0,0,0,0,u,sx,sz);
                if(missile && height<RAM_HEIGHT) missile_contact(&a_out,s,body,0,0,0);
                if(missile) out=shot_stop(s,1,pool,shots,&a_out);
            }
        }
        if(drive && !locked && !player_selected) {
            select_near(&a,world,count,p,steps-i,TANK_RADIUS,DRIVE_STEP,stats,map);
            DEV_ONLY(a.contacts=es?es->contacts:0;)
            player_selected=1;
        }
        a.other=missile?0:body;
        unsigned contact=move_tank(p,locked?0:drive,locked?0:turn*TURN_STEP,1,DRIVE_STEP,&a,stats);
        if(controller && !battle->dead)
            auto_feedback(controller,p->yaw,p->x!=px || p->z!=pz,contact);
        if(sound && !locked) sound->rev=drive || turn;
        if(missile && out!=UNIT) {
            int blocked=0;
            if(e->mode!=ENEMY_HOLD) {
                if(!selected) {
                    select_near(&b,world,count,body,steps-i,0,MISSILE_STEP,motion,map);
                    if(es) es->candidates+=b.n;
                    selected=1;
                }
                blocked=missile_move(e,p,battle,&b,es);
            }
            if(!locked && !blocked && height<=RAM_HEIGHT)
                ram=ram_contact(ex-px,ez-pz,body->x-ex-(p->x-px),body->z-ez-(p->z-pz));
        } else if(!missile && body && e->mode!=ENEMY_HOLD) {
            /* Sample before ai_command consumes the last pause tick. */
            int course=e->mode==ENEMY_AI && e->phase && !e->ai.pause && !e->ai.reverse;
            DEV_ONLY(if(e->mode==ENEMY_PATROL) patrol(e);)
            if(e->mode==ENEMY_AI) ai_command(e,p,es,g);
            int fast=e->kind==SUPER_TANK;
            int pivot=fast && course && e->turn && !e->drive;
            if(fast && e->drive>0 && ground_distance(p->x-ex,p->z-ez)<SUPER_HALT)
                e->drive=0;
            /* A pivot crosses two possible firing angles. Keep the first
             * successful muzzle direction even as the hull finishes turning. */
            e->body.yaw+=e->turn*ENEMY_TURN;
            int first=pivot && battle && can_fire(e,p,battle);
            if(pivot && !first) e->body.yaw+=e->turn*ENEMY_TURN;
            if(battle && e->mode==ENEMY_AI) {
                if(first || (course && can_fire(e,p,battle))) {
                    if(log) log->fired++;
                    shot_launch(in,body,ENEMY_MUZZLE);
                    if(first) e->body.yaw+=e->turn*ENEMY_TURN;
                    if(sound) sound->events|=S_HOSTILE;
                    new_in=1;
                    probe(map,&a_in,in,world,count,shots,p,0,0,1,u,sx,sz);
                } else if(log) log->suppressed++;
            }
            if(e->drive && !selected) {
                select_near(&b,world,count,body,steps-i,ENEMY_RADIUS,fast?SUPER_STEP:DRIVE_STEP,motion,map);
                if(es) es->candidates+=b.n;
                DEV_ONLY(b.contacts=es?es->contacts+1:0;)
                selected=1;
            }
            b.other=battle && (battle->dead&PLAYER_DEAD)?0:p;
            if(es) {
                if(e->drive) es->driven++;
                if(e->turn) es->turned++;
            }
            int speed=fast && e->drive>0?SUPER_STEP:ENEMY_STEP;
            unsigned blocked=move_tank(&e->body,e->drive,0,1,speed,&b,motion);
            if(es && e->drive) es->travel+=ground_distance(body->x-ex,body->z-ez);
            if(e->mode==ENEMY_AI) ai_finish(e,blocked,es);
        }
        if(new_out && new_in) contest(&a_out,&a_in);
        if(new_out && !missile) out=shot_stop(s,1,pool,shots,&a_out);
        if(new_in) hit=shot_stop(in,1,pool,shots,&a_in);
        if(out==DISC || hit==DISC) u=0;
        else if(slot) saucer_move(slot,p,g?g->score:0,map!=NULL);
        if(s->active) {
            advance_shot(s);
            probe(map,&a_out,s,world,count,shots,battle && !missile?body:0,
                        body?body->x-ex:0,body?body->z-ez:0,0,u,sx,sz);
            if(missile && height<RAM_HEIGHT)
                missile_contact(&a_out,s,body,body->x-ex,body->z-ez,&ram);
        }
        if(in && in->active) {
            /* A newly launched enemy round already sees the moved player. */
            advance_shot(in);
            probe(map,&a_in,in,world,count,shots,locked?0:p,new_in?0:p->x-px,new_in?0:p->z-pz,1,u,sx,sz);
        }
        if(s->active && in && in->active) contest(&a_out,&a_in);
        if(s->active) out=finish_shot(s,&a_out,pool,shots,log);
        if(controller && out==COVER) controller->cover=1;
        if(in && in->active) hit=finish_shot(in,&a_in,pool,shots,log);
        /* Commit both results only after both sweeps saw the same live set. */
        if(battle && (out || hit || ram.den)) resolve(battle,out,hit,e,ram.den && out!=UNIT);
        if(w && missile && !battle->dead && e->mode!=ENEMY_HOLD &&
           ((!map && (magnitude(body->x)>WORLD_LIMIT || magnitude(body->z)>WORLD_LIMIT)) ||
            ground_distance(body->x-p->x,body->z-p->z)>=2048)) {
            replace_enemy(battle,p,e,w->stage<4);
            selected=0;
        }
        if(g && battle->dead && !battle->glass && !battle->debris &&
           !shot_busy(s) && !shot_busy(in)) {
            /* A last shot can still earn the life that saves this game. */
            if(g->lives) {
                int force_tank=e->kind==MISSILE && (battle->dead&PLAYER_DEAD);
                respawn_player(g,p,e,battle->dead,map);
                int next=w && !force_tank && choose_missile(w,g->score);
                if(next) w->stage=2;
                replace_enemy(battle,p,e,next);
                g->state=RESPAWN;
                if(controller) *controller=(AutoPlayer){.helm.ai.rng=controller->helm.ai.rng};
                if(sound) {
                    if(battle->dead&PLAYER_DEAD) sound->rev=0;
                    sound->blocked=sound->known=0;
                }
                battle->dead=0;
                *s=(Projectile){0};
                *in=(Projectile){0};
                *pool=(ImpactPool){0};
                selected=player_selected=0;
            } else {
                g->state=GAME_OVER;
                if(map) map->final_step=i+1;
                if(slot) slot->state=SAUCER_WAIT;
                g->release=1;
            }
        }
        if(map && recall(map,p,e,battle,s)) selected=player_selected=0;
        if(battle && battle->radar) {
            Radar *r=battle->radar;
            int was_blocked=r->blocked;
            if(g && g->state==RESPAWN) r->blocked=r->tracked=0;
            else if(!locked && (drive || turn)) r->blocked=(contact&(BLOCK_STATIC|BLOCK_TANK))!=0;
            if(sound) {
                sound->blocked=r->blocked && !(battle->dead&PLAYER_DEAD);
                if(sound->blocked && !was_blocked) sound->events|=S_BUMP;
            }
            radar_update(r,p,e,battle->dead,sound);
        }
        if(map && (magnitude(p->x)>RECENTER || magnitude(p->z)>RECENTER)) {
            recenter(map,p,e,battle,s,pool,shots);
            selected=player_selected=0;
        }
    }
}

#ifndef AGONZONE_RELEASE_BUILD
/* Isolated driving, AI and shooting diagnostics use the same stepper. */
void game_play(Player *p,Projectile *s,int drive,int turn,int fire,
               unsigned steps,GameStats *stats,ShotStats *shots,
               const Obstacle *world,unsigned count,ImpactPool *pool,
               Enemy *e,EnemyStats *es) {
    battle_play(p,s,drive,turn,fire,steps,stats,shots,world,count,pool,e,es,0);
}
#endif
