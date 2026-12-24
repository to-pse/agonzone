/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONOIDS f522c674: top ten, initials, stable ties and file rotation. */
#include "highscore.h"
#include <agonvec/scorestore.h>

av_scores highscores;
static av_score_entry entries[HS_COUNT];
static char work[AV_SCORECODEC_BUFFER_SIZE(HS_COUNT)-AV_SCORECODEC_GAME_MAX+sizeof "AGONZONE"-1];
static const av_scorestore store={
    "AGONZONE","/agonzone.hi","/agonzone.bak","/agonzone.tmp",work,sizeof work
};
extern bool hs_io_error; /* score_io.h, observed only during load */
static bool read_error;

void hs_load(void) {
    av_scores_init(&highscores,entries,HS_COUNT);
    hs_io_error=false;
    av_scorestore_load(&store,&highscores,NULL);
    read_error=hs_io_error;
}

int hs_insert(const char *name,uint32_t score) {
    /* A failed save still leaves the new entry visible in this session. */
    if(av_scores_insert(&highscores,score,name)<0 || read_error) return 0;
    return av_scorestore_save(&store,&highscores)==AV_SCORESTORE_OK;
}

#ifndef AGONZONE_RELEASE_BUILD
#include "dev/highscore_test.inc"
#endif
