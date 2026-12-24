/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <agon/mos.h>
#include <agon/vdp.h>
#include <agonvec/audio_external.h>
#include <agonvec/mos_input.h>
#include <agonvec/resident_group.h>
#include <agonvec/rng16.h>
#include <agonvec/scoreedit.h>
#include <agonvec/text_relative.h>
#include <agonvec/vdp.h>
#include "wireframe.h"
#include "gameplay.h"
#include "highscore.h"
#include "textformat.h"
#include "version.h"
#include "profile.h"
#ifndef AGONZONE_RELEASE_BUILD
#include <agonvec/benchmark_run.h>
#endif
#ifdef AGONZONE_PROFILE
#include "dev/profile.inc"
#endif
static uint8_t complete_async(uint32_t check);
static int emit_program(const MeshPoint *p,unsigned type);

#include "plot.inc"

static Projectile shot;
static World terrain;
static uint16_t fixed_seed,previous_seed;
static uint32_t games_started;
typedef struct {
    uint8_t automatic,diag,mute,demo_sound,no_scores,report,statistics;
    DEV_ONLY(uint8_t benchmark;)
} GameOptions;
static GameOptions options;
#ifndef AGONZONE_RELEASE_BUILD
enum { QUICK_SUITE=1, FULL_SUITE, SOUND_PAIR, MOTOR_PAIR };
enum { BENCH_REF=1, SUP, MSL, UFO, AUDIO, WLD_A, WLD_B, WLD_C, SKY, RADAR, BENCH_PLAY };
static av_benchmark_run play_run;
static struct {
    uint8_t scene,renderer,reverse,range,fade,aborted;
    uint32_t input,init,ref;
} bench;
#define BENCH_ACTIVE (bench.scene!=0)
#define BUILD_NAME "development"
#else
#define BENCH_ACTIVE 0
#define BUILD_NAME "release"
#endif
static struct {
    AutoPlayer driver;
    uint32_t start;
    uint8_t demo,index,disabled,active,used,diagnostic,paused,held,neutral,refresh,start_fire;
    uint8_t super_title;
} arcade;
static Battle battle;
static Game game;
static Player player;
static Waves waves;
static ImpactPool impacts;

#include "projectile_draw.inc"
#include "missile_model.inc"
#include "tank.inc"
#include "missile_draw.inc"
#include "saucer_draw.inc"
#include "mesh_draw.inc"
#ifdef AGONZONE_PROJECTION_TEST
extern int agonzone_projection_test(void);
#endif

#ifndef AGONZONE_RELEASE_BUILD
static const char *names[MODES]={"FULL-R","CPU","VDP","VDP-BUF","FULL-P","OBJ-R","OBJ-P"};
#else
static const char *const names[MODES]={[FULL]="FULL-R",[FULL_P]="FULL-P"};
#endif
enum { FENCE_BYTES=3+7 };

/* Object programs and VDP-BUF never coexist. The loop drains measured D
 * before switching owners; the group never provides its own fence. */
#define AZ_ID(low) (0x5a00u+(low))
static av_resident_group buffers;

static int claim_slot(unsigned id) {
    int ok=av_resident_group_claim(&buffers,AZ_ID(id));
    /* Restore HOME even after a local collision on the hidden page. */
    return av_resident_group_home(&buffers) && ok;
}

static void object_release(int wait) {
    if(buffers.status==AV_RESIDENT_EMPTY) return;
    if(transport.status==AV_VDP_OK && av_resident_group_release(&buffers)) {
        if(wait) pixel_sync();
        return;
    }
    if(!sync_error) sync_error=RESIDENT_ERROR;
    av_resident_group_emergency(&buffers);
}

#include "sound.inc"

#ifndef AGONZONE_RELEASE_BUILD
#include "dev/replay.inc"
#endif

enum { ACK_FLUSH, ACK_PIXEL, ACK_GP, ACK_ASYNC, VARIANTS };
static const uint8_t ack_bytes[VARIANTS]={FENCE_BYTES,7,4,4};
static unsigned variant;
static int f_down;

/* Called only for a frame that needs confirmation. IDLE is never a flip. */
static uint8_t drain_frame(const uint32_t *gate) {
    uint8_t result=av_vdp_drain_measured(&transport,&ack,gate);
    switch(result) {
    case AV_VDP_READY:
    case AV_VDP_BLOCKED: break;
    case AV_VDP_IDLE: sync_error=GP_MISMATCH; break;
    case AV_VDP_ERROR: sync_error=transport.status==AV_VDP_TIMEOUT?GP_TIMEOUT:GP_MISMATCH; break;
    }
    return result;
}

/* A/B and C finish here. Only D returns with the original start still live. */
static uint32_t frame_fence(uint32_t start) {
    if(gp_pending) { sync_error=GP_MISMATCH; return 0; }
    ack.start=start;
    if(variant<ACK_GP) {
        if(!av_vdp_pixel_measured(&transport,variant==ACK_FLUSH,&ack)) sync_error=PIXEL_TIMEOUT;
    } else if(!av_vdp_request_measured(&transport,&ack)) {
        sync_error=GP_MISMATCH;
        return 0;
    } else if(variant==ACK_GP) {
        drain_frame(NULL);
    } else {
        uint32_t sent=av_vdp_now();
        if(sent-start>=GP_LIMIT) drain_frame(&sent);
        return sent-start;
    }
    return ack.end-start;
}

#include "reticle.inc"
#include "vector_hud.inc"
#include "strip.inc"
#include "panorama.inc"
#include "object_programs.inc"
#ifndef AGONZONE_RELEASE_BUILD
#include "dev/object_test.inc"
#endif

/* Manual and automatic selection share the same buffer lifetime. */
static void select_mode(unsigned next) {
    object_release(1);
    if(sync_error) { mode=FULL; return; }
    mode=next;
#ifndef AGONZONE_RELEASE_BUILD
    if(mode==VDP_BUF && (buffer_busy || !buffer_upload())) mode=VDP_UART;
    if(mode==FULL_P || mode==OBJ_P) {
        if((object_failed || !object_init()) && !sync_error) mode=mode==FULL_P?FULL:OBJ_R;
    }
#else
    if(mode==FULL_P && (object_failed || !object_init()) && !sync_error) mode=FULL;
#endif
#ifdef AGONZONE_PROFILE
    if(mode==CPU) profile_reset();
#endif
}

