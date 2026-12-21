/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include "ez80math.h"
#include <stdio.h>
#ifdef AGONDEV
#include <agon/mos.h>
#else
#include <time.h>
#endif
static int reference(int v,unsigned int z) { return (int)(((int32_t)v*256L)/(int32_t)z); }
static int native_full(int v,unsigned int z) { unsigned int m=(unsigned int)(v<0?-v:v); int q=(int)((m*256U)/z); return v<0?-q:q; }
static int generic(int v,unsigned int z) { int q=(int)ezm_project((uint16_t)(v<0?-v:v),(uint32_t)z); return v<0?-q:q; }
#ifndef AGONDEV
int ezm_project_signed12(int v,unsigned int z) { unsigned int n=(unsigned int)(v<0?-v:v)*256U,q=0,r=0; for(int i=17;i>=0;--i) { r=(r<<1)|((n>>i)&1U); q<<=1; if(r>=z){r-=z;q|=1U;} } return v<0?-(int)q:(int)q; }
#endif
static uint32_t rng=0x12345678UL;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint32_t count;
static int check(int v,unsigned int z){int r=reference(v,z),a=ezm_project_signed12(v,z),b=generic(v,z),c=native_full(v,z); if(r!=a||r!=b||r!=c){printf("FAIL signed12 v=%d z=%lu ref=%d asm=%d generic=%d native=%d\n",v,(unsigned long)z,r,a,b,c);return 1;} ++count; if(!(count&4095UL)) printf("\rSigned12 %lu",(unsigned long)count); return 0;}
static unsigned long ticks(void){
#ifdef AGONDEV
return getsysvar_time();
#else
return (unsigned long)clock();
#endif
}
static int vs[128]; static unsigned int zs[128]; static volatile uint32_t sink;
#define BENCH(fn,k) do { unsigned long t=ticks(); uint32_t sum=0; for(unsigned j=0;j<512;j++) for(unsigned i=0;i<128;i++) sum+=(uint32_t)fn(vs[i],zs[i]); sink=sum; elapsed[k]=ticks()-t; sums[k]=sink; } while(0)
int signed12_tests(int tests,int benches){
 if(tests){ static const uint32_t edges[]={128,129,180,255,256,257,920,1023,1024,65535,65536,65537,0x7fffffUL,0x800000UL,0xffffffUL}; puts("Signed12 boundaries"); count=0;
 for(unsigned j=0;j<sizeof edges/sizeof *edges;j++) for(int v=-1023;v<=1023;v++) if(check(v,(unsigned int)edges[j])) return 1;
 for(int v=1;v<=1023;v++){uint32_t n=(uint32_t)v*256U; for(int d=-1;d<=1;d++){unsigned int z=(unsigned int)(n+d); if(check(v,z)||check(-v,z))return 1;}}
 for(uint32_t i=0;i<65536UL;i++){int v=(int)(next()%2047UL)-1023; unsigned int z=(unsigned int)(128UL+next()%0xffff80UL);if(check(v,z))return 1;}
 printf("\rPASS %lu Signed12 vectors\n",(unsigned long)count);}
 if(benches){puts("Signed12 generic native ASM | checksum"); for(unsigned mode=0;mode<3;mode++){rng=0x12345678UL; for(unsigned i=0;i<128;i++){vs[i]=(int)(next()%(mode==0?1621UL:2047UL))-(mode==0?810:1023); zs[i]=(unsigned int)(mode==0?180UL+next()%741UL:mode==1?128UL+next()%896UL:128UL+next()%0xffff80UL);} unsigned long elapsed[3];uint32_t sums[3]; BENCH(generic,0);BENCH(native_full,1);BENCH(ezm_project_signed12,2);printf("%s %lu %lu %lu | %lu\n",mode==0?"scene":mode==1?"near":"wide",elapsed[0],elapsed[1],elapsed[2],(unsigned long)sums[0]);if(sums[0]!=sums[1]||sums[0]!=sums[2]){puts("FAIL checksum");return 1;}}}
 return 0;
}
