/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Host integration check. Run the real loop with scripted input and a
 * deliberately fast two-tick clock, including a uint32_t rollover. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "rt_fatfs.h"
#define main az_main
#define printf rt_printf
#define snprintf rt_snprintf
#include "../src/main.c"
#undef snprintf
#undef printf
#undef main

static char *option;
static int launch(void) {
    char *args[]={"agonzone",option,NULL};
    return az_main(option?2:1,args);
}
/* Existing gameplay scripts start at the first PLAY frame. */
static int start_game(void) { return run(FULL_P,ACK_ASYNC,START_PLAY); }

/* Original V01–V06 scripts deliberately start at the reference settings. */
static int benchmark(void) { return run(FULL,ACK_FLUSH,0); }

static unsigned frame, phase, flips, calls, clears, writes, ready;
static unsigned pending, stored, uart_size, foreign, probes, saw_buf_hud;
static uint32_t wire[VARIANTS][MODES];
static uint8_t uart[sizeof replay], resident[sizeof replay];
static uint32_t clock_ticks=UINT32_MAX-15;
static const char *script;
static uint8_t (*arcade_key)(void);
static uint8_t matrix[16];
static uint16_t port=UINT16_MAX;
static unsigned map_reads,stick_reads;
static unsigned raster,plain;
static union { SYSVAR system; uint8_t bytes[0x38]; } mos;
static uint8_t *const vars=mos.bytes;
static uint8_t token;
static unsigned time_samples,point_queries,point_fail,restored;
static unsigned cursor_queries,cursor_fail;
static int immediate_echo;
static unsigned polls, requests;
enum { NORMAL, MISSING, WRONG, LATE, STOPPED };
static int fault;
enum { AUTO_ALL=1, AUTO_ESC_WARM, AUTO_ESC_MEASURE, AUTO_TIMEOUT, AUTO_BUSY };
static unsigned automatic, running, observed, warm_frames;
static const unsigned plan[][2]={
    {FULL,ACK_FLUSH},{FULL,ACK_GP},{FULL,ACK_ASYNC},
    {VDP_UART,ACK_GP},{VDP_UART,ACK_ASYNC},{VDP_BUF,ACK_ASYNC}
};
static unsigned after_key, deferred, fail_at, early_block, during_geometry;
static int multi, slow, mid, failed;
/* Same 32-object REF as the hybrid renderer comparison. */
static unsigned ref_bytes(void) { return widescreen?2131:1945; }
static uint8_t stream[2][2*(2131+83)];
static unsigned stream_size[2], capture;
static int group_closed(void) {
    return buffers.status==(transport.status==AV_VDP_OK?AV_RESIDENT_EMPTY:AV_RESIDENT_TRANSPORT);
}
#include "object_programs.inc"
#include "hybrid.inc"
#include "fire.inc"
#include "scores.inc"
#include "tank.inc"
#include "attract.inc"
#include "radar.inc"
#include "sound.inc"
#include "panorama.inc"
#include "saucer.inc"
#include "missile.inc"
#include "super.inc"
#include "world.inc"
#include "auto.inc"
#include "arcade.inc"