#ifndef AGONZONE_RELEASE_BUILD
#include "dev/windows.inc"
#endif
/* One uncommitted frame's metadata, never its geometry. A failed echo
 * discards this sample and any partial work on the following frame. */
static struct {
    DEV_ONLY(uint32_t part[PARTS], elapsed;)
    unsigned logical, sent, forward, audio;
    uint8_t enemy_path,disc_path;
#ifndef AGONZONE_RELEASE_BUILD
    unsigned report;
    uint8_t bg_wire,bg_logical;
    uint32_t audio_tx;
    ObjectCounts objects;
    TankFrame tank;
    uint8_t comparison;
#endif
} sample;
static uint32_t frames,total;
#include "session.inc"

#ifndef AGONZONE_RELEASE_BUILD
#include "dev/balance.inc"
#endif

/* ACK_ASYNC only. Never clear the MOS byte. A matching first read needs no wait. */
static uint8_t complete_async(uint32_t check) {
    uint8_t result=drain_frame(&check);
    if(result==AV_VDP_IDLE) return result;
    DEV_ONLY(gp_ready=result==AV_VDP_READY;)
    uint32_t end=ack.end;
    wait_ticks=end-check;
    if(session.pending || session.display) {
        if(!sync_error) session_frame(end,session.pending);
        else if(session.pending) session_error();
        session.pending=session.display=0;
    }
    return result;
}

static void count_frame(void) {
    if(options.statistics DEV_ONLY(|| !battle.world)) total++;
    frames++;
}

/* Keep bookkeeping out of the first send. Charge the wait to the confirmed
 * frame and remove exactly that interval from the next geometry pass. */
static void commit_async(void) {
    count_frame();
#ifndef AGONZONE_RELEASE_BUILD
    sums[4]+=wait_ticks;
    if(recording) {
        commit_sample(wait_ticks);
        overlap[mode].wait+=wait_ticks;
        if(gp_ready) overlap[mode].ready++;
        else overlap[mode].blocked++;
    }
#endif
}

static void setup_print(void) {
    if(sound_setup.tried) printf("Sound SYNTH %s: %u bytes, %lu ticks\n",
        sound_setup.ready?"init":"unavailable",(unsigned)audio.setup_bytes,(unsigned long)sound_setup.ticks);
    if(object_failed) printf("P unavailable: buffer check failed, ID 5A%02X\n",object_failed);
    if(object_inits) printf("P init: %u x %u bytes, %lu ticks total, %u IDs\n",
        object_inits,object_init_bytes,(unsigned long)object_init_ticks,OBJ_IDS);
    if(radar_inits) printf("P radar extra: %u x %u bytes, %u IDs (ticks included)\n",
        radar_inits,radar_init_bytes,RADAR_IDS);
    if(bg_init_bytes) printf("P panorama extra: %u x %u bytes, %u IDs (ticks included)\n",
        radar_inits,bg_init_bytes,BG_IDS);
    if(model_init_bytes) printf("P models extra: %u x %u bytes, %u IDs (ticks included)\n",
        radar_inits,model_init_bytes,MODEL_IDS);
#ifndef AGONZONE_RELEASE_BUILD
    if(buffer_busy) printf("VDP-BUF unavailable: ID check failed\n");
    if(uploads) printf("VDP-BUF init total: %u uploads, %lu bytes, %lu ticks\n",
                       uploads,(unsigned long)upload_bytes,(unsigned long)upload_ticks);
#endif
}

#include "play.inc"
#include "input.inc"
#include "score_screen.inc"
#include "attract.inc"
#include "menu.inc"

enum { START_REF, START_PLAY, START_TITLE };
enum { HUD_TEXT=80 };
#ifndef AGONZONE_RELEASE_BUILD
#include "dev/drive_fire_test.inc"
#include "dev/tank_test.inc"
#include "dev/low_test.inc"
#include "dev/ai_test.inc"
#include "dev/sight_test.inc"
#include "dev/battle_test.inc"
#include "dev/cycle_test.inc"
#include "dev/score_test.inc"
#include "dev/aspect_test.inc"
#include "dev/panorama_test.inc"
#include "dev/saucer_test.inc"
#include "dev/missile_test.inc"
#include "dev/super_test.inc"
#include "dev/radar_test.inc"
#include "dev/sound_test.inc"
#include "dev/reference.inc"
#include "dev/trials.inc"
#include "dev/test_hud.inc"
#endif
/* Development supplies the optional radius/fade and pair observers. */
#include "world_draw.inc"

/* One frame loop for both builds. A pending asynchronous echo belongs to
 * the previous frame until a transition or the first send completes it.
 * Keep the draw sequence here: a separate call changes ADL stack allocation
 * and inlining of the individual renderers. */
