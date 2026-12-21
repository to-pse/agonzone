/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Fixed voices: motors, shell, explosion, bump/block, ping/alarm/bonus,
 * saucer flight/disintegration and missile buzz/crash. */
#include "sound_motor.inc"
enum { FLIGHT=9, DISINT=10, BUZZ=11, CRASH=13, VOICES=14 };
enum { BLAST_COUNTER=76, SHOT_GATE=50 };

#ifndef AGONZONE_RELEASE_BUILD
static unsigned sound_init_size(void) {
    return options.benchmark==MOTOR_PAIR?56:692;
}
#endif

static struct {
    uint8_t tried,ready,channels;
    unsigned bytes;
    uint32_t ticks;
} sound_setup;
static SoundEvents sound_events;
static struct {
    uint32_t motor_time,contact_time,loss_time,message_time;
    uint8_t running,level,contact,loss,message,disc,buzz,crash;
} sound;
/* Start (20) or tune (14), 2 retriggers (30), 3 replacements (60),
 * plus at most 25 for buzz <-> noise. */
static uint8_t sound_wire[144];

static unsigned sound_idle_all(void) {
    uint8_t *p=sound_wire;
    for(unsigned k=0;k<sound_setup.channels;k++) p=audio_idle(p,k);
    memset(&sound,0,sizeof sound);
    sound_events=(SoundEvents){0};
    return p-sound_wire;
}

static void sound_stop(void) {
    unsigned n=sound_idle_all();
    if(n) mos_puts((const char *)sound_wire,n,0);
}

/* Also safe after partial init or a failed GP: no requests/waits here. */
static void sound_release(void) {
    sound_stop();
    while(sound_setup.channels) audio_unbind(--sound_setup.channels);
}