static int fail_poll(void) {
    if(obj_case) return obj_case==OBJ_TIMEOUT && mode==OBJ_P && recording && recording->frames==2;
    return fault && (variant==ACK_ASYNC?failed:requests==3 && !fail_at);
}
uint8_t *mos_sysvars(void) { return vars; }
static unsigned metadata_reads,aspect_reads,declare_platform;
av_env_status av_mos_env_read(void *ctx,const char *name,char *dst,size_t capacity) {
    (void)ctx;
    static const char *const keys[]={"Platform","Emulator","HostOS","HostArch",
                                     "MOSVersion","VDPVersion","EmulatorVersion","HardwareID"};
    static const char *const values[]={"emulator","fab","linux","aarch64",
                                       "test-mos","test-vdp","test-fab","test-id"};
    assert(capacity && !strncmp(name,"AgonVec$",8));
    if(!strcmp(name,"AgonVec$Aspect")) aspect_reads++;
    else {
        assert(!frame && metadata_reads<8 && !strcmp(name+8,keys[metadata_reads]));
        const char *value=values[metadata_reads++];
        if(declare_platform) {
            assert(strlen(value)<capacity);
            strcpy(dst,value);
            return AV_ENV_OK;
        }
    }
    dst[0]='\0';
    return AV_ENV_MISSING;
}
static uint32_t sample_ticks(void) {
    time_samples++;
    if(phase==8) {
        /* Leave the old byte in place for one whole polling batch. */
        polls++;
        if(fail_poll()) {
            if(fault==STOPPED) return clock_ticks;
            if(fault==LATE && polls==60) vars[0x37]=token;
            if(fault==WRONG) vars[0x37]=(uint8_t)(token-2);
            if(variant==ACK_ASYNC && fault==LATE && geometry) {
                /* The echo is present at the gate, but the original request expired. */
                vars[0x37]=token; clock_ticks=ack.start+120;
            }
        } else {
            int reply=polls==2;
            if(arcade_key && slow && variant==ACK_ASYNC) reply=polls==10;
            if(variant==ACK_ASYNC && recording) {
                if(after_key) after_key++;
                if(mid && geometry && transformed && !replay_size) during_geometry++;
                if(mid) reply=(geometry && transformed && !replay_size) || (!geometry && after_key==5);
                else if(slow || (automatic && deferred%2==0)) reply=after_key==5;
            }
            if(reply) {
                vars[0x37]=token;
                phase=0; ++flips;
            }
        }
    }
    if(mid && geometry) return clock_ticks;
    return clock_ticks+=2;
}
volatile SYSVAR *fixture_sysvars(const char *caller) {
    if(!strcmp(caller,"av_vdp_now")) mos.system.time=sample_ticks();
    return &mos.system;
}
uint8_t vdp_getKeyCode(void) {
    assert((!phase || (phase==8 && gp_pending)) && !pending && !uart_size);
    after_key=1;
    if(arcade_key) return arcade_key();
    if(menu_case) return menu_input();
    if(tank_case==I_KEYS && (frame==4 || frame==8) && game.state==GAME_OVER) return 0;
    if(tank_case) return tank_key();
    if(fire_case) return fire_key();
    if(hybrid && !script) return hybrid_key();
    if(obj_case) {
        assert(frame<180);
        if(!frame++) return 0;
        if(frame==2) return 'O';
        if(mode==OBJ_P && obj_case==OBJ_ESC && recording && recording->frames==3) return 27;
        if(mode==OBJ_P && obj_case==OBJ_WARM && !recording) return 27;
        return "2fTab"[frame%5];
    }
    if(automatic) {
        /* Leave the hybrid start, alter the scene, enter replay, then V. */
        const char before[]=".c1f.+wdp3f.f.f";
        const char noise[]="TTwfP2b+4da";
        unsigned i=frame++;
        if(i<sizeof before-1) return before[i]=='.'?0:before[i];
        assert(i<600); /* no Q in the successful script */
        if(!running) { running=1; return 'v'; }
        if(automatic==AUTO_ESC_WARM && observed==6) return 27;
        if(automatic==AUTO_ESC_MEASURE && observed==5 && recording && recording->frames==2) return 27;
        return noise[i%(sizeof noise-1)];
    }
    if(script) {
        char c=script[frame++];
        assert(c);
        return c=='.'?0:c;
    }
    switch(frame++) {
        case 0: return 0; /* initial release */
        case 1: case 2: return 'B'; /* holding must not restart */
        case 65: return '2';
        case 66: return 'b';
        case 78: return '3';
        case 79: return 'b';
        case 81: case 82: return '4'; /* held: only one upload */
        case 83: return 'b';
        case 145: return '3';
        case 146: return '4';
        case 147: return '1';
        case 160: return '3';
        case 161: return '4';
        case 162: return 'q';
        case 163: return 0; /* second run: occupied ID */
        case 164: return '4'; /* no capture yet */
        case 165: case 166: return '4';
        case 167: return 27;
        default: return frame>148 && frame<=160?'+':0;
    }
}
void resetJoysticks(void) {}
uint8_t *mos_getkbmap(void) {
    map_reads++;
    return matrix;
}
uint16_t getJoystickButtons(void) {
    stick_reads++;
    if(arcade_key) return port;
    if(menu_case) return menu_stick();
    if(tank_case==I_KEYS && game.state==GAME_OVER) {
        assert(score_script<22);
        /* Wait on each post-game table through the next page change. */
        if(score_script==15 || score_script==19) clock_ticks+=1200;
        ++score_script;
        matrix[12]=(score_script==6 || score_script==7 || score_script==22)?4:0;
        matrix[7]=score_script==13?2:0;
        switch(score_script) {
        case 1: case 2: case 11: case 19: case 20: return 0xdfff;
        case 4: return 0xfffd;
        case 9: return 0xfff7; /* selected port 1: down */
        case 15: return 0xdfff;
        case 16: case 18: return 0xefff;
        }
    }
    if(fire_case==F_INPUT && frame==10) return 0xdffd; /* J1 up + button 1 */
    if(fire_case==F_INPUT && frame==14) return 0xdf77; /* J1 down + right + button 1 */
    if(hybrid==H_PLAY && frame==17) return 0xff7d; /* joystick 1: forward + right */
    if(hybrid==H_PLAY && (frame==7 || frame==14 || frame==18 || frame==21))
        return 0xffbe; /* joystick 2 held through renderer or scene change */
    return running?0xffdd:UINT16_MAX;
}
/* A mode transition is a sequence of distinct, adjacent MOS writes. */
static unsigned mode_step;
static int mode_packet(const uint8_t *p,unsigned n) {
    static const uint8_t blocks[][4]={{22,129},{23,0,0xc0,0},{23,1,0},{22,0},{23,1,1}};
    static const uint8_t sizes[]={2,4,3,2,3};
    if((!mode_step || mode_step==3) && *p!=22) return 0;
    assert(!gp_pending && n==sizes[mode_step] && !memcmp(p,blocks[mode_step],n));
    if(mode_step<3) assert(transport.status==AV_VDP_OK);
    else assert(!ready && !stored && (!phase || sync_error) && buffers.status!=AV_RESIDENT_LOADING);
    if(++mode_step==5) {
        restored++;
        mode_step=0;
    }
    return 1;
}
void vdp_define_colour(int l,int p,int r,int g,int b) {
    (void)l; (void)p; (void)r; (void)g; (void)b;
}
void vdp_request_text_cursor_position(bool wait) {
    assert(!wait && !phase && !gp_pending); /* audio setup */
    vars[sysvar_vdp_pflags]|=vdp_pflag_cursor;
}
void mos_puts(const char *data,uint24_t n,char delimiter) {
    const uint8_t *p=(const uint8_t *)data;
    int gp_request=n==4 && !memcmp(p,"\x17\x00\x80",3);
    assert(!delimiter && n && gp_pending==gp_request);
    if(mode_packet(p,n)) return;
    if(n==3 && !memcmp(p,"\x17\0\x82",3)) {
        assert(!phase && !(vars[sysvar_vdp_pflags]&vdp_pflag_cursor));
        if(obj_case || mode==FULL_P) init_wire+=3;
        if(++cursor_queries==cursor_fail) return;
        unsigned cells=obj_case || mode==FULL_P?cursor:foreign==1?1:stored;
        mos.system.cursorX=cells%80;
        mos.system.cursorY=cells/80;
        vars[sysvar_vdp_pflags]|=vdp_pflag_cursor;
        return;
    }
    if(n==1 && *p==30) {
        assert(!phase);
        if(obj_case || mode==FULL_P) { cursor=0; init_wire++; }
        return;
    }
    if(n==3 && !memcmp(p,"\x17\0\xca",3)) {
        vdp_flush_drawing_commands();
        return;
    }
    if(n==7 && !memcmp(p,"\x17\0\x84\0\0\0\0",7)) {
        assert(!(vars[sysvar_vdp_pflags]&vdp_pflag_point));
        if(++point_queries==point_fail) { phase=0; return; }
        vdp_request_pixel_colour(0,0,true);
        vars[sysvar_vdp_pflags]|=vdp_pflag_point;
        return;
    }
    if(audio_packet(p,n)) {
        if(phase==1 && arcade_key && session.active) frame_audio+=n;
        return;
    }
    if(score_packet(p,n)) { assert(!running_mask); return; }
    if(mode==FULL_P && (!geometry || sync_error) && n>=6 && (p[0]==30 || p[0]==23)) {
        object_control(p,n);
        return;
    }
    if(capture && recording) {
        unsigned i=variant-ACK_GP;
        assert(i<2 && stream_size[i]+n<=sizeof stream[i]);
        memcpy(stream[i]+stream_size[i],p,n);
        stream_size[i]+=n;
    }
    if(gp_request) {
        assert(phase==2 && (variant==ACK_GP || variant==ACK_ASYNC));
        token=p[3];
        assert(token==(uint8_t)(vars[0x37]+1));
        if(++requests==2 && !capture) assert(token==0); /* 254 -> 255 -> 0 */
        if(recording) wire[variant][mode]+=n;
        if(variant==ACK_ASYNC && recording) {
            deferred++;
            failed=fail_at && deferred==fail_at && (!automatic || observed==6) &&
                   (!hybrid || mode==FULL_P);
        }
        if(arcade_key && fault && requests==3) failed=1;
        phase=8; polls=after_key=0;
        if(immediate_echo) { vars[sysvar_gp]=token; phase=0; }
        return;
    }
    if(obj_case) {
        if(geometry) {
            assert(!phase && variant==ACK_GP);
            check_object_frame(p,n);
            phase=1;
        } else if(phase==1) {
            assert(!memcmp(p+n-4,"\x04\x17\x00\xc3",4));
            assert(!memcmp(p+n-16,mode==OBJ_R?"[C] Test 1/2":"[C] Test 2/2",12));
            phase=2;
        } else {
            object_control(p,n);
            return;
        }
        if(recording) wire[variant][mode]+=n;
        return;
    }
    if(pending) {
        assert(!phase && !stored && !ready && !foreign);
        assert(n==pending && n==replay_size && !memcmp(p,uart,n));
        if(writes==3) assert(n>4096 && chunk_count>1);
        else assert(n==ref_bytes());
        memcpy(resident,p,n);
        stored=n; pending=0; phase=4; /* require init fence */
        clock_ticks+=1198; /* upload latency, before the point deadline */
        return;
    }
    if(n==6 && !memcmp(p,"\x1e\x17\x00\x9b\x41\x5a",6)) {
        assert(!phase && !recording && !ready);
        ++probes;
        return;
    }
    if(n>=6 && !memcmp(p,"\x17\x00\xa0\x41\x5a",5)) {
        if(phase==8) {
            assert(fail_poll() && p[5]==2 && ready);
            phase=ready=stored=0;
            ++clears;
            return; /* fatal shutdown: no follow-up pixel wait */
        }
        assert(!phase && mode==VDP_BUF);
        switch(p[5]) {
            case 3:
                assert(!recording && !stored && n==8 && p[6]==1 && !p[7]);
                if(!foreign) stored=1;
                return;
            case 2:
                assert(!foreign && !recording && stored && n==6);
                if(ready) phase=6; /* require release fence */
                stored=ready=0; ++clears;
                return;
            case 0:
                assert(!foreign && !recording && !stored && n==8);
                pending=p[6]+256u*p[7]; ++writes;
                return;
            case 1:
                assert(!foreign && ready && n==6 && stored==replay_size);
                assert(!memcmp(resident,replay,stored));
                ++calls; phase=1;
                if(recording) wire[variant][mode]+=n;
                return;
            default: assert(0);
        }
    }
    if(recording) wire[variant][mode]+=n;
    if(geometry) {
        assert(full_mode(mode) || mode==VDP_UART);
        assert(phase<2 && uart_size+n<=sizeof uart);
        if(mode==FULL_P) expand_block(p,n);
        if(multi && recording && mode==FULL && !uart_size) {
            assert(n<=4096 && n>4084 && chunk_count==1);
            if(deferred) ++early_block;
        }
        memcpy(uart+uart_size,p,n); uart_size+=n; phase=1;
    } else {
        assert(phase==(mode!=CPU));
        if(radar_run) radar_capture();
        else if(tank_case) tank_hud(p,n);
        else if(fire_case) fire_hud(p,n);
        else if(hybrid && full_mode(mode) && n>3 && !(battle.world && options.diag)) hybrid_hud(p,n);
        if(arcade_key && session.active) {
            assert(captures<1024 && !recording && !arcade.demo);
            unsigned *v=captured[captures++];
            v[TX_TOTAL]=uart_size+n+frame_audio+(variant==ACK_FLUSH?10:variant==ACK_PIXEL?7:4);
            v[TX_GEOM]=uart_size;
            v[TX_AUDIO]=frame_audio;
            v[TX_LOGICAL]=mode==FULL_P?effective_size:uart_size;
            frame_audio=0;
        }
        if(mode==FULL_P) {
            assert(!replay_size && !chunk_count && bytes==uart_size);
            uart_size=effective_size=0;
        } else if(mode==FULL || mode==VDP_UART) {
            assert(uart_size==replay_size && !memcmp(uart,replay,uart_size));
            uart_size=0;
        }
        if(!hybrid && !multi && (automatic?running:(frame<=148 || frame>=165))) {
            uint32_t hash=2166136261U;
            for(unsigned i=0;i<replay_size;i++) hash=(hash^replay[i])*16777619U;
            assert(replay_size==ref_bytes() && hash==(widescreen?0x9b86098cU:0xabfc2c34U));
            assert(visible==(widescreen?28:26) && transformed==(widescreen?182:169) &&
                   lines==(widescreen?268:243));
        }
        if(mode==CPU) { assert(*p==16); ++p; --n; }
        if(battle.world && !recording && (n==3 || options.diag)) {
            assert(!memcmp(p+n-3,"\x17\0\xc3",3));
            if(n!=3) {
                assert(n>15 && !memcmp(p+10,"FPS ",4) && p[n-4]==4);
                const uint8_t *row=memchr(p+10,25,n-10);
                assert(row && row-p-10<=78 && row+12<=p+n-4 && p+n-4-(row+6)<=78);
                assert(!memcmp(p+4,"\x19\x04\x08\0\xd0\x01",6));
                assert(!memcmp(row,"\x19\x04\x08\0\xc0\x01O/V/L ",12));
                char text[80]={0};
                memcpy(text,row+6,p+n-4-(row+6));
                unsigned o,v,l,tx,geo,aud,log;
                assert(sscanf(text,"O/V/L %u/%u/%u TX %u GEO %u AUD %u LOG %u",
                              &o,&v,&l,&tx,&geo,&aud,&log)==7);
                assert(tx>=geo+aud+3 && geo && log);
                raster++;
            } else plain++;
            phase=2;
            return;
        }
        assert(n>=20 && !memcmp(p,"\x12\x00\x03\x05",4));
        assert(!memcmp(p+n-4,"\x04\x17\x00\xc3",4));
        const uint8_t *pos=memchr(p+10,25,n-10);
        assert(pos && pos+10<=p+n && pos[6]=='[' && pos[7]=='A'+variant && pos[8]==']');
        if(running && !hybrid) {
            assert(!detailed);
            unsigned index=p[n-7]-'0';
            assert(index>=1 && index<=6 && plan[index-1][0]==mode && plan[index-1][1]==variant);
            if(observed!=index) {
                assert(index==observed+1 && !recording);
                observed=index; warm_frames=deferred=0;
            }
            assert(n>=22 && !memcmp(p+n-12,"Test ",5) && p[n-7]=='0'+index);
            assert(p[n-6]=='/' && p[n-5]=='6');
            /* D: first warm frame 20 ticks, then 22 with a ready echo. */
            if(!recording) warm_frames++;
            else assert(warm_frames==(variant==ACK_ASYNC?17:variant==ACK_GP?15:18));
        }
        if(mode==VDP_BUF && !memcmp(p+10,"VDP-BUF FPS",11)) {
            assert(strstr(data+10," TX 6\x19"));
            saw_buf_hud=1;
        }
        phase=2;
    }
}
void vdp_flush_drawing_commands(void) {
    if(!phase && menu_sync<title_frames) {
        phase=9;
        return;
    }
    if(obj_case || (mode==FULL_P && !phase)) {
        assert(!phase && !recording);
        phase=buffers.status==AV_RESIDENT_LOADING?4:6;
    }
    assert((phase==2 && variant==ACK_FLUSH) || phase==4 || phase==6);
    phase++;
}
void vdp_request_pixel_colour(int x,int y,bool wait) {
    assert(!x && !y && wait);
    if(phase==9) { phase=0; menu_sync++; return; }
    if(obj_case || (mode==FULL_P && (phase==5 || phase==7))) {
        assert(phase==5 || phase==7);
        if(phase==5) {
            init_wire+=10;
        }
        phase=0;
        return;
    }
    if(phase==3 || phase==2) {
        assert(variant==(phase==3?ACK_FLUSH:ACK_PIXEL));
        ++flips;
        if(recording) wire[variant][mode]+=phase==3?10:7;
    } else if(phase==5) {
        ready=1;
    } else assert(phase==7);
    phase=0;
}

