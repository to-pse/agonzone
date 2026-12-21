/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Local +Z is forward. Centred at ground level on the collision circle. */
static const int8_t tank_model[][3]={
    /* Broad ground contact, shoulder and sloping deck. */
    {-26,0,-30},{26,0,-30},{26,0,29},{-26,0,29},
    {-28,11,-34},{28,11,-34},{28,11,34},{-28,11,34},
    {-23,24,-27},{23,24,-27},{22,24,20},{-22,24,20},
    /* Raked turret, offset aft. */
    {-20,24,-23},{20,24,-23},{20,24,15},{-20,24,15},
    {-14,46,-16},{14,46,-16},{14,46,4},{-14,46,4},
    /* Breech and square muzzle. */
    {-3,34,10},{3,34,10},{3,40,7},{-3,40,7},
    {-2,35,62},{2,35,62},{2,39,62},{-2,39,62}
};
static const int8_t super_model[][3]={
    {-28,0,-30},{28,0,-30},{18,0,34},{-18,0,34},
    {-27,16,-32},{27,16,-32},{17,5,33},{-17,5,33},
    {-21,24,-29},{21,24,-29},{8,9,29},{-8,9,29},
    {-20,20,-26},{20,20,-26},{19,16,11},{-19,16,11},
    {-14,46,-16},{14,46,-16},{14,46,4},{-14,46,4},
    {-7,32,4},{0,39,4},{7,32,4},{-7,32,62},{0,39,62},{7,32,62},
    {0,46,-16},{0,60,-16}
};
/* Two open sections, three rails, then the mast. */
static const uint8_t super_gun[][2]={
    {21,20},{20,23},{23,24},{24,25},{25,22},{22,21},{21,24},{26,27}
};
static const uint8_t tank_edges[][2]={
    {0,1},{1,2},{2,3},{3,0},{0,4},{4,5},{5,6},{6,7},{7,4},
    {4,8},{8,9},{9,10},{10,11},{11,8},{1,5},{5,9},{2,6},{6,10},{3,7},{7,11},
    {12,13},{13,14},{14,15},{15,12},{12,16},{16,17},{17,18},{18,19},{19,16},
    {13,17},{14,18},{15,19},
    {20,24},{24,25},{25,21},{22,26},{26,27},{27,23},{25,26},{27,24}
};
enum { TANK_VERTICES=sizeof tank_model/sizeof *tank_model,
       TANK_EDGES=sizeof tank_edges/sizeof *tank_edges, TANK_BOUND=64 };
typedef struct { unsigned vertices,edges,bytes; } TankFrame;
static Enemy enemy;
static TankFrame tank_frame;
enum { TANK_WIRE=11+4*TANK_VERTICES+3*6, TANK_PLOTS=52, SUPER_PLOTS=50 };
static unsigned tank_saved;
static int emit_tank(const MeshPoint *p,const uint8_t *codes,int super);

/* Five armour rings and the gun, or six missile triangles. Derive poses
 * directly from the simulation countdown, even off camera. */
