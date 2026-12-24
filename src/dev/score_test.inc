/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Z is terminal like I and M. Its only storage is the in-memory codec buffer.
 * Hash the actual expanded PLOT/GCOL stream, including the updated cursor. */
static uint32_t entry_hash,table_hash;
static uint32_t score_hash(unsigned n) {
    uint32_t h=2166136261UL;
    for(unsigned i=0;i<n;i++) h=(h^replay[i])*16777619UL;
    return h;
}

static int score_test(void) {
    int ok=hs_test();
    start_session();
    ok&=game.high==UINT32_MAX && !game.score && game.lives==START_LIVES;
    draw_board(&game);
    ok&=board[1].value==UINT32_MAX && board[1].cell[0]==15 && board[1].cell[9]==16;
    used=0; /* dry run; no more game frames in this diagnostic */
    replay_size=chunk_count=0;
    Entry e={.name="AAA",.previous=16};
    EntryPage page={0};
    for(unsigned i=0;i<=INITIALS_TIMEOUT;i++) ok&=!entry_tick(&e,16);
    ok&=!e.position && !e.idle;
    draw_entry(&page,&e,4000000000UL);
    entry_tick(&e,0);
    entry_tick(&e,1);
    draw_entry(&page,&e,4000000000UL);
    draw_entry(&page,&e,4000000000UL);
    entry_tick(&e,16);
    entry_tick(&e,16);
    ok&=e.position==1 && !strcmp(e.name,"BAA");
    draw_entry(&page,&e,4000000000UL);
    entry_hash=score_hash(page.size);
    entry_tick(&e,0);
    entry_tick(&e,16);
    entry_tick(&e,0);
    ok&=entry_tick(&e,16) && e.position==2;
    table_hash=score_hash(show_scores(1,0));
    ok&=widescreen ? entry_hash==0x9901e34fUL && table_hash==0x47e06fa5UL
                   : entry_hash==0x05e28887UL && table_hash==0x204c3f1aUL;
    game.score=123000;
    new_game();
    ok&=game.high==UINT32_MAX && !game.score && game.lives==START_LIVES;
    return ok;
}
