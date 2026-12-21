/* Copyright (c) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>

static int expected;
static char token;
static void a(void) { putchar('A'); }
static void b(void) { putchar('B'); }
static void add(void) { putchar('C'); if(atexit(b)) abort(); }
static void check(int status, void *arg) {
    if (status != expected || arg != &token) abort();
    putchar('S');
}
static void stop(void) { _Exit(1); }
int main(int argc, char **argv) {
    if(argc != 2) abort();
    char mode = *argv[1];
    if(mode == 'i') {
        int c;
        while((c=getchar())!=EOF) putchar(c);
        return 0;
    }
    if(mode == 'f' || mode == 'g') {
        unsigned count = mode == 'f' ? 33 : 32;
        for(unsigned i=1;i<count;i++) if(atexit(a)) abort();
        if(atexit(add) || !atexit(b) || !on_exit(check,&token)) abort();
        putchar('F');
        return 0;
    }
    expected = mode == 'e' ? 1 : mode == 'h' ? 0x123401 : 0;
    if(atexit(a) || on_exit(check,&token) || atexit(a) || atexit(add)) abort();
    if(mode=='x') _Exit(1);
    if(mode=='z') abort();
    if(mode=='s' && atexit(stop)) abort();
    if(mode=='e' || mode=='h') exit(expected);
    return expected;
}