static int run(unsigned initial_mode,unsigned initial_variant,int play) {
    char hud[HUD_TEXT]="",timing[HUD_TEXT]="";
#ifndef AGONZONE_RELEASE_BUILD
    strcpy(timing,"T/E/G/S/F: mean ms");
    char hint[16]="P:detail";
    unsigned step=0; /* zero is manual, otherwise one-based */
    const Step *plan=sequence;
    unsigned steps=sizeof sequence/sizeof *sequence;
    unsigned object_phase=0;
    int c_down=0,trial=0;
    int score_result=0,listen_result=0;
    uint32_t warm_start=0;
    unsigned saved_v=0,saved_l=0,saved_o=0;
    unsigned count=play?landscape_count:32;
#endif
    int g_down=0,e_down=0,r_down=0;
    uint8_t yaw=0;
    const Point3 origin={0,45,0};
    Point3 camera=origin;
    total=frames=0;
    memset(&sound_setup,0,sizeof sound_setup);
    DEV_ONLY(int start_pair=prepare_pairs();)
    memset(&arcade,0,sizeof arcade);
    memset(&session,0,sizeof session);
#ifndef AGONZONE_RELEASE_BUILD
    int preview=0;
    memset(sums,0,sizeof sums);
#endif
    if(!BENCH_ACTIVE) hs_load();
    else highscores.count=0;
    av_vdp_init(&transport);
    if(!av_vdp_enter_split(&transport,129)) return GP_MISMATCH;
    vdp_define_colour(0,255,0,0,0); vdp_define_colour(1,255,play?255:0,play?0:100,0);
    vdp_define_colour(2,255,80,255,80); vdp_define_colour(3,255,255,255,255);
    hud_compile();
    bg_compile();
    keymap=av_mos_input_init();
    if(!BENCH_ACTIVE && play!=START_TITLE) while(vdp_getKeyCode()) {}
    /* Finish ownership checks and the upload fence before the first frame.
     * select_mode may have fallen back to FULL-R; keep the requested ack. */
    variant=initial_variant;
    select_mode(initial_mode);
#ifndef AGONZONE_RELEASE_BUILD
    if(bench.scene==BENCH_REF && !object_failed && !sync_error) {
        if(!ref_check(origin)) bench.ref=0;
        step=steps=1;
        warm_start=av_vdp_now();
    }
#endif
    battle=(Battle){0};
    unsigned menu_key=0;
    int title=play==START_TITLE;
    if(title && !sync_error) {
        play=1;
        arcade.held=AUTO_KEY|DIAG_KEY|PAUSE_KEY;
        if(options.automatic) {
            menu_key=AUTO_RESTART;
            if(!BENCH_ACTIVE) arcade.neutral=read_buttons();
        } else {
            arcade.start_fire=START_ALL; /* First sample establishes held sources. */
            menu_key=attract(1,-1,0);
        }
    }
#ifndef AGONZONE_RELEASE_BUILD
    snprintf(hud,sizeof hud,"%s G:path 2 CPU 3 VDP 4 BUF Q",names[mode]);
    if(object_failed) memcpy(timing,"P unavailable",sizeof "P unavailable");
#endif
    uint32_t start=av_vdp_now(),report=start;
    DEV_ONLY(uint32_t last=start;)
    player=(Player){.clock=start};
    sight_clock=0;
    enemy=(Enemy){0};
    if(!sync_error && title && (!menu_key || menu_key>=DEMO_START)) {
        begin_play(menu_key);
        menu_key=0;
    }
    else if(!sync_error && play) {
        arcade.diagnostic=title;
        start_session();
    }
    shot=(Projectile){0};
    impacts=(ImpactPool){0};
    DEV_ONLY(if(bench.scene) bench.init=av_vdp_now()-bench.init;)
    while(!sync_error) {
#ifndef AGONZONE_RELEASE_BUILD
        if(bench.scene && (object_failed || (bench.scene==BENCH_REF && !bench.ref))) break;
#endif
        uint32_t now=av_vdp_now();
#ifndef AGONZONE_RELEASE_BUILD
        uint32_t dt=now-last;
        last=now;
        if(dt>12) dt=12;
        int end_window=recording && finish_window_frame(trial,now);
        if(menu_key) preview=start_preview(menu_key);
#endif

        /* Sample input before deciding whether the last GP must be drained. */
        unsigned key=menu_key?menu_key:vdp_getKeyCode();
        menu_key=0;
        int quit=key=='q'||key=='Q'||key==27;
#ifndef AGONZONE_RELEASE_BUILD
        if(bench.scene) {
            if(quit) bench.aborted=1;
            if(bench.scene==BENCH_PLAY && !av_benchmark_can_step(&play_run)) quit=1;
            key=0;
        }
        if(step || trial) key=0;
        if(preview) key=preview_key(&preview,key);
        int real=play && !trial && !preview && !step && battle.world && full_mode(mode);
#else
        int real=battle.world!=NULL;
#endif
        Control manual={0};
        int pause=0,demo_fire=0;
        if(real && !quit && !BENCH_ACTIVE) {
            unsigned edges=button_edges();
            unsigned buttons=arcade.demo?0:read_buttons();
            if(arcade.demo) {
                demo_fire=start_pressed();
                if(key!='g' && key!='G') key=0;
            } else if(game.state!=GAME_OVER) {
                manual=manual_control(buttons);
                if(edges&PAUSE_KEY) {
                    if(arcade.paused) {
                        arcade.paused=0;
                        game.release=!!(buttons&16);
                        player.clock=report=now;
                        DEV_ONLY(last=now;)
                        frames=0;
                        arcade.refresh=1;
                        continue;
                    }
                    pause=1;
                }
                if(!arcade.paused && !pause && ((buttons&15&~arcade.neutral) ||
                   (manual.fire && !game.release))) {
                    if(arcade.active) automation(0);
                } else if(!pause && (edges&AUTO_KEY)) automation(!arcade.active);
                if(arcade.paused) continue;
                if(pause) key=0;
            } else if(arcade.active && (edges&AUTO_KEY)) automation(0);
        }
        int scores=game.state==GAME_OVER || (arcade.demo && (demo_fire || now-arcade.start>=3600));
#ifndef AGONZONE_RELEASE_BUILD
        scores=scores && !trial && !preview && !pair_kind && !pair_wld && play && live_mode(mode);
        int test_scores=full_mode(mode) && (key=='z' || key=='Z');
        int chart=full_mode(mode) && (key=='x' || key=='X');
        int listen=full_mode(mode) && key=='5';
#endif
        if(scores) key=0;
#ifndef AGONZONE_RELEASE_BUILD
        int c_key=key=='c'||key=='C';
        int scene_change=c_key && !c_down;
        int start_trial=trial_key(key,start_pair);
        start_pair=0;
        int hybrid=key=='t'||key=='T';
        int objects=key=='o'||key=='O';
        int start_auto=hybrid || objects || key=='v'||key=='V';
        int next_step=start_auto || (step && end_window);
#endif
        int f_key=key=='f'||key=='F';
        DEV_ONLY(int p_key=key=='p'||key=='P';)
        int g_key=key=='g'||key=='G';
        int r_key=play && live_mode(mode) && (key=='r'||key=='R');
        if(r_key && !r_down) battle.disabled^=1;
        r_down=r_key;
        int e_key=play && live_mode(mode) && !battle.dead && (key=='e'||key=='E');
        if(e_key && !e_down) {
            if(!enemy.mode || enemy.kind==MISSILE) {
                if(battle.world) world_opponent(battle.world,&enemy,&player);
                else enemy_start(&enemy,&player);
                waves.stage=1;
                radar.tracked=sound_events.known=0;
            }
            else enemy.mode=enemy.mode==ENEMY_AI?ENEMY_HOLD:ENEMY_OFF;
        }
        e_down=e_key;
        unsigned next_mode=mode, next_variant=variant;
        if(f_key && !f_down) {
            if(++next_variant==VARIANTS) next_variant=ACK_FLUSH;
        } else if(g_key && !g_down && full_mode(mode) && !object_failed) {
            next_mode=mode==FULL?FULL_P:FULL;
#ifndef AGONZONE_RELEASE_BUILD
        } else if(key>='1' && key<='4' && (key<'3' || replay_size) && !(key=='4' && buffer_busy)) {
            next_mode=key-'1';
        }
        if(scene_change && !live_mode(mode)) next_mode=FULL;
        int change=scene_change || start_trial || next_step || next_mode!=mode ||
                   next_variant!=variant || (p_key && !p_down);
        int load=!play && live_mode(mode) && ((key=='+' && count<128) || (key=='-' && count>8));
        int measure=step ? !recording && now-warm_start>=WARMUP_TICKS :
                    start_trial || ((key=='b'||key=='B') && !b_down);
        if(start_trial==RADAR_TEST) {
            next_variant=ACK_ASYNC;
            measure=0;
        }
        if(trial==RADAR_TEST) measure=pair_index==PAIR_WARM;
#else
        } else if(key=='1') next_mode=FULL;
        int change=next_mode!=mode || next_variant!=variant;
#endif
        int drain=quit || pause || scores || change;
#ifndef AGONZONE_RELEASE_BUILD
        drain=drain || test_scores || chart || listen || end_window || measure || (load && recording);
#endif
        if(gp_pending && drain) {
            uint32_t check=av_vdp_now();
#ifndef AGONZONE_RELEASE_BUILD
            if(recording) {
                sample.part[LOOP]+=check-now;
                sample.elapsed+=check-now;
            }
#endif
            DEV_ONLY(uint8_t confirmed=) complete_async(check);
            if(sync_error) break;
            commit_async();
#ifndef AGONZONE_RELEASE_BUILD
            /* The frame GP followed audio on this transport. Consume its
             * actual result here, before any other output; never cache it. */
            if(trial==RADAR_TEST && pair_sound && (measure || end_window) &&
               pair_audible() && audio.needs_barrier &&
               !av_audio_external_ack_gp(&audio,&transport,confirmed)) {
                pair_error=1;
                break;
            }
#endif
            now=check+wait_ticks;
            DEV_ONLY(last=now;)
        }
#ifndef AGONZONE_RELEASE_BUILD
        if(trial==RADAR_TEST && end_window) {
            if(pair_sound && !pair_motors()) pair_error=1;
            pair_finish();
            recording=NULL;
            if(pair_sound) {
                sound_stop();
                if(!audio_stopped()) { pair_error=1; break; }
            }
            if(quit || pair_leg==2 || (bench.scene && pair_error)) break;
            strcpy(timing,pair_on()?"ON ":"OFF");
            continue;
        }
        if(end_window && real) arcade.refresh=1;
        if(end_window || change || load) recording=NULL;
#endif
        if(quit DEV_ONLY(|| (trial && end_window))) break;
        if(change || scores || pause DEV_ONLY(|| measure)) session.active=0;
        if(pause) {
            DEV_ONLY(recording=NULL;)
            pause_play();
            continue;
        }
#ifndef AGONZONE_RELEASE_BUILD
        if(battle.sound && (scores || chart || test_scores || listen || scene_change ||
                            start_trial || start_auto || !full_mode(next_mode))) {
#else
        if(battle.sound && scores) {
#endif
            sound_stop();
            battle.sound=NULL;
        }
#ifndef AGONZONE_RELEASE_BUILD
        if(listen) {
            recording=NULL;
            listen_result=sound_test()?1:-1;
            break;
        }
        if(test_scores || chart) {
            recording=NULL;
            if(!play) vdp_define_colour(1,255,255,0,0);
            if(chart) aspect_test();
            else score_result=score_test()?1:-1;
            break;
        }
#endif
        if(scores) {
            DEV_ONLY(recording=NULL;)
            if(arcade.demo) {
                battle.disabled=arcade.disabled;
                battle.controller=NULL;
                arcade.demo=0;
                if(!demo_fire) {
                    arcade.super_title^=1;
                    menu_key=attract(1,-1,0);
                }
            } else menu_key=post_game();
#ifndef AGONZONE_RELEASE_BUILD
            if(bench.scene && menu_key!=AUTO_RESTART) { bench.aborted=1; break; }
#endif
            if(sync_error) break;
            if(title && (!menu_key || menu_key>=DEMO_START)) {
                if(menu_key==AUTO_RESTART && !BENCH_ACTIVE) arcade.neutral=read_buttons();
                begin_play(menu_key);
                menu_key=0;
            } else {
                arcade.diagnostic=title;
                new_game();
                game.release=!menu_key;
            }
            camera=origin; yaw=0;
            player.clock=report=av_vdp_now();
            DEV_ONLY(last=report;)
            frames=0;
#ifndef AGONZONE_RELEASE_BUILD
            memset(sums,0,sizeof sums);
            snprintf(hud,sizeof hud,"%s N%u",names[mode],count);
            strcpy(timing,hint);
#endif
            continue;
        }
#ifndef AGONZONE_RELEASE_BUILD
        if(scene_change || start_trial || start_auto) {
            arcade.active=arcade.used=0;
            trial=start_trial;
            play=scene_change?!play:start_trial!=0;
            if(!setup_trial(play,trial,title)) break;
            camera=origin; yaw=0; count=play?landscape_count:32; detailed=0;
            if(pair_kind || pair_wld) camera.x=player.x;
            if(trial==LOW_TEST) {
                low_test_start();
                camera.x=player.x; camera.z=player.z; yaw=player.yaw;
            }
        }
        if(play && !trial)
#endif
        {
            battle.radar=&radar;
            if(!enemy.mode) {
                radar.tracked=radar.shown=0;
                sound_events.known=0;
            }
        }
#ifndef AGONZONE_RELEASE_BUILD
        if(start_auto) {
            if(hybrid) {
                plan=hybrid_sequence;
                steps=sizeof hybrid_sequence/sizeof *hybrid_sequence;
            } else if(objects) {
                plan=object_sequence;
                steps=sizeof object_sequence/sizeof *object_sequence;
                count=OBJ_COUNT;
                object_routes();
            }
        }
        if(next_step) {
            if(++step>steps) break;
            next_mode=plan[step-1].mode;
            next_variant=plan[step-1].variant;
        }
        /* Held PLAY controls must not move the camera on entry to REF. */
        if(!real && !BENCH_ACTIVE) {
            manual=test_control(key,step || scene_change || trial);
            if(!play && live_mode(mode)) move_reference(&camera,&yaw,manual,dt);
        }
#endif
        if(change) {
            arcade.refresh=1;
            DEV_ONLY(if(p_key) detailed=!detailed;)
            variant=next_variant;
#ifndef AGONZONE_RELEASE_BUILD
            if(next_mode!=mode || scene_change || start_trial) {
                if(next_mode!=mode) select_mode(next_mode);
                snprintf(hud,sizeof hud,"%s N%u",names[mode],count);
                strcpy(timing,mode!=next_mode && next_mode==FULL_P?"P unavailable":trial?"Esc:stop":hint);
                if(trial==RADAR_TEST) strcpy(timing,pair_on()?"ON ":"OFF");
            }
            if(next_step) {
                if(mode!=next_mode) break; /* never benchmark a fallback */
                object_phase=0;
                snprintf(hint,sizeof hint,"Test %u/%u",step,steps);
                snprintf(hud,sizeof hud,"%s N%u",names[mode],count);
                strcpy(timing,hint);
            }
#else
            if(next_mode!=mode) select_mode(next_mode);
#endif
            if(sync_error) break;
            frames=0; report=av_vdp_now();
            if(play) {
                player.clock=report; /* exclude mode setup and replay pauses */
                if(manual.fire && live_mode(mode) && !shot_busy(&shot) && !battle.dead && !game.release)
                    shot.pending=1;
            }
#ifndef AGONZONE_RELEASE_BUILD
            if(next_step) warm_start=report; /* after upload and its fence */
            memset(sums,0,sizeof sums);
#endif
        }
#ifndef AGONZONE_RELEASE_BUILD
        p_down=p_key; c_down=c_key;
        real=play && !trial && !preview && !step && battle.world && full_mode(mode);
        if(battle.world && (measure || !full_mode(mode))) arcade.diagnostic=1;
#endif
        f_down=f_key; g_down=g_key;
        if(arcade.active) battle.controller=real?&arcade.driver:NULL;
        if(DEV_ONLY(play && !trial && preview!=SKY_VIEW && full_mode(mode) &&)
           game.state!=GAME_OVER && !battle.sound &&
           !options.mute && (!arcade.demo || options.demo_sound)) {
            if(!sound_setup.tried) {
                /* Exclude setup latency without dropping the steps already
                 * due at this input sample (including a pending shot). */
                uint32_t due=change?0:now-player.clock;
                sound_init();
                report=av_vdp_now();
                DEV_ONLY(last=report;)
                if(arcade.demo) arcade.start+=report-now;
                now=report;
                player.clock=now-due;
            }
            if(sound_setup.ready) battle.sound=&sound_events;
        }
#ifndef AGONZONE_RELEASE_BUILD
        if(load) count=key=='+'?count+8:count-8;
        if(bench.scene==BENCH_PLAY && !sound_setup.ready) break;
        if(measure) {
            if(pair_sound && !pair_motors()) { pair_error=1; break; }
            start_window(count,play,preview);
            if(mode>=OBJ_R) object_phase=0; /* independent of warm-up FPS */
            if(trial==RADAR_TEST) {
                radar=(Radar){0};
                sight_clock=0;
                if(pair_bg) bg_reset();
                last=av_vdp_now();
            }
            window_start=last;
        }
#endif

        /* PLAY and D share the confirmation path. Exclude test windows. */
        int normal=real DEV_ONLY(&& !recording);
        if(normal && !arcade.demo && (options.statistics || options.diag)) {
            if(!session.active) {
                session.last=change?report:now;
                session.active=1;
            }
        } else session.active=0;
        if(normal && arcade.refresh) {
            frames=0;
            session.display=session.samples=0;
            memset(session.interval,0,sizeof session.interval);
            report=change?report:now;
            hud[0]=0;
            arcade.refresh=0;
        }
#ifndef AGONZONE_RELEASE_BUILD
        unsigned ai_sample=0;
        if(trial==RADAR_TEST) {
            if(pair_bg) player.yaw=yaw=pair_yaw();
            if(pair_wld) player.z=camera.z=0;
            pair_frame(&camera,yaw);
            if(pair_wld) world_camera(&camera);
        } else
#endif
        if(DEV_ONLY(play && live_mode(mode) &&) !change) {
            DEV_ONLY(uint32_t begin=recording?av_vdp_now():0;)
            unsigned steps=game_steps(&player,now);
#ifndef AGONZONE_RELEASE_BUILD
            if(bench.scene==BENCH_PLAY) {
                /* Keep the stepper's batch intact, bounded by the PLAY budget. */
                uint32_t left=play_run.budget-play_run.completed;
                if(steps>left) steps=left;
            }
            if(preview || trial) test_step(preview,trial,steps,manual);
            else
#endif
            {
                manual.fire=game_fire(manual.fire);
                battle_play(&player,&shot,manual.drive,manual.turn,manual.fire,steps,
#ifndef AGONZONE_RELEASE_BUILD
                           recording?&game_stats:NULL,recording?&shot_stats:NULL,
                           landscape,landscape_count,&impacts,&enemy,recording?&enemy_stats:NULL,&battle);
#else
                           NULL,NULL,NULL,0,&impacts,&enemy,NULL,&battle);
#endif
                if(battle.world && game.state==GAME_OVER) steps=terrain.final_step;
#ifndef AGONZONE_RELEASE_BUILD
                if(bench.scene==BENCH_PLAY && session.active) {
                    /* A game over can end the batch early. Count only completed updates. */
                    for(unsigned i=0;i<steps;i++) av_benchmark_step_done(&play_run);
                    session.steps=play_run.completed;
                } else
#endif
                if(session.active && (BENCH_ACTIVE || options.report)) session.steps+=steps;
                sight_clock+=steps;
                if(battle.world || game.state!=GAME_OVER) bg_advance(steps,1);
            }
            DEV_ONLY(if(recording) ai_sample=record_simulation(trial,steps,av_vdp_now()-begin);)
            camera.x=player.x; camera.z=player.z; yaw=player.yaw;
        }
        DEV_ONLY(b_down=key=='b'||key=='B';)

        /* Draw before waiting: the first send confirms the previous frame. */
        int finishing=gp_pending;
        used=bytes=lines=visible=transformed=0;
        DEV_ONLY(fallbacks=0;)
        boxes=pyramids=tank_saved=0;
        missile_saved=disc_saved=0;
        DEV_ONLY(tx_ticks=transform_ticks=edge_ticks=0;)
        wait_ticks=0;
#ifdef AGONZONE_PROFILE
        profile_active=(mode==CPU);
#endif
#ifndef AGONZONE_RELEASE_BUILD
        uint32_t gstart=av_vdp_now();
#ifdef AGONZONE_PROFILE
        if(profile_active) gstart=profile_now();
#endif
#endif
        unsigned sight_bytes=0;
        /* A replay keeps the background metadata of its captured frame. */
        if(mode!=VDP_UART && mode!=VDP_BUF) memset(&bg,0,sizeof bg);
        hud_wire=hud_logical=hud_lines=0;
        DEV_ONLY(uint32_t xy_ticks=0;)
        DEV_ONLY(geometry=1;)
        pen_valid=0;
        DEV_ONLY(if(live_mode(mode))) {
            DEV_ONLY(replay_size=chunk_count=0;)
            emit(16); emit(18); emit(0); emit(battle.game?2:1);
            line((Point2){0,240},(Point2){639,240});
#ifndef AGONZONE_RELEASE_BUILD
            if(play && ((!trial && game.state!=GAME_OVER) || (pair_bg && (pair_disc || pair_kind || pair_wld || pair_on()))))
#else
            if(game.state!=GAME_OVER)
#endif
                draw_panorama(yaw);
            emit(18); emit(0); emit(2); pen_valid=0;
            PR_START(pm);
            mesh_offsets(offsets,yaw);
            PR_END(pm,PR_MESH);
#ifndef AGONZONE_RELEASE_BUILD
            if(play)
#endif
            {
                tank_frame=(TankFrame){0};
                thrust_points=0;
                DEV_ONLY(thrust_projected=0;)
                DEV_ONLY(if(preview!=SKY_VIEW || !bg_view.hide)) {
#ifndef AGONZONE_RELEASE_BUILD
                    if(battle.world || (pair_wld && wld.profile==1 && pair_on()))
                        draw_world(camera,yaw);
                    else for(const Obstacle *o=landscape;o<landscape+landscape_count && !sync_error;o++)
                        object((Point3){o->x,0,o->z},o->type,camera,yaw);
                    if(pair_wld) world_geometry_end();
#else
                    draw_world(camera,yaw);
#endif
                    if(enemy.mode && !sync_error) {
                        if(enemy.kind==MISSILE) draw_missile(camera,yaw);
                        else draw_tank(camera,yaw);
                    }
                }
                if(battle.debris && !sync_error) draw_debris(camera,yaw);
                if(shot.active && !sync_error) draw_shot(&shot,camera,yaw);
                if(battle.incoming.active && !sync_error) draw_shot(&battle.incoming,camera,yaw);
                if(impacts.live && !sync_error) for(unsigned i=0;i<IMPACT_SLOTS;i++)
                    if(impacts.slots[i].left) draw_impact(&impacts.slots[i],camera,yaw);
                DEV_ONLY(if(trial==RADAR_TEST && recording) pair_world();)
                disc_frame=(TankFrame){0};
                if(battle.saucer && battle.saucer->state!=SAUCER_WAIT && !sync_error)
                    draw_saucer(battle.saucer,camera,yaw);
                if(!sync_error && sight_visible()) {
#ifndef AGONZONE_RELEASE_BUILD
                    if(trial==SIGHT_TEST && game_stats.steps>32) {
                        sight_bytes=draw_sight(sight_test.form);
                        sight_test.frames++;
                        sight_test.wire+=sight_bytes;
                    } else if(!trial || trial==BATTLE_TEST || trial==CYCLE_TEST || trial==RADAR_TEST)
#endif
                        sight_bytes=draw_sight(sight_form(&player,enemy.mode?&enemy.body:NULL));
                }
                if(battle.glass && !sync_error) {
                    sight_bytes=draw_sight(PLAYER_DESTROYED_OVERLAY);
                    DEV_ONLY(if(trial==BATTLE_TEST && sight_bytes==6) glass_calls++;)
                }
                if(battle.game && !sync_error DEV_ONLY(&& (!trial || trial==RADAR_TEST || game_stats.steps>32))) {
#ifndef AGONZONE_RELEASE_BUILD
                    if(trial==CYCLE_TEST) cycle_board();
                    else
#endif
                        draw_board(&game);
                }
            }
#ifndef AGONZONE_RELEASE_BUILD
            else draw_reference(count,camera,yaw);
#endif
            if(sync_error) break;
            flush();
#ifndef AGONZONE_RELEASE_BUILD
            saved_v=transformed; saved_l=lines; saved_o=visible;
        } else if(mode>=OBJ_R) {
            object_points(object_phase++,0,OBJ_COUNT);
            xy_ticks=av_vdp_now()-gstart;
            unsigned n=object_encode(cmd,mode,0,OBJ_COUNT);
            send_bytes(cmd,n);
        } else if(mode==VDP_BUF) {
            send_bytes(buf_call,sizeof buf_call);
        } else {
            unsigned offset=0;
            for(unsigned i=0;i<chunk_count && !sync_error;i++) {
                send_bytes(replay+offset,chunks[i]); offset+=chunks[i];
            }
        }
        /* CPU can go a full second without another HUD. Finish after one
         * geometry pass rather than letting an old echo reach its deadline. */
        if(mode==CPU && gp_pending) complete_async(av_vdp_now());
        if(sync_error) break;
        if(mode==VDP_UART || mode==VDP_BUF) { transformed=saved_v; lines=saved_l; visible=saved_o; }
        geometry=0;
        uint32_t gtime=av_vdp_now()-gstart, gtx=tx_ticks;
        unsigned geom_bytes=mode>=OBJ_R?bytes-OBJ_PREFIX:bytes;
#ifdef AGONZONE_PROFILE
        if(profile_active) { ++profile_frames; profile_geometry+=profile_delta(gstart+wait_ticks,profile_now()); }
        profile_active=0;
#endif
        uint32_t fence=0, fence_start=gstart+gtime;
#else
        }
        if(sync_error) break;
        unsigned geom_bytes=bytes;
        uint32_t fence,fence_start=av_vdp_now();
