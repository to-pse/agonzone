/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Terminal diagnostic: its table replaces the session table until exit. */
int hs_test(void) {
    TestDisk disk={0};
    test=&disk;
    hs_load();
    int ok=!highscores[0].score && hs_rank(0)<0 && hs_rank(1)==0;
    for(unsigned i=1;i<=HS_COUNT;i++) ok&=hs_insert("AZ ",i*1000);
    ok&=hs_rank(1000)<0 && hs_rank(999)<0 && hs_rank(9000)==2;
    ok&=hs_insert("A-1",9000) && highscores[9].score==2000;
    ok&=hs_insert("MAX",UINT32_MAX) && hs_insert("BIG",3000000000UL);
    hs_load();
    ok&=highscores[0].score==UINT32_MAX && highscores[1].score==3000000000UL &&
        !strcmp(highscores[3].name,"AZ ") && !strcmp(highscores[4].name,"A-1");
    if(disk.len[PRIMARY]) disk.len[PRIMARY]--;
    hs_load();
    ok&=source==BACKUP && highscores[0].score==UINT32_MAX && highscores[1].score==10000;
    disk.len[BACKUP]=0;
    static const char *const bad[]={HEADER,HEADER "abc,1\n" FOOTER,
        HEADER "AAA,4294967296\n" FOOTER,HEADER "AAA,0\n" FOOTER,
        HEADER "AAA,1\nBBB,2\n" FOOTER};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
        disk.len[PRIMARY]=strlen(bad[i]);
        memcpy(disk.data[PRIMARY],bad[i],disk.len[PRIMARY]);
        hs_load();
        ok&=source==FILES && !highscores[0].score;
    }
    disk.fail=1;
    ok&=!hs_insert("RAM",9000) && highscores[0].score==9000;
    disk.fail=0;
    ok&=hs_insert("MAX",UINT32_MAX);
    ok&=hs_insert("BAA",4000000000UL);
    ok&=hs_insert("AZ1",100000);
    ok&=hs_insert("VEC",15000);
    hs_load();
    ok&=highscores[0].score==UINT32_MAX && highscores[1].score==4000000000UL &&
        highscores[4].score==9000;
    test=NULL;
    return ok;
}
