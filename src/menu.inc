/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Called only after final GAME_OVER, with the last swap acknowledged.
 * The UI has its own 60 Hz clock. Never charge SD or display time to PLAY. */
static int post_game(void) {
    uint32_t start=av_vdp_now();
    while(av_vdp_now()-start<240) {
        if(exit_scores()) return 'Q';
        if(!BENCH_ACTIVE && (button_edges()&AUTO_KEY) && arcade.active) automation(0);
    }
    if(arcade.active) return AUTO_RESTART;
    int rank=-1,failed=0;
    if(!fixed_seed && !arcade.used && !arcade.demo && !arcade.diagnostic && !options.no_scores)
        rank=av_scores_rank(&highscores,game.score);
#ifndef AGONZONE_RELEASE_BUILD
    replay_size=chunk_count=0;
#endif
    if(rank>=0) {
        Entry e;
        entry_init(&e);
        EntryPage page={0};
        draw_entry(&page,&e,game.score);
        uint32_t last=av_vdp_now();
        int done=0;
        while(!done) {
            if(sync_error || exit_scores()) return 'Q';
            uint32_t ticks=av_vdp_now()-last;
            if(ticks<2) continue;
            last+=ticks&~1UL;
            unsigned b=read_buttons();
            unsigned steps=ticks>16?8:(unsigned)ticks/2;
            while(steps-- && !done) done=entry_tick(&e,b);
            if(!done) draw_entry(&page,&e,game.score);
        }
        failed=!hs_insert(e.edit.initials,game.score);
    }
    return attract(0,rank,failed);
}
