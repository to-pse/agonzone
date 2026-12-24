/* SPDX-License-Identifier: GPL-3.0-or-later
 * Share the add-on FIL types with the MOS fixture. AGONVEC's CSV writer
 * uses the host size_t for both transfer counts (24 bits on ADL). */
#ifndef AZ_TEST_RT_FATFS_H
#define AZ_TEST_RT_FATFS_H
#include <stddef.h>
#include <stdint.h>
typedef uint32_t uint24_t;
typedef int32_t int24_t;
#include <agon/mos.h>
uint8_t rt_ffs_write(FIL *,const char *,size_t,size_t *);
#endif
