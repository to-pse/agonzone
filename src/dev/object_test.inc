/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

enum { OBJ_COUNT=20, OBJ_PREFIX=4, OBJ_LOGICAL=OBJ_COUNT/2*(96+60) };
static uint32_t object_xy_ticks[2];

/* Deterministic 2D screen-space fixtures, five columns by four rows.
 * The isolated path may reuse replay[] after leaving the regular modes. */
static void object_points(unsigned phase,unsigned first,unsigned count) {
    static const int8_t delta[][2]={
        {-36,-34},{16,-34},{36,-18},{-16,-18},
        {-36,16},{16,16},{36,32},{-16,32},{0,36}
    };
    uint8_t *p=replay;
    for(unsigned i=first;i<first+count;i++) {
        unsigned s=(phase+3*i)&31;
        int dx=s<16?(int)s-8:24-(int)s;
        int x=64+128*(i%5)+dx, y=54+106*(i/5);
        for(unsigned j=0;j<((i&1)?5:8);j++) {
            unsigned k=(i&1) && j==4?8:j;
            unsigned a=x+delta[k][0], b=y+delta[k][1];
            *p++=a; *p++=a>>8; *p++=b; *p++=b>>8;
        }
    }
}

static unsigned object_encode(uint8_t *out,unsigned path,unsigned first,unsigned count) {
    const uint8_t *xy=replay;
    uint8_t *p=out;
    *p++=16; *p++=18; *p++=0; *p++=2;
    for(unsigned i=first;i<first+count;i++) {
        unsigned t=i&1, len=t?20:32;
        if(path==OBJ_R) {
            for(unsigned j=0;j<route[t].count;j++) {
                *p++=25; *p++=route[t].op[j];
                memcpy(p,xy+4*route[t].index[j],4); p+=4;
            }
        } else {
            p=begin_set(p,len);
            memcpy(p,xy,len); p+=len;
            p=end_call(p,t);
        }
        xy+=len;
    }
    return p-out;
}
