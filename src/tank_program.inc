/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * V05 aliases: reuse the eight obstacle points and both PLOT prefixes.
 * The parser finishes each mesh's CALLs before the next mesh's SET. */
enum {
    TANK_FIRST=BG_FIRST+BG_IDS, TANK_XY=TANK_FIRST+TANK_VERTICES-8,
    TANK_BODY, TANK_ROOF, TANK_ROOF_REV,
    TANK_NORMAL, TANK_JOIN, TANK_REVERSE, TANK_SUPER,
    MISSILE_BODY, DISC_BODY, MODEL_IDS=DISC_BODY-TANK_FIRST+1
};

static unsigned tank_slot(unsigned i) {
    return i<8?OBJ_FIRST+i:TANK_FIRST+i-8;
}

/* Preserve the directed edge order. Only the two roof edges and the
 * last two muzzle edges have alternate walks for coincident projections. */
static unsigned tank_view_refs(unsigned id,unsigned *size) {
    unsigned n=6;
    if(id==TANK_XY) {
        for(unsigned i=0;i<TANK_VERTICES;i++) {
            cmd[n++]=tank_slot(i); cmd[n++]='Z';
        }
        *size=4*TANK_VERTICES;
    } else if(id==MISSILE_BODY || id==DISC_BODY) {
        /* Both direct walkers invalidate the pen before each connected
         * run. Each entry is exactly one PLOT, including the first MOVE. */
        int disc=id==DISC_BODY;
        for(unsigned r=0;r<(disc?4:6);r++) {
            const uint8_t *run=disc?disc_runs[r]:missile_runs+missile_breaks[r];
            unsigned count=disc?9:missile_breaks[r+1]-missile_breaks[r];
            for(unsigned i=0;i<count;i++) {
                cmd[n++]=i?OBJ_DRAW:OBJ_MOVE; cmd[n++]='Z';
                cmd[n++]=tank_slot(run[i]); cmd[n++]='Z';
            }
        }
        *size=(n-6)/4*6;
    } else {
        unsigned first=id==TANK_BODY?0:id<TANK_NORMAL?30:32;
        unsigned end=!first?30:first==30?32:TANK_EDGES;
        unsigned prev=255;
        for(unsigned i=first;i<end;i++) {
            const uint8_t *edge=id==TANK_SUPER?super_gun[i-32]:tank_edges[i];
            unsigned a=edge[0],b=edge[1];
            if((id==TANK_ROOF_REV && i==30) || (id==TANK_REVERSE && i>=38)) {
                b=a; /* pen already at the second endpoint */
            } else if(prev!=a && !(id==TANK_JOIN && i==39)) {
                cmd[n++]=OBJ_MOVE; cmd[n++]='Z';
                cmd[n++]=tank_slot(a); cmd[n++]='Z';
            }
            cmd[n++]=OBJ_DRAW; cmd[n++]='Z';
            cmd[n++]=tank_slot(b); cmd[n++]='Z';
            prev=b;
        }
        *size=(n-6)/4*6;
    }
    cmd[n++]=255; cmd[n++]=255;
    return n;
}

static int model_init(unsigned *sent) {
    for(unsigned id=TANK_FIRST;id<=DISC_BODY;id++) {
        if(!claim_slot(id)) return id;
        if(id<TANK_XY) {
            uint8_t data[]={23,0,0xa0,id,'Z',2,23,0,0xa0,id,'Z',0,4,0,0,0,0,0};
            if(!av_resident_group_write(&buffers,AZ_ID(id),data,sizeof data)) return id;
            *sent+=27+sizeof data;
        } else {
            uint8_t header[]={23,0,0xa0,id,'Z',0x19};
            memcpy(cmd,header,sizeof header);
            unsigned size,n=tank_view_refs(id,&size);
            if(!av_resident_group_view(&buffers,AZ_ID(id),cmd,n)) return id;
            /* The XY probe checks the combined length of all point blocks. */
            if(!av_resident_group_verify(&buffers,AZ_ID(id),size)) return id;
            *sent+=27+n+9;
        }
    }
    return 0;
}

