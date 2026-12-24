/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Pre-include only for scorestore.c. A successful fallback hides earlier
 * I/O errors in the load result. Observe the same calls without retrying
 * reads or changing the results seen by the store. */
#ifndef AGONDEV
#include "rt_fatfs.h"
#endif
#include <agon/mos.h>
#include <stdbool.h>

bool hs_io_error;
static bool full_read;

static inline uint8_t hs_status(uint8_t rc) {
    if(rc!=FR_OK) hs_io_error=true;
    return rc;
}

static inline uint8_t hs_open(FIL *f,const char *path,uint8_t mode) {
    uint8_t rc=ffs_fopen(f,path,mode);
    return rc==FR_NO_FILE?rc:hs_status(rc);
}

static inline uint24_t hs_read(FIL *f,char *data,uint24_t size) {
    uint24_t n=ffs_fread(f,data,size);
    if(n>size) hs_io_error=true;
    full_read=n==size;
    return n;
}

static inline uint8_t hs_eof(FIL *f) {
    uint8_t eof=ffs_feof(f);
    /* A full buffer without EOF is an oversized file, not a short read. */
    if(!eof && !full_read) hs_io_error=true;
    return eof;
}

#define ffs_fopen hs_open
#define ffs_fread hs_read
#define ffs_feof hs_eof
#define ffs_ferror(f) hs_status(ffs_ferror(f))
#define ffs_fclose(f) hs_status(ffs_fclose(f))
