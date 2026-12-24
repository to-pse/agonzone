/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Host MOS stub: fail individual reads, writes and the final rename. */
static struct { char bytes[256]; unsigned n; } sd[4];
static unsigned opened,sd_writes,read_fail,short_write,rename_fail,empty_file,sd_opens;
static unsigned menu_case,menu_sync,menu_step,title_frames;
static char csv_data[2125+85*4095+1],csv_path[CSV_PATH_SIZE];
static unsigned csv_len,collision,deny_create,stat_error;
static unsigned disk_id(const char *path) {
    if(!strcmp(path,"/agonzone.hi")) return 1;
    if(!strcmp(path,"/agonzone.bak")) return 2;
    assert(!strcmp(path,"/agonzone.tmp"));
    return 3;
}
uint8_t mos_fopen(const char *path,uint8_t flags) {
    assert(!opened);
    if(strstr(path,".csv")) {
        assert(!recording && !gp_pending && !live && !sound_setup.channels);
        assert(flags==(FA_WRITE|FA_CREATE_NEW) && !csv_len && !collision && !stat_error);
        assert(strlen(path)<sizeof csv_path);
        if(deny_create) return 0;
        strcpy(csv_path,path);
        return opened=4;
    }
    sd_opens++;
    unsigned id=disk_id(path);
    if(flags==FA_READ && !sd[id].n && empty_file!=id) return 0;
    if(flags!=FA_READ) assert(id==3 && flags==(FA_WRITE|FA_CREATE_ALWAYS));
    return opened=id;
}
uint8_t ffs_stat(FILINFO *info,const char *path) {
    if(strstr(path,".csv")) {
        assert(!opened && !recording && !gp_pending);
        if(stat_error) return FR_DISK_ERR;
        if(collision) { collision--; return FR_OK; }
        if(strcmp(path,csv_path)) return FR_NO_FILE;
        info->fattrib=0;
        info->fsize=csv_len;
        return FR_OK;
    }
    assert(!sd[disk_id(path)].n);
    return FR_NO_FILE;
}
uint8_t mos_fclose(uint8_t f) { assert(f && opened==f); opened=0; return 0; }
static FIL *suite_file;
uint8_t ffs_fopen(FIL *f,const char *path,uint8_t flags) {
    assert(!suite_file && !strncmp(path,"/agonzone-bench-v2-",19));
    if(!mos_fopen(path,flags)) return FR_DISK_ERR;
    suite_file=f;
    return FR_OK;
}
uint8_t ffs_fclose(FIL *f) {
    assert(f==suite_file);
    suite_file=NULL;
    return mos_fclose(4);
}
uint8_t rt_ffs_write(FIL *f,const char *p,size_t n,size_t *actual) {
    assert(f==suite_file && !recording && !gp_pending && !live && !sound_setup.channels);
    assert(n<=AV_CSV_LINE_MAX && p[n-1]=='\n' && !p[n]);
    assert(csv_len?p==(char *)cmd:p==suite_header && n==2125);
    *actual=mos_fwrite(4,(char *)p,n);
    return FR_OK;
}
uint8_t mos_feof(uint8_t f) { return read_fail!=f; }
uint24_t mos_fread(uint8_t f,char *p,uint24_t n) {
    assert(opened==f);
    if(read_fail==f) return 0;
    if(n>sd[f].n) n=sd[f].n;
    memcpy(p,sd[f].bytes,n);
    return n;
}
uint24_t mos_fwrite(uint8_t f,char *p,uint24_t n) {
    if(f==4) {
        assert(opened==4 && csv_len+n<sizeof csv_data);
        if(short_write && csv_len) n--;
        memcpy(csv_data+csv_len,p,n);
        csv_len+=n;
        return n;
    }
    assert(f==3 && opened==f && n<=sizeof sd[f].bytes);
    sd_writes++;
    sd[f].n=n-short_write;
    memcpy(sd[f].bytes,p,sd[f].n);
    return sd[f].n;
}
uint8_t ffs_unlink(const char *path) {
    unsigned id=disk_id(path);
    if(!sd[id].n) return FR_NO_FILE;
    sd[id].n=0;
    return FR_OK;
}
uint8_t ffs_rename(const char *from,const char *to) {
    unsigned a=disk_id(from),b=disk_id(to);
    assert(sd[a].n && !sd[b].n);
    if(rename_fail && a==3) return FR_DISK_ERR;
    sd[b]=sd[a];
    sd[a].n=0;
    return FR_OK;
}

