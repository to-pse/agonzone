/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * V05 subset of the VDP protocol, driven only by the transmitted bytes.
 * A view contains aliases, not copies of the source data. */
enum { OBJ_ALL=1, OBJ_ESC, OBJ_WARM, OBJ_BUSY, OBJ_SHORT, OBJ_TIMEOUT, OBJ_SINGLE };
static unsigned obj_case, cursor, init_wire, live, released;
static unsigned warm[2], measured[2];
enum { INITIAL_BYTES=5025, RADAR_BYTES=2732, RADAR_INDEX=RADAR_FIRST-OBJ_FIRST };
enum { BG_INDEX=BG_FIRST-OBJ_FIRST, BG_BYTES=750 };
enum { TANK_INDEX=TANK_FIRST-OBJ_FIRST, MODEL_SETUP=1652+384 };
static uint8_t block[TANK_INDEX+MODEL_IDS][996], *view[TANK_INDEX+MODEL_IDS][240];
static unsigned length[TANK_INDEX+MODEL_IDS],radar_live,bg_live,bg_short,tank_live,tank_short;

static unsigned az_id(const uint8_t *p) {
    assert(p[0]>=0x50 && p[0]<=DISC_BODY && p[1]==0x5a);
    assert(p[0]<RADAR_FIRST+RADAR_IDS || p[0]>=BG_FIRST);
    return p[0]-0x50;
}

static void object_control(const uint8_t *p,unsigned n) {
    assert(n>=6 && !recording && (!phase || (phase==8 && sync_error)));
    if(n==6 && !memcmp(p,"\x1e\x17\x00\x9b",4)) {
        cursor=length[az_id(p+4)];
        init_wire+=n;
        return;
    }
    assert(!memcmp(p,"\x17\x00\xa0",3));
    unsigned id=az_id(p+3);
    if(id>=TANK_INDEX) {
        assert(bg_live==BG_IDS && radar_live==RADAR_IDS);
        if(p[5]==2 && n==6) {
            assert(tank_live && id==TANK_INDEX+tank_live-1);
            tank_live--; length[id]=0;
            return;
        }
        init_wire+=n;
        if(p[5]==3) {
            assert(n==8 && id==TANK_INDEX+tank_live && !length[id]);
            tank_live++; length[id]=1;
            return;
        }
        assert(id==TANK_INDEX+tank_live-1 && length[id]==1);
        if(p[5]==2) {
            assert(n==18 && !memcmp(p,p+6,5));
            assert(!p[11] && p[12]==n-14 && !p[13]);
            memcpy(block[id],p+14,n-14);
            length[id]=n-14;
        } else {
            assert(p[5]==0x19 && !(n&1) && p[n-2]==255 && p[n-1]==255);
            unsigned size=0;
            for(unsigned j=6;j<n-2;j+=2) {
                unsigned src=az_id(p+j);
                assert(src<10 || (src>=TANK_INDEX && src<TANK_XY-OBJ_FIRST));
                if(id==TANK_XY-OBJ_FIRST) {
                    unsigned vertex=(j-6)/2;
                    assert(src==(vertex<8?vertex:TANK_INDEX+vertex-8));
                }
                assert(src<id && length[src] && size+length[src]<=240);
                for(unsigned k=0;k<length[src];k++) view[id][size++]=&block[src][k];
            }
            static const unsigned sizes[]={112,216,24,18,72,66,60,60,228,216};
            assert(p[3]>=TANK_XY && size==sizes[p[3]-TANK_XY]);
            length[id]=size-(id==tank_short);
        }
        return;
    }
    if(id>=RADAR_INDEX) {
        assert(!tank_live);
        unsigned first=id>=BG_INDEX?BG_INDEX:RADAR_INDEX;
        unsigned *owned=id>=BG_INDEX?&bg_live:&radar_live;
        if(p[5]==2 && n==6) {
            assert(*owned && id==first+*owned-1 && length[id]);
            if(first==RADAR_INDEX) assert(!bg_live);
            (*owned)--; length[id]=0;
        } else {
            init_wire+=n;
            if(p[5]==3) {
                assert(!length[id] && id==first+*owned && n==8);
                length[id]=1; (*owned)++;
            } else {
                assert(p[5]==2 && length[id]==1 && n>=14 && n-14==p[12]+256u*p[13]);
                assert(n-14<=sizeof block[0]);
                assert(!memcmp(p,p+6,5) && p[11]==0);
                length[id]=n-14-(id==bg_short);
                memcpy(block[id],p+14,n-14);
            }
        }
        return;
    }
    if(p[5]==2 && n==6) {
        assert(!tank_live && !bg_live && !radar_live);
        if(cursor_fail && cursor_queries==cursor_fail && id==0) {
            assert(live==2 && length[0]==4 && length[1]==1);
            length[0]=0;
            live--; released++;
            return;
        }
        assert(live && id==live-1 && length[id]);
        length[id]=0;
        live--; released++;
        return;
    }
    assert(!phase);
    init_wire+=n;
    if(p[5]==3) {
        assert(n==8 && p[6]==1 && !p[7] && id==live && !length[id]);
        if(!live) clock_ticks+=1198; /* 1202 total including fence start and receipt */
        length[id]=1;
        live++;
        return;
    }
    assert(id==live-1 && length[id]==1);
    if(p[5]==2) {
        assert(id<10 || id>=13);
        if(id<16) assert(n==14+(id==15?240:id>=13?96:id<8?4:2));
        assert(!memcmp(p+6,p,5) && !p[11] && p[12]+256u*p[13]==n-14);
        assert(n-14<=sizeof block[0]);
        length[id]=n-14;
        memcpy(block[id],p+14,length[id]);
        if(id<10) for(unsigned j=0;j<length[id];j++) view[id][j]=&block[id][j];
    } else {
        assert(p[5]==0x19 && id>=10 && !(n&1) && p[n-2]==255 && p[n-1]==255);
        unsigned size=0;
        for(unsigned j=6;j<n-2;j+=2) {
            unsigned src=az_id(p+j);
            assert(src<10 && size+length[src]<=96);
            for(unsigned k=0;k<length[src];k++) view[id][size++]=view[src][k];
        }
        assert(size==(id==10?32:id==11?96:60));
        length[id]=size-(obj_case==OBJ_SHORT && id==12);
    }
}

