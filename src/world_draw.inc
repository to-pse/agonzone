/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Iterate in spatial order, not physical slot order. No address generation
 * or vertex scaling in the normal path. Squared distances fit signed ADL. */
static void draw_world(Point3 camera,uint8_t yaw) {
#ifndef AGONZONE_RELEASE_BUILD
    int radius=ranges[wld.range].radius,limit=radius*radius;
    unsigned centers=0,band=0;
#else
    int radius=PLAY_RADIUS,limit=radius*radius;
#endif
    int start=terrain.x.head+RING-HALF_RING;
    if(start>=RING) start-=RING;
    int iz=terrain.z.head+RING-HALF_RING;
    for(int z=-HALF_RING*CELL;z<=HALF_RING*CELL;z+=CELL,iz++) {
        if(iz>=RING) iz-=RING;
        int dz=z-(int)camera.z;
        if(dz>=radius+128 || dz<=-radius-127) continue;
        const Cell *row=terrain.ring[iz];
        /* Walk the suffix then the prefix; only the pointer wraps, never X. */
        int x=-HALF_RING*CELL;
        const Cell *first=row+start;
        for(int part=0;part<2;part++) {
            const Cell *cell=part?row:first,*end=part?first:row+RING;
            for(;cell!=end && !sync_error;cell++,x+=CELL) {
                if(cell->type==EMPTY_CELL) continue;
                int dx=x+cell->x-(int)camera.x,d=dz+cell->z;
                if(dx<=-radius || dx>=radius || d<=-radius || d>=radius) continue;
                int sq=dx*dx+d*d;
                if(sq>=limit) continue;
                int scale=256;
#ifndef AGONZONE_RELEASE_BUILD
                if(wld.fade && limit-sq<256*ranges[wld.range].divisor) {
                    scale=(limit-sq)/ranges[wld.range].divisor;
                    band++;
                }
                centers++;
#endif
                object_mesh((Point3){x+cell->x,0,z+cell->z},cell->type,camera,yaw,scale);
            }
        }
    }
#ifndef AGONZONE_RELEASE_BUILD
    if(pair_wld && recording) { wr[1].centers+=centers; wr[1].band+=band; }
#endif
}