#endif
        /* First geometry send has already handled D. Keep audio out of the
         * replay and geometry counters; TX is a subset of HUD_TX. */
        unsigned audio_bytes=0;
#ifndef AGONZONE_RELEASE_BUILD
        if(pair_sound) {
            if(pair_disc) pair_disc_audio();
            audio_bytes=audio.state.used;
        }
        else
#endif
        if(battle.sound) {
            if(game.state==GAME_OVER) {
                audio_bytes=sound_idle_all();
                battle.sound=NULL;
            } else audio_bytes=sound_frame(fence_start);
        }
        DEV_ONLY(uint32_t audio_tx=0;)
        if(audio_bytes) {
            DEV_ONLY(uint32_t before=av_vdp_now();)
            sound_send();
#ifndef AGONZONE_RELEASE_BUILD
            audio_tx=av_vdp_now()-before;
            tx_ticks+=audio_tx;
#endif
        }
        unsigned forward_bytes=0;
        /* CPU mode sends only a periodic HUD, not geometry or per-frame fences. */
        DEV_ONLY(if(mode!=CPU || av_vdp_now()-report>=120)) {
#ifndef AGONZONE_RELEASE_BUILD
            if(!normal) test_hud(hud,timing,play,trial,preview,step,yaw);
            else
#endif
            if(options.diag && hud[0]) {
                emit(18); emit(0); emit(3); emit(5);
                used=plot(cmd+used,4,8,464)-cmd;
                for(const char *p=hud;*p;p++) emit((uint8_t)*p);
                used=plot(cmd+used,4,8,448)-cmd;
                for(const char *p=timing;*p;p++) emit((uint8_t)*p);
                emit(4);
            }
            emit(23); emit(0); emit(0xc3); flush();
            if(sync_error) break;
            fence_start=av_vdp_now();
            fence=frame_fence(fence_start);
            forward_bytes=bytes+ack_bytes[variant]+audio_bytes;
        }
        if(finishing) commit_async();
        int observe=normal && (session.active || options.diag);
        if(DEV_ONLY(recording ||) observe) {
            sample.sent=geom_bytes;
            sample.forward=forward_bytes;
            sample.audio=audio_bytes;
            DEV_ONLY(sample.logical=mode>=OBJ_R?OBJ_LOGICAL:replay_size;)
            if(full_mode(mode)) {
                /* Expand successful SET/CALLs to their actual PLOT sizes. */
                sample.logical=geom_bytes+boxes*(96-49)+pyramids*(60-37)+tank_saved+missile_saved+disc_saved;
                sample.logical+=hud_logical-hud_wire;
                sample.logical+=bg.logical-bg.wire;
                if(sight_bytes==6) sample.logical+=(battle.glass?sizeof glass:sizeof sights[0])-6;
            }
        }
        if(observe) {
            session.display=options.diag;
            if(session.active && (BENCH_ACTIVE || options.report)) {
                sample.enemy_path=!tank_frame.bytes?0:enemy.kind==MISSILE?3+!!missile_saved:1+!!tank_saved;
                sample.disc_path=!disc_frame.bytes?0:5+!!disc_saved;
            }
            if(options.statistics)
                session.sent=(PlayConfig){terrain.seed,mode*VARIANTS+variant,
                                          sound_setup.ready && !options.mute,arcade.active,options.diag};
            if(sync_error) { if(session.active) session_error(); }
            else if(gp_pending) session.pending=session.active;
            else session_frame(fence_start+fence,session.active);
        }
        if(sync_error) break;
        DEV_ONLY(uint32_t cpu_ticks=gtime-gtx-wait_ticks;)
        if(!gp_pending) {
            DEV_ONLY(hud_add(cpu_ticks,fence);)
            count_frame();
        }
        now=av_vdp_now();
        /* Fixed-length HUD in the isolated comparison, independent of FPS. */
        int reported=DEV_ONLY(trial!=RADAR_TEST && mode<OBJ_R &&) frames && now-report>=120;
        if(normal) {
            if(options.diag && (reported || !hud[0])) {
                unsigned fps10=reported?(unsigned)(frames*1200UL/(now-report)):0;
                char minimum[12]="--";
                if(!arcade.demo && session.have_min)
                    snprintf(minimum,sizeof minimum,"%lu",(unsigned long)session.min);
                snprintf(hud,sizeof hud,"FPS %u.%u MIN %s %s-%c S %u AUTO %s GP %lu%s",
                         fps10/10,fps10%10,minimum,names[mode],'A'+variant,(unsigned)terrain.seed,
                         arcade.demo?"DEMO":arcade.active?"ON":"OFF",(unsigned long)session.errors,
                         sound_setup.tried && !sound_setup.ready?" NO AUDIO":"");
                snprintf(timing,sizeof timing,"O/V/L %u/%u/%u TX %u GEO %u AUD %u LOG %u",
                         visible,transformed,lines,interval_mean(TX_TOTAL,sample.forward),
                         interval_mean(TX_GEOM,sample.sent),interval_mean(TX_AUDIO,sample.audio),
                         interval_mean(TX_LOGICAL,sample.logical));
                if(reported) {
                    session.samples=0;
                    memset(session.interval,0,sizeof session.interval);
                }
            }
            if(reported) { frames=0; report=now; }
        }
