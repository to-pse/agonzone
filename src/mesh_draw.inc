/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

static Point3 offsets[8];
static void object_mesh(Point3 center, int type, Point3 camera, uint8_t yaw,int scale) {
    DEV_ONLY(uint32_t t=detailed?getsysvar_time():0;)
    PR_START(po);
    Point3 raw=camera_raw(center,camera,yaw);
    Point3 c=camera_finish(raw);
    int cx=(int)c.x, cz=(int)c.z;
    /* Yaw-only box/pyramid: XZ radius < 56.571, rounded depth offset <= 58.
     * The side margin covers rotation, near clipping and the leftmost pixel. */
    /* Rounded center components < 23200; 5*23200+432 fits signed ADL int. */
    /* Horizontal half-frustum: 5*z/4 or 5*z/3. The same conservative
     * margins cover both: the X coefficient only decreases. */
    int side=widescreen?3*cx:4*cx, z5=5*cz;
    int outer=z5+432;
    if(cz < -42 || (scale<0 && cz>1800) || side>outer || side < -outer) {
        PR_END(po,PR_OBJ);
        DEV_ONLY(if(detailed) transform_ticks+=getsysvar_time()-t;)
        return;
    }
    /* With camera Y=45, z>=50 keeps all mesh heights on screen.
     * The inward margin bounds both sides for every rotated corner. */
    int inner=z5-400;
    int inside=cz>=108 && side < inner && side > -inner;
    PR_END(po,PR_OBJ);
    int pyramid=type==PYRAMID;
    MeshVertex v[8]; MeshPoint p[8]; uint8_t codes[8], front[8]; unsigned n=pyramid?5:8;
    static const Point3 apex={0,PYRAMID_HEIGHT,0};
    unsigned before=lines;
    for(unsigned i=0;i<n;i++) {
        const Point3 *offset=(pyramid && i==4)?&apex:&offsets[i];
        PR_START(pm);
        mesh_vertex(&v[i],&raw,offset);
        if(type==LOW_BOX && i>=4) v[i].y=(int)raw.y+LOW_HEIGHT;
        PR_END(pm,PR_MESH);
        if(!inside) {
            front[i]=v[i].z>=16;
            if(!front[i]) continue;
        }
        /* Cube top vertices have exactly the same X/Z as their base.
         * The corresponding base was already projected in this loop. */
        mesh_project(&p[i],&v[i],(!pyramid && i>=4)?&p[i-4]:NULL);
        if(!inside) codes[i]=(uint8_t)code(p[i]);
    }
    transformed+=n;
#ifndef AGONZONE_RELEASE_BUILD
    if(scale>=0 && scale<256 && !shrink_mesh(p,codes,n,c,scale)) return;
    if(detailed) { transform_ticks+=getsysvar_time()-t; t=getsysvar_time(); }
    uint32_t tx_before=detailed?tx_ticks+wait_ticks:0;
#endif
    if(inside && mode==FULL_P) {
        if(emit_program(p,pyramid)) {
            visible++;
            DEV_ONLY(if(detailed) edge_ticks+=(getsysvar_time()-t)-(tx_ticks+wait_ticks-tx_before);)

            return;
        }
        if(sync_error) return;
        DEV_ONLY(fallbacks++;)
    }
    const uint8_t (*table)[4]=pyramid?pyramid_edges:edges;
    const unsigned char *points=(const unsigned char *)&p;
    for(unsigned i=0;i<(pyramid?8:12) && !sync_error;i++) {
        const uint8_t *edge=table[i];
        const MeshPoint *pa=(const MeshPoint *)(points+edge[2]);
        const MeshPoint *pb=(const MeshPoint *)(points+edge[3]);
        if(inside) { emit_line(pa,pb); continue; }
        unsigned a=edge[0], b=edge[1];
        Point2 x,y;
        if(front[a] && front[b]) {
            unsigned ca=codes[a], cb=codes[b];
            if(ca&cb) continue;
            if(!(ca|cb)) { emit_line(pa,pb); continue; }
            x=(Point2){pa->x,pa->y}; y=(Point2){pb->x,pb->y};
        } else {
            /* Widen before interpolation, including all differences/products. */
            Point3 va={v[a].x,v[a].y,v[a].z}, vb={v[b].x,v[b].y,v[b].z};
            if(!project_edge(va,vb,&x,&y)) continue;
        }
        line(x,y);
    }
    if(lines!=before) visible++;
    DEV_ONLY(if(detailed) edge_ticks+=(getsysvar_time()-t)-(tx_ticks+wait_ticks-tx_before);)
}
#ifndef AGONZONE_RELEASE_BUILD
static void object(Point3 center,int type,Point3 camera,uint8_t yaw) {
    object_mesh(center,type,camera,yaw,-1);
}
#endif
