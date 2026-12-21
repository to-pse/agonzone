/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

static void draw_reference(unsigned count,Point3 camera,uint8_t yaw) {
    for(unsigned i=0;i<count && !sync_error;i++) {
        int x=((int)(i%8)-4)*220+110;
        int z=(int)(i/8)*220+220;
        object((Point3){x,0,z},i&1,camera,yaw);
    }
}
