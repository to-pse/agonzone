/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include "ez80math.h"
int32_t ref_mul_q14(int16_t a,int16_t b){return ((int32_t)a*b)/16384L;}
int32_t ref_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d){return (int32_t)(((int64_t)a*b+(int64_t)c*d)/16384L);}
int32_t ref_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d){return (int32_t)(((int64_t)a*b-(int64_t)c*d)/16384L);}
int32_t base_mul_q14(int16_t a,int16_t b){return ezm_q14(ezm_mul16(a,b));}
int32_t base_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d){int32_t p=ezm_mul16(a,b),q=ezm_mul16(c,d); if(p==1073741824L && q==p)return 131072L; return ezm_q14(p+q);}
int32_t base_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d){return ezm_q14(ezm_mul16(a,b)-ezm_mul16(c,d));}
#ifndef AGONDEV
int32_t asm_mul_q14(int16_t a,int16_t b){return ezm_q14_asm_b(ezm_mul16_asm_c(a,b));}
static int32_t model(uint32_t u){int32_t v=u<=INT32_MAX?(int32_t)u:-1-(int32_t)(UINT32_MAX-u);return ezm_q14_asm_b(v);}
int32_t asm_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d){uint32_t u=(uint32_t)ezm_mul16_asm_c(a,b)+(uint32_t)ezm_mul16_asm_c(c,d);return u==0x80000000UL?131072L:model(u);}
int32_t asm_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d){return model((uint32_t)ezm_mul16_asm_c(a,b)-(uint32_t)ezm_mul16_asm_c(c,d));}
#endif
int32_t ezm_mul_q14(int16_t a,int16_t b){return asm_mul_q14(a,b);}
int32_t ezm_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d){return asm_madd_q14(a,b,c,d);}
int32_t ezm_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d){return asm_msub_q14(a,b,c,d);}
