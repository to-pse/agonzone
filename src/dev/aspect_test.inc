/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * X: one static chart. Keep the two side targets in their screen regions. */
static unsigned aspect_chart(void) {
    uint8_t *p=score_colour(replay,2);
    p=column(p,320,30,32,widescreen?"ASPECT 16:9":"ASPECT 4:3");
    p=column(p,320,88,20,"AGONZONE");
    for(unsigned i=0;i<=64;i++) {
        int x=sin_q14(4*i+64)/256,y=sin_q14(4*i)/256;
        p=plot(p,i?5:4,128+aspect_dx(x),240+y);
    }
    for(unsigned i=0;i<=4;i++) {
        int x=(i==1 || i==2)?64:-64,y=(i==2 || i==3)?64:-64;
        p=plot(p,i?5:4,512+aspect_dx(x),240+y);
    }
    /* A separate, centred camera, shifted down after projection. */
    MeshPoint cube[8];
    for(unsigned i=0;i<8;i++) {
        MeshVertex v={((i+1)&2)?40:-40,(i&4)?40:-40,(i&2)?336:256};
        mesh_project(cube+i,&v,NULL);
        cube[i].y+=160;
    }
    for(unsigned i=0;i<12;i++) {
        MeshPoint a=cube[edges[i][0]],b=cube[edges[i][1]];
        p=plot(plot(p,4,a.x,a.y),5,b.x,b.y);
    }
    memcpy(p,sights[0],sizeof sights[0]);
    p+=sizeof sights[0];
    p=score_colour(p,1);
    for(int x=0;x<=639;x+=639) {
        p=plot(plot(p,4,x,216),5,x,264);
        p=plot(plot(p,4,x,240),5,x+aspect_dx(x?-32:32),240);
    }
    return p-replay;
}

static void aspect_test(void) {
    unsigned n=aspect_chart();
    score_upload(n);
    score_present(n,0);
    while(!exit_scores()) {}
}