#ifndef AGONZONE_RELEASE_BUILD
        else if(reported) {
            test_timing(hud,timing,play,count,yaw,geom_bytes,now-report,hint);
            report=now; frames=0;
        }
        /* D's new frame must not enter the report above. Its count and
         * residual time will be added together on successful completion. */
        if(gp_pending) hud_add(cpu_ticks,fence);
        if(trial==RADAR_TEST) {
            if(recording) pair_activity();
            pair_index++;
        }
        if(recording) {
            tail=reported?av_vdp_now():now;
            sample.report=reported;
            uint32_t *part=sample.part;
            uint32_t htx=tx_ticks-gtx;
            part[INPUT]=gstart-last;
            part[GEOM]=cpu_ticks;
            part[GEOM_TX]=gtx;
            part[HUD]=fence_start-(gstart+gtime)-htx;
            part[HUD_TX]=htx;
            part[FENCE]=fence;
            part[ADMIN]=now-fence_start-fence;
            part[REPORT]=tail-now;
            if(mode>=OBJ_R) object_xy_ticks[mode-OBJ_R]+=xy_ticks;
            sample.bg_wire=mode==CPU || mode==VDP_BUF?0:bg.wire;
            sample.bg_logical=bg.logical;
            if(full_mode(mode))
                sample.objects=(ObjectCounts){boxes,pyramids,visible-boxes-pyramids,fallbacks};
            sample.audio_tx=audio_tx;
            if(play && live_mode(mode)) {
                sample.tank=tank_frame;
                sample.comparison=trial!=TANK_TEST?ai_sample:game_stats.steps<=60?1:game_stats.steps<=120?2:0;
                if((trial==SIGHT_TEST || trial==CYCLE_TEST) && game_stats.steps)
                    sample.comparison=game_stats.steps<=32?1:game_stats.steps<=64?2:0;
                if(trial==CYCLE_TEST && cycle.update_frame) sample.comparison=3;
            }
        }