static void check_storage(void) {
    hs_load();
    assert(hs_insert("ABC",10000));
    assert(hs_insert("DEF",UINT32_MAX));
    assert(!hs_insert("bad",7777) && !hs_insert("AAA",0) && sd_writes==2);
    hs_load();
    start_session();
    assert(game.high==UINT32_MAX && highscores[1].score==10000);
    short_write=1;
    assert(!hs_insert("RAM",123456) && highscores[1].score==123456);
    short_write=0; rename_fail=1;
    assert(!hs_insert("AAA",234567) && highscores[1].score==234567);
    rename_fail=0;
    hs_load();
    assert(highscores[1].score==10000 && !highscores[2].score);
    assert(hs_insert("BCD",345678));
    read_fail=1;
    hs_load();
    assert(highscores[1].score==10000 && !hs_insert("EEE",555555) && sd_writes==5);
    read_fail=0;
    sd[1].n=0;
    empty_file=1;
    hs_load();
    assert(highscores[1].score==10000 && !opened);
    empty_file=0;
    assert(hs_insert("REC",444444) && sd[2].n);
    sd[3]=sd[1];
    sd[1].n=sd[2].n=0;
    hs_load();
    assert(highscores[1].score==444444 && hs_insert("NEW",999999));
    assert(sd[1].n && sd[2].n && !sd[3].n);
    unsigned before=sd_writes;
    assert(hs_test() && sd_writes==before);
    hs_load();
    assert(highscores[1].score==999999);
    memset(sd,0,sizeof sd);
    hs_load();
    for(unsigned i=0;i<HS_COUNT;i++) assert(hs_insert("888",UINT32_MAX));
    before=sd_writes;
    assert(!hs_insert("AAA",UINT32_MAX) && sd_writes==before);
    hs_load();
    assert(highscores[9].score==UINT32_MAX);
    mode=FULL;
    assert(show_scores(9,1)<sizeof replay);
    Entry e={.name="AAA"};
    EntryPage page={0};
    draw_entry(&page,&e,3888888888UL);
    assert(page.size<4800);
    for(unsigned i=0;i<initials_charset_count;i++) {
        assert(!entry_tick(&e,1));
        draw_entry(&page,&e,3888888888UL);
        assert(!entry_tick(&e,0));
    }
    assert(!strcmp(e.name,"AAA"));
    assert(!entry_tick(&e,4) && e.position==2);
    assert(!entry_tick(&e,8) && !e.position);
    for(unsigned i=0;i<24;i++) {
        assert(!entry_tick(&e,1));
        assert(e.name[0]==(i<18?'B':i<23?'C':'D'));
    }
    for(unsigned i=1;i<INITIALS_TIMEOUT;i++) assert(!entry_tick(&e,0));
    assert(entry_tick(&e,0));
}

static unsigned score_script,score_frames,score_bytes,score_size,score_pending;
static int in_scores;
static uint8_t score_program[4800],score_frame[sizeof replay];

/* The menu uses one checked ID, not the normal gameplay frame fences. */
static int score_packet(const uint8_t *p,unsigned n) {
    if(score_pending) {
        assert(n==score_pending && n<sizeof score_program);
        memcpy(score_program,p,n);
        score_pending=0;
        return 1;
    }
    if(!phase && n>=6 && !memcmp(p,"\x17\0\xa0\x79\x5a",5)) {
        if(p[5]==2 && n==14) {
            assert(live==OBJ_IDS+1);
            score_pending=length[OBJ_IDS]=p[12]+256*p[13];
            return 1;
        }
        if(p[5]==5) {
            unsigned off=p[7]+256*p[8],len=p[9]+256*p[10];
            assert(p[6]==0xc2 && n==11+len && off+len<=length[OBJ_IDS]);
            assert(memcmp(score_program+off,p+11,len));
            memcpy(score_program+off,p+11,len);
            score_bytes+=n;
            return 1;
        }
    }
    if(!phase && !geometry && *p==16 && (n==1 || n==7)) {
        assert(!in_scores && !gp_pending);
        in_scores=1;
        score_bytes+=n;
        if(n==7) {
            assert(!memcmp(p+1,"\x17\0\xa0\x79\x5a\x01",6));
            score_size=length[OBJ_IDS];
            memcpy(score_frame,score_program,score_size);
        }
        return 1;
    }
    if(!in_scores) return 0;
    score_bytes+=n;
    if(n==3 && !memcmp(p,"\x17\0\xc3",3)) {
        assert(score_size && !memcmp(score_frame,replay,score_size));
        uint32_t hash=2166136261U;
        for(unsigned i=0;i<score_size;i++) hash=(hash^score_frame[i])*16777619U;
        /* V0.2.0 adds one relative PLOT compared with V0.1.75. */
        if(score_size==2931) {
            if(!title_frames) assert(hash==(widescreen?0x717b0adfU:0xf6112bd3U));
            assert(score_bytes==(mode==FULL_P?490:2935));
            title_frames++;
        }
        printf("score-frame %u %u %08x bytes=%u\n",++score_frames,score_size,hash,score_bytes);
        score_size=score_bytes=in_scores=0;
    } else {
        assert(score_size+n<=sizeof score_frame);
        memcpy(score_frame+score_size,p,n);
        score_size+=n;
    }
    return 1;
}

uint8_t vdp_getKeyMap(uint8_t index) {
    if(arcade_key) return matrix[index];
    if(menu_case==3 && index==12 && menu_step>=8) return 4;
    if(index==12 && (score_script==6 || score_script==7 || score_script==22)) return 4;
    if(index==7 && score_script==13) return 2;
    return 0;
}
