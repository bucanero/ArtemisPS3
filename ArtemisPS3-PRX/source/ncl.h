/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * ncl: the Artemis PS3 code engine (NetCheat PS3 code lists).
 *
 * A code list (what ArtemisPS3-GUI writes to /dev_hdd0/tmp/art.txt) is a
 * series of codes:
 *
 *   Name
 *   1                  constant write: 1 or T (else written only on demand)
 *   <code line>...
 *   #
 *
 * A code line is "<type><arg> <address> <value>" in hex (type 1: the value
 * is text; type 2: a decimal float).  Types 4 and B take a second line.
 * Type 5 (Joker Select's "disable" code) is written like type 0.
 *
 * The engine has no PS3 dependency: the caller gives it functions that read
 * and write the target process's memory, so it also builds and runs on a PC
 * for tests (see tests/).
 *
 * MIT License, Copyright (c) 2020 Daniel Gerendasy (original engine);
 * PSL1GHT port and fixes 2026.
 */
#ifndef NCL_H
#define NCL_H

#include <stddef.h>
#include <stdint.h>

#define NCL_LINE_MAX    1024    /* longest code line kept */
#define NCL_VALUE_MAX   512     /* bytes in one value (hex: 1024 digits) */
#define NCL_COPY_MAX    4096    /* type A: bytes copied */
#define NCL_SCAN_CHUNK  0x1000  /* type B: bytes read at a time */

/* Read/write size bytes at addr in the target process; return < 0 on error. */
typedef int (*ncl_read_fn)(void *user, uint64_t addr, void *buf, uint32_t size);
typedef int (*ncl_write_fn)(void *user, uint64_t addr, const void *buf, uint32_t size);

typedef struct {
	void        *user;
	ncl_read_fn  read;
	ncl_write_fn write;

	/* 1: the user asked to apply the codes (all codes run, find/replace
	   searches); 0: a periodic pass (only constant-write codes run). */
	int          force_write;

	/* engine state */
	uint64_t     ptr_addr;                  /* type 6: address for the next line */
	uint32_t     copy_size;                 /* type A */
	uint8_t      copy[NCL_COPY_MAX];
	uint8_t      scan[NCL_SCAN_CHUNK];      /* type B */
} ncl_ctx_t;

/* Run a code list (len bytes; need not end in 0). */
void ncl_run(ncl_ctx_t *ctx, const char *codes, size_t len);

/* Is this one line (no line end) a code line the engine runs? */
int ncl_line_valid(const char *line);

/* Decimal to double, without libc (VSH plugins have no strtod). */
double ncl_strtod(const char *s, const char **end);

#endif