#endif
    }
    uint32_t elapsed=options.statistics?av_vdp_now()-start:0;
#ifndef AGONZONE_RELEASE_BUILD
    if(sync_error && recording) recording->error=sync_error;
    recording=NULL;
#endif
    sound_release();
    battle.sound=NULL;
    object_release(!sync_error);
    /* A failed transport still sends both restore blocks, exactly once. */
    av_vdp_leave_split(&transport,0);
#ifndef AGONZONE_RELEASE_BUILD
    if(bench.scene) return sync_error || object_failed || pair_error;
#ifdef AGONZONE_PROFILE
    profile_report();
#endif
#endif
    if(options.statistics) {
        printf("AGONZONE %s - %lu frames / %lu MOS ticks\n",AGONZONE_VERSION,(unsigned long)total,(unsigned long)elapsed);
        if(session.count.lo || session.count.hi || session.errors) session_report();
        else if(battle.world) printf("World seed=%u\n",(unsigned)terrain.seed);
    }
#ifndef AGONZONE_RELEASE_BUILD
    if(sync_error==REPLAY_LIMIT) printf("STOP: replay capacity exceeded\n");
    else
#endif
        if(sync_error==PIXEL_TIMEOUT) printf("STOP: pixel timeout\n");
    else if(sync_error==RESIDENT_ERROR) printf("STOP: resident transport error\n");
    else if(sync_error==AUDIO_ERROR) printf("STOP: audio output error\n");
        else if(sync_error) printf("%s-%c STOP: GP %s (err=%u)\n",names[mode],'A'+variant,
                              sync_error==GP_TIMEOUT?"timeout":"mismatch",(unsigned)sync_error);
    if(options.statistics DEV_ONLY(|| trial || step || !battle.world)) setup_print();
    else if(object_failed) printf("P unavailable: buffer check failed, ID 5A%02X\n",object_failed);