static void check_window(unsigned v,unsigned m) {
    const Balance *b=&windows[v][m];
    assert(b->frames && !b->error && b->flips==(m==CPU?1:b->frames));
    assert(b->logical==ref_bytes()*b->frames && b->forward==wire[v][m]);
    assert(b->sent==(m==CPU?0:m==VDP_BUF?6:ref_bytes())*b->frames);
    uint32_t sum=0;
    for(unsigned i=0;i<PARTS;i++) sum+=b->part[i];
    assert(sum==b->ticks);
    if(v==ACK_ASYNC) {
        assert(b->flips==overlap[m].ready+overlap[m].blocked);
        assert(b->part[FENCE]==2*b->flips+overlap[m].wait);
        if(m!=CPU && !b->detail) assert(b->part[GEOM]==4*b->frames+2*(b->frames-1));
    } else assert(b->part[FENCE]==b->flips*(v==ACK_GP?6:2));
}

static void check_variants(void) {
    /* F held across two frames, active windows closed by F, mode or Q.
     * Stay in CPU long enough to exercise one periodic fence per variant. */
    script=".b.fFb.fb.fb.2b............f.b............f.b............f.b............3b.fb.fb.fb.4b.fb.fb.fb.q";
    vars[0x37]=254;
    int result=benchmark();
    assert(!result && uploads==1 && clears==2 && requests>3);
    for(unsigned v=0;v<VARIANTS;v++)
        for(unsigned m=0;m<=VDP_BUF;m++) check_window(v,m);
}

