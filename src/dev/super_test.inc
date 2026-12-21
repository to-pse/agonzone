/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Short probes freeze on the final simulation step, not the next frame. */
static struct {
    const char *name;
    uint8_t key,paused,left,motion,near,bonus,selection,box,batch;
} sup;

static void sup_fixture(unsigned key) {
    new_game();
    battle.saucer=NULL;
    sound_events=(SoundEvents){0};
    enemy_stats=(EnemyStats){0};
    waves.count=5;
    player.x=200;
    enemy.body.x=200;
    enemy.kind=SUPER_TANK;
    sup.name="AI";
    sup.paused=sup.left=sup.batch=0;
    if(key=='1') return;
    enemy.phase=AI_BOUND;
    enemy.ai.target=128;
    if(key=='2') {
        unsigned i=sup.motion++%4;
        sup.left=16;
        sup.name=i==0?"FWD":i==1?"BACK":i==2?"PIVOT":"FINE";
        if(i==1) { enemy.phase=AI_BACK; enemy.ai.reverse=1; }
        if(i==2) enemy.ai.target=192;
        if(i==3) { enemy.ai.target=140; enemy.ai.threshold=AI_WIDE; }
    } else if(key=='V') {
        unsigned i=sup.near++%3;
        enemy.body.z=i==0?70:i==1?69:52;
        sup.name=i==0?"D70":i==1?"D69":"D52";
        sup.left=1;
    } else if(key=='B') {
        player.x=enemy.body.x=0;
        enemy.body.z=495;
        sup.batch=sup.box++&1?1:8;
        sup.name=sup.batch==8?"BOX8":"BOX1";
        sup.left=8;
    } else if(key=='T') {
        sup.name="FIRE";
        enemy.body.z=240;
        enemy.body.yaw=127;
        enemy.ai.target=160;
        enemy.ai.age=AI_MATURE;
        sup.left=1;
    } else if(key=='4') {
        sup.name="BONUS";
        enemy.mode=ENEMY_HOLD;
        enemy.body.z=240;
        game.bonuses=sup.bonus++&1;
        game.score=game.bonuses?97000:12000;
        game.lives+=game.bonuses;
    } else if(key=='5') {
        static const uint8_t counts[]={4,5,127,128,255,0};
        unsigned i=sup.selection++%15;
        sup.left=1;
        if(i>=9) {
            if(i==9 || i==10 || i==14) {
                sup.name=i==14?"WRAP":"TIME";
                waves.count=i==14?255:i==9?4:5;
                enemy.kind=i==10?SUPER_TANK:TANK;
                waves.stage=3; waves.clock=3; waves.frame=255;
            } else {
                sup.name=i==11?"RETRY":i==12?"END":"RAM";
                waves.count=i==11?4:5;
                waves.stage=i==11?2:4;
                enemy.kind=MISSILE;
                enemy.body.z=-2040;
                enemy.flight.course=128;
                if(i==13) {
                    enemy.body.z=68;
                    sup.left=1+DEBRIS_TIME;
                    game.score=10000;
                    waves.last=1; /* an unforced roll would select a missile */
                }
            }
            return;
        }
        sup.name=i<6?"CLASS":i==6?"XOR1":i==7?"XOR2":"XOR3";
        waves.count=i<6?counts[i]:5;
        game.score=i<6?9999:10000;
        /* Replay the selection prefix from the session seed. */
        for(unsigned j=6;j<i;j++) {
            battle.dead=ENEMY_DEAD;
            enemy.mode=ENEMY_OFF;
            battle_play(&player,&shot,0,0,0,1,NULL,NULL,landscape,landscape_count,
                        &impacts,&enemy,NULL,&battle);
        }
        battle.dead=ENEMY_DEAD;
        enemy.mode=ENEMY_OFF;
    }
    if(game.high<game.score) game.high=game.score;
}

static unsigned sup_input(unsigned key) {
    if(key>='a' && key<='z') key-='a'-'A';
    unsigned edge=key==sup.key?0:key;
    sup.key=key;
    if(edge && strchr("12VBT45",edge)) sup_fixture(edge);
    if(edge=='P') sup.paused^=1;
    if(edge=='6' || edge=='7') return edge;
    return key && strchr("WASDGR ",key)?key:0;
}

static void sup_step(unsigned steps,int drive,int turn,int fire) {
    if(sup.paused || game.state==GAME_OVER) return;
    if(sup.left) {
        drive=turn=fire=0;
        if(sup.batch) steps=sup.batch;
        if(steps>sup.left) steps=sup.left;
        if(steps && !(sup.left-=steps)) sup.paused=1;
    }
    sight_clock+=steps;
    battle_play(&player,&shot,drive,turn,fire,steps,NULL,NULL,landscape,landscape_count,
                &impacts,&enemy,&enemy_stats,&battle);
    bg_advance(steps,1);
}