#ifndef AGONZONE_RELEASE_BUILD
    return test_report(trial,score_result,listen_result);
#else
    return sync_error?sync_error:object_failed!=0;
#endif
}

#include "csv.inc"
#ifndef AGONZONE_PROJECTION_TEST
#include "cli.inc"
#ifndef AGONZONE_RELEASE_BUILD
#include "dev/benchmark.inc"
#endif
#endif

int main(int argc,char **argv) {
#ifdef AGONZONE_PROJECTION_TEST
    (void)argc; (void)argv;
    return agonzone_projection_test();
#else
    ParsedOptions parsed={0};
    av_cli_args args;
    switch(av_cli_parse(&args,argc,argv,cli_options,&parsed)) {
        case AV_CLI_VERSION:
            puts("AGONZONE " AGONZONE_RELEASE " " BUILD_NAME);
            return 0;
        case AV_CLI_HELP:
            puts("AGONZONE " AGONZONE_RELEASE " " BUILD_NAME "\n--help / --version\n--aspect=4:3|16:9 [4:3]\n"
                 "--seed=N  1..65535\n--auto=off|full [off]\n--[no-]diag [off]\n"
                 "--[no-]sound [on]\n--[no-]demo-sound [off, requires sound]\n"
                 "--[no-]highscore [on, except seed, demo or any auto use]\n"
                 "--statistics  print session statistics [off]\n"
                 "--report  enable statistics and save /azsession-" AGONZONE_RELEASE "[-001..-999].csv\n"
#ifndef AGONZONE_RELEASE_BUILD
                 "--benchmark[=quick|full]  suite CSV, Q/Esc abort\n"
                 "--benchmark=sound|motor  SOUND pair: OFF vs ON or motors only\n"
                  "CSV: /agonzone-bench-v2-000001.csv through 999999\n"
                 "Benchmarks require sound; override report, auto, diag and scores.\n"
                 "Aspect applies throughout; seed sets AUTO only [42].\n"
#endif
                 "PLAY: arrows or joystick, Space/fire, A auto, D diagnostics,\n"
                 "Tab pause, G renderer, Q/Esc exit. R enemy fire, E enemy,\n"
                 "F acknowledgement."
#ifndef AGONZONE_RELEASE_BUILD
                 " P detail timing."
#endif
                 );
            return 0;
        case AV_CLI_OK:
            break;
        default:
            printf("Invalid option: %s\nUse --help\n",argv[args.error_index]);
            return 1;
    }
    const av_config_profile *profile=NULL;
#ifndef AGONZONE_RELEASE_BUILD
    if(parsed.suite && parsed.game.mute) {
        puts("Benchmark requires sound");
        return 1;
    }
    /* Skip the aspect variable for suites, but read descriptive metadata. */
    static const av_config_profile suite={AV_ASPECT_UNSET};
    av_benchmark_result result;
    if(parsed.suite) {
        if(resolve_suite(&result,parsed.suite,args.seed)!=AV_BENCHMARK_OK) return 1;
        parsed.game.benchmark=result.profile->id;
        profile=&suite;
    }
#endif
    av_config config;
    if(av_config_resolve(&config,&args.config,profile,
                         DEV_ONLY(profile?av_mos_env_read:) aspect_env,NULL)!=AV_CONFIG_OK)
        return 1;
    options=parsed.game;
    fixed_seed=args.seed;
    widescreen=config.aspect.value==AV_ASPECT_16_9;
#ifndef AGONZONE_RELEASE_BUILD
    memset(&bench,0,sizeof bench);
    if(options.benchmark) return benchmark_suite(&result,&config,&parsed,&args);
#endif
    int status=run(FULL_P,ACK_ASYNC,START_TITLE);
    if(options.report && !session_export(status)) return 1;
    return status;
#endif
}
