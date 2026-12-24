/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static uint8_t menu_input(void) {
    /* Sample the first rotation, then release and start on the score page. */
    /* The rotation's point deadline and reply now consume two clock
     * samples. Keep the second turn at age 1198, just before expiry. */
    static const unsigned advance[]={8,1182,0,0,0,1190,0,0};
    static const unsigned images[]={1,2,3,4,4,4,4,4};
    if(game.lives) {
        assert(menu_step>=8 && !shot_busy(&shot) && arcade.start_fire);
        assert(active_port==(menu_case==2?AV_JOY_2:AV_JOY_1));
        return frame++?'q':menu_case==3?' ':0;
    }
    assert(menu_step<8 && !enemy.ai.age && !game.score && !shot.active);
    assert(score_frames==images[menu_step]);
    clock_ticks+=advance[menu_step];
    ++menu_step;
    if(menu_case==3 && menu_step>=8) matrix[12]=4;
    return menu_step==1?'R':0;
}

static uint16_t menu_stick(void) {
    if(menu_step<7) return 0xdfff;
    if(menu_step==7 || menu_case==3) return UINT16_MAX;
    return menu_case==1?0xdfff:0xefff;
}

static void check_menu(unsigned scenario) {
    menu_case=scenario;
    hybrid=H_SCENES;
    vars[0x37]=254;
    if(scenario==3) length[OBJ_IDS]=9;
    int result=scenario==2?run(FULL,ACK_GP,START_TITLE):launch();
    assert(result==(scenario==3) && !live && !gp_pending && sd_opens==3 && !sd_writes);
    assert(game.lives==START_LIVES && !game.score && battle.disabled);
    assert(menu_sync==title_frames && title_frames==3);
    assert(mode==(scenario==1?FULL_P:FULL) && variant==(scenario==2?ACK_GP:ACK_ASYNC));
    if(scenario==1) {
        /* FULL-P setup, one late claim, then two page length checks.
         * Page writes add neither a renewal claim nor a point fence. */
        assert(cursor_queries==231+2+2 && point_queries==1+title_frames+1);
        assert(released==OBJ_IDS+1 && group_closed());
    }
    if(scenario==3) assert(length[OBJ_IDS]==9 && object_failed==SCORE_PAGE);
}