static int sound_init(void) {
    /* Local rates only, after waveform attachment and before first PLAY. */
    static const uint8_t low[]={AUDIO_HEAD(BUZZ,13),AUDIO_LE(16311)};
    static const uint8_t high[]={AUDIO_HEAD(BUZZ+1,13),AUDIO_LE(16403)};
    static const uint8_t crash[]={AUDIO_HEAD(CRASH,6),1,AUDIO_LE(3),AUDIO_LE(144),30,AUDIO_LE(300)};
    /* Simple noise ignores pitch. Shape a short crack and a quieter tail.
     * VIC noise uses a counter, not Hz. The local rate gives 9 internal
     * steps per output sample; counter 76 advances the LFSR every 52. */
    static const uint8_t shot_noise[]={AUDIO_HEAD(2,6),1,AUDIO_LE(2),AUDIO_LE(48),26,AUDIO_LE(500-SHOT_GATE)};
    static const uint8_t blast_rate[]={AUDIO_HEAD(3,13),AUDIO_LE(61440)};
    static const uint8_t blast_noise[]={AUDIO_HEAD(3,6),1,AUDIO_LE(3),AUDIO_LE(96),56,AUDIO_LE(450)};
    static const uint8_t spring[]={AUDIO_HEAD(4,6),1,AUDIO_LE(2),AUDIO_LE(144),23,AUDIO_LE(310)};
    static const uint8_t bounce[]={AUDIO_HEAD(4,7),1,10,0,4,0,
        AUDIO_LE(10),6,0,AUDIO_LE(-7),12,0,AUDIO_LE(6),12,0,AUDIO_LE(-6),12,0,
        AUDIO_LE(5),12,0,AUDIO_LE(-4),12,0,AUDIO_LE(3),12,0,AUDIO_LE(-2),12,0,
        AUDIO_LE(1),12,0,AUDIO_LE(-1),12,0};
    static const uint8_t pulse[]={AUDIO_HEAD(5,14),0,48};
    static const uint8_t warning[]={AUDIO_HEAD(7,7),1,3,1,8,0,7,0,8,0,9,0,8,0,13,0,8,0};
#define RAMP(v) AUDIO_LE(v),4,0
    static const uint8_t flight[]={AUDIO_HEAD(FLIGHT,7),1,8,1,4,0,
        RAMP(15),RAMP(19),RAMP(27),RAMP(40),RAMP(-40),RAMP(-27),RAMP(-19),RAMP(-15)};
#undef RAMP
    /* One falling sawtooth sweep. Cover the entire 180 + 280 ms note,
     * including release, without wrapping back to the attack pitch. */
    static const uint8_t disint[]={AUDIO_HEAD(DISINT,7),1,8,0,4,0,
        AUDIO_LE(-105),8,0,AUDIO_LE(-65),8,0,AUDIO_LE(-36),10,0,AUDIO_LE(-17),12,0,
        AUDIO_LE(-8),14,0,AUDIO_LE(-4),16,0,AUDIO_LE(-2),24,0,AUDIO_LE(-1),24,0};
    static const uint8_t tail[]={AUDIO_HEAD(DISINT,6),1,AUDIO_LE(3),AUDIO_LE(105),68,AUDIO_LE(280)};
#define LEVEL(v) v,0,0,v,130,0
    static const uint8_t bonus[]={AUDIO_HEAD(8,6),2,14,LEVEL(127),LEVEL(0),LEVEL(127),
        LEVEL(0),LEVEL(127),LEVEL(0),LEVEL(127),0,0};
#undef LEVEL
    if(options.mute) return 0;
    if(sound_setup.tried) return sound_setup.ready;
    sound_setup.tried=1;
    uint32_t start=getsysvar_time();
#ifndef AGONZONE_RELEASE_BUILD
    int motors=options.benchmark==MOTOR_PAIR;
#else
    const int motors=0;
#endif
    for(unsigned k=0;k<(motors?2:VOICES);k++) {
        unsigned type=k<2?1:(k==2 || k==CRASH)?4:k==3?5:k==DISINT?2:0;
        if(!audio_channel(k,type,&sound_setup.channels,&sound_setup.bytes)) goto fail;
    }
#define CONFIG(a) audio_config(a,sizeof a,&sound_setup.bytes)
    if(!motors) {
        if(!CONFIG(shot_noise) || !CONFIG(blast_rate) || !CONFIG(blast_noise)) goto fail;
        if(!CONFIG(spring) || !CONFIG(bounce) || !CONFIG(pulse) || !CONFIG(warning) ||
           !CONFIG(bonus) || !CONFIG(flight) || !CONFIG(disint) || !CONFIG(tail) ||
           !CONFIG(low) || !CONFIG(high) || !CONFIG(crash)) goto fail;
    }
#undef CONFIG
    sound_setup.ready=1;
    sound_setup.ticks=getsysvar_time()-start;
    return 1;
fail:
    sound_setup.ticks=getsysvar_time()-start;
    sound_release();
    return 0;
}

/* Only ever retune a running generator. 12 MOS ticks = 100 ms. */
static uint8_t *sound_motor(uint8_t *p,uint32_t now,int rev,int fast_start) {
    if(!sound.running) {
        sound.running=1;
        sound.motor_time=now;
        sound.level=fast_start?255:0;
        p=audio_note(p,0,12,motor_hz[sound.level][0],65535);
        return audio_note(p,1,10,motor_hz[sound.level][1],65535);
    }
    unsigned prev=sound.level;
    unsigned left=rev?255-prev:prev;
    if(!left || now-sound.motor_time<12) return p;
    unsigned delta=(!rev && left>79)?(43*left+50)/100:(left+5)/10;
    if(!delta) delta=1;
    sound.level=rev?prev+delta:prev-delta;
    sound.motor_time=now;
    for(unsigned k=0;k<2;k++)
        if(motor_hz[prev][k]!=motor_hz[sound.level][k])
            p=audio_tune(p,k,motor_hz[sound.level][k]);
    return p;
}

static uint8_t *sound_trigger(uint8_t *p,unsigned k,unsigned level,unsigned hz,unsigned ms) {
    return audio_note(audio_idle(p,k),k,level,hz,ms);
}

/* One winner per group. Explicitly silence the previous physical channel
 * on a group change, even if its nominal end has already passed. */