/* Only the prefix of the 28 shared slots is read. No internal jumps to
 * validate: even coincident points continue at the previous endpoint.
 * The caller restores green after a flash and invalidates the pen. */
static int emit_flight(const MeshPoint *p,const uint8_t *codes,unsigned count,int flash) {
    for(unsigned i=0;i<count;i++) if(codes[i]) return 0;
    unsigned len=4*count;
    if(used+11+len+6+(flash?6:0)>sizeof cmd) {
        flush();
        if(sync_error) return 0;
    }
    if(flash) { emit(18); emit(0); emit(3); }
    uint8_t *out=begin_set(cmd+used,len);
    cmd[used+3]=TANK_XY;
    out=pack_xy(out,p,count);
    *out++=23; *out++=0; *out++=0xa0;
    *out++=count==DISC_VERTICES?DISC_BODY:MISSILE_BODY;
    *out++='Z'; *out++=1;
    used=out-cmd;
    pen=p[count==DISC_VERTICES?disc_runs[3][8]:missile_runs[sizeof missile_runs-1]];
    lines+=32;
    return 1;
}

static inline int same_xy(const MeshPoint *a,const MeshPoint *b) {
    return a->x==b->x && a->y==b->y;
}

/* As for obstacles, continuous edges keep their direction even at zero
 * length. Check every planned MOVE before committing any output. */
static int emit_tank(const MeshPoint *p,const uint8_t *codes,int super) {
    for(unsigned i=0;i<TANK_VERTICES;i++) if(codes[i]) return 0;
    if((pen_valid && touches(&pen,p,p+1)) || touches(p+8,p+1,p+5) ||
       touches(p+9,p+2,p+6) || touches(p+10,p+3,p+7) ||
       touches(p+11,p+12,p+13) || touches(p+16,p+13,p+17)) return 0;
    unsigned roof=TANK_ROOF,gun=TANK_NORMAL,last=24;
    unsigned plots=super?SUPER_PLOTS:TANK_PLOTS;
    if(same_xy(p+17,p+14)) return 0;
    if(same_xy(p+17,p+18)) {
        roof=TANK_ROOF_REV; plots--;
        if(touches(p+14,p+15,p+19)) return 0;
    } else if(touches(p+18,p+15,p+19)) return 0;
    if(super) {
        if(touches(p+19,p+21,p+20) || touches(p+24,p+26,p+27)) return 0;
        gun=TANK_SUPER; last=27;
    } else {
        if(touches(p+19,p+20,p+24) || touches(p+21,p+22,p+26) ||
           same_xy(p+23,p+25)) return 0;
        if(same_xy(p+23,p+26)) {
            /* Both final edges run backwards, without a MOVE. */
            if(same_xy(p+25,p+27) || !same_xy(p+25,p+24)) return 0;
            gun=TANK_REVERSE; last=27; plots-=2;
        } else if(same_xy(p+26,p+27)) {
            gun=TANK_JOIN; plots--;
        } else if(same_xy(p+26,p+24)) return 0;
    }
    if(used+TANK_WIRE>sizeof cmd) {
        flush();
        if(sync_error) return 0;
    }
    uint8_t *out=begin_set(cmd+used,4*TANK_VERTICES);
    cmd[used+3]=TANK_XY;
    out=pack_xy(out,p,TANK_VERTICES);
    static const uint8_t calls[]={23,0,0xa0,TANK_BODY,'Z',1,
                                  23,0,0xa0,0,'Z',1,23,0,0xa0,0,'Z',1};
    memcpy(out,calls,sizeof calls);
    out[9]=roof; out[15]=gun;
    used+=TANK_WIRE;
    pen=p[last]; pen_valid=1; lines+=TANK_EDGES;
    tank_saved=6*plots-TANK_WIRE;
    return 1;
}