/* Resolve the transmitted SET/CALL through the live aliases at CALL time. */
static unsigned expand_pair(const uint8_t *p,const uint8_t *end,uint8_t *out,unsigned type) {
    unsigned size=type?20:32;
    assert(live>=OBJ_IDS && end-p>=(int)size+17);
    assert(!memcmp(p,"\x17\x00\xa0\x5a\x5a\x05\xc2\x00\x00",9));
    assert(p[9]==size && !p[10]);
    p+=11;
    for(unsigned j=0;j<size;j++) *view[10][j]=*p++;
    assert(!memcmp(p,"\x17\x00\xa0",3) && p[5]==1);
    unsigned id=az_id(p+3);
    assert(id==11+type);
    for(unsigned j=0;j<length[id];j++) *out++=*view[id][j];
    return length[id];
}

static void expand_objects(const uint8_t *p,unsigned n,uint8_t *out,unsigned count,unsigned first) {
    assert(live==OBJ_IDS && n==4+(count==20?860:first?37:49));
    const uint8_t *end=p+n;
    memcpy(out,p,4); out+=4; p+=4;
    for(unsigned i=first;i<first+count;i++) {
        out+=expand_pair(p,end,out,i&1);
        p+=(i&1)?37:49;
    }
    assert(p==end);
}

static void check_plots(const uint8_t *p,unsigned count,unsigned first) {
    /* Explicit reference walk: negative entries encode MOVE to ~index. */
    static const int box[]={~0,1,2,3,0,4,5,6,7,4,~1,5,~2,6,~3,7};
    static const int pyr[]={~0,1,2,3,0,4,1,~2,4,3};
    const uint8_t *xy=replay;
    assert(!memcmp(p,"\x10\x12\x00\x02",4)); p+=4;
    for(unsigned i=first;i<first+count;i++) {
        for(unsigned j=0;j<((i&1)?5:8);j++)
            for(const uint8_t *q=replay;q<xy+4*j;q+=4) assert(memcmp(q,xy+4*j,4));
        for(unsigned j=0;j<((i&1)?10:16);j++,p+=6) {
            int v=(i&1?pyr:box)[j];
            assert(p[0]==25 && p[1]==(v<0?4:5));
            assert(!memcmp(p+2,xy+4*(v<0?~v:v),4));
            assert(p[2]+256*p[3]<640 && p[4]+256*p[5]<480);
        }
        xy+=(i&1)?20:32;
    }
}

