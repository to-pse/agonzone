/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Active, confirmed PLAY only. No display clock or polling of our own.
 * The low words do the work; wide arithmetic is confined to the report. */
typedef struct { uint32_t lo; uint16_t hi; } Total48;
enum { TX_TOTAL,TX_GEOM,TX_AUDIO,TX_LOGICAL,TX_FIELDS };
typedef struct { uint16_t seed; uint8_t path,sound,auto_play,diag; } PlayConfig;
enum { MIXED=255 };
static struct {
    uint32_t last,longest,frames,min,max,bins[4],errors;
    Total48 ticks,count;
    uint8_t rest,active,pending,saturated,have_min;
    uint32_t starts,steps; /* CSV only */
    Total48 sum[TX_FIELDS];
    unsigned peak[TX_FIELDS];
    PlayConfig config,sent;
    uint32_t interval[TX_FIELDS];
    unsigned samples;
    uint8_t display;
    uint32_t models[6]; /* direct / resident for tank, missile, saucer */
} session;

static void add48(Total48 *t,uint32_t n) {
    t->lo+=n;
    if(t->lo<n) {
        if(t->hi!=UINT16_MAX) t->hi++;
        else { t->lo=UINT32_MAX; session.saturated=1; }
    }
}

static void session_window(uint32_t n) {
    uint32_t f=session.frames;
    if(!session.have_min || f<session.min) session.min=f;
    session.have_min=1;
    session.frames=session.rest=0;
    if(!options.statistics) return;
    if(f>session.max) session.max=f;
    uint32_t *bin=&session.bins[f<15?0:f<20?1:f<25?2:3];
    if(UINT32_MAX-*bin<n) { *bin=UINT32_MAX; session.saturated=1; }
    else *bin+=n;
}

static void session_confirm(uint32_t end) {
    uint32_t dt=end-session.last;
    session.last=end;
    if(options.statistics) {
        if(dt>session.longest) session.longest=dt;
        add48(&session.ticks,dt);
        add48(&session.count,1);
    }
    unsigned left=120-session.rest;
    /* Right endpoint belongs to the closing window. If strictly later,
     * close the previous second before counting this confirmation. */
    if(dt>left) {
        dt-=left;
        session_window(1);
        while(dt>120) {
            uint32_t span=120,n=1;
            while(span<=((dt-1)>>1)) { span+=span; n+=n; }
            session_window(n);
            dt-=span;
        }
    }
    if(session.frames!=UINT32_MAX) session.frames++;
    else session.saturated=1;
    session.rest+=dt;
    if(session.rest==120) session_window(1);
}

static void session_error(void) {
    if(session.errors!=UINT32_MAX) session.errors++;
    else session.saturated=1;
}

/* sample still belongs to the previous send until complete_async returns.
 * Input may already have changed Auto or D by the time the echo arrives. */
static void session_frame(uint32_t end,int playing) {
    const unsigned values[]={sample.forward,sample.sent,sample.audio,sample.logical};
    if(session.display) {
        for(unsigned i=0;i<TX_FIELDS;i++) session.interval[i]+=values[i];
        session.samples++;
        session.display=0;
    }
    if(!playing) return;
    /* D needs the same confirmed one-second minimum, but no report totals. */
    session_confirm(end);
    if(!options.statistics) return;
    if(sample.enemy_path) session.models[sample.enemy_path-1]++;
    if(sample.disc_path) session.models[sample.disc_path-1]++;
    PlayConfig *c=&session.config;
    if(session.count.lo==1 && !session.count.hi) *c=session.sent;
    else {
        if(c->seed!=session.sent.seed) c->seed=0;
        if(c->path!=session.sent.path) c->path=MIXED;
        if(c->sound!=session.sent.sound) c->sound=MIXED;
        if(c->auto_play!=session.sent.auto_play) c->auto_play=MIXED;
        if(c->diag!=session.sent.diag) c->diag=MIXED;
    }
    for(unsigned i=0;i<TX_FIELDS;i++) {
        add48(&session.sum[i],values[i]);
        if(values[i]>session.peak[i]) session.peak[i]=values[i];
    }
}

static unsigned interval_mean(unsigned i,unsigned initial) {
    return session.samples?(session.interval[i]+session.samples/2)/session.samples:initial;
}

/* agondev 0.23 can emit short-address stack accesses for uint64_t / 10
 * in ADL. Use big-endian bytes here only. The largest numerator is
 * (2^48-1)*1200, and a byte times 10000 plus carry fits unsigned (24 bits). */
typedef uint8_t ReportNumber[8];

static void report_scale(ReportNumber n,Total48 t,unsigned scale) {
    n[0]=n[1]=0;
    n[2]=t.hi>>8; n[3]=t.hi;
    n[4]=t.lo>>24; n[5]=t.lo>>16; n[6]=t.lo>>8; n[7]=t.lo;
    unsigned carry=0;
    for(int i=7;i>=0;i--) {
        carry+=n[i]*scale;
        n[i]=carry;
        carry>>=8;
    }
}

static unsigned report_shift(ReportNumber n,unsigned bit) {
    for(int i=7;i>=0;i--) {
        bit+=2*n[i];
        n[i]=bit;
        bit>>=8;
    }
    return bit;
}

