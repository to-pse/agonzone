/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include "ez80math.h"
#include <stdio.h>
#ifdef AGONDEV
#include <agon/mos.h>
#else
#include <time.h>
#endif
static unsigned long ft(void){
#ifdef AGONDEV
return getsysvar_time();
#else
return (unsigned long)clock();
#endif
}
static uint32_t seed=0x91abcdefUL;
static int16_t rnd(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;uint16_t u=(uint16_t)seed;return u<=32767?(int16_t)u:(int16_t)(-1-(int32_t)(65535UL-u));}
static int checkf(int16_t a,int16_t b,int16_t c,int16_t d){
#define CHECK(n, args) do { int32_t r=ref_##n##_q14 args, v=asm_##n##_q14 args, w=base_##n##_q14 args, u=ezm_##n##_q14 args; if(r!=v || r!=w || r!=u){printf("FAIL " #n " %d %d %d %d ref=%ld asm=%ld base=%ld api=%ld\n",(int)a,(int)b,(int)c,(int)d,(long)r,(long)v,(long)w,(long)u);return 1;} } while(0);
CHECK(mul,(a,b)); CHECK(madd,(a,b,c,d)); CHECK(msub,(a,b,c,d));
return 0;
}
static int16_t a[128],b[128],c[128],d[128];
static volatile uint32_t fsink;
#define RUN(fn,args,col) do {unsigned long t=ft();uint32_t sum=0;for(unsigned r=0;r<512;r++)for(unsigned i=0;i<128;i++)sum+=(uint32_t)fn args;fsink=sum;times[col]=ft()-t; sums[col]=fsink;}while(0)
#define GROUP(n,args) do {RUN(ref_##n##_q14,args,0);RUN(base_##n##_q14,args,1);RUN(asm_##n##_q14,args,2);printf(#n " %lu %lu %lu checksum %lu\n",times[0],times[1],times[2],(unsigned long)sums[0]);if(sums[0]!=sums[1]||sums[0]!=sums[2])return 1;}while(0)
int fused_tests(int tests,int benches){static const int16_t e[]={-32768,-32767,-16385,-16384,-16383,-257,-256,-1,0,1,255,256,16383,16384,16385,32767};uint32_t count=0;
if(tests) puts("Fused boundary/random tests");
if(tests) for(unsigned i=0;i<16;i++)for(unsigned j=0;j<16;j++)for(unsigned k=0;k<16;k++)for(unsigned l=0;l<16;l++){if(checkf(e[i],e[j],e[k],e[l]))return 1;++count;if(!(count&4095UL)) printf("\rFused %lu",(unsigned long)count);}
for(uint32_t i=0;i<65536UL;i++){int16_t w=rnd(),x=rnd(),y=rnd(),z=rnd();if(tests && checkf(w,x,y,z))return 1;++count;if(tests && !(count&4095UL)) printf("\rFused random %lu",(unsigned long)i+1);}
if(tests) puts("\rPASS 131072 fused vectors (3 operations each)");
if(!benches) return 0;
for(unsigned i=0;i<128;i++){a[i]=rnd();b[i]=rnd();c[i]=rnd();d[i]=rnd();}
unsigned long times[3];uint32_t sums[3];puts("Fused ticks: ref composed ASM");GROUP(mul,(a[i],b[i]));GROUP(madd,(a[i],b[i],c[i],d[i]));GROUP(msub,(a[i],b[i],c[i],d[i]));return 0;}