/* Exercise the game's fence and accounting with a real AV27 transport.
 * The timestamp before submission and the D gate are already available. */
static void check_fences(void) {
    vars[sysvar_gp]=254;
    vars[sysvar_vdp_pflags]=0x1f;
    av_vdp_init(&transport);
    for(variant=ACK_FLUSH;variant<=ACK_GP;variant++) {
        phase=2;
        immediate_echo=1;
        time_samples=0;
        uint32_t start=clock_ticks;
        assert(frame_fence(start)==2 && ack.start==start && ack.end==clock_ticks);
        assert(time_samples==1 && !gp_pending && !sync_error && !phase);
    }
    assert(point_queries==2 && requests==1 && vars[sysvar_vdp_pflags]==0x1f);
    variant=ACK_ASYNC;
    mid=geometry=1; /* clock stopped during both identical gates */
    uint32_t start=clock_ticks;
    for(unsigned i=0;i<2;i++) {
        immediate_echo=!i;
        phase=2;
        time_samples=0;
        /* Hold the submission clock at start, then jump to the gate. */
        clock_ticks=start;
        assert(!frame_fence(start) && gp_pending && time_samples==1);
        assert(!av_vdp_enter_split(&transport,129) && !av_vdp_leave_split(&transport,0));
        assert(gp_pending && time_samples==1);
        clock_ticks+=119;
        complete_async(clock_ticks);
        assert(!gp_pending && !sync_error && !wait_ticks && gp_ready==!i);
        assert(ack.start==start && ack.end==clock_ticks && time_samples==(i?3:1));
        recording=&windows[variant][FULL];
        commit_async();
        recording=NULL;
    }
    assert(overlap[FULL].ready==1 && overlap[FULL].blocked==1 && !overlap[FULL].wait);
    assert(windows[variant][FULL].frames==2 && frames==2 && requests==3);
    complete_async(clock_ticks);
    assert(sync_error==GP_MISMATCH && frames==2 && time_samples==3); /* IDLE */
}

static void check_deadline(int at_send) {
    av_vdp_init(&transport);
    variant=ACK_ASYNC;
    immediate_echo=1;
    phase=2;
    uint32_t start=clock_ticks;
    if(at_send) clock_ticks+=118;
    assert(frame_fence(start)==(at_send?120:2));
    if(!at_send) {
        assert(gp_pending);
        session.pending=1;
        complete_async(start+120);
        assert(!session.pending && session.errors==1 && !session.count.lo);
    }
    assert(!gp_pending && sync_error==GP_TIMEOUT && ack.end-start==120);
    assert(ack.start==start && requests==1 && time_samples==1 && !frames);
}

