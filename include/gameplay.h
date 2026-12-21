/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONZONE_GAMEPLAY_H
#define AGONZONE_GAMEPLAY_H
#include <stdint.h>

/* Short development-only declarations and observer updates. Keep the
 * actual simulation, drawing and frame confirmation outside these guards. */
#ifdef AGONZONE_RELEASE_BUILD
#define DEV_ONLY(...)
#else
#define DEV_ONLY(...) __VA_ARGS__
#endif

enum { TANK_RADIUS=20, DRIVE_STEP=6, TURN_STEP=2, MAX_STEPS=8, WORLD_LIMIT=8192 };
enum { HIGH_BOX=0, PYRAMID=1, LOW_BOX=2 };
typedef struct { int16_t x,z; uint8_t type; } Obstacle;
#ifndef AGONZONE_RELEASE_BUILD
extern const Obstacle landscape[];
extern const unsigned landscape_count;
#endif

enum { CELL=480, RING=9, HALF_RING=4, RECENTER=336, EMPTY_CELL=255,
       PLAY_RADIUS=1500, TANK_FADE=2304, TANK_FAR=2560 };
typedef struct { int8_t x,z; uint8_t type; } Cell;
typedef struct { uint32_t field; uint8_t index,head; } Axis;
typedef struct {
    Cell ring[RING][RING];
    Axis x,z;
    uint32_t key;
    DEV_ONLY(uint32_t changes,generated,returns;)
    uint16_t seed,opponent,brain;
    uint8_t far,final_step;
    /* Two independent movement lists and two live ShotContact owners. */
    Obstacle local[4][4];
} World;
uint32_t world_mix(uint32_t x);
uint16_t world_stream(uint16_t seed,unsigned domain);
void world_init(World *w,uint16_t seed);
void world_refill(World *w);
Cell world_cell(const World *w,int x,int z);
/* Closed local bounds, each span < CELL. Provide space for four values. */
unsigned world_query(const World *w,Obstacle *out,int x0,int z0,int x1,int z1);

typedef struct {
    int x,z,rx,rz; /* integer position and signed Q14 displacement remainders */
    uint8_t yaw;
    uint32_t clock;
} Player;
typedef struct { unsigned steps, scanned, tests, hits, limited; } GameStats;

enum { ENEMY_STEP=4, ENEMY_TURN=1, ENEMY_RADIUS=32, TANK_GAP=TANK_RADIUS+ENEMY_RADIUS };
enum { ENEMY_OFF, ENEMY_PATROL, ENEMY_HOLD, ENEMY_TEST, ENEMY_AI };
enum { TANK, MISSILE, SUPER_TANK };
enum { SUPER_STEP=8, SUPER_HALT=70, SUPER_POINTS=3000 };
enum { MISSILE_STEP=8, FLIGHT_HEIGHT=96, RAM_HEIGHT=8, HOP_HEIGHT=12,
       MISSILE_SEED=0x4d37, MISSILE_POINTS=2000, MISSILE_MAX_RADIUS=85 };
typedef struct {
    uint8_t course,height,hop,thrust;
} Missile;
typedef struct {
    uint16_t rng;
    uint8_t last,count,clock,frame,stage;
} Waves;
enum { AI_PAUSE=4, AI_DIRECT=16, AI_OFFSET=256, AI_VOLUNTARY=256,
       AI_BACK=192, AI_BOUND=204, AI_MATURE=1020, AI_FINE=2, AI_WIDE=16,
       AI_SEED=0x1234 };
typedef struct {
    uint16_t age,rng;
    uint8_t target,pause,threshold; /* zero threshold: no direct choice yet */
    int8_t reverse; /* 0: course, +/-1: reverse turn (after any pause) */
} EnemyAI;
typedef struct {
    Player body; /* same pose and Q14 remainders; only the player's clock runs */
    unsigned phase;
    uint8_t mode;
    int8_t drive,turn;
    EnemyAI ai;
    uint8_t kind;
    Missile flight;
} Enemy;
typedef struct { int8_t drive,turn; uint8_t fire; } Control;
typedef struct {
    Enemy helm; /* private G06 command state, never a world entity */
    Control input;
    uint8_t clock,kind,spin,pressure,retry,cover,direct;
    int8_t side;
} AutoPlayer;
typedef struct {
    GameStats motion;
    unsigned driven,turned,contacts[2]; /* moving player, moving enemy */
    unsigned direct,offset,voluntary,forced,completed,bearings;
    unsigned candidates,lift,travel;
} EnemyStats;
void enemy_start(Enemy *e,const Player *p);
uint8_t enemy_bearing(int dx,int dz,uint8_t current);

enum { MUZZLE=24, SHOT_Y=45, SHOT_STEP=20, SHOT_RANGE=1800,
       SHOT_LIFE=SHOT_RANGE/SHOT_STEP };
typedef struct {
    int x,z,prev_x,prev_z;
    int vx,vz,rx,rz; /* fixed Q14 step and carried fractions */
    unsigned distance;
    uint8_t active,pending,barrel,impact,yaw;
} Projectile;
static inline int shot_busy(const Projectile *s) { return s->active || s->impact; }
void shot_launch(Projectile *s,const Player *p,int barrel);
enum { ENEMY_MUZZLE=62, FIRE_GRACE=128, FIRE_CLOSE=312, FIRE_VIEW=32,
       FIRE_YAW_TOLERANCE=1, UNIT_IMPACT=36, FRAGMENTS=6, DEBRIS_TIME=96, GLASS_TIME=92,
       PLAYER_DEAD=1, ENEMY_DEAD=2 };
