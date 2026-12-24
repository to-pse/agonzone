/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>

/* Terminal diagnostic: use the real ranking and codec in RAM only.
 * The host FatFS fixture exercises rotation and injected I/O failures. */
static int round_trip(void) {
    size_t n;
    av_score_format format;
    if(av_scorecodec_encode(&highscores,store.game,work,sizeof work,&n)!=AV_SCORECODEC_OK || !n)
        return 0;
    av_scores_init(&highscores,entries,HS_COUNT);
    return av_scorecodec_decode(&highscores,store.game,work,n-1,NULL)!=AV_SCORECODEC_OK &&
           !highscores.count &&
           av_scorecodec_decode(&highscores,store.game,work,n,&format)==AV_SCORECODEC_OK &&
           format==AV_SCORE_FORMAT_AGONVEC;
}

int hs_test(void) {
    av_scores_init(&highscores,entries,HS_COUNT);
    int ok=!hs_best() && av_scores_rank(&highscores,0)<0 && av_scores_rank(&highscores,1)==0;
    for(unsigned i=1;i<=HS_COUNT;i++) ok&=av_scores_insert(&highscores,i*1000,"AZ ")==0;
    ok&=av_scores_rank(&highscores,1000)<0 && av_scores_rank(&highscores,999)<0;
    ok&=av_scores_insert(&highscores,9000,"A-1")==2 && entries[9].score==2000;
    ok&=av_scores_insert(&highscores,UINT32_MAX,"MAX")==0;
    ok&=av_scores_insert(&highscores,3000000000UL,"BIG")==1;
    ok&=round_trip() && highscores.count==HS_COUNT && hs_best()==UINT32_MAX &&
        entries[1].score==3000000000UL && !memcmp(entries[3].initials,"AZ ",3) &&
        !memcmp(entries[4].initials,"A-1",3);
    static const char legacy[]="AGONZONE-HIGHSCORES-1\nRAM,9000\nEND\n";
    av_score_format format;
    ok&=av_scorecodec_decode(&highscores,store.game,legacy,sizeof legacy-1,&format)==AV_SCORECODEC_OK &&
        format==AV_SCORE_FORMAT_AGONZONE && highscores.count==1 && hs_best()==9000;
    ok&=av_scores_insert(&highscores,UINT32_MAX,"MAX")==0;
    ok&=av_scores_insert(&highscores,4000000000UL,"BAA")==1;
    ok&=av_scores_insert(&highscores,100000,"AZ1")==2;
    ok&=av_scores_insert(&highscores,15000,"VEC")==3;
    return ok && round_trip() && highscores.count==5 && hs_best()==UINT32_MAX &&
           entries[1].score==4000000000UL && entries[4].score==9000;
}