static void check_point_failure(unsigned path) {
    point_fail=path<2?1:2;
    vars[sysvar_vdp_pflags]=0x1f;
    script=path==3?".q":"..";
    if(path) hybrid=H_SCENES;
    int result=path==0?benchmark():path==3?start_game():launch();
    assert(result==PIXEL_TIMEOUT && transport.status==AV_VDP_TIMEOUT);
    assert(ack.end-ack.start==120 && point_queries==point_fail);
    assert(vars[sysvar_vdp_pflags]==(0x1f & ~vdp_pflag_point));
    assert(!gp_pending && !live && restored==1);
    assert(buffers.status==((path==1 || path==2)?AV_RESIDENT_TRANSPORT:AV_RESIDENT_EMPTY));
    assert(!total && !requests && !flips && !running_mask);
}

static void check_point_play(void) {
    hybrid=H_SCENES;
    options.automatic=options.statistics=1;
    arcade_key=fixed_keys;
    fixed_seed=42;
    point_fail=3; /* resident upload, first B frame, lost second reply */
    assert(run(FULL_P,ACK_PIXEL,START_TITLE)==PIXEL_TIMEOUT);
    assert(point_queries==3 && !requests && flips==1 && total==1);
    assert(session.count.lo==1 && session.errors==1 && !session.pending);
    assert(restored==1 && !gp_pending && !live && group_closed() && audio_calls);
    check_audio_clean();
}

static void check_claim_timeout(void) {
    /* Lose confirmation of the second CREATE. The marker on the VDP
     * must survive: only the first slot was positively claimed. */
    cursor_fail=4;
    hybrid=H_SCENES;
    script="..";
    assert(start_game()==RESIDENT_ERROR && transport.status==AV_VDP_TIMEOUT);
    assert(group_closed() && restored==1 && released==1 && live==1);
    assert(!length[0] && length[1]==1 && cursor_queries==4);
    assert(!requests && !point_queries && !flips && !gp_pending);
}

static void check_failure(int kind) {
    script="..4f.fb."; /* no Q: must stop on the failed GP */
    vars[0x37]=254;
    fault=kind;
    int result=benchmark();
    assert(result==(kind==WRONG?GP_MISMATCH:GP_TIMEOUT));
    assert(requests==3 && clears==2 && !ready);
    const Balance *b=&windows[ACK_GP][VDP_BUF];
    assert(b->error==result && b->frames==1 && b->flips==1 && b->sent==6);
    assert(b->ticks==24 && b->part[FENCE]==6);
    if(kind==STOPPED) assert(polls==8192); /* last batch is the final timestamp */
}

static void check_auto(unsigned scenario) {
    automatic=scenario;
    vars[0x37]=254;
    if(scenario==AUTO_TIMEOUT) { fault=MISSING; fail_at=2; }
    if(scenario==AUTO_BUSY) foreign=1;
    int result=start_game();
    assert(object_inits==1 && released==OBJ_IDS && !live);
    assert(result==(scenario==AUTO_TIMEOUT?GP_TIMEOUT:SYNC_OK));
    assert(!ready && !recording && !stored);
    if(scenario==AUTO_BUSY) assert(buffer_busy && observed==5 && !uploads && !clears);
    else if(scenario==AUTO_ESC_MEASURE) assert(observed==5 && windows[ACK_ASYNC][VDP_UART].frames==3 && !uploads);
    else assert(uploads==1 && upload_bytes==51+ref_bytes() && clears==2);
    if(scenario==AUTO_ESC_WARM) assert(observed==6 && warm_frames==1);
    if(scenario==AUTO_ALL || scenario==AUTO_TIMEOUT) assert(observed==6);
    for(unsigned i=0;i<6;i++) {
        unsigned m=plan[i][0], v=plan[i][1];
        const Balance *b=&windows[v][m];
        if(i>=observed || (scenario==AUTO_ESC_WARM && i==5)) {
            assert(!b->frames);
            continue;
        }
        assert(b->count==32 && !b->detail);
        if(scenario==AUTO_TIMEOUT && i==5) {
            assert(b->error==GP_TIMEOUT && b->frames==1 && b->flips==1);
            continue;
        }
        check_window(v,m);
        if(scenario!=AUTO_ESC_MEASURE || i!=4) assert(b->ticks>=1200 && b->ticks<1240);
        if(v==ACK_ASYNC) assert(overlap[m].blocked && overlap[m].ready && overlap[m].wait);
    }
}

static void check_stream(void) {
    /* Match the token sequence at B despite two extra C frames on the
     * way to D. HUD values have not yet been refreshed in either run. */
    capture=1;
    for(unsigned i=0;i<2;i++) {
        script=i?".f.f.fb.q":".f.fb.q";
        vars[0x37]=i?252:254;
        variant=frame=requests=0;
        int result=benchmark();
        assert(!result && !gp_pending);
        check_window(ACK_GP+i,FULL);
        unsigned packet=ref_bytes()+83; /* geometry, HUD/swap and GP */
        assert(stream_size[i]==2*packet);
        assert(stream[i][packet-1]==0 && stream[i][2*packet-1]==1);
        assert(windows[ACK_GP+i][FULL].ticks==clock_ticks-window_start);
    }
    unsigned labels=0;
    for(unsigned i=0;i<stream_size[0];i++) if(stream[0][i]!=stream[1][i]) {
        assert(stream[0][i]=='C' && stream[1][i]=='D');
        assert(i && stream[0][i-1]=='[' && stream[0][i+1]==']');
        labels++;
    }
    assert(labels==2 && overlap[FULL].ready==2 && !overlap[FULL].wait);
}

