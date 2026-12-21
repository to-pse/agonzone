/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

enum { AUTO_KEY=1, DIAG_KEY=2, PAUSE_KEY=4 };
static unsigned button_edges(void) {
    unsigned buttons=((vdp_getKeyMap(8)&2)?AUTO_KEY:0) |
                     ((vdp_getKeyMap(6)&4)?DIAG_KEY:0) |
                     ((vdp_getKeyMap(12)&1)?PAUSE_KEY:0);
    unsigned edge=buttons&~arcade.held;
    arcade.held=buttons;
    if(edge&DIAG_KEY) {
        options.diag^=1;
        arcade.refresh=1;
    }
    return edge;
}

/* Keyboard and both joystick ports share the direction/fire bits in
 * PLAY, attract mode and initials entry. */
static unsigned read_buttons(void) {
    uint16_t j=getJoystickButtons();
    return ((joystick1_UP(j) || joystick2_UP(j) || (vdp_getKeyMap(7)&2))?1:0) |
           ((joystick1_DOWN(j) || joystick2_DOWN(j) || (vdp_getKeyMap(5)&2))?2:0) |
           ((joystick1_LEFT(j) || joystick2_LEFT(j) || (vdp_getKeyMap(3)&2))?4:0) |
           ((joystick1_RIGHT(j) || joystick2_RIGHT(j) || (vdp_getKeyMap(15)&2))?8:0) |
           ((joystick1_BUTTON1(j) || joystick2_BUTTON1(j) || (vdp_getKeyMap(12)&4))?16:0);
}

static Control manual_control(unsigned buttons) {
    arcade.neutral&=buttons;
    buttons&=~arcade.neutral;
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
