/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
static Saucer saucer;
static TankFrame disc_frame;
enum { DISC_BOUND=62, DISC_VERTICES=17 };
static const int8_t disc_model[DISC_VERTICES][3]={
    {0,40,15},{10,40,10},{15,40,0},{10,40,-10},
    {0,40,-15},{-10,40,-10},{-15,40,0},{-10,40,10},
    {0,55,60},{42,55,42},{60,55,0},{42,55,-42},
    {0,55,-60},{-42,55,-42},{-60,55,0},{-42,55,42},{0,80,0}
};
/* Each run covers two edges of each ring, two ribs and two spokes. */
static const uint8_t disc_runs[4][9]={
    {0,1,9,16,8,9,10,2,1}, {2,3,11,16,10,11,12,4,3},
    {4,5,13,16,12,13,14,6,5}, {6,7,15,16,14,15,8,0,7}
};
enum { DISC_SAVED=6*sizeof disc_runs-(11+4*DISC_VERTICES+6) };

static void draw_saucer(const Saucer *u,Point3 camera,uint8_t yaw) {
    Point3 raw=camera_raw((Point3){u->x>>5,0,u->z>>5},camera,yaw);
    Point3 center=camera_finish(raw);
    int side=(widescreen?3:4)*(int)center.x,z=(int)center.z;
    int outer=5*z+9*DISC_BOUND+8;
    if(z+DISC_BOUND<16 || side>outer || side< -outer) return;
    uint8_t angle=u->yaw-yaw;
    int s=sin_q14(angle),c=sin_q14((uint8_t)(angle+64));
    MeshVertex v[DISC_VERTICES];
    MeshPoint p[DISC_VERTICES];
    uint8_t codes[DISC_VERTICES];
    for(unsigned i=0;i<DISC_VERTICES;i++) {
        const int8_t *q=disc_model[i];
        Point3 offset={q[0]*c+q[2]*s,q[1],q[2]*c-q[0]*s};
        mesh_vertex(v+i,&raw,&offset);
        if(v[i].z<16) { codes[i]=16; continue; }
        mesh_project(p+i,v+i,NULL);
        codes[i]=code(p[i]);
        disc_frame.vertices++;
    }
    transformed+=disc_frame.vertices;
    unsigned before=lines;
    unsigned start=(mode==CPU?replay_size:bytes)+used;
    int flash=u->state==SAUCER_FLASH;
    if(mode==FULL_P && emit_flight(p,codes,DISC_VERTICES,flash)) {
        disc_saved=DISC_SAVED;
    } else for(unsigned i=0;i<4;i++) {
        pen_valid=0;
        for(unsigned j=0;j<8;j++) {
            unsigned a=disc_runs[i][j],b=disc_runs[i][j+1];
            if(codes[a]&codes[b]) continue;
            MeshPoint x,y;
            if(codes[a]|codes[b]) {
                Point2 from=codes[a]==16?project_cut(v[a],v[b]):(Point2){p[a].x,p[a].y};
                Point2 to=codes[b]==16?project_cut(v[b],v[a]):(Point2){p[b].x,p[b].y};
                if(!screen_clip(&from,&to)) continue;
                x=(MeshPoint){from.x,from.y}; y=(MeshPoint){to.x,to.y};
            } else { x=p[a]; y=p[b]; }
            if(lines==before && flash) {
                if(used+3>sizeof cmd) flush();
                if(sync_error) return;
                emit(18); emit(0); emit(3);
            }
            emit_line(&x,&y);
            if(sync_error) return;
        }
    }
    if(lines!=before && flash) {
        if(used+3>sizeof cmd) flush();
        if(sync_error) return;
        emit(18); emit(0); emit(2);
    }
    pen_valid=0;
    disc_frame.edges=lines-before;
    disc_frame.bytes=(mode==CPU?replay_size:bytes)+used-start;
}
