/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Parse the actual bytes separately from the geometry and GP models. */
static unsigned setup_wire;
static unsigned audio_blocks,audio_wire;
static unsigned audio_calls,audio_fail,missing_reply,stops,notes[VOICES],running_mask;
static uint8_t status[VOICES],wave[VOICES];

static unsigned word_le(const uint8_t *p) { return p[0]+256u*p[1]; }

static int audio_packet(const uint8_t *p,unsigned n) {
    if(sound_setup.tried && !sound_setup.ready) setup_wire+=n;
    if(n<5 || memcmp(p,"\x17\0\x85",3)) {
        if(n>=9 && !memcmp(p,"\014AGONZONE",9)) return 1;
        if(n==9 && !memcmp(p+6,"\x17\0\xc3",3)) return 1;
        return 0;
    }
    if(!sync_error) assert(!geometry);
    assert(!options.mute);
    audio_blocks++;
    audio_wire+=n;
    if(phase==1) {
        assert(uart_size && !gp_pending && n<=sizeof sound_wire && !sync_error);
        if(recording) wire[variant][mode]+=n;
        if(pair_sound && recording) {
            unsigned r=(pair_index-PAIR_WARM)%64;
            unsigned base=r==24 || r==40?30:r==0 || r==8 || r==12 || r==56?15:0;
            assert((pair_bg || pair_on()) && n>=base);
            if(pair_kind==MISSILE && pair_on()) {
                unsigned i=pair_index-PAIR_WARM;
                unsigned k=r<32?r:63-r;
                unsigned level=(16-(1088-32*k)/128)/2;
                int change=r==7 || r==15 || r==23 || r==31 || r==33 || r==41 || r==49 || r==57;
                assert(n==base+(!i?20:change?12:0));
                for(unsigned j=base;j<n;j+=i?6:10)
                    assert(p[j+3]==(j==base?11:12) && p[j+4]==(i?2:0) && p[j+5]==level);
            } else assert(n==base || (pair_disc && pair_on() && p[base+3]>=9));
            if(pair_bg && base) {
                static uint8_t sounds[PAIR_FRAMES][30];
                unsigned i=pair_index-PAIR_WARM;
                if(!pair_leg) memcpy(sounds[i],p,base);
                else assert(!memcmp(sounds[i],p,base));
            }
            if(base) {
                assert(p[3]==(r==12?3:r==56?6:2) && p[4]==9);
                assert(p[10]==(r==12?15:r==56?12:r==8 || r==40?10:28));
                if(base==30) assert(p[18]==3 && p[25]==(r==24?15:40));
            }
        }
    }
    if(n==5*VOICES && p[4]==9) stops++;
    const uint8_t *end=p+n;
    while(p<end) {
        assert(end-p>=5 && !memcmp(p,"\x17\0\x85",3) && p[3]<VOICES);
        unsigned k=p[3],op=p[4],len=5,reply=1;
        if(options.benchmark==MOTOR_PAIR) assert(k<2);
        switch(op) {
        case 0:
            assert(end-p>=10 && p[5]<=127);
            if(k==2) {
                assert((p[5]==28 || p[5]==10) && wave[k]==4);
                assert(word_le(p+6)==0 && word_le(p+8)==50);
            }
            if(k==3) {
                assert(wave[k]==5 && word_le(p+6)==76);
                assert((p[5]==15 && word_le(p+8)==451) || (p[5]==40 && word_le(p+8)==1032));
            }
            len=10;
            if(status[k]&2) { reply=0; break; }
            status[k]|=word_le(p+8)==65535?7:3;
            running_mask|=1u<<k;
            assert(__builtin_popcount(running_mask)<=9 && (running_mask&0x600)!=0x600);
            assert(!(running_mask&0x2000) || !(running_mask&0x1800));
            if(k==11 || k==12) assert(p[5] && p[5]<=8 && word_le(p+6)==94+k && word_le(p+8)==65535);
            if(k==13) assert(p[5]==15 && (word_le(p+8)==151 || word_le(p+8)==732));
            if(k==9) assert(p[5]==4 && word_le(p+6)==415 && word_le(p+8)==65535);
            if(k==10) assert(wave[k]==2 && p[5]==20 && word_le(p+6)==2400 && word_le(p+8)==180);
            notes[k]++;
            break;
        case 1: reply=status[k]; break;
        case 2: assert((k==11 || k==12) && status[k]==7 && p[5] && p[5]<=8); len=6; break;
        case 13:
            if(k==3) {
                assert(wave[k]==5 && !status[k] && word_le(p+5)==61440);
                len=7;
                break;
            }
            assert((k==11 || k==12) && !wave[k] && !status[k]);
            assert(word_le(p+5)==(k==11?16311:16403));
            len=7;
            break;
        case 3: assert(k<2 && status[k]==7); len=7; break;
        case 4:
            wave[k]=p[5];
            len=6;
            if((k==2 || k==3) && wave[k]) assert(wave[k]==k+2);
            else assert(!wave[k] || (wave[k]==1 && k<2) || (k==10 && wave[k]==2) || (k==13 && wave[k]==4));
            break;
        case 6:
            len=p[5]==2?51:p[5]==1?13:6;
            if(k==2 && p[5]) {
                assert(wave[k]==4 && p[5]==1 && word_le(p+6)==2);
                assert(word_le(p+8)==48 && p[10]==26 && word_le(p+11)==450);
            }
            if(k==3 && p[5]) {
                assert(p[5]==1 && word_le(p+6)==3 && word_le(p+11)==450);
                assert(word_le(p+8)==96 && p[10]==56);
            }
            if(k==10 && p[5]) {
                assert(p[5]==1 && word_le(p+6)==3 && word_le(p+8)==105);
                assert(p[10]==68 && word_le(p+11)==280);
            }
            if(k==13 && p[5]) assert(wave[k]==4 && !memcmp(p+5,"\1\3\0\220\0\36\54\1",8));
            if(p[5]==2) {
                assert(k==8 && p[6]==14 && !p[49] && !p[50]);
                for(unsigned j=0;j<14;j++)
                    assert(p[7+3*j]==(j&2?0:127) && word_le(p+8+3*j)==(j&1?130:0));
            }
            status[k]=(status[k]&~8)|(p[5]?8:0);
            break;
        case 7:
            len=p[5]?10+4*p[6]:6;
            if(p[5] && k==10) {
                const int target[]={1560,1040,680,476,364,300,252,228};
                int hz=2400;
                unsigned ms=0;
                assert(p[5]==1 && len==42 && !p[7] && word_le(p+8)==4);
                for(unsigned j=0;j<p[6];j++) {
                    int steps=word_le(p+12+4*j);
                    hz+=(int16_t)word_le(p+10+4*j)*steps;
                    ms+=4*steps;
                    assert(hz==target[j]);
                }
                assert(ms>=180+280);
            } else if(p[5] && k>=9) {
                assert(k==9 && p[7]==1 && word_le(p+8)==4 && len==42);
                int hz=415;
                for(unsigned j=0;j<p[6];j++) {
                    assert(word_le(p+12+4*j)==4);
                    hz+=(int16_t)word_le(p+10+4*j)*4;
                    if(j==3) assert(hz==819);
                }
                assert(hz==415);
            } else if(p[5]) assert((k==4 && len==50 && word_le(p+14)==65529) ||
                            (k==7 && len==22 && p[7]==1 && word_le(p+8)==8));
            status[k]=(status[k]&~16)|(p[5]?16:0);
            break;
        case 8: break;
        case 9:
            status[k]&=~7;
            running_mask&=~(1u<<k);
            break;
        case 14: assert(k==5 && !p[5] && p[6]==48); len=7; break;
        default: assert(0);
        }
        assert(end-p>=(int)len);
        if(++audio_calls!=missing_reply) {
            mos.system.audioChannel=k;
            mos.system.audioSuccess=audio_calls==audio_fail?0:reply;
            vars[sysvar_vdp_pflags]|=vdp_pflag_audio;
        }
        p+=len;
    }
    return 1;
}

