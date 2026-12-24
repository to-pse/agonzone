/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pre-include only for the host vdp.c. Drive the synthetic clock on U32
 * samples, not on accesses to the point flag in the same MOS structure. */
#include "rt_fatfs.h"
volatile SYSVAR *fixture_sysvars(const char *caller);
#define sys_vars fixture_sysvars(__func__)