/* Binary long division in place. The next quotient bit rounds ties up. */
static void report_divide(ReportNumber n,Total48 divisor) {
    ReportNumber d,r={0};
    report_scale(d,divisor,1);
    for(unsigned bit=0;bit<64;bit++) {
        report_shift(r,report_shift(n,0));
        if(memcmp(r,d,sizeof r)<0) continue;
        unsigned borrow=0;
        for(int i=7;i>=0;i--) {
            unsigned sub=d[i]+borrow;
            borrow=r[i]<sub;
            r[i]-=sub;
        }
        n[7]++;
    }
    report_shift(r,0);
    if(memcmp(r,d,sizeof r)>=0)
        for(int i=7;i>=0;i--) if(++n[i]) break;
}

/* Up to 18 digits, optional decimal point and terminator. */
static char *report_number(char buf[20],Total48 value,unsigned scale,Total48 divisor,unsigned places) {
    ReportNumber n;
    report_scale(n,value,scale);
    if(divisor.hi || divisor.lo!=1) report_divide(n,divisor);
    char *p=buf+19;
    *p=0;
    for(unsigned digit=1;digit<=18;digit++) {
        unsigned rem=0,more=0;
        for(unsigned i=0;i<8;i++) {
            unsigned v=rem*256+n[i];
            n[i]=v/10;
            rem=v%10;
            more|=n[i];
        }
        *--p='0'+rem;
        if(digit==places) *--p='.';
        if(!more && digit>places) break;
    }
    return p;
}

static const char *switch_name(uint8_t state) {
    return state==MIXED?"MIXED":state?"ON":"OFF";
}

static void session_header(void) {
    PlayConfig c=session.config;
    printf("AGONZONE " AGONZONE_RELEASE "\nSEED ");
    if(!session.count.lo && !session.count.hi) {
        printf("-- %s AUTO --\n%s -- SOUND -- DIAG --\n\n",
               fixed_seed?"FIXED":"VARIABLE",widescreen?"16:9":"4:3");
        return;
    }
    if(c.seed) printf("%u",(unsigned)c.seed);
    else printf("MIXED");
    printf(" %s AUTO %s\n%s ",fixed_seed?"FIXED":"VARIABLE",
           c.auto_play==1?"FULL":switch_name(c.auto_play),widescreen?"16:9":"4:3");
    if(c.path==MIXED) printf("MIXED");
    else printf("%s-%c",names[c.path/VARIANTS],'A'+c.path%VARIANTS);
    printf(" SOUND %s DIAG %s\n\n",c.sound==1?"SYNTH":switch_name(c.sound),switch_name(c.diag));
}

static __attribute__((noinline)) void uart_report(void) {
    static const char *labels[]={"Total","Geometry","Audio","Logical geometry"};
    char buf[20];
    puts("\nUART bytes/frame        AVG       MAX");
    for(unsigned i=0;i<TX_FIELDS;i++) {
        const char *avg=session.count.lo || session.count.hi?
            report_number(buf,session.sum[i],1,session.count,0):"--";
        printf("%-17s%10s%10lu\n",labels[i],avg,(unsigned long)session.peak[i]);
    }
    Total48 log=session.sum[TX_LOGICAL],geo=session.sum[TX_GEOM];
    printf("Geometry reduction: ");
    if(!log.lo && !log.hi) { puts("--"); return; }
    int negative=geo.hi>log.hi || (geo.hi==log.hi && geo.lo>log.lo);
    Total48 a=negative?geo:log,b=negative?log:geo;
    Total48 diff={a.lo-b.lo,a.hi-b.hi-(a.lo<b.lo)};
    printf("%s%s%%\n",negative?"-":"",report_number(buf,diff,1000,log,1));
}

static __attribute__((noinline)) void session_report(void) {
    char buf[20];
    const Total48 one={1,0},hz={120,0},longest={session.longest,0};
    Total48 windows={0,0};
    for(unsigned i=0;i<4;i++) {
        windows.lo+=session.bins[i];
        if(windows.lo<session.bins[i]) windows.hi++;
    }
    session_header();
    printf("PLAY %s s   ",report_number(buf,session.ticks,100,hz,2));
    printf("%s frames%s\nAVG ",report_number(buf,session.count,1,one,0),
           session.saturated?" (SATURATED)":"");
    if(session.ticks.lo || session.ticks.hi)
        printf("%s",report_number(buf,session.count,1200,session.ticks,1));
    else printf("--");
    if(windows.lo || windows.hi) printf(" FPS   MIN %lu   MAX %lu\n",(unsigned long)session.min,(unsigned long)session.max);
    else puts(" FPS   MIN --   MAX --");
    printf("1s windows %s\n",report_number(buf,windows,1,one,0));
    printf("<15:%lu  15-<20:%lu  20-<25:%lu  >=25:%lu\n",
           (unsigned long)session.bins[0],(unsigned long)session.bins[1],
           (unsigned long)session.bins[2],(unsigned long)session.bins[3]);
    printf("LONGEST %lu ticks (%s ms)\nGP errors %lu\n",(unsigned long)session.longest,
           report_number(buf,longest,10000,hz,1),(unsigned long)session.errors);
    uart_report();
}
