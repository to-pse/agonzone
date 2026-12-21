/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Y runs exactly 60 forward, 120 reverse and 60 forward steps. Split
 * batches at the input boundaries, even when the frame cadence changes. */
static void drive_test(unsigned steps) {
    while(steps && game_stats.steps<240) {
        unsigned at=game_stats.steps;
        unsigned n=(at<60?60:at<180?180:240)-at;
        if(n>steps) n=steps;
        game_move(&player,at>=60 && at<180?-1:1,0,n,landscape,landscape_count,&game_stats);
        steps-=n;
    }
}

enum { FIRE_STEPS=178+SHOT_LIFE };
/* End-exclusive step boundaries. After two hits on the forward box, turn
 * to the rear pyramid. Shift 24 units east for the final near miss. */
static void fire_test(unsigned steps) {
    static const struct { unsigned end; int8_t drive,turn,fire; } script[]={
        {30,0,0,1},{94,0,1,0},{95,0,0,1},{110,0,0,0},
        {142,0,-1,0},{146,1,0,0},{178,0,1,0},{179,0,0,1},{FIRE_STEPS,0,0,0}
    };
    while(steps && game_stats.steps<FIRE_STEPS) {
        unsigned i=0;
        while(game_stats.steps>=script[i].end) i++;
        unsigned n=script[i].end-game_stats.steps;
        if(n>steps) n=steps;
        game_play(&player,&shot,script[i].drive,script[i].turn,script[i].fire,n,
                  &game_stats,&shot_stats,landscape,landscape_count,&impacts,NULL,NULL);
        steps-=n;
    }
}
