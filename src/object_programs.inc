/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Shared by FULL-P and V05. Two views of the same four-byte blocks: SET sees eight
 * consecutive points, CALL sees PLOT prefixes interleaved with references
 * to those points. All IDs have high byte 'Z'; AZ remains VDP-BUF's. */
enum {
    OBJ_FIRST=0x50, OBJ_MOVE=OBJ_FIRST+8, OBJ_DRAW, OBJ_XY, OBJ_BOX, OBJ_PYR,
    OBJ_IDS=HUD_LAST-OBJ_FIRST+1, SCORE_PAGE=HUD_LAST+1
};
static unsigned object_failed, object_init_bytes, object_inits;
static uint8_t page_loaded;
static unsigned radar_inits,radar_init_bytes;
static unsigned model_init_bytes;
static int object_plan(void);
static int model_init(unsigned *sent);
static uint32_t object_init_ticks;
typedef struct {
    uint8_t count, op[16], index[16];
    /* Byte offsets of the incoming pen and both ends at internal MOVEs. */
    uint8_t breaks, jump[3][3];
} Route;
static Route route[2];

/* For distinct, unclipped vertices the existing edge order fixes all
 * pen continuations. Build the route once for both R and COPY_REF. */
static void object_routes(void) {
    for(unsigned type=0;type<2;type++) {
        const uint8_t (*table)[4]=type?pyramid_edges:edges;
        unsigned pen_index=255, n=0;
        route[type].breaks=0;
        for(unsigned i=0;i<(type?8:12);i++) {
            unsigned a=table[i][0], b=table[i][1];
            if(pen_index==b) { b=a; a=pen_index; }
            if(pen_index!=a) {
                if(n) {
                    uint8_t *jump=route[type].jump[route[type].breaks++];
                    jump[0]=pen_index*sizeof(MeshPoint);
                    jump[1]=table[i][2]; jump[2]=table[i][3];
                }
                route[type].op[n]=4;
                route[type].index[n++]=a;
            }
            route[type].op[n]=5;
            route[type].index[n++]=b;
            pen_index=b;
        }
        route[type].count=n;
    }
}

static int object_init(void) {
    uint32_t start=av_vdp_now();
    if(!object_plan()) { sync_error=RESIDENT_ERROR; return 0; }
    page_loaded=0;
    object_routes();
    unsigned sent=0, id;
    hud_compile();
    if(mode==FULL_P && !bg_width) bg_compile();
    for(id=OBJ_FIRST;id<=HUD_LAST;id++) {
        if(!claim_slot(id)) goto fail;
        sent+=2*(6+3)+8+1; /* Home/9B/82 twice, CREATE, Home */
        if(id>=RETICLE_NORMAL) {
            unsigned len=id>=HUD_FIRST?hud_program(cmd+14,id):overlay_size(id);
            uint8_t header[]={23,0,0xa0,id,'Z',2,23,0,0xa0,id,'Z',0,len,len>>8};
            memcpy(cmd,header,sizeof header);
            if(id<HUD_FIRST) memcpy(cmd+sizeof header,overlay_data(id),len);
            if(!av_resident_group_write(&buffers,AZ_ID(id),cmd,sizeof header+len) ||
               !av_resident_group_verify(&buffers,AZ_ID(id),len)) goto fail;
            sent+=sizeof header+len+9;
        } else if(id<=OBJ_DRAW) {
            /* WRITE appends: first discard our one-byte ownership marker. */
            unsigned len=id<OBJ_MOVE?4:2;
            uint8_t init[]={23,0,0xa0,id,'Z',2,23,0,0xa0,id,'Z',0,len,0,0,0,0,0};
            if(len==2) { init[14]=25; init[15]=id==OBJ_MOVE?4:5; }
            if(!av_resident_group_write(&buffers,AZ_ID(id),init,14+len)) goto fail;
            sent+=14+len;
        } else {
            /* COPY_REF replaces the target (including the marker). */
            uint8_t refs[6+16*4+2]={23,0,0xa0,id,'Z',0x19};
            unsigned n=6, size=32;
            if(id==OBJ_XY) {
                for(unsigned i=0;i<8;i++) { refs[n++]=OBJ_FIRST+i; refs[n++]='Z'; }
            } else {
                unsigned t=id-OBJ_BOX;
                size=6*route[t].count;
                for(unsigned i=0;i<route[t].count;i++) {
                    refs[n++]=route[t].op[i]==4?OBJ_MOVE:OBJ_DRAW; refs[n++]='Z';
                    refs[n++]=OBJ_FIRST+route[t].index[i]; refs[n++]='Z';
                }
            }
            refs[n++]=255; refs[n++]=255;
            if(!av_resident_group_view(&buffers,AZ_ID(id),refs,n)) goto fail;
            /* Literal length check before any SET: a missing target could
             * leave inline coordinate bytes in the command stream. */
            if(!av_resident_group_verify(&buffers,AZ_ID(id),size)) goto fail;
            sent+=n+9;
        }
    }
    /* Keep the established ID layout, including the independent title page (79). */
    unsigned base_bytes=sent+1+FENCE_BYTES;
    unsigned extra=0;
    if(mode==FULL_P) for(unsigned i=0;i<RADAR_IDS+BG_IDS;i++) {
        int sky=i>=RADAR_IDS;
        unsigned j=sky?i-RADAR_IDS:i;
        id=(sky?BG_FIRST:RADAR_FIRST)+j;
        if(!claim_slot(id)) goto fail;
        unsigned len=sky?6*bg_edges(j):radar_piece[j].size;
        uint8_t header[]={23,0,0xa0,id,'Z',2,23,0,0xa0,id,'Z',0,len,len>>8};
        memcpy(cmd,header,sizeof header);
        if(sky) memcpy(cmd+sizeof header,bg_data(j),len);
        else radar_copy(cmd+sizeof header,j);
        if(!av_resident_group_write(&buffers,AZ_ID(id),cmd,sizeof header+len) ||
           !av_resident_group_verify(&buffers,AZ_ID(id),len)) goto fail;
        sent+=27+sizeof header+len+9;
        if(sky) extra+=27+sizeof header+len+9;
    }
    unsigned before_models=sent;
    if(mode==FULL_P && (id=model_init(&sent))) goto fail;
    if(!av_resident_group_home(&buffers)) { sync_error=RESIDENT_ERROR; return 0; }
    pixel_sync();
    if(sync_error) return 0;
    object_init_bytes=base_bytes;
    if(mode==FULL_P) {
        bg_init_bytes=extra;
        radar_init_bytes=before_models+1+FENCE_BYTES-base_bytes-extra;
        model_init_bytes=sent-before_models;
        radar_inits++;
    }
    object_init_ticks+=ack.end-start;
    object_inits++;
    return 1;
fail:
    if(transport.status!=AV_VDP_OK) { sync_error=RESIDENT_ERROR; return 0; }
    object_failed=id;
    object_release(1);
    return 0;
}

