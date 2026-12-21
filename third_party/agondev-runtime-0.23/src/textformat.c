/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT
 * 2026-12-21: AGONZONE integer formatter adapted to stdio signatures.
 */

#include "textformat.h"
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifndef AGONDEV
/* Keep the native libc available to the host fixture itself. */
#define printf rt_printf
#define snprintf rt_snprintf
#endif

void text_begin(TextFormat *t, char *buffer, size_t size) {
    t->next=buffer; t->remaining=size;
    t->count=0; t->console=0;
    if(size) *buffer=0;
}
static void text_char(TextFormat *t, char c) {
    if(t->count<0) return;
    if(t->count==INT_MAX) { t->count=-1; return; }
    ++t->count;
    if(t->console) {
        if(putchar((unsigned char)c)==EOF) t->count=-1;
        return;
    }
    if(t->remaining>1) { *t->next++=c; *t->next=0; --t->remaining; }
}
void text_add(TextFormat *t, const char *s) {
    while(*s) text_char(t,*s++);
}
void text_uint(TextFormat *t, unsigned long value, unsigned width, char pad) {
    char digits[sizeof(unsigned long)*CHAR_BIT]; unsigned n=0;
    do { digits[n++]=(char)('0'+value%10); value/=10; } while(value);
    while(width>n) { text_char(t,pad); --width; }
    while(n) text_char(t,digits[--n]);
}

/* Keep this load separate: agondev 0.23 -O2 otherwise advances the
 * argument pointer before reading byte 3 of some 32-bit fields. */
static __attribute__((noinline)) unsigned long read_ulong(va_list *args) {
    return va_arg(*args,unsigned long);
}

/* Preserve the report and HUD templates without pulling the SDK's float
 * formatter into either build. putchar honours MOS redirection.
 * Only the field types used by the game are supported. */
static void render(TextFormat *t,const char *fmt,va_list *args) {
    while(*fmt) {
        char ch=*fmt++;
        if(ch!='%') { text_char(t,ch); continue; }
        int left=*fmt=='-';
        if(left) ++fmt;
        unsigned width=0;
        while(*fmt>='0' && *fmt<='9') width=10*width+(*fmt++-'0');
        int wide=*fmt=='l';
        if(wide) ++fmt;
        switch(*fmt++) {
        case '%': text_char(t,'%'); break;
        case 'c': text_char(t,(char)va_arg(*args,int)); break;
        case 's': {
            const char *s=va_arg(*args,const char *);
            size_t n=width?strlen(s):0;
            if(left) text_add(t,s);
            while(width>n) { text_char(t,' '); --width; }
            if(!left) text_add(t,s);
            break;
        }
        case 'u':
            text_uint(t,wide?read_ulong(args):va_arg(*args,unsigned),width,' ');
            break;
        case 'd': {
            long value=wide?va_arg(*args,long):va_arg(*args,int);
            unsigned long magnitude=(unsigned long)value;
            if(value<0) { text_char(t,'-'); magnitude=0UL-magnitude; }
            text_uint(t,magnitude,0,' ');
            break;
        }
        case 'X': { /* %02X: low byte of a failed VDP buffer ID */
            static const char hex[]="0123456789ABCDEF";
            unsigned id=va_arg(*args,unsigned);
            text_char(t,hex[(id>>4)&15]);
            text_char(t,hex[id&15]);
            break;
        }
        default: t->count=-1; return;
        }
    }
}

int printf(const char *format,...) {
    TextFormat t;
    text_begin(&t,NULL,0);
    t.console=1;
    va_list args;
    va_start(args,format);
    render(&t,format,&args);
    va_end(args);
    return t.count;
}

int snprintf(char *buffer,size_t size,const char *format,...) {
    TextFormat t;
    text_begin(&t,buffer,size);
    va_list args;
    va_start(args,format);
    render(&t,format,&args);
    va_end(args);
    return t.count;
}
