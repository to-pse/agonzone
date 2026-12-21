/* SPDX-License-Identifier: GPL-3.0-or-later */
/* check.py inserts an instrumented copy of mesh_draw.inc at the marker. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "wireframe.c"
#include "gameplay.h"
static unsigned objects,edge_count,inner_objects,inner_v,inner_e;
static int unpruned;
static uint32_t getsysvar_time(void){return 0;}
static inline void complete_async(uint32_t t){(void)t;assert(0);}
static inline int emit_program(const MeshPoint *p,unsigned type){(void)p;(void)type;assert(0);return 0;}
static void mos_puts(const char *p,unsigned n,int delim){(void)p;(void)n;(void)delim;assert(0);}
#include "plot.inc"
/*RENDER*/
#include "dev/reference.inc"
static void check_plot(const uint8_t *p,int op,MeshPoint q) {
    assert(p[0]==25 && p[1]==op && (p[2]+256*p[3])==q.x && (p[4]+256*p[5])==q.y);
}
static void segment(MeshPoint a,MeshPoint b,int move,MeshPoint target) {
    unsigned u=used, l=lines;
    emit_line(&a,&b);
    if(u+(move?12:6)>sizeof cmd)u=0;
    assert(lines==l+1 && used==u+(move?12:6));
    if(move) check_plot(cmd+u,4,a);
    check_plot(cmd+used-6,5,target);
    assert(pen_valid && pen.x==target.x && pen.y==target.y);
}
static void write_frame(FILE *f) {
    for(unsigned shift=0;shift<32;shift+=8) fputc((replay_size>>shift)&255,f);
    assert(fwrite(replay,1,replay_size,f)==replay_size);
}
static void boundaries(FILE *f) {
    const int depths[]={-43,-42,-41,-25,-24,-23,15,16,17,55,56,57,
                        107,108,109,128,220,900,1799,1800,1801};
    for(unsigned yaw=0;yaw<256;yaw++) {
        mesh_offsets(offsets,yaw);
        for(unsigned j=0;j<sizeof depths/sizeof *depths;j++) {
            int z=depths[j];
            int scale=widescreen?3:4;
            int limits[]={0,(5*z+432)/scale,(5*z-400)/scale};
            for(int i=0;i<3;i++) for(int dx=-1;dx<=1;dx++)
            for(int sign=-1;sign<=1;sign+=2) for(int type=0;type<=1;type++) {
                int x=sign*(limits[i]+dx);
                pen_valid=0;used=chunk_count=replay_size=lines=0;
                /* Place the center exactly in camera space, rotate the local mesh. */
                object((Point3){x,0,z},type,(Point3){0,45,0},0);
                flush();
                write_frame(f);
            }
        }
    }
}
int main(int argc,char **argv) {
    assert(argc>=3 && argc<=5);
    widescreen=argc>=4;
    unpruned=argc==5;
    FILE *stats=fopen(argv[2],"w"), *boundary=fopen(argv[1],"wb");
    assert(stats && boundary);
    (void)p_down; (void)live_mode; (void)boxes; (void)pyramids;
    MeshPoint a={48,264},b={0,220},c={639,479},d={7,32};
    geometry=1;mode=1;
    segment(a,b,1,b);
    segment(a,b,0,a);
    segment(a,c,0,c);
    segment(c,c,0,c);
    segment(a,d,1,d);
    segment(b,b,1,b);
    pen_valid=0;segment(b,a,1,a);
    memset(cmd,0,sizeof cmd);used=4092;
    segment(b,a,0,b);
    assert(replay_size==4092 && chunks[0]==4092);
    const int32_t coord[]={INT32_MIN,-16777216,-8388609,-8388608,-524288,-1,0,1,478,479,480,481,638,639,640,641,524608,8388607,8388608,16777216,INT32_MAX};
    for(unsigned i=0;i<sizeof coord/sizeof *coord;i++)
        for(unsigned j=0;j<sizeof coord/sizeof *coord;j++){
            Point2 p={coord[i],coord[j]};
            unsigned r=(p.x<0?1:0)|(p.x>639?2:0)|(p.y<0?4:0)|(p.y>479?8:0);
            assert(code((MeshPoint){p.x,p.y})==r && outcode(p)==r);
        }
    unsigned count,yaw,total_v=0;int xcam,zcam;
    while(scanf("%u%d%d%u",&count,&xcam,&zcam,&yaw)==4) {
        Point3 camera={xcam,45,zcam};
        pen_valid=0;used=bytes=lines=visible=transformed=0;
        replay_size=chunk_count=0;
        emit(16); emit(18); emit(0); emit(1);
        line((Point2){0,240},(Point2){639,240});
        emit(18); emit(0); emit(2); pen_valid=0;
        mesh_offsets(offsets,yaw);
        draw_reference(count,camera,yaw);
        flush();
        total_v+=transformed;
        if(count==32 && !xcam && !zcam && !yaw) {
            if(widescreen) assert(lines==268 && replay_size==2131 && visible==28);
            else assert(lines==243 && replay_size==1945 && visible==26);
            fprintf(stats,"start %u %u %u %u %u %u\n",objects,transformed,edge_count,inner_objects,inner_v,inner_e);
        }
        write_frame(stdout);
    }
    fprintf(stats,"sweep %u %u %u %u %u %u\n",objects,total_v,edge_count,inner_objects,inner_v,inner_e);
    boundaries(boundary);
    assert(!fclose(stats) && !fclose(boundary));
}
