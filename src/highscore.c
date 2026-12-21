/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONOIDS f522c674: top ten, initials, stable ties and file rotation.
 * The footer also detects truncation exactly between two valid rows. */
#include "highscore.h"
#include "textformat.h"
#include <string.h>
#ifndef AGONDEV
typedef uint32_t uint24_t;
typedef int32_t int24_t;
#endif
#include <agon/mos.h>

Highscore highscores[HS_COUNT];
const char initials_charset[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-!?*&";
const unsigned initials_charset_count=sizeof initials_charset-1;

enum { PRIMARY, BACKUP, TEMP, FILES };
static const char *const paths[FILES]={"/agonzone.hi","/agonzone.bak","/agonzone.tmp"};
#define HEADER "AGONZONE-HIGHSCORES-1\n"
#define FOOTER "END\n"
enum { CAP=sizeof HEADER-1+HS_COUNT*15+sizeof FOOTER };
enum { IO_ERROR=-1, MISSING, VALID, INVALID };
static int source,read_error;

#ifndef AGONZONE_RELEASE_BUILD
/* Z supplies three in-memory file images. No MOS calls while attached. */
typedef struct { char data[FILES][CAP]; unsigned len[FILES]; int fail; } TestDisk;
static TestDisk *test;
#endif

static int read_file(unsigned id,char *data) {
#ifndef AGONZONE_RELEASE_BUILD
    if(test) {
        unsigned n=test->len[id];
        if(n) memcpy(data,test->data[id],n);
        return n?(int)n:0;
    }
#endif
    uint8_t f=mos_fopen(paths[id],FA_READ);
    if(!f) {
        FILINFO info;
        return ffs_stat(&info,paths[id])==FR_NO_FILE?MISSING:IO_ERROR;
    }
    unsigned n=mos_fread(f,data,CAP);
    int ok=n==CAP || mos_feof(f);
    mos_fclose(f);
    if(!ok) return IO_ERROR;
    return n?(int)n:CAP; /* Empty, like oversized, is invalid, not missing. */
}

static int write_temp(const char *data,unsigned len) {
#ifndef AGONZONE_RELEASE_BUILD
    if(test) {
        if(test->fail) return 0;
        memcpy(test->data[TEMP],data,len);
        test->len[TEMP]=len;
        return 1;
    }
#endif
    uint8_t f=mos_fopen(paths[TEMP],FA_WRITE|FA_CREATE_ALWAYS);
    if(!f) return 0;
    unsigned n=mos_fwrite(f,(char *)data,len);
    mos_fclose(f);
    return n==len;
}

static int remove_file(unsigned id) {
#ifndef AGONZONE_RELEASE_BUILD
    if(test) { test->len[id]=0; return 1; }
#endif
    uint8_t r=ffs_unlink(paths[id]);
    return r==FR_OK || r==FR_NO_FILE;
}

static int move_file(unsigned from,unsigned to) {
#ifndef AGONZONE_RELEASE_BUILD
    if(test) {
        if(!test->len[from] || test->len[to]) return 0;
        memcpy(test->data[to],test->data[from],test->len[from]);
        test->len[to]=test->len[from];
        test->len[from]=0;
        return 1;
    }
#endif
    return ffs_rename(paths[from],paths[to])==FR_OK;
}

static int valid_name(const char *name) {
    for(unsigned i=0;i<3;i++)
        if(!name[i] || !strchr(initials_charset,name[i])) return 0;
    return 1;
}

static int read_scores(unsigned id) {
    char data[CAP];
    int n=read_file(id,data);
    if(n<=0) return n;
    if(n>=CAP || n<(int)(sizeof HEADER+sizeof FOOTER-2) ||
       memcmp(data,HEADER,sizeof HEADER-1) ||
       memcmp(data+n-(sizeof FOOTER-1),FOOTER,sizeof FOOTER-1)) return INVALID;
    const char *p=data+sizeof HEADER-1,*end=data+n-(sizeof FOOTER-1);
    Highscore tmp[HS_COUNT]={0};
    unsigned i=0;
    while(p<end) {
        if(i==HS_COUNT || end-p<6 || !valid_name(p) || p[3]!=',') return INVALID;
        memcpy(tmp[i].name,p,3);
        p+=4;
        uint32_t score=0;
        const char *start=p;
        while(p<end && *p>='0' && *p<='9') {
            unsigned digit=*p++-'0';
            if(p-start>10 || score>UINT32_MAX/10 ||
               (score==UINT32_MAX/10 && digit>UINT32_MAX%10)) return INVALID;
            score=score*10+digit;
        }
        if(!score || p==end || *p++!='\n' || (i && score>tmp[i-1].score)) return INVALID;
        tmp[i++].score=score;
    }
    memcpy(highscores,tmp,sizeof tmp);
    return VALID;
}

void hs_load(void) {
    memset(highscores,0,sizeof highscores);
    read_error=0;
    for(source=PRIMARY;source<FILES;source++) {
        int r=read_scores(source);
        if(r==VALID) break;
        if(r==IO_ERROR) read_error=1;
    }
}

int hs_rank(uint32_t score) {
    if(score) for(int i=0;i<HS_COUNT;i++) if(score>highscores[i].score) return i;
    return -1;
}

static int save_scores(void) {
    /* A read error is not proof that the SD copy is disposable. */
    if(read_error) return 0;
    if(source==TEMP) {
        if(!remove_file(BACKUP) || !move_file(TEMP,BACKUP)) return 0;
        source=BACKUP;
    }
    char data[CAP],check[CAP];
    TextFormat tf;
    text_begin(&tf,data,sizeof data);
    text_add(&tf,HEADER);
    for(unsigned i=0;i<HS_COUNT && highscores[i].score;i++) {
        text_add(&tf,highscores[i].name);
        text_add(&tf,",");
        text_uint(&tf,highscores[i].score,0,' ');
        text_add(&tf,"\n");
    }
    text_add(&tf,FOOTER);
    unsigned len=tf.next-data;
    if(!write_temp(data,len) || read_file(TEMP,check)!=(int)len || memcmp(data,check,len))
        return 0;
    if(source==PRIMARY) {
        if(!remove_file(BACKUP) || !move_file(PRIMARY,BACKUP)) return 0;
        source=BACKUP;
    } else if(!remove_file(PRIMARY)) return 0;
    if(!move_file(TEMP,PRIMARY)) {
        if(source==BACKUP && move_file(BACKUP,PRIMARY)) source=PRIMARY;
        return 0;
    }
    source=PRIMARY;
    return 1;
}

int hs_insert(const char *name,uint32_t score) {
    int r=hs_rank(score);
    if(r<0 || !valid_name(name)) return 0;
    for(int i=HS_COUNT-1;i>r;i--) highscores[i]=highscores[i-1];
    memcpy(highscores[r].name,name,3);
    highscores[r].name[3]=0;
    highscores[r].score=score;
    return save_scores();
}

#ifndef AGONZONE_RELEASE_BUILD
#include "dev/highscore_test.inc"
#endif