/* ADJUST SET, multi-target + multi-operand, offset zero. The parser
 * finishes each CALL before reading the next SET. */
static inline uint8_t *begin_set(uint8_t *p,unsigned len) {
    static const uint8_t set[]={23,0,0xa0,OBJ_XY,'Z',5,0xc2,0,0};
    memcpy(p,set,sizeof set); p+=sizeof set;
    *p++=len; *p++=0;
    return p;
}
static inline uint8_t *end_call(uint8_t *p,unsigned type) {
    static const uint8_t call[][6]={{23,0,0xa0,OBJ_BOX,'Z',1},
                                    {23,0,0xa0,OBJ_PYR,'Z',1}};
    memcpy(p,call[type],6);
    return p+6;
}

static inline int touches(const MeshPoint *pos,const MeshPoint *a,const MeshPoint *b) {
    return (pos->x==a->x && pos->y==a->y) || (pos->x==b->x && pos->y==b->y);
}

/* Keep the pack loop out of the large mesh stack frames. The VDP takes
 * the low 16 bits of each native coordinate, X then Y, little endian. */
static __attribute__((noinline)) uint8_t *pack_xy(uint8_t *out,const MeshPoint *p,unsigned count) {
    while(count--) {
        unsigned x=p->x,y=p->y;
        *out++=x; *out++=x>>8; *out++=y; *out++=y>>8;
        p++;
    }
    return out;
}

#include "tank_program.inc"

/* Only points and PLOT prefixes back COPY_REF. SET changes point bytes
 * in place, never replacing a source. The optional page has its own
 * schedule; leave 0x5a81/82 outside the plan. */
static int object_plan(void) {
    static av_resident_range ranges[]={
        {.first=AZ_ID(OBJ_FIRST), .count=OBJ_XY-OBJ_FIRST, .mode=AV_RESIDENT_SOURCE},
        {.first=AZ_ID(OBJ_XY), .count=HUD_LAST-OBJ_XY+1, .mode=AV_RESIDENT_CHECKED},
        {.first=AZ_ID(SCORE_PAGE), .count=1, .mode=AV_RESIDENT_CHECKED},
        {.first=AZ_ID(RADAR_FIRST), .count=RADAR_IDS, .mode=AV_RESIDENT_CHECKED},
        {.first=AZ_ID(BG_FIRST), .count=BG_IDS, .mode=AV_RESIDENT_CHECKED},
        {.first=AZ_ID(TANK_FIRST), .count=TANK_XY-TANK_FIRST, .mode=AV_RESIDENT_SOURCE},
        {.first=AZ_ID(TANK_XY), .count=DISC_BODY-TANK_XY+1, .mode=AV_RESIDENT_CHECKED}
    };
    return av_resident_group_init(&buffers,&transport,ranges,sizeof ranges/sizeof *ranges);
}

/* Only a planned MOVE can disappear or turn into a reversed DRAW.
 * On each continuous edge the reference already starts at the pen,
 * including a zero-length edge. Check every planned MOVE before writing. */
static int emit_program(const MeshPoint *p,unsigned type) {
    const Route *r=&route[type];
    if(pen_valid && touches(&pen,p,p+1)) return 0; /* both start with 0 -> 1 */
    const unsigned char *base=(const unsigned char *)p;
    for(unsigned i=0;i<r->breaks;i++) {
        const uint8_t *j=r->jump[i];
        if(touches((const MeshPoint *)(base+j[0]),(const MeshPoint *)(base+j[1]),
                   (const MeshPoint *)(base+j[2]))) return 0;
    }
    unsigned n=type?5:8;
    if(used+11+4*n+6>sizeof cmd) {
        flush();
        if(sync_error) return 0;
    }
    uint8_t *out=begin_set(cmd+used,4*n);
    out=pack_xy(out,p,n);
    used=end_call(out,type)-cmd;
    pen=p[r->index[r->count-1]];
    pen_valid=1;
    if(type) { pyramids++; lines+=8; }
    else { boxes++; lines+=12; }
    return 1;
}