static void check_deferred(int kind) {
    /* 128 objects requested; only eight rows are within z <= 1800.
     * 19 B setup/horizon, then six bytes per MOVE or DRAW. */
    unsigned large=19+6*(widescreen?178+587:174+562);
    vars[0x37]=254;
    fault=kind;
    if(kind) {
        /* Fail at the first automatic flush or immediately before CALL. */
        script=multi?".++++++++++++f.f.fb..":"..4f.f.fb..";
        fail_at=2;
    } else if(multi) {
        script=".++++++++++++f.f.fb..3b..q";
        slow=1;
    } else {
        script=".f.f.fpb..q";
        mid=1;
    }
    int result=benchmark();
    assert(!gp_pending && !ready);
    if(kind) {
        const Balance *b=&windows[ACK_ASYNC][multi?FULL:VDP_BUF];
        assert(result==(kind==WRONG?GP_MISMATCH:GP_TIMEOUT));
        assert(deferred==2 && b->error==result && b->frames==1 && b->flips==1);
        assert(total==frame-3);
        if(multi) {
            assert(b->sent==large && b->logical==large && early_block==1);
            assert(chunk_count==1 && !used && !uart_size && !bytes);
        } else assert(b->sent==6 && b->logical==ref_bytes());
    } else if(multi) {
        assert(!result && early_block==2 && replay_size==large && chunk_count==2);
        for(unsigned m=FULL;m<=VDP_UART;m+=2) {
            const Balance *b=&windows[ACK_ASYNC][m];
            assert(b->frames==3 && b->sent==3*large && b->forward==wire[ACK_ASYNC][m]);
            assert(overlap[m].blocked==3 && overlap[m].wait>0);
            uint32_t sum=0;
            for(unsigned k=0;k<PARTS;k++) sum+=b->part[k];
            /* Two sends per frame: three 6-tick CPU spans, plus two
             * two-tick re-stamps after the first-block gates. */
            assert(sum==b->ticks && b->part[GEOM]==22 && b->part[GEOM_TX]==12);
        }
        assert(windows[ACK_ASYNC][VDP_UART].ticks==clock_ticks-window_start);
    } else {
        assert(!result && during_geometry==2);
        assert(overlap[FULL].ready==2 && overlap[FULL].blocked==1);
        check_window(ACK_ASYNC,FULL);
    }
}

static void check_debris(void) {
    for(unsigned t=1;t<=DEBRIS_TIME;t++) for(int z=-80;z<=220;z+=10) {
        reset_scene();
        enemy.body=(Player){.z=z,.yaw=t*13};
        battle.debris=t;
        draw_debris((Point3){0,45,0},0);
        assert(used<=28*12 && used%6==0 && lines<=28);
        for(unsigned j=0;j<used;j+=6) {
            assert(cmd[j]==25 && (cmd[j+1]==4 || cmd[j+1]==5));
            assert(coordinate(cmd+j+2)<640 && coordinate(cmd+j+4)<480);
        }
    }
    for(unsigned n=0;n<=6;n++) {
        game_stats=(GameStats){0};
        shot_stats=(ShotStats){0};
        battle_test_start();
        for(unsigned i=0;game_stats.steps<BATTLE_STEPS;i++) battle_test(n?n:i%9);
        assert(!battle_failure && duel.releases==10 && duel.fired==4 && duel.bearings==5);
        assert(duel.kills[0]==4 && duel.kills[1]==3 && duel.ended==24 && duel.mutual==1);
    }
}

static void check_cycle(void) {
    mode=FULL_P;
    assert(object_init());
    /* Right anchoring: label and life row move right, last digit stays
     * within a pixel of the old right edge even for ten-digit scores. */
    assert(coordinate(ink+piece[SCORE_TEXT].start+2)==(widescreen?440:376));
    assert(cell_x[2][0]==(widescreen?440:376));
    assert(cell_x[0][9]+aspect_dx(13)==632);
    assert(cell_x[1][9]+aspect_dx(8)==(widescreen?626:624));
    for(unsigned rate=0;rate<=MAX_STEPS;rate++) {
        game_stats=(GameStats){0};
        cycle_start();
        for(unsigned f=0;game_stats.steps<CYCLE_STEPS;f++) {
            cycle_test(rate?rate:f%9);
            if(game_stats.steps<=32) continue;
            used=effective_size=0;
            cycle_board();
            expand_block(cmd,used);
            assert(effective_size==hud_logical && !pen_valid);
            mode=FULL;
            used=0;
            draw_board(&game);
            assert(used==effective_size && !memcmp(effective,cmd,used));
            mode=FULL_P;
        }
        assert(!cycle.failed && cycle.updates==15 && cycle.starts==1 && cycle.over==1);
    }
    /* Exercise every digit in both sizes and long, multi-cell SETs. */
    const uint32_t values[]={1234567890U,3888888888U,UINT32_MAX,0};
    for(unsigned i=0;i<sizeof values/sizeof *values;i++) {
        game.score=game.high=values[i];
        game.lives=MAX_LIVES;
        used=effective_size=0;
        draw_board(&game);
        expand_block(cmd,used);
        mode=FULL;
        used=sizeof cmd-effective_size;
        draw_board(&game);
        assert(used==sizeof cmd && !memcmp(effective,cmd+used-effective_size,effective_size));
        mode=FULL_P;
        used=0;
        draw_board(&game);
        assert(used==24);
    }
    object_release(1);
    assert(!live && released==OBJ_IDS);
}

static void check_sights(void) {
    /* All headings across wrap and both inclusive/exclusive boundaries. */
    for(int k=0;k<256;k++) {
        Player p={.x=-100,.z=-200},q={.x=p.x+sin_q14(k)/4,.z=p.z+sin_q14(k+64)/4};
        for(int d=-3;d<=3;d++) {
            p.yaw=k+d;
            assert(sight_form(&p,&q)==(d>=-1 && d<=1?RETICLE_TARGET:RETICLE_NORMAL));
            assert(sight_form(&p,NULL)==RETICLE_NORMAL);
        }
    }
    Player p={.x=-8192,.z=-8192,.yaw=32},q={.x=8192,.z=8192};
    assert(sight_form(&p,&q)==RETICLE_TARGET && sight_form(&q,&p)==RETICLE_NORMAL);
    for(int n=52;n<=16384;n*=2) {
        q.x=p.x+n; q.z=p.z+n;
        assert(sight_form(&p,&q)==RETICLE_TARGET);
    }
    for(unsigned rate=0;rate<=6;rate++) {
        player=(Player){0}; game_stats=(GameStats){0}; shot_stats=(ShotStats){0};
        shot=(Projectile){0}; impacts=(ImpactPool){0}; sight_clock=0;
        sight_start();
        for(unsigned f=0;game_stats.steps<SIGHT_STEPS;f++)
            sight_run(rate?rate:f%9);
        assert(!sight_test.failed && sight_test.hidden==61 && sight_test.phases==8);
        assert(sight_test.changes==4 && sight_test.normal==130 && sight_test.target==145);
        assert(!shot_busy(&shot) && !impacts.live && sight_visible());
    }
    mode=FULL_P;
    assert(object_init());
    for(unsigned form=RETICLE_NORMAL;form<=PLAYER_DESTROYED_OVERLAY;form++) {
        for(unsigned m=0;m<2;m++) {
            mode=m?FULL_P:FULL;
            unsigned len=form==PLAYER_DESTROYED_OVERLAY?240:96,n=m?6:len;
            used=sizeof cmd-n; lines=0; pen_valid=1;
            assert(draw_sight(form)==n && used==sizeof cmd && !pen_valid);
            assert(lines==(form==PLAYER_DESTROYED_OVERLAY?31:form==RETICLE_NORMAL?12:10));
            if(m) {
                effective_size=0;
                expand_block(cmd+used-n,n);
                assert(effective_size==len && !memcmp(effective,resident,len));
            } else {
                memcpy(resident,cmd+used-n,n);
                assert(resident[0]==25 && resident[1]==4);
                int left=640,right=0,top=480,bottom=0;
                for(unsigned j=0;j<len;j+=6) {
                    int x=coordinate(resident+j+2),y=coordinate(resident+j+4);
                    assert(x<640 && y<480);
                    if(x<left) left=x;
                    if(x>right) right=x;
                    if(y<top) top=y;
                    if(y>bottom) bottom=y;
                }
                if(form==PLAYER_DESTROYED_OVERLAY)
                    assert(!left && right==639 && !top && bottom==479);
                else {
                    int half=widescreen?35:46;
                    assert(left==320-half && right==320+half && top==136 && bottom==344);
                }
            }
        }
    }
    object_release(1);
    assert(!live && released==OBJ_IDS);
}

