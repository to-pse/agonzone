/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

static const volatile uint8_t *keymap;
static uint8_t active_port=AV_JOY_1;

enum { AUTO_KEY=1, DIAG_KEY=2, PAUSE_KEY=4 };
static unsigned button_edges(void) {
    unsigned buttons=((keymap[8]&2)?AUTO_KEY:0) |
                     ((keymap[6]&4)?DIAG_KEY:0) |
                     ((keymap[12]&1)?PAUSE_KEY:0);
    unsigned edge=buttons&~arcade.held;
    arcade.held=buttons;
    if(edge&DIAG_KEY) {
        options.diag^=1;
        arcade.refresh=1;
    }
    return edge;
}

/* AGONOIDS I09/I17: detect each start source independently. The last
 * attract sample becomes the mask of held sources on entry to PLAY. */
enum { START_JOY1=1, START_JOY2=2, START_SPACE=4, START_ALL=7 };
static uint8_t start_buttons(const av_input_sample *s) {
    return ((s->joy1&AV_INPUT_FIRE1)?START_JOY1:0) |
           ((s->joy2&AV_INPUT_FIRE1)?START_JOY2:0) |
           ((s->keys&AV_INPUT_FIRE1)?START_SPACE:0);
}

static int start_pressed(void) {
    av_input_sample sample;
    av_mos_input_read(&sample,keymap);
    uint8_t fire=start_buttons(&sample);
    uint8_t edge=fire&~arcade.start_fire;
    arcade.start_fire=fire;
    if(edge&START_JOY1) active_port=AV_JOY_1;
    else if(edge&START_JOY2) active_port=AV_JOY_2;
    return edge!=0;
}

static unsigned read_buttons(void) {
    av_input_sample sample;
    av_mos_input_read(&sample,keymap);
    unsigned buttons=av_input_union(&sample,active_port)&(AV_INPUT_DIRECTIONS|AV_INPUT_FIRE1);
    if(arcade.start_fire) {
        unsigned sources=START_SPACE|(active_port==AV_JOY_1?START_JOY1:START_JOY2);
        if(!(av_input_gate(&arcade.start_fire,start_buttons(&sample))&sources))
            buttons&=~AV_INPUT_FIRE1;
    }
    return buttons;
}

static Control manual_control(unsigned buttons) {
    buttons=av_input_gate(&arcade.neutral,buttons);
    return (Control){!!(buttons&1)-!!(buttons&2),!!(buttons&8)-!!(buttons&4),
                     !!(buttons&16)};
}

/* Require a release after game over, then consume the start press until
 * released again. Sample only live inputs, not forced-up replay keys. */
static int game_fire(int fire) {
    if(!fire) { game.release=0; return 0; }
    if(game.release) return 0;
    if(game.state!=GAME_OVER) return 1;
    if(battle.world) play_start(); else new_game();
    game.release=1;
    return 0;
}

static int exit_scores(void) {
    uint8_t key=vdp_getKeyCode();
    return key==27 || key=='q' || key=='Q';
}
