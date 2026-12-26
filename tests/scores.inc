/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Isolated FatFS images. Only the CSV paths use the MOS handle interface. */
typedef struct { char bytes[256]; unsigned n; } Image;
static Image sd[4];
static unsigned opened,sd_writes,short_write,rename_fail,empty_file,sd_opens;
enum { SD_OK,OPEN_FAIL,SHORT_READ,EXCESS_COUNT,READ_ERROR,READ_CLOSE,WRITE_CLOSE,VERIFY_MISMATCH };
static unsigned sd_fault,fault_file=1;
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
        assert(!recording && !gp_pending && !live && !audio.state.owned);
        assert(flags==(FA_WRITE|FA_CREATE_NEW) && !csv_len && !collision && !stat_error);
        assert(strlen(path)<sizeof csv_path);
        if(deny_create) return 0;
        strcpy(csv_path,path);
        return opened=4;
    }
    assert(0);
    return 0;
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
    assert(!suite_file && !opened);
    if(!strncmp(path,"/agonzone-bench-v2-",19)) {
        if(!mos_fopen(path,flags)) return FR_DISK_ERR;
        suite_file=f;
        return FR_OK;
    }
    sd_opens++;
    unsigned id=disk_id(path);
    if(flags==FA_READ) {
        if(id==fault_file && sd_fault==OPEN_FAIL) return FR_DISK_ERR;
        if(!sd[id].n && empty_file!=id) return FR_NO_FILE;
    } else {
        assert(id==3 && flags==(FA_WRITE|FA_CREATE_ALWAYS));
        sd[id].n=0;
    }
    opened=id;
    f->flag=flags;
    f->fptr=0;
    return FR_OK;
}
uint8_t ffs_fclose(FIL *f) {
    if(suite_file) {
        assert(f==suite_file);
        suite_file=NULL;
        return mos_fclose(4);
    }
    assert(opened);
    int fail=(opened==fault_file && sd_fault==READ_CLOSE) ||
             (f->flag&FA_WRITE && sd_fault==WRITE_CLOSE);
    opened=0;
    return fail?FR_DISK_ERR:FR_OK;
}
uint8_t rt_ffs_write(FIL *f,const char *p,size_t n,size_t *actual) {
    assert(f==suite_file && !recording && !gp_pending && !live && !audio.state.owned);
    assert(n<=AV_CSV_LINE_MAX && p[n-1]=='\n' && !p[n]);
    assert(csv_len?p==(char *)cmd:p==suite_header && n==2125);
    *actual=mos_fwrite(4,(char *)p,n);
    return FR_OK;
}
uint8_t ffs_feof(FIL *f) { return f->fptr==sd[opened].n; }
uint8_t ffs_ferror(FIL *f) {
    (void)f;
    return opened==fault_file && sd_fault==READ_ERROR?FR_DISK_ERR:FR_OK;
}
uint24_t ffs_fread(FIL *f,char *p,uint24_t n) {
    assert(opened && opened<=3 && f->flag==FA_READ);
    Image *file=&sd[opened];
    if(opened==fault_file && sd_fault==EXCESS_COUNT) return n+1;
    if(n>file->n-f->fptr) n=file->n-f->fptr;
    if(opened==fault_file && sd_fault==SHORT_READ && n) --n;
    memcpy(p,file->bytes+f->fptr,n);
    f->fptr+=n;
    if(opened==3 && sd_fault==VERIFY_MISMATCH && n) p[n-1]^=1;
    return n;
}
uint24_t mos_fwrite(uint8_t f,char *p,uint24_t n) {
    assert(f==4 && opened==4 && csv_len+n<sizeof csv_data);
    if(short_write && csv_len) n--;
    memcpy(csv_data+csv_len,p,n);
    csv_len+=n;
    return n;
}
uint24_t ffs_fwrite(FIL *f,const char *p,uint24_t n) {
    assert(opened==3 && (f->flag&FA_WRITE) && n<=sizeof sd[3].bytes);
    sd_writes++;
    sd[3].n=n-short_write;
    memcpy(sd[3].bytes,p,sd[3].n);
    return f->fptr=sd[3].n;
}
uint8_t ffs_unlink(const char *path) {
    unsigned id=disk_id(path);
    if(!sd[id].n && empty_file!=id) return FR_NO_FILE;
    if(empty_file==id) empty_file=0;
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

static void put_score(unsigned id,const char *data) {
    sd[id].n=strlen(data);
    assert(sd[id].n<=sizeof sd[id].bytes);
    memcpy(sd[id].bytes,data,sd[id].n);
}
static void expect_score(unsigned id,const char *data) {
    assert(sd[id].n==strlen(data) && !memcmp(sd[id].bytes,data,sd[id].n));
}

/* A recovered table is usable in RAM but must not trigger even a save
 * preflight after a transient I/O error. Only a new load clears the latch. */
static void check_read_lock(unsigned failed,unsigned fallback) {
    put_score(failed,"AGONZONE-HIGHSCORES-1\nOLD,100\nEND\n");
    put_score(fallback,"AGONZONE-HIGHSCORES-1\nBAK,900\nEND\n");
    Image before[4];
    memcpy(before,sd,sizeof sd);
    unsigned writes=sd_writes;
    fault_file=failed;
    for(unsigned fault=OPEN_FAIL;fault<=READ_CLOSE;fault++) {
        unsigned opens=sd_opens;
        sd_fault=fault;
        hs_load();
        sd_fault=SD_OK;
        assert(!opened && highscores.count==1 && hs_best()==900);
        assert(!hs_insert("RAM",901) && hs_best()==901);
        assert(!hs_insert("NEW",902) && hs_best()==902);
        assert(sd_opens==opens+fallback && sd_writes==writes && !memcmp(sd,before,sizeof sd));
    }
    fault_file=1;
    hs_load();
    assert(hs_best()==100 && hs_insert("NEW",903) && sd_writes==writes+1);
    memset(sd,0,sizeof sd);
    sd_writes=0;
}

static void check_migration(void) {
    static const char legacy[]="AGONZONE-HIGHSCORES-1\n A ,00000900\nB&B,800\nC*!,800\nEND\n";
    static const char common[]="AGONVEC-HIGHSCORES-1\nAGONZONE\n4\n A ,900\nB&B,800\nC*!,800\nNEW,800\nEND\n";
    static const char *const invalid[]={
        "AGONZONE-HIGHSCORES-1\nABC,1\n", "AGONZONE-HIGHSCORES-1\nABC,1\nEND",
        "AGONZONE-HIGHSCORES-1\r\nABC,1\r\nEND\r\n", "AGONOIDS-HIGHSCORES-1\nABC,1\n",
        "AGONVEC-HIGHSCORES-1\nAGONZONE\n2\nABC,1\nEND\n",
        "AGONZONE-HIGHSCORES-1\nabc,1\nEND\n", "AGONZONE-HIGHSCORES-1\nABC,0\nEND\n",
        "AGONZONE-HIGHSCORES-1\nABC,4294967296\nEND\n",
        "AGONZONE-HIGHSCORES-1\nABC,1\nDEF,2\nEND\n"
    };
    check_read_lock(1,2);
    put_score(2,invalid[0]);
    check_read_lock(1,3);
    check_read_lock(2,3);

    /* A full buffer without EOF is a conflict, not a latched I/O error. */
    sd[1].n=sizeof sd[1].bytes;
    put_score(2,legacy);
    hs_load();
    unsigned opens=sd_opens;
    assert(hs_best()==900 && !hs_insert("RAM",901));
    assert(sd_opens==opens+1 && !sd_writes && sd[1].n==sizeof sd[1].bytes);
    expect_score(2,legacy);
    memset(sd,0,sizeof sd);
    put_score(1,legacy);
    hs_load();
    assert(!sd_writes && !sd[2].n && !sd[3].n && highscores.count==3);
    expect_score(1,legacy);
    assert(hs_best()==900 && av_scores_rank(&highscores,800)==3);
    assert(hs_insert("NEW",800) && sd_writes==1 && !sd[3].n);
    expect_score(1,common);
    expect_score(2,legacy);
    hs_load();
    assert(highscores.count==4 && sd_writes==1);
    for(unsigned i=0;i<4;i++) {
        assert(highscores.entries[i].score==(i?800:900));
        assert(!memcmp(highscores.entries[i].initials," A B&BC*!NEW"+3*i,3));
    }

    sd_fault=WRITE_CLOSE;
    assert(!hs_insert("ERR",950));
    expect_score(1,common);
    expect_score(2,legacy);
    sd[3].n=0;
    sd_fault=VERIFY_MISMATCH;
    assert(!hs_insert("TMP",990));
    expect_score(1,common);
    expect_score(2,legacy);
    sd_fault=SD_OK;
    put_score(3,common);
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++) {
        put_score(1,invalid[i]);
        hs_load();
        assert(highscores.count==3 && !opened);
        expect_score(1,invalid[i]);
    }
    sd[2].n=0;
    hs_load();
    assert(highscores.count==4 && sd_writes==3);
    short_write=1;
    assert(!hs_insert("RAM",999));
    expect_score(2,common); /* the only valid TMP was protected first */
    short_write=0;
    memset(sd,0,sizeof sd);
    sd_writes=0;
}