static void check_audio_clean(void) {
    assert(!running_mask && !audio.state.owned && !audio.state.used && !audio.state.vdp);
    for(unsigned k=0;k<VOICES;k++) assert(!status[k] && !wave[k]);
}

/* Isolated event fixtures bypass the frame loop's TX window. */
static unsigned emit_sound_frame(uint32_t now) {
    unsigned n=sound_frame(now);
    if(n) sound_send();
    assert(!sync_error && !audio.state.used);
    return n;
}

static void check_sound(const char *test) {
    if(!strcmp(test,"boundary")) {
        options.benchmark=MOTOR_PAIR;
        assert(sound_init() && audio.state.owned==2 && audio.setup_bytes==56);
        assert(audio_calls==10 && audio_blocks==10 && audio_wire==56 && time_samples==12);
        sound_motor(0,1,1);
        assert(audio.state.used==20);
        sound_send();
        pair_leg=1;
        assert(audio.needs_barrier && !pair_motors());
        variant=ACK_ASYNC;
        immediate_echo=1;
        phase=2;
        frame_fence(clock_ticks);
        unsigned calls=audio_calls, samples=time_samples, blocks=audio_blocks, bytes=audio_wire;
        assert(gp_pending && !av_audio_external_send(&audio) && !av_audio_external_release(&audio));
        assert(audio.state.owned==2 && audio_calls==calls && time_samples==samples);
        uint8_t result=complete_async(clock_ticks);
        assert(!sync_error && !gp_pending && result==AV_VDP_READY);
        commit_async();
        assert(av_audio_external_ack_gp(&audio,&transport,result) && pair_motors());
        assert(audio_calls==calls+2 && time_samples==samples+2 && !cursor_queries);
        assert(audio_blocks==blocks+2 && audio_wire==bytes+10);
        sound_stop();
        assert(audio.needs_barrier && !pair_motors());
        assert(audio_stopped() && cursor_queries==1);
        blocks=audio_blocks; bytes=audio_wire; samples=time_samples;
        sound_release();
        assert(audio_blocks==blocks+3 && audio_wire==bytes+46 && time_samples==samples);
        check_audio_clean();
        return;
    }
    if(!strcmp(test,"cursor") || !strcmp(test,"late")) {
        if(!strcmp(test,"cursor")) {
            script="0q";
            cursor_fail=1;
        } else {
            script="Tq";
            missing_reply=84+VOICES+2; /* first PLAY in the busy check */
        }
        assert(!sound_test() && frame==1 && audio.state.status==AV_AUDIO_TIMEOUT);
        assert(audio_calls==84+VOICES+(cursor_fail?VOICES:2));
        unsigned calls=audio_calls, samples=time_samples;
        mos.system.audioChannel=2;
        mos.system.audioSuccess=1;
        vars[sysvar_vdp_pflags]|=cursor_fail?vdp_pflag_cursor:vdp_pflag_audio;
        assert(!audio_stopped() && !sound_busy_test());
        assert(cursor_queries==1 && audio_calls==calls && time_samples==samples);
        sound_release();
        assert(transport.status==AV_VDP_OK && !sync_error);
        check_audio_clean();
        return;
    }
    if(!strcmp(test,"setup")) {
        unsigned commands=84;
        /* Fail each setup request, including both new envelopes and the
         * channel-local rate. Never retry automatically or leak ownership. */
        for(unsigned i=1;i<=commands;i++) {
            audio=(av_audio_external){0}; /* independent instance, synchronous replies */
            memset(&sound_setup,0,sizeof sound_setup);
            unsigned blocks=audio_blocks, bytes=audio_wire;
            audio_fail=audio_calls+i;
            assert(!sound_init() && !sound_init());
            unsigned owned=i>70?14:(i+3)/5;
            assert(audio.state.status==AV_AUDIO_REJECTED);
            assert(audio_blocks==blocks+i+owned+(owned!=0));
            assert(audio_wire==bytes+audio.setup_bytes+23*owned);
            check_audio_clean();
        }
        audio=(av_audio_external){0};
        memset(&sound_setup,0,sizeof sound_setup);
        unsigned before=audio_calls;
        setup_wire=audio_fail=0;
        assert(sound_init() && sound_init() && audio_calls-before==commands);
        assert(setup_wire==audio.setup_bytes && setup_wire==692);
        assert(audio.state.owned==14 && status[2]==8 && status[3]==8);
        unsigned blocks=audio_blocks, bytes=audio_wire, samples=time_samples;
        sound_release();
        assert(audio_blocks==blocks+15 && audio_wire==bytes+322 && time_samples==samples);
        check_audio_clean();
        return;
    }
    if(!strcmp(test,"unit")) {
        assert(sound_init());
        uint32_t t=UINT32_MAX-6;
        assert(emit_sound_frame(t)==20 && !memcmp(sound_wire,
            "\x17\0\x85\0\0\x0c\x1a\0\xff\xff\x17\0\x85\x01\0\x0a\x1f\0\xff\xff",20));
        assert(!sound_frame(t+80));
        sound_events.rev=1;
        assert(emit_sound_frame(t+=120)==14 && sound.level==26);
        assert(!sound_frame(t+11) && sound.level==26);
        emit_sound_frame(t+=12);
        assert(sound.level==49);
        sound_events.rev=0;
        emit_sound_frame(t+=12);
        assert(sound.level==44);
        sound_events.rev=1;
        for(unsigned i=0;i<70;i++) {
            unsigned prev=sound.level,n=emit_sound_frame(t+=12),j=0;
            for(unsigned k=0;k<2;k++) if(motor_hz[prev][k]!=motor_hz[sound.level][k]) {
                assert(sound_wire[j+3]==k && sound_wire[j+4]==3 &&
                       word_le(sound_wire+j+5)==motor_hz[sound.level][k]);
                j+=7;
            }
            assert(n==j);
        }
        assert(sound.level==255 && motor_hz[255][0]==59 && motor_hz[255][1]==71);
        assert(!sound_frame(t+=12));
        sound_events.rev=0;
        assert(emit_sound_frame(t+=12)==14 && sound.level==145);
        for(unsigned i=0;i<70;i++) emit_sound_frame(t+=12);
        assert(!sound.level && !sound_frame(t));
        sound_events.events=S_LOSS|S_KILL|S_COVER|S_FIRE|S_HOSTILE|S_BONUS|S_ALARM|S_PING;
        assert(emit_sound_frame(t)==45 && !memcmp(sound_wire,
            "\x17\0\x85\x02\x09\x17\0\x85\x02\0\x1c",11));
        assert(word_le(sound_wire+11)==0 && word_le(sound_wire+13)==50);
        assert(sound_wire[18]==3 && sound_wire[25]==40 && word_le(sound_wire+28)==1032);
        assert(sound_wire[33]==8 && word_le(sound_wire+41)==1588);
        sound_events.events=S_COVER|S_ALARM;
        assert(!sound_frame(t+109) && !sound_frame(t+110));
        sound_events.events=S_ALARM|S_PING;
        assert(emit_sound_frame(t+110)==20 && sound_wire[3]==8 && sound_wire[8]==7);
        sound_events.events=S_KILL|S_PING;
        assert(!sound_frame(t+123));
        sound_events.events=S_COVER;
        assert(emit_sound_frame(t+124)==15 && sound_wire[10]==15);
        sound_events.events=S_PING;
        assert(emit_sound_frame(t+180)==20 && sound_wire[8]==6);
        sound_stop();
        new_game(); battle.sound=&sound_events; battle.radar=&radar;
        enemy.mode=ENEMY_HOLD; enemy.body=(Player){.z=512};
        radar_move(0,0,3); assert(!sound_events.events);
        radar_move(0,0,1); assert(sound_events.events==(S_ALARM|S_PING));
        sound_events.events=0; radar.sweep=0;
        radar_move(0,0,4); assert(sound_events.events==S_PING);
        sound_events.events=0; radar.echo=0;
        radar_move(0,0,4); assert(!sound_events.events && sound_events.known);
        enemy.body.z=1110; radar.sweep=0;
        radar_move(0,0,4); assert(!sound_events.events && !sound_events.known);
        enemy.body.z=512;
        radar_move(0,0,4); assert(sound_events.events==S_ALARM);
        sound_events.events=0; enemy.mode=ENEMY_OFF;
        radar_move(0,1,1); assert(!sound_events.known && sound_events.rev);
        radar_move(0,0,0); assert(sound_events.rev);
        player=(Player){.z=299};
        radar_move(1,0,8); assert(sound_events.events==S_BUMP && sound_events.rev);
        assert(emit_sound_frame(0)==35 && sound_wire[23]==4);
        radar_move(1,0,8); radar_move(0,0,1);
        assert(!sound_events.events && !sound_events.rev && sound_events.blocked);
        assert(!sound_frame(55) && emit_sound_frame(56)==20 && sound_wire[8]==5);
        assert(!sound_frame(71) && emit_sound_frame(72)==15);
        radar_move(-1,0,1); assert(sound_events.rev && !sound_events.blocked);
        player.z=-WORLD_LIMIT; radar_move(-1,0,1);
        assert(!sound_events.events && !sound_events.blocked);
        player=(Player){0}; enemy.mode=ENEMY_HOLD; enemy.body=(Player){.z=52};
        radar_move(1,0,1); assert(sound_events.events==S_BUMP);
        sound_events.events=0;
        battle.dead=PLAYER_DEAD; battle.glass=9; radar.sweep=0;
        radar_move(0,0,8);
        assert(sound_events.rev && !sound_events.blocked && !sound_events.events);
        radar_move(0,0,1); assert(!sound_events.rev && !battle.dead);
        sound_release();
        check_audio_clean();
        return;
    }
    hybrid=H_SCENES; vars[0x37]=254;
    if(!strcmp(test,"listen")) {
        script="5.1.2.......3.4567890BPAL0MRT01q";
        assert(!launch() && stops>=4 && notes[0]==3 && notes[2]==7);
        for(unsigned i=0;i<9;i++) assert(notes[i]);
    } else if(!strcmp(test,"abort") || !strcmp(test,"badstatus")) {
        script="7.........q";
        if(!strcmp(test,"badstatus")) missing_reply=115;
        assert(launch()==1 && !pair_leg && sound_setup.ready && notes[0]==1);
        assert(pair_error==!!missing_reply);
    } else if(!strcmp(test,"fail") || !strcmp(test,"timeout")) {
        if(!strcmp(test,"fail")) audio_fail=53;
        else missing_reply=25;
        script="...q";
        assert(!start_game() && sound_setup.tried && !sound_setup.ready && !notes[0] && total==2);
        assert(transport.status==AV_VDP_OK && !sync_error);
        assert(audio.state.status==(missing_reply?AV_AUDIO_TIMEOUT:AV_AUDIO_REJECTED));
        unsigned calls=audio_calls, samples=time_samples;
        mos.system.audioChannel=0;
        mos.system.audioSuccess=1;
        vars[sysvar_vdp_pflags]|=vdp_pflag_audio;
        assert(!sound_init() && audio_calls==calls && time_samples==samples);
    } else if(!strcmp(test,"life")) {
        script="..g.g.c.c..yq";
        assert(!start_game() && notes[0]==2 && stops==3 && !notes[2]);
    } else if(!strcmp(test,"sync") || !strcmp(test,"mismatch")) {
        script=".b.....q";
        fail_at=2; fault=*test=='s'?MISSING:WRONG;
        assert(start_game() && sync_error && notes[0] && stops);
        assert(transport.status==(fault==MISSING?AV_VDP_TIMEOUT:AV_VDP_MISMATCH));
        assert(restored==1 && group_closed() && !live);
    } else {
        static char keys[2*PAIR_END+4];
        memset(keys,'.',sizeof keys);
        int toggle=test[0]=='r';
        if(toggle) keys[0]='G';
        keys[toggle]=test[1]=='7'?'7':'6';
        script=keys;
        radar_run=1;
        assert(!launch() && pair_leg==2 && pair_sound && !pair_error && !gp_pending);
        assert(mode==(toggle?FULL:FULL_P) && pair_reverse==(unsigned)(test[1]=='7'));
        assert(audio.setup_bytes==692 && setup_wire==audio.setup_bytes);
        assert(notes[0]==1 && notes[1]==1);
        assert(notes[2]==16 && notes[3]==12 && notes[6]==4 && !notes[7]);
        for(unsigned i=0;i<2;i++) {
            assert(pair_result[i].time.sent==radar_sent[i] && pair_result[i].time.logical==radar_logical[i]);
            assert(pair_result[i].time.audio==480*i);
        }
    }
    check_audio_clean();
}
