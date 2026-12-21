/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static unsigned thrust_points;
DEV_ONLY(static unsigned thrust_projected;)
enum { MISSILE_VERTICES=21, MISSILE_SAVED=6*sizeof missile_runs-(11+4*MISSILE_VERTICES+6) };
static uint8_t missile_saved,disc_saved;
static int emit_flight(const MeshPoint *p,const uint8_t *codes,unsigned count,int flash);

static void draw_missile(Point3 camera,uint8_t yaw) {
    const Player *t=&enemy.body;
    Point3 raw=camera_raw((Point3){t->x,0,t->z},camera,yaw);
    Point3 center=camera_finish(raw);
    int side=(widescreen?3:4)*(int)center.x,z=(int)center.z;
    int outer=5*z+9*88+8;
    if(z+88<16 || side>outer || side< -outer) return;
    uint8_t angle=t->yaw-yaw;
    int sn=sin_q14(angle),cs=sin_q14((uint8_t)(angle+64));
    MeshVertex v[MISSILE_VERTICES];
    MeshPoint p[MISSILE_VERTICES];
    uint8_t codes[MISSILE_VERTICES];
    unsigned projected=0;
    for(unsigned i=0;i<MISSILE_VERTICES;i++) {
        const int8_t *q=missile_model[i];
        Point3 offset={q[0]*cs+q[2]*sn,q[1]+6*enemy.flight.height,q[2]*cs-q[0]*sn};
        mesh_vertex(v+i,&raw,&offset);
        if(v[i].z<16) { codes[i]=16; continue; }
        mesh_project(p+i,v+i,NULL);
        codes[i]=code(p[i]);
        projected++;
    }
    unsigned start=(mode==CPU?replay_size:bytes)+used,before=lines;
    if(mode==FULL_P && emit_flight(p,codes,MISSILE_VERTICES,0)) {
        missile_saved=MISSILE_SAVED;
    } else for(unsigned r=0;r<6;r++) {
        pen_valid=0;
        for(unsigned i=missile_breaks[r]+1;i<missile_breaks[r+1] && !sync_error;i++) {
            unsigned a=missile_runs[i-1],b=missile_runs[i];
            if(codes[a]&codes[b]) continue;
            if(!(codes[a]|codes[b])) emit_line(p+a,p+b);
            else line(codes[a]==16?project_cut(v[a],v[b]):(Point2){p[a].x,p[a].y},
                      codes[b]==16?project_cut(v[b],v[a]):(Point2){p[b].x,p[b].y});
        }
    }
    /* Expanding ground spray, independent of the body altitude. */
    int phase=enemy.flight.thrust,radius=3+phase*22/7;
    for(unsigned i=0;i<4 && !sync_error;i++) {
        Point3 off={radius*cs,18-phase*18/7,-radius*sn};
        int old=sn; sn=cs; cs=-old;
        mesh_vertex(v,&raw,&off);
        if(v->z<16) continue;
        mesh_project(p,v,NULL);
#ifndef AGONZONE_RELEASE_BUILD
        thrust_projected++;
#endif
        projected++;
        if(code(*p)) continue;
        if(used+6>sizeof cmd) flush();
        if(sync_error) return;
        used=plot(cmd+used,0x45,p->x,p->y)-cmd;
        thrust_points++;
    }
    pen_valid=0;
    transformed+=projected;
    tank_frame=(TankFrame){projected,lines-before,(mode==CPU?replay_size:bytes)+used-start};
    lines+=thrust_points;
}
