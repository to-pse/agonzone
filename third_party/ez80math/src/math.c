/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include "ez80math.h"
uint32_t ezm_project(uint16_t m, uint32_t z) { return ezm_project_asm_d(m,z); }
int32_t ezm_q14(int32_t x) { return ezm_q14_asm_b(x); }
int32_t ezm_mul16(int16_t a,int16_t b) { return ezm_mul16_asm_c(a,b); }
#ifndef AGONDEV
static uint32_t product16(uint16_t a,uint16_t b) {
 uint32_t p=(uint32_t)(a&255)*(b&255);
 uint32_t t=(p>>8)+(uint32_t)(a&255)*(b>>8)+(uint32_t)(a>>8)*(b&255);
 return (p&255)|((t&255)<<8)|(((uint32_t)(a>>8)*(b>>8)+(t>>8))<<16);
}
static int32_t signed_product(uint32_t p) { return p<=INT32_MAX?(int32_t)p:-1-(int32_t)(UINT32_MAX-p); }
int32_t ezm_mul16_asm_a(int16_t a,int16_t b) {
 uint16_t u=a<0?(uint16_t)(-(int32_t)a):(uint16_t)a, v=b<0?(uint16_t)(-(int32_t)b):(uint16_t)b;
 uint32_t p=product16(u,v); return signed_product((a<0)!=(b<0)?0u-p:p);
}
int32_t ezm_mul16_asm_b(int16_t a,int16_t b) {
 uint32_t p=product16((uint16_t)a,(uint16_t)b);
 if(a<0) p-=(uint32_t)(uint16_t)b<<16;
 if(b<0) p-=(uint32_t)(uint16_t)a<<16;
 return signed_product(p);
}

/* Model C: separate low byte, cross accumulator, and corrected high word. */
int32_t ezm_mul16_asm_c(int16_t a,int16_t b) {
 uint32_t u=(uint16_t)a,v=(uint16_t)b;
 uint32_t p=(u&255)*(v&255);
 uint32_t t=(u&255)*(v>>8)+(u>>8)*(v&255)+(p>>8);
 uint32_t h=(u>>8)*(v>>8)+(t>>8);
 if(a<0) h-=v;
 if(b<0) h-=u;
 return signed_product(((h&65535)<<16)|((t&255)<<8)|(p&255));
}

int32_t ezm_q14_asm_a(int32_t x) {
 uint32_t u=(uint32_t)x; if(x<0) u+=16383;
 uint32_t q=u>>14; return (u>>31)?(int32_t)q-262144:(int32_t)q;
}
int32_t ezm_q14_asm_b(int32_t x) {
 uint32_t u=(uint32_t)x; int32_t q=(int32_t)(u>>14);
 if(x<0) { q-=262144; if(u&16383) ++q; } return q;
}
/* Host stand-in, not an assembly validation. */
uint32_t ezm_project_asm_a(uint16_t m,uint32_t z) { return ezm_project_c(m,z); }
/* Independent algorithm model; does not execute target instructions. */
static uint32_t model(uint16_t m,uint32_t z,unsigned n) {
 uint32_t d=(uint32_t)m<<8, r=d>>n, q=0;
 while(n) { --n; r=(r<<1)|((d>>n)&1); q<<=1; if(r>=z) { r-=z; q|=1; } }
 return q;
}
uint32_t ezm_project_asm_b(uint16_t m,uint32_t z) { return model(m,z,20); }
uint32_t ezm_project_asm_c(uint16_t m,uint32_t z) {
 if(((uint32_t)m<<8)<z) return 0;
 return model(m,z,z>=0x100000?4:z>=65536?8:z>=4096?12:z>=256?16:20);
}
/* Model the packed 24-bit dividend/quotient register and remainder. */
uint32_t ezm_project_asm_d(uint16_t m,uint32_t z) {
 uint32_t d=(uint32_t)m<<8;
 unsigned n=z>=0x100000?4:z>=65536?8:z>=4096?12:z>=256?16:20;
 if(z>=65536 && d<z) return 0;
 uint32_t r=d>>n, q=(d<<(24-n))&0xffffffUL;
 for(unsigned i=0;i<n;i++) {
  r=(r<<1)|(q>>23); q=(q<<1)&0xffffffUL;
  if(r>=z) { r-=z; ++q; }
 }
 return q;
}
#endif
