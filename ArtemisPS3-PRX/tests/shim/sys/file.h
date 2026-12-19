/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/* Host stand-in for PSL1GHT's <sys/file.h>: just what cheats.c uses. */
#ifndef SHIM_SYS_FILE_H
#define SHIM_SYS_FILE_H
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
typedef int32_t s32;
typedef uint64_t u64;
typedef struct { u64 st_size; } sysFSStat;
#define SYS_O_RDONLY 0
static inline s32 sysLv2FsStat(const char *p, sysFSStat *s)
{ struct stat st; if (stat(p, &st)) return -1; s->st_size = st.st_size; return 0; }
static FILE *shim_files[16];
static inline s32 sysLv2FsOpen(const char *p, int f, s32 *fd, int m, void *a, u64 n)
{
	int i;
	(void)f; (void)m; (void)a; (void)n;
	for (i = 0; i < 16 && shim_files[i]; i++)
		;
	if (i == 16 || !(shim_files[i] = fopen(p, "rb")))
		return -1;
	*fd = i;
	return 0;
}
static inline s32 sysLv2FsRead(s32 fd, void *b, u64 n, u64 *got)
{ *got = fread(b, 1, n, shim_files[fd]); return 0; }
static inline s32 sysLv2FsClose(s32 fd)
{ fclose(shim_files[fd]); shim_files[fd] = NULL; return 0; }
#endif
