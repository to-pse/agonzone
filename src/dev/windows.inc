/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

typedef struct { uint8_t mode, variant; } Step;
static const Step sequence[]={
    {FULL,ACK_FLUSH},  {FULL,ACK_GP},        {FULL,ACK_ASYNC},
    {VDP_UART,ACK_GP}, {VDP_UART,ACK_ASYNC}, {VDP_BUF,ACK_ASYNC}
};
static const Step object_sequence[]={{OBJ_R,ACK_GP},{OBJ_P,ACK_GP}};
static const Step hybrid_sequence[]={
    {FULL,ACK_GP}, {FULL_P,ACK_GP}, {FULL,ACK_ASYNC}, {FULL_P,ACK_ASYNC}
};
enum { WARMUP_TICKS=360 };

/* B records one window per mode and acknowledgement variant. */
enum { INPUT, GEOM, GEOM_TX, HUD, HUD_TX, FENCE, ADMIN, REPORT, LOOP, PARTS };
enum { WINDOW_TICKS=1200 };
typedef struct {
    uint32_t part[PARTS], ticks, frames;
    uint32_t logical, sent, forward, audio, audio_tx;
    unsigned bg_wire,bg_logical;
    unsigned count, detail, flips, reports;
    uint8_t error,play;
} Balance;
static Balance windows[VARIANTS][MODES], *recording;
typedef struct { unsigned boxes, pyramids, normal, fallbacks; } ObjectCounts;
static ObjectCounts full_counts[VARIANTS][2];
static struct { uint32_t wait; unsigned ready, blocked; } overlap[MODES];

static uint32_t window_start, tail, sums[5];
static int gp_ready;
static int b_down;
/* Simulation work in the most recent live PLAY measurement, including
 * attempted work on an aborted frame. GPU confirmations remain separate. */
static GameStats game_stats;
static ShotStats shot_stats;
static EnemyStats enemy_stats;
static TankFrame tank_sum;
typedef struct { unsigned frames,ticks,input,geom,tx,sent; } Comparison;
static Comparison comparison[3]; /* I also records the first score update */
static uint32_t game_ticks;
static const Balance *game_window;
static void world_confirm(uint32_t ticks);
static unsigned pair_wld;
