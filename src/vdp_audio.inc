/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Console8 VDP 2.16.0. The caller owns channels and UART scheduling.
 * Only setup and diagnostics wait for replies; MOS retains just the last one. */
#define AUDIO_HEAD(k,op) 23,0,0x85,k,op
#define AUDIO_LE(x) (uint8_t)(x),(uint8_t)((uint16_t)(x)>>8)

static int audio_wait(volatile uint8_t *vars,uint8_t flag) {
    uint32_t start=getsysvar_time();
    for(unsigned i=0;i<8192;i++) {
        uint8_t n=0;
        do {
            if(vars[sysvar_vdp_pflags]&flag) return 1;
        } while(++n);
        if(getsysvar_time()-start>=60) break;
    }
    return 0;
}

static int audio_request(const uint8_t *p,unsigned n) {
    volatile uint8_t *vars=mos_sysvars();
    vars[sysvar_vdp_pflags]&=~vdp_pflag_audio;
    mos_puts((const char *)p,n,0);
    if(!audio_wait(vars,vdp_pflag_audio) || vars[sysvar_audioChannel]!=p[3]) return -1;
    return vars[sysvar_audioChannel+1];
}

#ifndef AGONZONE_RELEASE_BUILD
/* Finish earlier unpolled audio traffic before querying channel status. */
static int audio_barrier(void) {
    volatile uint8_t *vars=mos_sysvars();
    vars[sysvar_vdp_pflags]&=~vdp_pflag_cursor;
    vdp_request_text_cursor_position(false);
    return audio_wait(vars,vdp_pflag_cursor);
}

static int audio_stopped(unsigned channels) {
    if(!audio_barrier()) return 0;
    for(unsigned k=0;k<channels;k++) {
        uint8_t query[]={AUDIO_HEAD(k,1)};
        int status=audio_request(query,sizeof query);
        if(status<0 || (status&7)) return 0; /* Envelope bits can remain set. */
    }
    return 1;
}
#endif

static uint8_t *audio_idle(uint8_t *p,unsigned k) {
    *p++=23; *p++=0; *p++=0x85; *p++=k; *p++=9;
    return p;
}

static uint8_t *audio_note(uint8_t *p,unsigned k,unsigned volume,unsigned hz,unsigned ms) {
    *p++=23; *p++=0; *p++=0x85; *p++=k; *p++=0;
    *p++=volume; *p++=hz; *p++=hz>>8; *p++=ms; *p++=ms>>8;
    return p;
}

static uint8_t *audio_tune(uint8_t *p,unsigned k,unsigned hz) {
    *p++=23; *p++=0; *p++=0x85; *p++=k; *p++=3;
    *p++=hz; *p++=hz>>8;
    return p;
}

static int audio_config(const uint8_t *data,unsigned n,unsigned *bytes) {
    *bytes+=n;
    return audio_request(data,n)==1;
}

/* A successful enable establishes ownership even if a later request fails.
 * The parser only consumes variable length envelopes on enabled channels. */
static int audio_channel(unsigned k,unsigned type,uint8_t *owned,unsigned *bytes) {
    uint8_t enable[]={AUDIO_HEAD(k,8)};
    uint8_t idle[]={AUDIO_HEAD(k,9)};
    uint8_t volume[]={AUDIO_HEAD(k,6),0};
    uint8_t freq[]={AUDIO_HEAD(k,7),0};
    uint8_t wave[]={AUDIO_HEAD(k,4),type};
    if(!audio_config(enable,sizeof enable,bytes)) return 0;
    ++*owned;
    return audio_config(idle,sizeof idle,bytes) && audio_config(volume,sizeof volume,bytes) &&
           audio_config(freq,sizeof freq,bytes) && audio_config(wave,sizeof wave,bytes);
}

static void audio_unbind(unsigned k) {
    uint8_t reset[]={AUDIO_HEAD(k,6),0,AUDIO_HEAD(k,7),0,AUDIO_HEAD(k,4),0};
    mos_puts((const char *)reset,sizeof reset,0);
}