static uint8_t *sound_effects(uint8_t *p,uint32_t now,unsigned bits,int blocked) {
    if(bits&(S_FIRE|S_HOSTILE))
        p=sound_trigger(p,2,bits&S_FIRE?28:10,0,SHOT_GATE);
    if(sound.loss && now-sound.loss_time>=124) sound.loss=0;
    if(bits&S_LOSS) {
        sound.loss=1;
        sound.loss_time=now;
        p=sound_trigger(p,3,40,BLAST_COUNTER,1032);
    } else if(!sound.loss && (bits&(S_COVER|S_KILL)))
        p=sound_trigger(p,3,15,BLAST_COUNTER,451);
    if(bits&S_BUMP) {
        if(sound.contact==5) p=audio_idle(p,5);
        sound.contact=4;
        sound.contact_time=now;
        p=sound_trigger(p,4,18,140,153);
    } else if(blocked && (!sound.contact ||
              now-sound.contact_time>=(sound.contact==4?56:16))) {
        if(sound.contact==4) p=audio_idle(p,4);
        sound.contact=5;
        sound.contact_time=now;
        p=sound_trigger(p,5,4,212,65);
    }
    unsigned msg=bits&S_BONUS?8:bits&S_ALARM?7:bits&S_PING?6:0;
    if(msg) {
        unsigned old=sound.message;
        if(msg<old && now-sound.message_time<(old==8?110:70)) return p;
        if(old && old!=msg) p=audio_idle(p,old);
        sound.message=msg;
        sound.message_time=now;
        if(msg==8) p=sound_trigger(p,8,10,1588,910);
        else if(msg==7) p=sound_trigger(p,7,12,415,576);
        else p=sound_trigger(p,6,12,750,65);
    }
    return p;
}

static uint8_t *sound_disc(uint8_t *p,int hit,int flying) {
    if(hit) {
        if(sound.disc==FLIGHT) p=audio_idle(p,FLIGHT);
        sound.disc=DISINT;
        return sound_trigger(p,DISINT,20,2400,180);
    }
    if(flying && sound.disc!=FLIGHT) {
        if(sound.disc==DISINT) p=audio_idle(p,DISINT);
        sound.disc=FLIGHT;
        return audio_note(p,FLIGHT,4,415,65535);
    }
    if(!flying && sound.disc==FLIGHT) {
        sound.disc=0;
        return audio_idle(p,FLIGHT);
    }
    return p;
}

static unsigned missile_level(void) {
    if(!enemy.mode || enemy.kind!=MISSILE) return 0;
    int d=ground_distance(enemy.body.x-player.x,enemy.body.z-player.z);
    return d>=1920?0:(16-(d>>7))/2;
}

static uint8_t *sound_missile(uint8_t *p,unsigned level,unsigned effect) {
    if(sound.crash && level) {
        p=audio_idle(p,CRASH);
        sound.crash=0;
    }
    if(level!=sound.buzz) {
        for(unsigned k=BUZZ;k<CRASH;k++) {
            if(!level) p=audio_idle(p,k);
            else if(!sound.buzz) p=audio_note(p,k,level,k==BUZZ?105:106,65535);
            else {
                uint8_t volume[]={AUDIO_HEAD(k,2),level};
                memcpy(p,volume,sizeof volume);
                p+=sizeof volume;
            }
        }
        sound.buzz=level;
    }
    if(effect) {
        sound.crash=1;
        p=sound_trigger(p,CRASH,15,0,effect&S_RAM?732:151);
    }
    return p;
}

static unsigned sound_frame(uint32_t now) {
    uint8_t *p=sound_motor(sound_wire,now,sound_events.rev,0);
    unsigned bits=sound_events.events;
    unsigned effect=bits&S_LOSS?0:bits&(S_RAM|S_MISSILE);
    if(effect) bits&=~(S_COVER|S_KILL);
    p=sound_effects(p,now,bits,sound_events.blocked);
    p=sound_disc(p,bits&S_DISINT,disc_frame.edges && saucer.state==SAUCER_FLY);
    if(sound.loss) effect=0;
    if(effect&S_RAM) { sound.loss=1; sound.loss_time=now; }
    p=sound_missile(p,effect?0:missile_level(),effect);
    sound_events.events=0;
    return p-sound_wire;
}
