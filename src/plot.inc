/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Keep the original indices for status tests, plus byte offsets for the
 * projected endpoints. A six-byte ADL stride otherwise costs two __imulu
 * calls per interior edge. All offsets index the same MeshPoint[8]. */
#define EDGE(a,b) {a,b,(a)*sizeof(MeshPoint),(b)*sizeof(MeshPoint)}
static const uint8_t edges[][4]={
    EDGE(0,1),EDGE(1,2),EDGE(2,3),EDGE(3,0),EDGE(0,4),EDGE(4,5),
    EDGE(5,6),EDGE(6,7),EDGE(7,4),EDGE(1,5),EDGE(2,6),EDGE(3,7)
};
static const uint8_t pyramid_edges[][4]={
    EDGE(0,1),EDGE(1,2),EDGE(2,3),EDGE(3,0),
    EDGE(0,4),EDGE(4,1),EDGE(2,4),EDGE(4,3)
};
#undef EDGE
static uint8_t *plot(uint8_t *p,uint8_t mode,int x,int y) {
    uint16_t a=(uint16_t)x,b=(uint16_t)y;
    *p++=25; *p++=mode; *p++=(uint8_t)a; *p++=(uint8_t)(a>>8);
    *p++=(uint8_t)b; *p++=(uint8_t)(b>>8); return p;
}
static uint8_t cmd[4096];
static unsigned used, bytes, lines, visible, transformed;
/* Shared by title, score table and initials. Development also captures
 * up to 128 * 12 edges * 12 bytes + horizon/setup here. */
static uint8_t replay[20000];
#ifndef AGONZONE_RELEASE_BUILD
static unsigned replay_size, chunk_count, chunks[8];
#else
enum { replay_size=0 };
#endif
enum { FULL, CPU, VDP_UART, VDP_BUF, FULL_P, OBJ_R, OBJ_P, MODES };
static unsigned mode;
static int full_mode(unsigned m) { return m==FULL || m==FULL_P; }
static int live_mode(unsigned m) { return m==CPU || full_mode(m); }
#ifndef AGONZONE_RELEASE_BUILD
static unsigned boxes, pyramids, fallbacks;
static int geometry;
static int detailed=0, p_down=0;
static uint32_t tx_ticks, transform_ticks, edge_ticks;
#else
static unsigned boxes,pyramids;
#endif
static uint32_t wait_ticks;
static av_vdp transport;
static av_vdp_fence ack;
#define gp_pending (transport.status==AV_VDP_PENDING)
static int sync_error;
enum { SYNC_OK, GP_TIMEOUT, GP_MISMATCH, REPLAY_LIMIT, PIXEL_TIMEOUT, RESIDENT_ERROR, GP_LIMIT=120 };

/* Never let an implicit, unmeasured drain consume a frame. */
static void submit(const void *p,unsigned n) {
    if(!sync_error && (gp_pending || !av_vdp_send(&transport,p,n))) sync_error=GP_MISMATCH;
}

/* Audio teardown must still silence channels after a lost reply. */
static void cleanup_bytes(const void *p,unsigned n) {
    if(sync_error) mos_puts(p,n,0);
    else submit(p,n);
}

static void pixel_sync(void) {
    if(sync_error) return;
    if(gp_pending) { sync_error=GP_MISMATCH; return; }
    ack.start=av_vdp_now();
    if(!av_vdp_pixel_measured(&transport,true,&ack)) sync_error=PIXEL_TIMEOUT;
}
static void send_bytes(const uint8_t *p, unsigned n) {
    if(sync_error) return;
    uint32_t t=av_vdp_now();
    if(gp_pending) {
        complete_async(t);
        if(sync_error) return;
        DEV_ONLY(t=av_vdp_now();)
    }
    submit(p,n);
    DEV_ONLY(tx_ticks+=av_vdp_now()-t;)
    bytes+=n;
}
static void flush(void) {
    if(used) {
#ifndef AGONZONE_RELEASE_BUILD
        PR_START(pt);
        /* Replay accepts standalone PLOT streams only. FULL-P invalidates
         * the capture at frame start and sends directly from cmd[]. */
        if(geometry && (mode==FULL || mode==CPU)) {
            if(replay_size+used>sizeof replay || chunk_count>=sizeof chunks/sizeof *chunks) {
                sync_error=REPLAY_LIMIT;
                used=0;
                return;
            }
            memcpy(replay+replay_size,cmd,used);
            replay_size+=used; chunks[chunk_count++]=used;
        }
        PR_END(pt,PR_VDU);
        if(!geometry || full_mode(mode)) send_bytes(cmd,used);
#else
        send_bytes(cmd,used);
#endif
        used=0;
    }
}
static void emit(uint8_t b) { if(used==sizeof cmd) flush(); cmd[used++]=b; }
/* Cache screen classification once per projected vertex. */
static inline unsigned code(MeshPoint p) {
    uint8_t r = 0;
    if ((unsigned)p.x >= 640U)
        r = p.x < 0 ? 1 : 2;
    if ((unsigned)p.y >= 480U)
        r |= p.y < 0 ? 4 : 8;
    return r;
}
static MeshPoint pen;
static int pen_valid;
static inline void emit_line(const MeshPoint *a, const MeshPoint *b) {
    PR_START(pt);
    /* Absolute DRAW continues from the last graphics cursor position.
     * Reverse an edge if its other endpoint matches; clipping may break a run. */
    unsigned reverse=pen_valid && pen.x==b->x && pen.y==b->y &&
                     !(pen.x==a->x && pen.y==a->y);
    const MeshPoint *from=reverse?b:a, *to=reverse?a:b;
    unsigned move=!(pen_valid && pen.x==from->x && pen.y==from->y);
    unsigned size=move?12:6;
    PR_END(pt,PR_VDU);
    if(used+size>sizeof cmd) {
        flush();
        if(sync_error) return;
    }
    PR_START(pt2);
    uint8_t *p=cmd+used;
    if(move) p=plot(p,4,from->x,from->y);
    plot(p,5,to->x,to->y);
    used+=size; lines++; pen.x=to->x; pen.y=to->y; pen_valid=1;
    PR_END(pt2,PR_VDU);
}
static void line(Point2 a, Point2 b) {
    if(screen_clip(&a,&b)) {
        MeshPoint from={(int)a.x,(int)a.y}, to={(int)b.x,(int)b.y};
        emit_line(&from,&to);
    }
}
/* Far meshes lie wholly in front of the near plane. Keep their projected
 * ground anchor fixed, then clip and choose the VDP route as usual. */
static int shrink_mesh(MeshPoint *p,uint8_t *codes,unsigned n,Point3 c,int scale) {
    MeshVertex v={c.x,c.y,c.z};
    MeshPoint anchor;
    mesh_project(&anchor,&v,NULL);
    int distinct=0;
    for(unsigned i=0;i<n;i++) {
        p[i].x=anchor.x+(((p[i].x-anchor.x)*scale+128)>>8);
        p[i].y=anchor.y+(((p[i].y-anchor.y)*scale+128)>>8);
        codes[i]=code(p[i]);
        if(p[i].x!=p->x || p[i].y!=p->y) distinct=1;
    }
    return distinct;
}
