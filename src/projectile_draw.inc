/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* A camera-facing diamond: every vertex has the same depth. Transform
 * the relative position, since a shot can pass the player's world limit. */
static void draw_shot(const Projectile *round,Point3 camera,uint8_t yaw) {
    enum { RADIUS=8 };
    Point3 rel={round->x-(int)camera.x,SHOT_Y-camera.y,round->z-(int)camera.z};
    Point3 c=camera_transform(rel,(Point3){0,0,0},yaw);
    if(c.z<16) return;
    Point2 p[4];
    p[0]=project_vertex((Point3){c.x,c.y+RADIUS,c.z});
    p[1]=project_vertex((Point3){c.x+RADIUS,c.y,c.z});
    p[2]=project_vertical((Point3){c.x,c.y-RADIUS,c.z},p[0].x);
    p[3]=project_vertex((Point3){c.x-RADIUS,c.y,c.z});
    /* Preserve a one-pixel radius if truncation collapses either axis. */
    if(p[0].y==p[2].y) { p[0].y--; p[2].y++; }
    if(p[1].x==p[3].x) { p[1].x++; p[3].x--; }
    transformed+=4;
    MeshPoint saved=pen;
    int valid=pen_valid,started=0;
    for(unsigned i=0;i<4;i++) {
        Point2 a=p[i],b=p[(i+1)&3];
        if(!screen_clip(&a,&b)) continue;
        if(!started) {
            if(used+60>sizeof cmd) flush(); /* colours, 4 MOVE/DRAW, restore */
            if(sync_error) return;
            emit(18); emit(0); emit(3);
            pen_valid=0; started=1;
        }
        emit_line(&(MeshPoint){a.x,a.y},&(MeshPoint){b.x,b.y});
    }
    if(started) {
        emit(18); emit(0); emit(2);
        if(valid) used=plot(cmd+used,4,saved.x,saved.y)-cmd;
        pen=saved; pen_valid=valid;
    }
}
/* Project the anchor and one radius in doubled coordinates. All eight
 * spokes lie in the same camera-facing plane, including at the near cut. */
static void draw_impact(const Impact *e,Point3 camera,uint8_t yaw) {
    static const uint8_t radii[IMPACT_PHASES]={4,9,14,19,24};
    static const int8_t rays[8][2]={
        {4,0},{3,3},{0,4},{-3,3},{-4,0},{-3,-3},{0,-4},{3,-3}
    };
    Point3 rel={e->point.x2-2*(int)camera.x,2*(SHOT_Y-camera.y),
                e->point.z2-2*(int)camera.z};
    Point3 c=camera_transform(rel,(Point3){0,0,0},yaw);
    if(c.z<32) return;
    Point2 center=project_vertex(c);
    c.y+=2*radii[(IMPACT_LIFE-e->left)/PHASE_TICKS];
    int r=(int)(center.y-project_vertical(c,center.x).y);
    transformed+=2;
    if(r>56) r=56;
    if(r<3) r=3;
    MeshPoint saved=pen;
    int valid=pen_valid,started=0;
    for(unsigned i=0;i<8;i++) {
        int dx=r*rays[i][0]/4,dy=r*rays[i][1]/4;
        Point2 a={center.x+aspect_dx(dx/4),center.y+dy/4},b={center.x+aspect_dx(dx),center.y+dy};
        if(!screen_clip(&a,&b)) continue;
        if(!started) {
            if(used+108>sizeof cmd) flush();
            if(sync_error) return;
            emit(18); emit(0); emit(3);
            pen_valid=0; started=1;
        }
        emit_line(&(MeshPoint){a.x,a.y},&(MeshPoint){b.x,b.y});
    }
    if(started) {
        emit(18); emit(0); emit(2);
        if(valid) used=plot(cmd+used,4,saved.x,saved.y)-cmd;
        pen=saved; pen_valid=valid;
    }
}
