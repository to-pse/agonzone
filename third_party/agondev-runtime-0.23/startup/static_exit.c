/* Copyright (c) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT
 * See MIT.txt. Single-threaded ADL startup, reset by clearing BSS.
 */
#include <stdlib.h>

typedef void (*Plain)(void);
typedef void (*WithStatus)(int, void *);
typedef struct {
    union { Plain plain; WithStatus extended; } call;
    void *arg;
    unsigned char extended;
} Entry;

enum { CAPACITY = 32 + 1 }; /* C minimum plus command-line cleanup */
static Entry entries[CAPACITY];
static unsigned char used;
unsigned char exit_io_failed;

int atexit(Plain fn) {
    if (!fn || used == CAPACITY) return -1;
    Entry *e = &entries[used++];
    e->call.plain = fn;
    e->extended = 0;
    return 0;
}

int on_exit(WithStatus fn, void *arg) {
    if (!fn || used == CAPACITY) return -1;
    Entry *e = &entries[used++];
    e->call.extended = fn;
    e->arg = arg;
    e->extended = 1;
    return 0;
}

int run_static_exit(int status) {
    while (used) {
        /* Pop first. A callback can reuse its slot, even at capacity. */
        Entry *e = &entries[--used];
        if (e->extended) e->call.extended(status, e->arg);
        else e->call.plain();
    }
    return exit_io_failed && status == EXIT_SUCCESS ? EXIT_FAILURE : status;
}
