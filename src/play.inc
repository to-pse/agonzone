/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

static void restart_battle(void) {
    battle=(Battle){.disabled=battle.disabled DEV_ONLY(,.log=battle.log)};
    player=(Player){.clock=player.clock};
    enemy_start(&enemy,&player);
    shot=(Projectile){0};
    impacts=(ImpactPool){0};
    sight_clock=0;
}

static void new_game(void) {
    game_start(&game);
    bg_reset();
    radar=(Radar){0};
    restart_battle();
    battle.game=&game;
    waves=(Waves){.rng=MISSILE_SEED,.count=255,.stage=1};
    battle.waves=&waves;
    saucer=(Saucer){.rng=SAUCER_SEED};
    battle.saucer=&saucer;
}

static void seeded_game(uint16_t seed) {
    new_game();
    world_init(&terrain,seed);
    battle.world=&terrain;
    game.random=world_stream(seed,2);
    world_opponent(&terrain,&enemy,&player);
    waves.rng=world_stream(seed,5);
    saucer.rng=world_stream(seed,6);
    volcano.rng=world_stream(seed,7);
    sound_events=(SoundEvents){0};
}

static void play_start(void) {
    uint16_t seed=fixed_seed;
    game.high=highscores[0].score;
    if(!seed) {
        uint32_t now=getsysvar_time();
        seed=world_mix(now^(now>>16)^++games_started);
        if(!seed || seed==previous_seed) seed=previous_seed==65535?1:previous_seed+1;
        previous_seed=seed;
    }
    seeded_game(seed);
    arcade.driver=(AutoPlayer){.helm.ai.rng=world_stream(seed,8)};
    arcade.used=arcade.active;
    arcade.diagnostic=0;
    arcade.refresh=1;
    if(arcade.active) battle.controller=&arcade.driver;
    DEV_ONLY(if(bench.scene==BENCH_PLAY) battle.input_hash=&bench.input;)
    if(BENCH_ACTIVE || options.report) session.starts++;
    player.clock=getsysvar_time();
}

static void automation(int on) {
    arcade.active=on;
    if(on) {
        arcade.used=1;
        arcade.driver=(AutoPlayer){.helm.ai.rng=arcade.driver.helm.ai.rng};
        battle.controller=&arcade.driver;
    } else battle.controller=NULL;
    arcade.refresh=1;
}

enum { DEMO_START=256, AUTO_RESTART };

static void begin_play(unsigned reason) {
    static const uint16_t seeds[]={42,1,65535};
    arcade.active=reason==AUTO_RESTART;
    if(reason==DEMO_START) {
        uint16_t seed=seeds[arcade.index];
        if(++arcade.index==3) arcade.index=0;
        arcade.demo=arcade.refresh=1;
        arcade.disabled=battle.disabled;
        battle.disabled=0;
        game.high=highscores[0].score;
        seeded_game(seed);
        arcade.driver=(AutoPlayer){.helm.ai.rng=world_stream(seed,8)};
        battle.controller=&arcade.driver;
        arcade.start=player.clock=getsysvar_time();
    } else {
        if(!arcade.active) arcade.neutral=0;
        play_start();
        game.release=reason!=AUTO_RESTART;
    }
}

static void start_session(void) {
    game.high=highscores[0].score;
    new_game();
}

static void pause_play(void) {
    arcade.paused=1;
    if(battle.sound) {
        sound_stop();
        battle.sound=NULL;
    }
}
