/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Fixed voices: motors, shell, explosion, bump/block, ping/alarm/bonus,
 * saucer flight/disintegration and missile buzz/crash. */
#include "sound_motor.inc"
enum { FLIGHT=9, DISINT=10, BUZZ=11, CRASH=13, VOICES=14 };
enum { BLAST_COUNTER=76, SHOT_GATE=50, SHOT_VOLUME=28 };

#ifndef AGONZONE_RELEASE_BUILD
static unsigned sound_init_size(void) {
    return options.benchmark==MOTOR_PAIR?56:692;
}
#endif

static struct {
    uint8_t tried,ready;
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
static av_audio_external audio;
static av_audio_voice voices[VOICES];

static void sound_reset(void) {
    memset(&sound,0,sizeof sound);
    sound_events=(SoundEvents){0};
}

/* A failed append must never result in a partial frame on the wire. */
static void sound_check(bool ok) {
    if(!ok && !sync_error) sync_error=AUDIO_ERROR;
}

static void sound_send(void) {
    if(!sync_error) sound_check(av_audio_external_send(&audio));
}

static unsigned sound_idle_all(void) {
    sound_reset();
    if(!audio.state.owned) return 0;
    sound_check(av_audio_external_idle_all(&audio));
    return audio.state.used;
}

static void sound_stop(void) {
    if(sound_idle_all()) sound_send();
}

/* Also safe after partial init or a failed GP: no requests/waits here. */
static void sound_release(void) {
    sound_reset();
    sound_check(av_audio_external_release(&audio));
}

#ifndef AGONZONE_RELEASE_BUILD
static int audio_stopped(void) {
    if(sync_error || !av_audio_external_barrier(&audio)) return 0;
    for(unsigned k=0;k<audio.state.owned;k++)
        if(!av_audio_external_query_status(&audio,k) || (audio.reply&7)) return 0;
    return 1;
}
#endif

static int sound_init(void) {
    /* Local rates only, after waveform attachment and before first PLAY. */
    static const uint8_t low[]={AV_AUDIO_HEADER(BUZZ,13),AV_AUDIO_LE(16311)};
    static const uint8_t high[]={AV_AUDIO_HEADER(BUZZ+1,13),AV_AUDIO_LE(16403)};
    static const uint8_t crash[]={AV_AUDIO_ADSR(CRASH,3,144,30,300)};
    /* Simple noise ignores pitch. Shape a short crack and a quieter tail.
     * VIC noise uses a counter, not Hz. The local rate gives 9 internal
     * steps per output sample; counter 76 advances the LFSR every 52. */
    static const uint8_t shot_noise[]={AV_AUDIO_ADSR(2,2,48,26,500-SHOT_GATE)};
    static const uint8_t blast_rate[]={AV_AUDIO_HEADER(3,13),AV_AUDIO_LE(61440)};
    static const uint8_t blast_noise[]={AV_AUDIO_ADSR(3,3,96,56,450)};
    static const uint8_t spring[]={AV_AUDIO_ADSR(4,2,144,23,310)};
    static const uint8_t bounce[]={AV_AUDIO_HEADER(4,7),1,10,0,4,0,
        AV_AUDIO_LE(10),6,0,AV_AUDIO_LE(-7),12,0,AV_AUDIO_LE(6),12,0,AV_AUDIO_LE(-6),12,0,
        AV_AUDIO_LE(5),12,0,AV_AUDIO_LE(-4),12,0,AV_AUDIO_LE(3),12,0,AV_AUDIO_LE(-2),12,0,
        AV_AUDIO_LE(1),12,0,AV_AUDIO_LE(-1),12,0};
    static const uint8_t pulse[]={AV_AUDIO_HEADER(5,14),0,48};
    static const uint8_t warning[]={AV_AUDIO_HEADER(7,7),1,3,1,8,0,7,0,8,0,9,0,8,0,13,0,8,0};
#define RAMP(v) AV_AUDIO_LE(v),4,0
    static const uint8_t flight[]={AV_AUDIO_HEADER(FLIGHT,7),1,8,1,4,0,
        RAMP(15),RAMP(19),RAMP(27),RAMP(40),RAMP(-40),RAMP(-27),RAMP(-19),RAMP(-15)};
#undef RAMP
    /* One falling sawtooth sweep. Cover the entire 180 + 280 ms note,
     * including release, without wrapping back to the attack pitch. */
    static const uint8_t disint[]={AV_AUDIO_HEADER(DISINT,7),1,8,0,4,0,
        AV_AUDIO_LE(-105),8,0,AV_AUDIO_LE(-65),8,0,AV_AUDIO_LE(-36),10,0,AV_AUDIO_LE(-17),12,0,
        AV_AUDIO_LE(-8),14,0,AV_AUDIO_LE(-4),16,0,AV_AUDIO_LE(-2),24,0,AV_AUDIO_LE(-1),24,0};
    static const uint8_t tail[]={AV_AUDIO_ADSR(DISINT,3,105,68,280)};
#define LEVEL(v) v,0,0,v,130,0
    static const uint8_t bonus[]={AV_AUDIO_HEADER(8,6),2,14,LEVEL(127),LEVEL(0),LEVEL(127),
        LEVEL(0),LEVEL(127),LEVEL(0),LEVEL(127),0,0};
#undef LEVEL
    if(options.mute) return 0;
    if(sound_setup.tried) return sound_setup.ready;
    sound_setup.tried=1;
    uint32_t start=av_vdp_now();
#ifndef AGONZONE_RELEASE_BUILD
    int motors=options.benchmark==MOTOR_PAIR;
#else
    const int motors=0;
#endif
    unsigned count=motors?2:VOICES;
    for(unsigned k=0;k<count;k++) {
        voices[k].channel=k;
        voices[k].wave=k<2?AV_AUDIO_TRIANGLE:(k==2 || k==CRASH)?AV_AUDIO_NOISE:
                       k==3?AV_AUDIO_VIC_NOISE:k==DISINT?AV_AUDIO_SAW:AV_AUDIO_SQUARE;
    }
    if(!av_audio_external_init(&audio,&transport,voices,count,sound_wire,sizeof sound_wire)) goto fail;
#define CONFIG(a) av_audio_external_config(&audio,a,sizeof a)
    if(!motors) {
        if(!CONFIG(shot_noise) || !CONFIG(blast_rate) || !CONFIG(blast_noise)) goto fail;
        if(!CONFIG(spring) || !CONFIG(bounce) || !CONFIG(pulse) || !CONFIG(warning) ||
           !CONFIG(bonus) || !CONFIG(flight) || !CONFIG(disint) || !CONFIG(tail) ||
           !CONFIG(low) || !CONFIG(high) || !CONFIG(crash)) goto fail;
    }
#undef CONFIG
    sound_setup.ready=1;
    sound_setup.ticks=av_vdp_now()-start;
    return 1;
fail:
    sound_setup.ticks=av_vdp_now()-start;
    sound_release();
    return 0;
}

/* Only ever retune a running generator. 12 MOS ticks = 100 ms. */
static void sound_motor(uint32_t now,int rev,int fast_start) {
    if(!sound.running) {
        sound.running=1;
        sound.motor_time=now;
        sound.level=fast_start?255:0;
        sound_check(av_audio_external_play(&audio,0,12,motor_hz[sound.level][0],AV_AUDIO_FOREVER));
        sound_check(av_audio_external_play(&audio,1,10,motor_hz[sound.level][1],AV_AUDIO_FOREVER));
        return;
    }
    unsigned prev=sound.level;
    unsigned left=rev?255-prev:prev;
    if(!left || now-sound.motor_time<12) return;
    unsigned delta=(!rev && left>79)?(43*left+50)/100:(left+5)/10;
    if(!delta) delta=1;
    sound.level=rev?prev+delta:prev-delta;
    sound.motor_time=now;
    for(unsigned k=0;k<2;k++)
        if(motor_hz[prev][k]!=motor_hz[sound.level][k])
            sound_check(av_audio_external_frequency(&audio,k,motor_hz[sound.level][k]));
}

static void sound_trigger(unsigned k,unsigned level,unsigned hz,unsigned ms) {
    sound_check(av_audio_external_retrigger(&audio,k,level,hz,ms));
}

static void expire_loss(uint32_t now) {
    if(sound.loss && now-sound.loss_time>=124) sound.loss=0;
}

/* One winner per group. Explicitly silence the previous physical channel
 * on a group change, even if its nominal end has already passed. */
static void sound_effects(uint32_t now,unsigned bits,int blocked) {
    if(bits&(S_FIRE|S_HOSTILE))
        sound_trigger(2,bits&S_FIRE?SHOT_VOLUME:10,0,SHOT_GATE);
    expire_loss(now);
    if(bits&S_LOSS) {
        sound.loss=1;
        sound.loss_time=now;
        sound_trigger(3,40,BLAST_COUNTER,1032);
    } else if(!sound.loss && (bits&(S_COVER|S_KILL)))
        sound_trigger(3,15,BLAST_COUNTER,451);
    if(bits&S_BUMP) {
        if(sound.contact==5) sound_check(av_audio_external_idle(&audio,5));
        sound.contact=4;
        sound.contact_time=now;
        sound_trigger(4,18,140,153);
    } else if(blocked && (!sound.contact ||
              now-sound.contact_time>=(sound.contact==4?56:16))) {
        if(sound.contact==4) sound_check(av_audio_external_idle(&audio,4));
        sound.contact=5;
        sound.contact_time=now;
        sound_trigger(5,4,212,65);
    }
    unsigned msg=bits&S_BONUS?8:bits&S_ALARM?7:bits&S_PING?6:0;
    if(msg) {
        unsigned old=sound.message;
        if(msg<old && now-sound.message_time<(old==8?110:70)) return;
        if(old && old!=msg) sound_check(av_audio_external_idle(&audio,old));
        sound.message=msg;
        sound.message_time=now;
        if(msg==8) sound_trigger(8,10,1588,910);
        else if(msg==7) sound_trigger(7,12,415,576);
        else sound_trigger(6,12,750,65);
    }
}

static void sound_disc(int hit,int flying) {
    if(hit) {
        if(sound.disc==FLIGHT) sound_check(av_audio_external_idle(&audio,FLIGHT));
        sound.disc=DISINT;
        sound_trigger(DISINT,20,2400,180);
    } else if(flying && sound.disc!=FLIGHT) {
        if(sound.disc==DISINT) sound_check(av_audio_external_idle(&audio,DISINT));
        sound.disc=FLIGHT;
        sound_check(av_audio_external_play(&audio,FLIGHT,4,415,AV_AUDIO_FOREVER));
    } else if(!flying && sound.disc==FLIGHT) {
        sound.disc=0;
        sound_check(av_audio_external_idle(&audio,FLIGHT));
    }
}

static unsigned missile_level(void) {
    if(!enemy.mode || enemy.kind!=MISSILE) return 0;
    int d=ground_distance(enemy.body.x-player.x,enemy.body.z-player.z);
    return d>=1920?0:(16-(d>>7))/2;
}

static void sound_missile(unsigned level,unsigned effect) {
    if(sound.crash && level) {
        sound_check(av_audio_external_idle(&audio,CRASH));
        sound.crash=0;
    }
    if(level!=sound.buzz) {
        for(unsigned k=BUZZ;k<CRASH;k++) {
            if(!level) sound_check(av_audio_external_idle(&audio,k));
            else if(!sound.buzz)
                sound_check(av_audio_external_play(&audio,k,level,k==BUZZ?105:106,AV_AUDIO_FOREVER));
            else sound_check(av_audio_external_volume(&audio,k,level));
        }
        sound.buzz=level;
    }
    if(effect) {
        sound.crash=1;
        sound_trigger(CRASH,15,0,effect&S_RAM?732:151);
    }
}

static unsigned sound_frame(uint32_t now) {
    sound_motor(now,sound_events.rev,0);
    unsigned bits=sound_events.events;
    unsigned effect=bits&S_LOSS?0:bits&(S_RAM|S_MISSILE);
    if(effect) bits&=~(S_COVER|S_KILL);
    sound_effects(now,bits,sound_events.blocked);
    sound_disc(bits&S_DISINT,disc_frame.edges && saucer.state==SAUCER_FLY);
    if(sound.loss) effect=0;
    if(effect&S_RAM) { sound.loss=1; sound.loss_time=now; }
    sound_missile(effect?0:missile_level(),effect);
    sound_events.events=0;
    return audio.state.used;
}