typedef struct {
    unsigned fired,suppressed,bearings,cover,kills[2],mutual,releases,ended;
} BattleStats;
enum { PLAYING, DESTROYING, RESPAWN, GAME_OVER };
enum { START_LIVES=3, TANK_POINTS=1000, SAUCER_POINTS=5000, FIRST_BONUS=15000, LAST_BONUS=100000,
       MAX_LIVES=START_LIVES+2 };
typedef struct {
    uint32_t score,high;
    uint16_t random;
    uint8_t lives,bonuses,losses,state,release;
} Game;
typedef struct {
    uint8_t clock,sweep,echo,shown; /* 60 Hz clock; next and displayed echo levels */
    uint8_t blocked,tracked,angle,range_bin;
    int dx,dz; /* sampled pose for shared reticle bearing */
    uint8_t yaw;
} Radar;
/* Optional output only. Keep edges across substeps, levels across frames. */
enum { S_FIRE=1, S_HOSTILE=2, S_COVER=4, S_KILL=8, S_LOSS=16, S_BUMP=32,
       S_PING=64, S_ALARM=128, S_BONUS=256, S_DISINT=512, S_MISSILE=1024, S_RAM=2048 };
typedef struct {
    unsigned events;
    uint8_t rev,blocked,known;
} SoundEvents;
enum { SAUCER_WAIT, SAUCER_FLY, SAUCER_FLASH, SAUCER_SEED=0x6b39, FLASH_STEPS=16 };
enum { COURSE_RANDOM, COURSE_FIXED, COURSE_PAUSED };
typedef struct {
    int x,z; /* Q5 world position */
    uint16_t rng;
    int8_t vx,vz;
    uint8_t state,yaw,clock,timer;
    DEV_ONLY(uint8_t control;)
} Saucer;
void saucer_flash(Saucer *u);
typedef struct {
    Projectile incoming;
    uint8_t disabled,dead,debris,glass;
    DEV_ONLY(BattleStats *log;)
    Game *game; /* NULL for isolated G01-G08 diagnostics */
    Radar *radar; /* optional observer, never an input to combat */
    SoundEvents *sound;
    Saucer *saucer;
    Waves *waves; /* NULL for isolated tank fixtures */
    World *world; /* NULL for historical static scenes */
    AutoPlayer *controller;
    DEV_ONLY(uint32_t *input_hash;) /* optional benchmark observer */
} Battle;
void world_opponent(World *w,Enemy *e,const Player *p);
int world_clear(const World *w,const Player *p,int radius,const Player *other);
int ground_distance(int x,int z);
void game_start(Game *g);
enum { IMPACT_SLOTS=2, IMPACT_PHASES=5, PHASE_TICKS=3, IMPACT_LIFE=IMPACT_PHASES*PHASE_TICKS };
typedef struct { int x2,z2; } HitPoint; /* doubled world coordinates */
typedef struct { HitPoint point; uint8_t left; } Impact;
typedef struct { Impact slots[IMPACT_SLOTS]; uint8_t live; } ImpactPool;
typedef struct {
    unsigned requests,launched,rejected,expired,furthest;
    unsigned scanned,tests,hits[2],created,ended,replaced;
    HitPoint last[2];
} ShotStats;

/* Closed horizontal segment, |delta| <= ENEMY_MUZZLE on each axis. */
typedef struct { HitPoint point; int num,den; } ShotHit;
const Obstacle *shot_trace(const Projectile *s,int y,const Obstacle *world,
                           unsigned count,ShotHit *hit,ShotStats *stats);
void impact_tick(ImpactPool *pool,ShotStats *stats);
enum { MISS, COVER, UNIT, DISC };
typedef struct { int num,den; } Fraction;
Fraction ram_contact(int x,int z,int dx,int dz);
typedef struct {
    ShotHit wall;
    const Obstacle *obstacle;
    Fraction disc; /* den=0 if the ordinary contact wins */
    uint8_t ordinary;
} ShotContact;
void shot_probe(ShotContact *c,const Projectile *s,const Obstacle *world,unsigned count,
                ShotStats *stats,const Player *target,int dx,int dz,int hostile,
                const Saucer *u,int old_x,int old_z);
int shot_stop(Projectile *s,int muzzle,ImpactPool *pool,ShotStats *stats,const ShotContact *c);
void missile_contact(ShotContact *c,const Projectile *s,const Player *target,
                     int dx,int dz,const Fraction *ram);

/* Two MOS ticks per step; reset clock on entry/resume. */
unsigned game_steps(Player *p,uint32_t now);
#ifndef AGONZONE_RELEASE_BUILD
/* Isolated fixtures (the live stepper handles these updates internally). */
void radar_step(Radar *r,const Player *p,const Enemy *e,unsigned dead);
void saucer_step(Saucer *u,const Player *p,uint32_t score);
int spawn_clear(const Player *p,int radius,const Player *other);
/* One input sample (-1, 0, +1 per control), up to MAX_STEPS.
 * The player must start clear; all world coordinates within +/-WORLD_LIMIT. */
void game_move(Player *p,int drive,int turn,unsigned steps,
               const Obstacle *world,unsigned count,GameStats *stats);
/* Fire uses the pose at the beginning of each simulated step. */
void game_play(Player *p,Projectile *shot,int drive,int turn,int fire,
               unsigned steps,GameStats *stats,ShotStats *shots,
               const Obstacle *world,unsigned count,ImpactPool *pool,
               Enemy *enemy,EnemyStats *enemy_stats);
#endif
void battle_play(Player *p,Projectile *shot,int drive,int turn,int fire,
                 unsigned steps,GameStats *stats,ShotStats *shots,
                 const Obstacle *world,unsigned count,ImpactPool *pool,
                 Enemy *enemy,EnemyStats *enemy_stats,Battle *battle);
#endif