static void check_storage(void) {
    check_migration();
    hs_load();
    assert(!hs_best() && !highscores.count && !sd_writes);
    assert(hs_insert("ABC",10000));
    assert(hs_insert("DEF",UINT32_MAX));
    assert(!hs_insert("bad",7777) && !hs_insert("AAA",0) && sd_writes==2);
    hs_load();
    start_session();
    assert(game.high==UINT32_MAX && highscores.entries[1].score==10000);
    short_write=1;
    assert(!hs_insert("RAM",123456) && highscores.entries[1].score==123456);
    short_write=0; rename_fail=1;
    assert(!hs_insert("AAA",234567) && highscores.entries[1].score==234567);
    rename_fail=0;
    hs_load();
    assert(highscores.entries[1].score==10000 && highscores.count==2);
    assert(hs_insert("BCD",345678));
    sd_fault=SHORT_READ;
    hs_load();
    assert(highscores.entries[1].score==10000 && !hs_insert("EEE",555555) && sd_writes==5);
    sd_fault=SD_OK;
    sd[1].n=0;
    empty_file=1;
    hs_load();
    assert(highscores.entries[1].score==10000 && !opened);
    empty_file=0;
    assert(hs_insert("REC",444444) && sd[2].n);
    sd[3]=sd[1];
    sd[1].n=sd[2].n=0;
    hs_load();
    assert(highscores.entries[1].score==444444 && hs_insert("NEW",999999));
    assert(sd[1].n && sd[2].n && !sd[3].n);
    unsigned before=sd_writes;
    unsigned opens=sd_opens;
    assert(hs_test() && sd_writes==before && sd_opens==opens);
    hs_load();
    assert(highscores.entries[1].score==999999);
    memset(sd,0,sizeof sd);
    hs_load();
    for(unsigned i=0;i<HS_COUNT;i++) assert(hs_insert("888",UINT32_MAX));
    before=sd_writes;
    assert(!hs_insert("AAA",UINT32_MAX) && sd_writes==before);
    hs_load();
    assert(highscores.count==10 && highscores.entries[9].score==UINT32_MAX);
    mode=FULL;
    assert(show_scores(9,1)<sizeof replay);
    Entry e;
    entry_init(&e);
    EntryPage page={0};
    draw_entry(&page,&e,3888888888UL);
    assert(page.size<4800);
    for(unsigned i=0;i<sizeof AV_SCORES_ALPHABET-1;i++) {
        assert(e.edit.initials[0]==AV_SCORES_ALPHABET[i]);
        assert(!entry_tick(&e,1));
        draw_entry(&page,&e,3888888888UL);
        assert(!entry_tick(&e,0));
    }
    assert(!memcmp(e.edit.initials,"AAA",3));
    assert(!entry_tick(&e,4) && e.edit.position==2);
    assert(!entry_tick(&e,8) && !e.edit.position);
    for(unsigned i=0;i<24;i++) {
        assert(!entry_tick(&e,1));
        assert(e.edit.initials[0]==(i<18?'B':i<23?'C':'D'));
    }
    for(unsigned i=1;i<900;i++) assert(!entry_tick(&e,0));
    assert(entry_tick(&e,0) && e.edit.status==AV_SCOREEDIT_TIMEOUT);

    /* A new action on the deadline loses, even after holding fire. */
    entry_init(&e);
    for(unsigned i=1;i<900;i++) assert(!entry_tick(&e,16));
    assert(av_scoreedit_remaining(&e.edit,e.now)==2);
    assert(entry_tick(&e,1) && e.edit.status==AV_SCOREEDIT_TIMEOUT);
    assert(!e.edit.position && !memcmp(e.edit.initials,"AAA",3));
}

