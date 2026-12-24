/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Isolated listening test. Keep the screen static between key edges. */
static void sound_menu(unsigned key,int ok) {
    static const char menu[]="\014AGONZONE " AGONZONE_RELEASE "   SOUND TEST\r\n\r\n"
        "1 Idle    2 Rev up    3 Coast    (0+1 to reset)\r\n"
        "4 Fire    5 Enemy fire    6 Cover    7 Kill    8 Loss\r\n"
        "9 Bump    B Block on/off   P Ping    A Alarm   L Life\r\n"
        "M Mix (6 voices)   R Double fire   T Busy / retrigger check\r\n"
        "0 Stop + check   Q / Esc Exit\r\n\r\nLast key: ";
    char tail[]={' ', ' ', ' ', ' ', ' ', ' ',23,0,(char)0xc3};
    tail[0]=key;
    if(key=='0' || key=='T') memcpy(tail+2,ok?"OK ":"ERR",3);
    submit(menu,sizeof menu-1);
    submit(tail,sizeof tail);
}

/* Diagnostic only: a second bare PLAY must fail, 9 + PLAY must work. */
static int sound_busy_test(void) {
    if(!av_audio_external_barrier(&audio)) return 0;
    expire_loss(av_vdp_now());
    return av_audio_external_query_idle(&audio,2) && audio.reply==1 &&
           av_audio_external_query_play(&audio,2,SHOT_VOLUME,0,SHOT_GATE) && audio.reply==1 &&
           av_audio_external_query_play(&audio,2,SHOT_VOLUME,0,SHOT_GATE) && audio.reply==0 &&
           av_audio_external_query_idle(&audio,2) && audio.reply==1 &&
           av_audio_external_query_play(&audio,2,SHOT_VOLUME,0,SHOT_GATE) && audio.reply==1;
}

static int sound_test(void) {
    if(!sound_init()) return 0;
    int ok=1,rev=0,blocked=0;
    unsigned previous='5';
    sound_stop();
    sound_menu('-',1);
    for(;;) {
        unsigned k=vdp_getKeyCode();
        if(k>='a' && k<='z') k-='a'-'A';
        int edge=k && k!=previous;
        previous=k;
        if(k==27 || k=='Q') break;
        unsigned bits=0;
        int passed=1;
        if(edge) switch(k) {
        case '0':
            sound_stop();
            blocked=rev=0;
            passed=audio_stopped();
            break;
        case 'T': passed=sound_busy_test(); break;
        case '1': case '3': rev=0; break;
        case '2': rev=1; break;
        case '4': case 'R': bits=S_FIRE; break;
        case '5': bits=S_HOSTILE; break;
        case '6': bits=S_COVER; break;
        case '7': bits=S_KILL; break;
        case '8': bits=S_LOSS; break;
        case '9': bits=S_BUMP; break;
        case 'B': blocked=!blocked; break;
        case 'P': bits=S_PING; break;
        case 'A': bits=S_ALARM; break;
        case 'L': bits=S_BONUS; break;
        case 'M': bits=S_FIRE|S_KILL|S_BUMP|S_ALARM; break;
        default: edge=0; break;
        }
        if(sync_error || audio.state.status==AV_AUDIO_TIMEOUT || audio.state.status==AV_AUDIO_MISMATCH)
            return 0; /* Do not reuse a reply slot after a failed exchange. */
        uint32_t now=av_vdp_now();
        if(sound.running || (edge && ((k>='1' && k<='3') || k=='M')))
            sound_motor(now,rev,0);
        if(edge && k=='R') sound_effects(now,S_FIRE,0);
        sound_effects(now,bits,blocked);
        if(audio.state.used) sound_send();
        if(!passed) ok=0;
        if(edge) sound_menu(k,passed);
    }
    sound_stop();
    return audio_stopped() && ok;
}