static void check_object_frame(const uint8_t *p,unsigned n) {
    static uint8_t ref[32][1564];
    uint8_t expanded[1564];
    unsigned m=mode-OBJ_R;
    assert(m<2 && n==(m?864:1564));
    if(m) {
        expand_objects(p,n,expanded,20,0);
        p=expanded;
    }
    check_plots(p,20,0);
    if(!recording) { warm[m]++; return; }
    assert(warm[m]==14); /* synthetic clock: 14 * 26 ticks */
    unsigned index=measured[m]++%32;
    if(!m && measured[m]<=32) {
        if(index) assert(memcmp(ref[index-1],p,1564));
        memcpy(ref[index],p,1564);
    } else assert(!memcmp(ref[index],p,1564));
}

static void check_objects(unsigned scenario) {
    obj_case=scenario;
    vars[0x37]=254;
    if(scenario==OBJ_BUSY) length[11]=9; /* foreign box ID */
    if(scenario==OBJ_SINGLE) {
        object_routes();
        assert(object_init());
        uint8_t r[100], p[53], effective[100], prev[100];
        for(unsigned type=0;type<2;type++) for(unsigned f=0;f<=32;f++) {
            object_points(f,type,1);
            unsigned nr=object_encode(r,OBJ_R,type,1);
            unsigned np=object_encode(p,OBJ_P,type,1);
            assert(nr==(type?64:100));
            expand_objects(p,np,effective,1,type);
            check_plots(r,1,type);
            assert(!memcmp(r,effective,nr));
            if(f) assert(memcmp(prev,r,nr));
            memcpy(prev,r,nr);
        }
        object_release(1);
        assert(!live && released==OBJ_IDS);
        return;
    }
    int result=scenario==OBJ_ALL?start_game():benchmark();
    assert(!live && group_closed() && !recording);
    assert(windows[ACK_GP][OBJ_R].ticks>=1200);
    const Balance *b=&windows[ACK_GP][OBJ_P];
    if(scenario==OBJ_BUSY || scenario==OBJ_SHORT) {
        assert(result && object_failed==(scenario==OBJ_BUSY?0x5b:0x5c));
        assert(!b->frames && released==(scenario==OBJ_BUSY?11:13));
        if(scenario==OBJ_BUSY) assert(length[11]==9);
    } else {
        unsigned inits=scenario==OBJ_ALL?2:1;
        assert(object_init_bytes==INITIAL_BYTES && init_wire==inits*INITIAL_BYTES+
               (scenario==OBJ_ALL?RADAR_BYTES+BG_BYTES+MODEL_SETUP:0) && object_init_ticks==inits*1202);
        assert(released==OBJ_IDS*inits && result==(scenario==OBJ_TIMEOUT?GP_TIMEOUT:0));
        if(scenario==OBJ_TIMEOUT) assert(b->error==GP_TIMEOUT && b->frames==2 && measured[1]==3);
        if(scenario==OBJ_ESC) assert(b->frames==3);
        if(scenario==OBJ_WARM) assert(warm[1]==1 && !b->frames);
        if(scenario==OBJ_ALL) assert(b->ticks>=1200 && b->ticks<1226);
    }
    for(unsigned m=OBJ_R;m<=OBJ_P;m++) {
        b=&windows[ACK_GP][m];
        if(!b->frames) continue;
        assert(b->count==20 && !b->detail && b->frames==b->flips);
        assert(b->logical==1560*b->frames && b->sent==(m==OBJ_R?1560:860)*b->frames);
        assert(b->forward==b->sent+49*b->frames);
        if(!b->error) assert(b->forward==wire[ACK_GP][m] && measured[m-OBJ_R]==b->frames);
        uint32_t sum=0;
        for(unsigned k=0;k<PARTS;k++) sum+=b->part[k];
        assert(sum==b->ticks && b->ticks==26*b->frames);
        assert(b->part[GEOM]==6*b->frames && object_xy_ticks[m-OBJ_R]==2*b->frames);
        assert(b->part[FENCE]==6*b->frames);
    }
}
