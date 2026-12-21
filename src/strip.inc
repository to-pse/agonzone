/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Cyclic strips in pixel coordinates. Preserve off-screen pen positions:
 * clipping belongs to the rasterizer, not to the relative command stream. */
typedef struct { int x; unsigned index; } StripStart;

static int strip_offset(unsigned phase,unsigned width,unsigned shift) {
    return (phase*width+(1u<<(shift-1)))>>shift;
}

static StripStart strip_start(int x,unsigned index,unsigned width,unsigned count) {
    while(x>0) {
        x-=(int)width;
        index=index?index-1:count-1;
    }
    return (StripStart){x,index};
}

/* Both anchors are already rounded, in the same ring [0,period). */
static int strip_delta(int anchor,int scroll,int period) {
    int d=anchor-scroll;
    if(d>=period/2) d-=period;
    if(d< -period/2) d+=period;
    return d;
}

static uint8_t *relative_draw(uint8_t *p,int *x,int *y,int nx,int ny) {
    p=plot(p,1,nx-*x,ny-*y);
    *x=nx; *y=ny;
    return p;
}

static uint8_t *strip_program(uint8_t *p,const uint8_t *data,unsigned len,
                              unsigned id,int resident) {
    if(resident) {
        *p++=23; *p++=0; *p++=0xa0; *p++=id; *p++=id>>8; *p++=1;
        return p;
    }
    memcpy(p,data,len);
    return p+len;
}
