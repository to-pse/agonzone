/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

static void test_hud(char *hud,char *timing,int play,int trial,int preview,unsigned step,uint8_t yaw) {
    if(mode==CPU) emit(16);
    emit(18); emit(0); emit(3); emit(5);
    used=plot(cmd+used,4,8,464)-cmd;
    if(preview==WLD_VIEW) world_address(hud,HUD_TEXT);
    for(const char *p=hud;*p;p++) emit((uint8_t)*p);
    used=plot(cmd+used,4,8,448)-cmd;
    emit('['); emit('A'+variant); emit(']'); emit(' ');
    if(!step) {
        const char *label=preview==WLD_VIEW || pair_wld?"WLD ":preview==SUP_VIEW || pair_kind==SUPER_TANK?"SUP ":
                          preview==MSL_VIEW || pair_kind==MISSILE?"MSL ":preview==DISC_VIEW || pair_disc?"UFO ":preview || pair_bg?"SKY ":
                          trial==RADAR_TEST?(pair_sound?"SOUND ":"RADAR "):trial==CYCLE_TEST?"CYCLE ":
                          trial==BATTLE_TEST?"DUEL ":trial==SIGHT_TEST?"AIM ":trial==AI_TEST?"AI ":trial==LOW_TEST?"LOW ":trial==TANK_TEST?"TANK ":
                          trial==FIRE_TEST?"FIRE ":trial?"DRIVE ":play?"PLAY ":"REF ";
        while(*label) emit((uint8_t)*label++);
    }
    if(preview==WLD_VIEW) {
        world_status(timing,HUD_TEXT);
    } else if(preview==SUP_VIEW) {
        snprintf(timing,HUD_TEXT,"%s %s n%u D%d Y%u mv%u tr%u shot%u %s%s%s",
                 sup.name,enemy.kind==SUPER_TANK?"SUP":enemy.kind==MISSILE?"MSL":"TANK",
                 (unsigned)waves.count,ground_distance(enemy.body.x-player.x,enemy.body.z-player.z),
                 (unsigned)enemy.body.yaw,enemy_stats.driven,enemy_stats.turned,
                 (unsigned)battle.incoming.yaw,battle.disabled?"OFF":"ON",sup.paused?" PAUSE":"",
                 battle.sound?"":" NO AUDIO");
    } else if(preview==MSL_VIEW) {
        snprintf(timing,HUD_TEXT,"%s h%u D%d %u/%u vol%u n%u t%u%s%s",
                 !enemy.mode?"-":enemy.kind==MISSILE?"MSL":"TANK",(unsigned)enemy.flight.height,
                 ground_distance(enemy.body.x-player.x,enemy.body.z-player.z),
                 (unsigned)enemy.flight.course,(unsigned)enemy.body.yaw,missile_level(),
                 (unsigned)waves.count,(unsigned)waves.stage,msl_view.paused?" PAUSE":"",
                 battle.sound?"":" NO AUDIO");
    } else if(preview==DISC_VIEW) {
        snprintf(timing,HUD_TEXT,"Yaw%u %s%s V/1/2 6/7:pair",(unsigned)yaw,
                 saucer.state==SAUCER_FLASH?"HIT":saucer.state==SAUCER_WAIT?"WAIT":
                 saucer.control==COURSE_PAUSED?"PAUSE":"FLY",battle.sound?"":" NO AUDIO");
    } else if(preview) {
        snprintf(timing,HUD_TEXT,"Yaw%u %s %s 6/7:pair",(unsigned)yaw,
                 bg_view.paused?"PAUSE":"AUTO",bg_view.hide?"SKY":"WORLD");
    }
    for(const char *p=timing;*p;p++) emit((uint8_t)*p);
    if(play && !preview && !trial && live_mode(mode)) {
        const char *gun=battle.disabled?" FIRE:OFF":" FIRE:ON";
        while(*gun) emit(*gun++);
        if(sound_setup.tried && !sound_setup.ready) {
            const char *silent=" NO AUDIO";
            while(*silent) emit(*silent++);
        }
        emit(' '); emit('E'); emit(':');
        emit(enemy.mode==ENEMY_AI?'M':enemy.mode==ENEMY_HOLD?'S':'-');
    }
    if(play && !preview && (!trial || trial==FIRE_TEST) && live_mode(mode)) {
        const char *status=game.state==GAME_OVER && !trial?" GAME OVER":battle.dead?" HIT":
                           shot_busy(&shot)?" SHOT":" READY";
        while(*status) emit((uint8_t)*status++);
    }
    emit(4);
}

static void test_timing(char *hud,char *timing,int play,unsigned count,uint8_t yaw,
                        unsigned geom_bytes,uint32_t elapsed,const char *hint) {
    unsigned long fps10=(unsigned long)(frames*1200L/elapsed);
    snprintf(hud,HUD_TEXT,"%s FPS120 %lu.%lu O %u V %u L %u TX %u",
             names[mode],fps10/10,fps10%10,visible,transformed,lines,
             geom_bytes);
    unsigned long ms[5];
    for(unsigned i=0;i<5;i++) ms[i]=(unsigned long)(sums[i]*1000L/(120L*frames));
    if(detailed) snprintf(timing,HUD_TEXT,"ms T%lu E%lu G%lu S%lu F%lu N%u",ms[0],ms[1],ms[2],ms[3],ms[4],count);
    else if(battle.world) snprintf(timing,HUD_TEXT,"Seed%u X%d Z%d Yaw%u G%lu S%lu F%lu",
                           (unsigned)terrain.seed,player.x,player.z,(unsigned)yaw,ms[2],ms[3],ms[4]);
    else if(play) snprintf(timing,HUD_TEXT,"X%d Z%d Yaw%u ms G%lu S%lu F%lu N%u",
                           player.x,player.z,(unsigned)yaw,ms[2],ms[3],ms[4],count);
    else snprintf(timing,HUD_TEXT,"ms T- E- G%lu S%lu F%lu N%u %s",ms[2],ms[3],ms[4],count,hint);
    memset(sums,0,sizeof sums);
}