static void draw_debris(Point3 camera,uint8_t yaw) {
    static const int8_t flight[FRAGMENTS][4]={
        {-5,2,2,1},{5,1,3,-2},{-2,5,4,-3},{3,-3,5,3},{-3,-2,7,2},{6,3,6,-1}
    };
    int t=DEBRIS_TIME-battle.debris;
    int rocket=enemy.kind==MISSILE;
    const int8_t (*model)[3]=enemy.kind==SUPER_TANK?super_model:tank_model;
    const uint8_t (*weapon)[2]=enemy.kind==SUPER_TANK?super_gun:tank_edges+32;
    int lift=rocket?6*enemy.flight.height*battle.debris/DEBRIS_TIME:0;
    for(unsigned i=0;i<FRAGMENTS && !sync_error;i++) {
        const int8_t *f=flight[i];
        Point3 raw=camera_raw((Point3){enemy.body.x+t*f[0]/4,lift+t*(DEBRIS_TIME-t)*f[2]/128,
                                      enemy.body.z+t*f[1]/4},camera,yaw);
        uint8_t a=enemy.body.yaw-yaw+t*f[3];
        int sn=sin_q14(a),cs=sin_q14(a+64);
        MeshVertex v[8];
        MeshPoint p[8];
        uint8_t codes[8];
        int gun=!rocket && i==FRAGMENTS-1;
        unsigned n=rocket?3:gun?8:4;
        for(unsigned j=0;j<n;j++) {
            const int8_t *q=rocket?missile_model[missile_parts[i][j]]:model[i*4+j];
            Point3 off={q[0]*cs+q[2]*sn,q[1],q[2]*cs-q[0]*sn};
            mesh_vertex(v+j,&raw,&off);
            if(v[j].z<16) codes[j]=16;
            else {
                mesh_project(p+j,v+j,NULL);
                codes[j]=code(p[j]); transformed++;
            }
        }
        for(unsigned j=0;j<n;j++) {
            unsigned u=gun?weapon[j][0]-20u:j;
            unsigned w=gun?weapon[j][1]-20u:j+1==n?0:j+1;
            if(codes[u]&codes[w]) continue;
            if(!(codes[u]|codes[w])) emit_line(p+u,p+w);
            else line(codes[u]==16?project_cut(v[u],v[w]):(Point2){p[u].x,p[u].y},
                      codes[w]==16?project_cut(v[w],v[u]):(Point2){p[w].x,p[w].y});
        }
    }
}

/* Yaw rotations compose before rounding. The largest horizontal radius
 * (muzzle) is <63. Allow another unit for truncation of the centre. */
static void draw_tank(Point3 camera,uint8_t yaw) {
    const Player *body=&enemy.body;
    Point3 raw=camera_raw((Point3){body->x,0,body->z},camera,yaw);
    Point3 center=camera_finish(raw);
    int side=(widescreen?3:4)*(int)center.x,z=(int)center.z;
    int outer=5*z+9*TANK_BOUND+8;
    if(z+TANK_BOUND<16 || side>outer || side< -outer) return;
    int distance=battle.world?ground_distance(body->x-camera.x,body->z-camera.z):0;
    if(distance>=TANK_FAR) return;
    uint8_t angle=body->yaw-yaw;
    int s=sin_q14(angle),c=sin_q14((uint8_t)(angle+64));
    MeshVertex v[TANK_VERTICES];
    MeshPoint p[TANK_VERTICES];
    uint8_t codes[TANK_VERTICES];
    unsigned projected=0;
    const int8_t (*model)[3]=enemy.kind==SUPER_TANK?super_model:tank_model;
    for(unsigned i=0;i<TANK_VERTICES;i++) {
        const int8_t *q=model[i];
        Point3 offset={q[0]*c+q[2]*s,q[1],q[2]*c-q[0]*s};
        mesh_vertex(v+i,&raw,&offset);
        if(v[i].z<16) { codes[i]=16; continue; }
        mesh_project(p+i,v+i,NULL);
        codes[i]=code(p[i]);
        projected++;
    }
    transformed+=projected;
    if(distance>TANK_FADE && !shrink_mesh(p,codes,TANK_VERTICES,center,TANK_FAR-distance)) return;
    unsigned before=lines;
    unsigned start=(mode==CPU?replay_size:bytes)+used;
    if(mode==FULL_P && projected==TANK_VERTICES && emit_tank(p,codes,enemy.kind==SUPER_TANK)) {
        tank_frame=(TankFrame){TANK_VERTICES,TANK_EDGES,TANK_WIRE};
        return;
    }
    for(unsigned i=0;i<TANK_EDGES && !sync_error;i++) {
        const uint8_t *edge=i>=32 && enemy.kind==SUPER_TANK?super_gun[i-32]:tank_edges[i];
        unsigned a=edge[0],b=edge[1];
        if(codes[a]&codes[b]) continue;
        if(!(codes[a]|codes[b])) { emit_line(p+a,p+b); continue; }
        Point2 u=codes[a]==16?project_cut(v[a],v[b]):(Point2){p[a].x,p[a].y};
        Point2 w=codes[b]==16?project_cut(v[b],v[a]):(Point2){p[b].x,p[b].y};
        line(u,w);
    }
    /* emit_line leaves the actual VDP pen cached, in landscape green. */
    tank_frame=(TankFrame){projected,lines-before,(mode==CPU?replay_size:bytes)+used-start};
}