#include "benchmark.inc"
int main(int argc,char **argv) {
    av_vdp_init(&transport); /* isolated renderer cases bypass run() */
    if(argc==3) {
        option=argv[2];
        if(strcmp(option,"--aspect=4:3") && strcmp(option,"--aspect=16:9")) {
            assert(launch()==1 && !frame && !object_inits);
            return 0;
        }
        widescreen=!strcmp(option,"--aspect=16:9");
    }
    /* Standalone page cases bypass run() and hud_compile(). */
    assert(av_display_init(&display,widescreen?AV_ASPECT_16_9:AV_ASPECT_4_3));
    if(argc>1) {
        if(!strncmp(argv[1],"bench-",6)) check_bench(argv[1]+6);
        else if(!strncmp(argv[1],"arcade-",7)) check_arcade(argv[1]+7);
        else if(!strcmp(argv[1],"auto-replay")) auto_replay();
        else if(!strncmp(argv[1],"wld-",4)) check_world(argv[1]+4);
        else if(!strncmp(argv[1],"sup-",4)) check_super(argv[1]+4);
        else if(!strncmp(argv[1],"msl-",4)) check_missile(argv[1]+4);
        else if(!strncmp(argv[1],"ufo-",4)) check_saucer(argv[1]+4);
        else if(!strncmp(argv[1],"sky-",4)) check_panorama(argv[1]+4);
        else if(!strncmp(argv[1],"sound-",6)) check_sound(argv[1]+6);
        else if(!strcmp(argv[1],"radar-p")) check_radar_pair(1,0);
        else if(!strcmp(argv[1],"radar-r")) check_radar_pair(0,0);
        else if(!strcmp(argv[1],"radar-reverse")) check_radar_pair(1,1);
        else if(!strcmp(argv[1],"radar-unit")) check_radar();
        else if(!strcmp(argv[1],"radar-table")) print_radar_table();
        else if(!strcmp(argv[1],"radar-size")) check_radar_size();
        else if(!strcmp(argv[1],"radar-busy")) {
            length[RADAR_INDEX+PREFIX_INK]=9;
            check_radar_pair(0,0);
        }
        else if(!strcmp(argv[1],"title-p")) {
            check_menu(1);
            assert(notes[0]==1 && !notes[2]);
        }
        else if(!strcmp(argv[1],"title-r")) check_menu(2);
        else if(!strcmp(argv[1],"title-busy")) check_menu(3);
        else if(!strcmp(argv[1],"matrix")) check_variants();
        else if(!strcmp(argv[1],"fences")) check_fences();
        else if(!strcmp(argv[1],"deadline-send")) check_deadline(1);
        else if(!strcmp(argv[1],"deadline-gate")) check_deadline(0);
        else if(!strcmp(argv[1],"pixel-frame")) check_point_failure(0);
        else if(!strcmp(argv[1],"pixel-init")) check_point_failure(1);
        else if(!strcmp(argv[1],"pixel-title")) check_point_failure(2);
        else if(!strcmp(argv[1],"pixel-release")) check_point_failure(3);
        else if(!strcmp(argv[1],"pixel-play")) check_point_play();
        else if(!strcmp(argv[1],"claim-timeout")) check_claim_timeout();
        else if(!strcmp(argv[1],"missing")) check_failure(MISSING);
        else if(!strcmp(argv[1],"wrong")) check_failure(WRONG);
        else if(!strcmp(argv[1],"late")) check_failure(LATE);
        else if(!strcmp(argv[1],"stopped")) check_failure(STOPPED);
        else if(!strcmp(argv[1],"auto")) check_auto(AUTO_ALL);
        else if(!strcmp(argv[1],"auto-warm")) check_auto(AUTO_ESC_WARM);
        else if(!strcmp(argv[1],"auto-esc")) check_auto(AUTO_ESC_MEASURE);
        else if(!strcmp(argv[1],"auto-timeout")) check_auto(AUTO_TIMEOUT);
        else if(!strcmp(argv[1],"auto-busy")) check_auto(AUTO_BUSY);
        else if(!strcmp(argv[1],"d-stream")) check_stream();
        else if(!strcmp(argv[1],"d-mid")) check_deferred(NORMAL);
        else if(!strcmp(argv[1],"d-multi")) { multi=1; check_deferred(NORMAL); }
        else if(!strcmp(argv[1],"d-multi-fail")) { multi=1; check_deferred(MISSING); }
        else if(!strcmp(argv[1],"d-missing")) check_deferred(MISSING);
        else if(!strcmp(argv[1],"d-wrong")) check_deferred(WRONG);
        else if(!strcmp(argv[1],"d-late")) check_deferred(LATE);
        else if(!strcmp(argv[1],"objects")) check_objects(OBJ_ALL);
        else if(!strcmp(argv[1],"objects-single")) check_objects(OBJ_SINGLE);
        else if(!strcmp(argv[1],"objects-esc")) check_objects(OBJ_ESC);
        else if(!strcmp(argv[1],"objects-warm")) check_objects(OBJ_WARM);
        else if(!strcmp(argv[1],"objects-busy")) check_objects(OBJ_BUSY);
        else if(!strcmp(argv[1],"objects-short")) check_objects(OBJ_SHORT);
        else if(!strcmp(argv[1],"objects-timeout")) check_objects(OBJ_TIMEOUT);
        else if(!strcmp(argv[1],"hybrid")) check_hybrid(H_ALL);
        else if(!strcmp(argv[1],"start")) check_hybrid(H_START);
        else if(!strcmp(argv[1],"start-fallback")) check_hybrid(H_FALLBACK);
        else if(!strcmp(argv[1],"hybrid-esc")) check_hybrid(H_ESC);
        else if(!strcmp(argv[1],"hybrid-timeout")) check_hybrid(H_TIMEOUT);
        else if(!strcmp(argv[1],"hybrid-busy")) check_hybrid(H_BUSY);
        else if(!strcmp(argv[1],"hybrid-drive")) check_hybrid(H_DRIVE);
        else if(!strcmp(argv[1],"hybrid-scenes")) check_scenes();
        else if(!strcmp(argv[1],"play")) check_play(H_PLAY);
        else if(!strcmp(argv[1],"drive-p")) check_play(H_TRIAL);
        else if(!strcmp(argv[1],"drive-r")) check_play(H_TRIAL_R);
        else if(!strcmp(argv[1],"drive-a")) check_play(H_TRIAL_A);
        else if(!strcmp(argv[1],"drive-b")) check_play(H_TRIAL_B);
        else if(!strcmp(argv[1],"drive-esc")) check_play(H_TRIAL_ESC);
        else if(!strcmp(argv[1],"fire-p")) check_fire(F_P);
        else if(!strcmp(argv[1],"fire-r")) check_fire(F_R);
        else if(!strcmp(argv[1],"fire-esc")) check_fire(F_ESC);
        else if(!strcmp(argv[1],"fire-controls")) check_fire(F_INPUT);
        else if(!strcmp(argv[1],"fire-render")) check_shot_render();
        else if(!strcmp(argv[1],"impact-render")) check_star();
        else if(!strcmp(argv[1],"tank-p")) check_tank_run(J_P);
        else if(!strcmp(argv[1],"ai-p")) check_tank_run(L_P);
        else if(!strcmp(argv[1],"aim-p")) check_tank_run(AIM_P);
        else if(!strcmp(argv[1],"duel-p")) check_tank_run(M_P);
        else if(!strcmp(argv[1],"duel-r")) check_tank_run(M_R);
        else if(!strcmp(argv[1],"cycle-p")) check_tank_run(I_P);
        else if(!strcmp(argv[1],"cycle-r")) check_tank_run(I_R);
        else if(!strcmp(argv[1],"cycle-controls")) check_tank_run(I_KEYS);
        else if(!strcmp(argv[1],"cycle-unit")) check_cycle();
        else if(!strcmp(argv[1],"scores-p")) check_tank_run(Z_P);
        else if(!strcmp(argv[1],"scores-r")) check_tank_run(Z_R);
        else if(!strcmp(argv[1],"scores-busy")) check_tank_run(Z_BUSY);
        else if(!strcmp(argv[1],"scores-files")) check_storage();
        else if(!strcmp(argv[1],"text-programs")) check_text_programs();
        else if(!strcmp(argv[1],"chart-p") || !strcmp(argv[1],"chart-r")) {
            int resident=!strcmp(argv[1],"chart-p");
            script=".xq";
            hybrid=H_SCENES;
            assert(!(resident?launch():run(FULL,ACK_GP,START_TITLE)));
            assert(!live && score_frames==2 && menu_sync==1 && released==(resident?OBJ_IDS+1:0));
        }
        else if(!strcmp(argv[1],"debris")) check_debris();
        else if(!strcmp(argv[1],"duel-controls")) check_tank_run(M_KEYS);
        else if(!strcmp(argv[1],"aim-unit")) check_sights();
        else if(!strcmp(argv[1],"aim-r")) check_tank_run(AIM_R);
        else if(!strcmp(argv[1],"ai-r")) check_tank_run(L_R);
        else if(!strcmp(argv[1],"ai-esc")) check_tank_run(L_ESC);
        else if(!strcmp(argv[1],"low-p")) check_tank_run(K_P);
        else if(!strcmp(argv[1],"low-r")) check_tank_run(K_R);
        else if(!strcmp(argv[1],"low-render")) check_low_render();
        else if(!strcmp(argv[1],"tank-r")) check_tank_run(J_R);
        else if(!strcmp(argv[1],"tank-esc")) check_tank_run(J_ESC);
        else if(!strcmp(argv[1],"tank-controls")) check_tank_run(J_CONTROLS);
        else if(!strcmp(argv[1],"tank-render")) check_tank_render();
        else if(!strcmp(argv[1],"tank-programs")) check_tank_programs();
        else assert(0);
        assert(!mode_step);
        return 0;
    }
    /* Each read advances by one VBlank. FULL stops at the first whole frame
     * >=1200 ticks, CPU and VDP stop on mode change. */
    const uint32_t expected[][PARTS]={
        {120,240,120,240,120,120,120,20,120},
        {24,24,0,6,2,2,46,2,24},
        {4,8,4,8,4,4,4,0,4},
        {118,236,118,236,118,118,118,20,118}
    };
    int result=benchmark();
    assert(!result && flips==64+1+3+64+1+1+13+1+1);
    assert(saw_buf_hud && calls==66 && clears==6 && writes==3 && probes==6);
    assert(uploads==3 && upload_ticks==3*1202);
    assert(upload_bytes==3*51+2*ref_bytes()+replay_size);
    const Balance *ref=windows[ACK_FLUSH];
    assert(ref[0].frames==60 && ref[0].ticks==1220);
    assert(ref[1].frames==12 && ref[1].ticks==130);
    assert(ref[2].frames==2 && ref[2].ticks==40);
    assert(ref[0].reports==10 && ref[1].reports==1 && !ref[2].reports);
    /* Two warm-up frames shift the first report inside the window. */
    assert(ref[3].frames==59 && ref[3].ticks==1200 && ref[3].reports==10);
    for(unsigned m=0;m<=VDP_BUF;m++) {
        check_window(ACK_FLUSH,m);
        assert(!memcmp(expected[m],ref[m].part,sizeof ref[m].part));
    }
    /* A foreign empty buffer rejects CREATE; a nonempty one must not even
     * see CREATE. Neither may be cleared, appended to or executed. */
    foreign=2;
    assert(!buffer_upload() && probes==8);
    buffer_busy=mode=replay_size=0;
    memset(windows,0,sizeof windows);
    foreign=1;
    result=benchmark();
    assert(!result && buffer_busy && mode==VDP_UART && probes==9);
    assert(clears==6 && writes==3 && calls==66);
    return 0;
}
