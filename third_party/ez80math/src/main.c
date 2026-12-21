/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include "ez80math.h"
#include <stdio.h>
#include <limits.h>
#include <string.h>
static int groups=31, tests=1, benches=1;
static void progress(const char *name,uint32_t n) { if(!(n&4095UL)) printf("\r%s %lu",name,(unsigned long)n); }
#ifdef AGONDEV
#include <agon/mos.h>
#else
#include <time.h>
#endif
static uint32_t rng=0x12345678UL;
static uint32_t next(void) { rng ^= rng<<13; rng ^= rng>>17; rng ^= rng<<5; return rng; }
static int32_t signed32(uint32_t x) { return x<=INT32_MAX ? (int32_t)x : -1-(int32_t)(UINT32_MAX-x); }
static int16_t signed16(uint16_t x) { return x<=INT16_MAX ? (int16_t)x : (int16_t)(-1-(int32_t)(UINT16_MAX-x)); }
static unsigned long ticks(void) {
#ifdef AGONDEV
return getsysvar_time();
#else
return (unsigned long)clock();
#endif
}
static volatile uint32_t sink;
#define N 128
static uint16_t m[N]; static uint32_t z[N]; static int32_t x[N]; static int16_t a[N],b[N];
static int check_project(uint16_t m0,uint32_t z0) {
 uint32_t r=ref_project(m0,z0), aa=ezm_project_asm_a(m0,z0), bb=ezm_project_asm_b(m0,z0), cc=ezm_project_asm_c(m0,z0), dd=ezm_project_asm_d(m0,z0);
 if(aa==r && bb==r && cc==r && dd==r && ezm_project_c(m0,z0)==r) return 0;
 printf("FAIL project m=%u z=%lu ref=%lu A=%lu B=%lu C=%lu D=%lu\n",(unsigned)m0,(unsigned long)z0,(unsigned long)r,(unsigned long)aa,(unsigned long)bb,(unsigned long)cc,(unsigned long)dd); return 1;
}
static int check_q14(int32_t v) {
 int32_t r=ref_q14(v), aa=ezm_q14_asm_a(v), bb=ezm_q14_asm_b(v);
 if(r==aa && r==bb && r==ezm_q14_c(v)) return 0;
 printf("FAIL q14 x=%ld ref=%ld A=%ld B=%ld\n",(long)v,(long)r,(long)aa,(long)bb); return 1;
}
static int check_mul(int16_t a0,int16_t b0) {
 int32_t r=ref_mul16(a0,b0), aa=ezm_mul16_asm_a(a0,b0), bb=ezm_mul16_asm_b(a0,b0), cc=ezm_mul16_asm_c(a0,b0);
 if(r==aa && r==bb && r==cc && r==ezm_mul16_c(a0,b0) && r==ezm_mul16(a0,b0)) return 0;
 printf("FAIL mul16 a=%d b=%d ref=%ld A=%ld B=%ld C=%ld\n",(int)a0,(int)b0,(long)r,(long)aa,(long)bb,(long)cc); return 1;
}
static int check(uint16_t m0,uint32_t z0,int32_t x0,int16_t a0,int16_t b0) {
 if(!tests) return 0;
 return ((groups&1) && (check_project(m0,z0)||ezm_project(m0,z0)!=ref_project(m0,z0))) ||
 ((groups&2) && (check_q14(x0)||ezm_q14(x0)!=ref_q14(x0))) ||
 ((groups&4) && check_mul(a0,b0));
}
static unsigned long bt[6]; static uint32_t bs[6]; static unsigned bi;
#define BENCH(label,expr) do { if(benches) { unsigned long t=ticks(); uint32_t sum=0; for(unsigned r=0;r<512;r++) for(unsigned i=0;i<N;i++) sum+=(uint32_t)(expr); sink=sum; bt[bi]=ticks()-t; bs[bi++]=sink; } } while(0)
static int report(const char *name) {
 if(!benches) return 0;
 printf("%s",name); for(unsigned i=0;i<bi;i++) printf(" %lu",bt[i]);
 printf(" | %lu\n",(unsigned long)bs[0]);
 for(unsigned i=1;i<bi;i++) if(bs[i]!=bs[0]) { puts("FAIL checksum"); return 1; }
 bi=0; return 0;
}
int main(int argc,char **argv) {
 if(argc>3) goto usage;
 if(argc>1) { if(!strcmp(argv[1],"all")) groups=31; else if(!strcmp(argv[1],"project")) groups=1; else if(!strcmp(argv[1],"q14")) groups=2; else if(!strcmp(argv[1],"mul16")) groups=4; else if(!strcmp(argv[1],"fused")) groups=8; else if(!strcmp(argv[1],"signed12")) groups=16; else goto usage; }
 if(argc>2) { if(!strcmp(argv[2],"test")) benches=0; else if(!strcmp(argv[2],"bench")) tests=0; else if(strcmp(argv[2],"both")) goto usage; }

 static const uint16_t ms[]={0,1,255,256,32768,65535}; static const uint32_t zs[]={16,17,255,256,1800,65535,65536,0xffffffUL};
 static const int32_t xs[]={INT32_MIN,-16385,-16384,-16383,-1,0,1,16383,16384,16385,INT32_MAX};
 static const int16_t ab[]={INT16_MIN,-16384,-1,0,1,16384,INT16_MAX};
 puts("ez80math 0.1.10 | 65536 calls/bench");
 if(groups&7) {
 if(tests) puts("Core tests");
 for(unsigned i=0;i<sizeof ms/sizeof *ms;i++) for(unsigned j=0;j<sizeof zs/sizeof *zs;j++) for(unsigned k=0;k<sizeof xs/sizeof *xs;k++) if(check(ms[i],zs[j],xs[k],ab[k%7],ab[(i+j)%7])) return 1;
 for(unsigned i=0;i<4096;i++) { uint16_t mm=(uint16_t)next(); uint32_t zz=16+next()%((uint32_t)0xffffff-15); int32_t xx=signed32(next()); int16_t aa=signed16((uint16_t)next()),bb=signed16((uint16_t)next()); if(check(mm,zz,xx,aa,bb)) return 1; }
 for(unsigned i=0;i<N;i++) { m[i]=(uint16_t)(next()%24000); z[i]=16+next()%1800; x[i]=signed32(next()); a[i]=signed16((uint16_t)next()); b[i]=signed16((uint16_t)next()); }
#ifndef AGONDEV
 puts("HOST: ASM A stand-in; B/C/D, Q14 and MUL16 algorithm models");
#endif
 }
 uint32_t qcount=0,mc=0;
 if(tests && (groups&1)) {
 puts("Projection boundaries");
 /* Separate boundary sweep; do not change original RNG or benchmark data. */
 static const uint32_t edges[]={16,17,255,256,257,4095,4096,4097,65535,65536,65537,1048575,1048576,1048577,0xffffffUL};
 for(unsigned j=0;j<sizeof edges/sizeof *edges;j++) for(uint32_t mm=0;mm<=65535;mm+=17) if(check_project((uint16_t)mm,edges[j])) return 1;
 puts("PASS 57840 additional projection boundary vectors");
 /* Sweep quotient-zero transition without disturbing benchmark RNG. */
 for(uint32_t mm=1;mm<=65535;mm+=17) {
  uint32_t d=mm<<8;
  if(check_project((uint16_t)mm,d-1)||check_project((uint16_t)mm,d)||check_project((uint16_t)mm,d+1)) return 1;
 }
 puts("PASS 11565 additional quotient-zero transition vectors");
 }
 if(tests && (groups&2)) {
 puts("Q14 boundaries");
 /* All representable exact Q14 boundaries and immediate neighbours. */

 for(int32_t q=-131072L;q<=131071L;++q) {
  if(!((uint32_t)(q+131072L)&4095UL)) printf("\rQ14 %lu",(unsigned long)qcount);
  int32_t v=q*16384L;
  if(check_q14(v)) return 1;
  ++qcount;
  if(v!=INT32_MIN) { if(check_q14(v-1)) return 1; ++qcount; }
  if(check_q14(v+1)) return 1;
  ++qcount;
 }
 if(check_q14(INT32_MAX)) return 1;
 ++qcount;
 printf("\rPASS %lu additional Q14 boundary vectors\n",(unsigned long)qcount);
 }
 if(tests && (groups&4)) {
 puts("MUL16 boundaries");
 static const int16_t me[]={INT16_MIN,-32767,-32512,-257,-256,-255,-129,-128,-127,-2,-1,0,1,2,127,128,129,255,256,257,32512,32766,INT16_MAX};

 for(unsigned j=0;j<sizeof me/sizeof *me;j++) for(uint32_t u=0;u<=65535;u+=17) {
  progress("MUL16",mc);
  int16_t v=signed16((uint16_t)u);
  if(check_mul(v,me[j])||check_mul(me[j],v)) return 1;
  mc+=2;
 }
 for(unsigned j=0;j<sizeof me/sizeof *me;j++) for(unsigned k=0;k<sizeof me/sizeof *me;k++) { if(check_mul(me[j],me[k])) return 1; ++mc; }
 printf("\rPASS %lu additional MUL16 boundary vectors\n",(unsigned long)mc);
 }
 if(tests && (groups&7)) puts("PASS core: 4624 vectors");
 if(groups&1) {
 if(benches) puts("Project ref C ASM-A/B/C/D ticks | checksum");
 BENCH("project ref",ref_project(m[i],z[i])); BENCH("project C",ezm_project_c(m[i],z[i]));
 BENCH("project ASM A",ezm_project_asm_a(m[i],z[i]));
 BENCH("project ASM B",ezm_project_asm_b(m[i],z[i]));
 BENCH("project ASM C",ezm_project_asm_c(m[i],z[i]));
 BENCH("project ASM D",ezm_project_asm_d(m[i],z[i]));
 if(report("std")) return 1;
 for(unsigned mode=0;mode<3;mode++) {
  rng=0x12345678UL;
  for(unsigned i=0;i<N;i++) {
   m[i]=(uint16_t)next();
   uint32_t v=next();
   z[i]=mode==0?16+v%((uint32_t)0xffffff-15):mode==1?16+v%240:65536+v%((uint32_t)0xffffff-65535);
   if(tests && check_project(m[i],z[i])) { puts("FAIL distribution"); return 1; }
  }

  BENCH("project ref",ref_project(m[i],z[i]));
  BENCH("project C",ezm_project_c(m[i],z[i]));
  BENCH("project ASM A",ezm_project_asm_a(m[i],z[i]));
 BENCH("project ASM B",ezm_project_asm_b(m[i],z[i]));
 BENCH("project ASM C",ezm_project_asm_c(m[i],z[i]));
 BENCH("project ASM D",ezm_project_asm_d(m[i],z[i]));
  if(report(mode==0?"uniform":mode==1?"small-z":"large-z")) return 1;
 }
 }
 if(groups&2) {
 if(benches) puts("Q14 ref C A B ticks | checksum");
 BENCH("q14 ref",ref_q14(x[i])); BENCH("q14 C",ezm_q14_c(x[i]));
 BENCH("q14 ASM A",ezm_q14_asm_a(x[i])); BENCH("q14 ASM B",ezm_q14_asm_b(x[i]));
 if(report("std")) return 1;
 for(unsigned mode=0;mode<3;mode++) {
  rng=0x12345678UL;
  for(unsigned i=0;i<N;i++) { uint32_t u=next();
   x[i]=mode==0?(int32_t)(u&0x7fffffffUL):mode==1?signed32(u|0x80000000UL):signed32(u&0xffffc000UL);
   if(tests && check_q14(x[i])) return 1;
  }

  BENCH("q14 ref",ref_q14(x[i])); BENCH("q14 C",ezm_q14_c(x[i]));
  BENCH("q14 ASM A",ezm_q14_asm_a(x[i])); BENCH("q14 ASM B",ezm_q14_asm_b(x[i]));
  if(report(mode==0?"positive":mode==1?"negative":"exact")) return 1;
 }
 }
 if(groups&4) {
 if(benches) puts("MUL16 ref C A B ASM-C ticks | checksum");
 BENCH("mul16 ref",ref_mul16(a[i],b[i])); BENCH("mul16 C",ezm_mul16_c(a[i],b[i]));
 BENCH("mul16 ASM A",ezm_mul16_asm_a(a[i],b[i])); BENCH("mul16 ASM B",ezm_mul16_asm_b(a[i],b[i])); BENCH("mul16 ASM C",ezm_mul16_asm_c(a[i],b[i]));
 if(report("std")) return 1;
 for(unsigned mode=0;mode<4;mode++) {
  rng=0x12345678UL;
  for(unsigned i=0;i<N;i++) {
   uint16_t u=(uint16_t)next(),v=(uint16_t)next();
   a[i]=signed16((u&0x7fff)|(mode&1?0x8000:0));
   b[i]=signed16((v&0x7fff)|(mode&2?0x8000:0));
   if(tests && check_mul(a[i],b[i])) return 1;
  }

  BENCH("mul16 ref",ref_mul16(a[i],b[i])); BENCH("mul16 C",ezm_mul16_c(a[i],b[i]));
 BENCH("mul16 ASM A",ezm_mul16_asm_a(a[i],b[i])); BENCH("mul16 ASM B",ezm_mul16_asm_b(a[i],b[i])); BENCH("mul16 ASM C",ezm_mul16_asm_c(a[i],b[i]));
  if(report(mode==0?"++":mode==1?"-+":mode==2?"+-":"--")) return 1;
 }
 }
 if((groups&8) && fused_tests(tests,benches)) return 1;
 if((groups&16) && signed12_tests(tests,benches)) return 1;
 puts("PASS selected checks"); return 0;
usage:
 puts("ez80math [all|project|q14|mul16|fused|signed12] [both|test|bench]"); return 1;
}