static unsigned score_script,score_frames,score_bytes,score_size,score_pending;
static int in_scores;
static uint8_t score_program[4800],score_frame[sizeof replay];

static void check_text_programs(void) {
    mode=FULL_P;
    assert(object_init());
    assert(piece[10].start==504 && piece[LIFE_ICON].start==1008);
    assert(column(replay,320,32,72,"AGONZONE")-replay==342);
    unsigned probes_before=cursor_queries;
    assert(title_text()==2457 && cursor_queries==probes_before+3);

    /* Replace the title, then change the active name cell and both
     * countdown digits. Neither partial update may re-upload the page. */
    Entry e;
    entry_init(&e);
    /* Prepare the display fixture using the library's direct input. */
    assert(!av_scoreedit_update(&e.edit,e.now,0,'A'));
    assert(!av_scoreedit_update(&e.edit,e.now,0,'8'));
    assert(!av_scoreedit_update(&e.edit,e.now,0,' '));
    assert(!entry_tick(&e,4) && e.edit.position==1);
    EntryPage page={0};
    draw_entry(&page,&e,1288);
    assert(page.size==4029 && score_frames==1 && !pen_valid);
    assert(!entry_tick(&e,8) && e.edit.position==2);
    draw_entry(&page,&e,1288);
    for(unsigned i=0;i<6*60;i++) assert(!entry_tick(&e,0)); /* 15 -> 09 */
    draw_entry(&page,&e,1288);
    draw_entry(&page,&e,1288);
    assert(score_frames==3 && cursor_queries==probes_before+4);
    assert(!memcmp(score_program,replay,page.size) && point_queries==1 && !requests);
    object_release(1);
    assert(!sync_error && !live && group_closed() && point_queries==2);
}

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
            unsigned tail=length[OBJ_IDS]-off;
            assert((len==135 && (tail==624 || tail==489 || tail==354)) ||
                   (len==108 && (tail==216 || tail==108)));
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
        /* V0.3.0 adds one more relative PLOT for the digit 3. */
        if(score_size==2937) {
            if(!title_frames) assert(hash==(widescreen?0x7c9bfdf4U:0xe12b1aa4U));
            assert(score_bytes==(mode==FULL_P?490:2941));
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
