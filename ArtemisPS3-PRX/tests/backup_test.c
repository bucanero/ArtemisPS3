/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * Tests for the cheat backups (../source/backup.c), with the engine writing
 * through a recording write as the plugin does (main.c's game_write).
 *
 * Then, given a folder (backup_test ../../docs/codes): every cheat of every
 * .ncl file is switched ON (written twice, as a constant cheat would be) and
 * OFF on a fake game memory, which must then be as it was.
 */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "backup.h"
#include "cheats.h"
#include "ncl.h"

static int failures;

/* ------------------------------------------------------------------------- */
/* The fake game memory: every address holds a byte of its own (a hash of the
   address) until written; written bytes are kept in a hash table. */

#define SLOTS   (1u << 23)

static uint64_t *keys;
static uint8_t *vals, *used;
static uint32_t *order, norder;         /* used slots, to empty the table */
static int overflow;
static uint64_t lo = ~0ull, hi;         /* the written addresses are in [lo, hi] */
static uint64_t read_left = ~0ull;      /* type B searches of whole memory: only so much */
#define SEARCH_MAX      (256 * 1024)

static uint8_t own(uint64_t a) { return (uint8_t)((a * 2654435761u) >> 13); }

static uint32_t slot(uint64_t a)
{
	uint32_t h = (uint32_t)((a * 0x9E3779B97F4A7C15ull) >> 40) & (SLOTS - 1);

	while (used[h] && keys[h] != a)
		h = (h + 1) & (SLOTS - 1);
	return h;
}

static uint8_t peek(uint64_t a)
{
	uint32_t h = slot(a);

	return used[h] ? vals[h] : own(a);
}

static void poke(uint64_t a, uint8_t v)
{
	uint32_t h = slot(a);

	if (a < lo)
		lo = a;
	if (a > hi)
		hi = a;
	if (!used[h]) {
		if (norder >= SLOTS / 2) {
			overflow = 1;
			return;
		}
		used[h] = 1;
		keys[h] = a;
		order[norder++] = h;
	}
	vals[h] = v;
}

static void mem_reset(void)
{
	while (norder)
		used[order[--norder]] = 0;
	overflow = 0;
	lo = ~0ull;
	hi = 0;
}

static int rd(void *u, uint64_t a, void *b, uint32_t n)
{
	uint32_t i;

	(void)u;
	if (n == NCL_SCAN_CHUNK) {              /* a search: the rest of it reads nothing */
		if (read_left < n)
			return -1;
		read_left -= n;
	}
	if (a > hi || a + n <= lo) {            /* nothing written there */
		for (i = 0; i < n; i++)
			((uint8_t *)b)[i] = own(a + i);
		return 0;
	}
	for (i = 0; i < n; i++)
		((uint8_t *)b)[i] = peek(a + i);
	return 0;
}

static int wr_raw(void *u, uint64_t a, const void *b, uint32_t n)
{
	uint32_t i;

	(void)u;
	for (i = 0; i < n; i++)
		poke(a + i, ((const uint8_t *)b)[i]);
	return 0;
}

/* as main.c: the cheat being run gets each write in its backup */
static backup_t *recording;

static int wr(void *u, uint64_t a, const void *b, uint32_t n)
{
	if (recording && !recording->full)
		backup_write(recording, a, b, n, rd, u);
	return wr_raw(u, a, b, n);
}

static void run(backup_t *b, const char *codes, size_t len, int force)
{
	static ncl_ctx_t ctx;

	memset(&ctx, 0, sizeof(ctx));
	ctx.read = rd;
	ctx.write = wr;
	ctx.force_write = force;
	recording = b;
	ncl_run(&ctx, codes, len);
	recording = NULL;
}

static void on(backup_t *b, const char *codes) { run(b, codes, strlen(codes), 1); }

/* a periodic pass (constant cheats) */
static void again(backup_t *b, const char *codes) { run(b, codes, strlen(codes), 0); }

static int off(backup_t *b, int *skipped) { return backup_restore(b, rd, wr_raw, NULL, skipped); }

/* Is every written byte back to its own value? */
static int pristine(void)
{
	uint32_t i;

	for (i = 0; i < norder; i++)
		if (vals[order[i]] != own(keys[order[i]]))
			return 0;
	return 1;
}

static void check(const char *what, int ok)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	if (!ok)
		failures++;
}

static uint32_t get32(uint64_t a) { uint8_t b[4]; rd(NULL, a, b, 4); return (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
static void set32(uint64_t a, uint32_t v) { uint8_t b[4] = { v >> 24, v >> 16, v >> 8, v }; wr_raw(NULL, a, b, 4); }

/* ------------------------------------------------------------------------- */

static void unit_tests(void)
{
	backup_t a = { 0 }, b = { 0 };
	int n, skipped;
	uint32_t was;

	mem_reset();
	on(&a, "Write\n0\n0 00010000 11223344\n#\n");
	n = off(&a, &skipped);
	check("ON then OFF: the bytes are back", pristine() && n == 1 && skipped == 0);
	check("OFF: the backup is emptied", a.len == 0 && a.data == NULL);

	mem_reset();
	on(&a, "Const\n1\n0 00010000 11223344\n#\n");
	again(&a, "Const\n1\n0 00010000 11223344\n#\n");
	again(&a, "Const\n1\n0 00010000 11223344\n#\n");
	check("written 3 times: one record", a.len == 12 + 2 * 4);
	off(&a, NULL);
	check("constant cheat: the bytes are back", pristine());

	mem_reset();
	on(&a, "Overlap\n0\n0 00010000 1122334455667788\n0 00010004 AABBCCDD\n0 00010002 EEFF\n#\n");
	off(&a, NULL);
	check("overlapping writes in one cheat: back", pristine());

	mem_reset();
	on(&a, "Inside\n1\n0 00010000 1122334455667788\n0 00010004 AABBCCDD\n#\n");
	check("a write inside a record: no new record", a.len == 12 + 2 * 8);
	off(&a, NULL);
	check("... and back", pristine());

	mem_reset();
	on(&a, "Health\n0\n0 00020000 000003E7\n#\n");
	set32(0x20000, 950);                    /* the game changed it */
	n = off(&a, &skipped);
	check("changed by the game: left alone", get32(0x20000) == 950 && n == 0 && skipped == 1);

	mem_reset();
	was = get32(0x30000);
	on(&a, "A\n0\n0 00030000 AAAAAAAA\n#\n");
	on(&b, "B\n0\n0 00030000 BBBBBBBB\n#\n");
	off(&b, NULL);
	check("two cheats, same address, B off: A's value", get32(0x30000) == 0xAAAAAAAA);
	off(&a, NULL);
	check("... then A off: the game's value", get32(0x30000) == was);

	mem_reset();
	on(&a, "A\n0\n0 00030000 AAAAAAAA\n#\n");
	on(&b, "B\n0\n0 00030000 BBBBBBBB\n#\n");
	off(&a, &skipped);
	check("A off first: B's value stays", get32(0x30000) == 0xBBBBBBBB && skipped == 1);
	off(&b, NULL);
	check("... then B off: A's value (A's own backup is gone)", get32(0x30000) == 0xAAAAAAAA);

	mem_reset();
	set32(0x40000, 0x12345678);
	on(&a, "Copy\n1\nA1 00040000 00000004\nA2 00050000 00000004\n#\n");
	set32(0x40000, 0x9ABCDEF0);             /* the source moves on */
	again(&a, "Copy\n1\nA1 00040000 00000004\nA2 00050000 00000004\n#\n");
	set32(0x40000, own(0x40000) << 24 | own(0x40001) << 16 | own(0x40002) << 8 | own(0x40003));
	off(&a, &skipped);
	check("a constant copy whose value changes: back", pristine() && skipped == 0);

	mem_reset();
	on(&a, "Big\n0\n4 00100000 00000000\n4 00000004 00001000\n#\n");
	check("over BACKUP_CHEAT_MAX: full", a.full);
	n = off(&a, NULL);
	check("... not restored at all", n == -1 && get32(0x100000) == 0);
	check("... and emptied", !a.full && a.len == 0 && backup_total() == 0);

	mem_reset();
	on(&a, "Five\n0\n0 00010000 01\n#\n");
	on(&b, "(OFF) Five\n0\n5 00010000 00\n#\n");
	off(&b, NULL);
	off(&a, NULL);
	check("type 5 twin: both off, back", pristine());

	check("all backups freed", backup_total() == 0);
}

/* Every cheat of every file of dir: ON (twice), OFF, memory as it was. */
static void all_cheats(const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	long cheats = 0, wrote = 0, full = 0, bad = 0, skipped_total = 0;

	if (!d) {
		perror(dir);
		failures++;
		return;
	}
	while ((e = readdir(d)) != NULL) {
		char path[1024];
		int n, i, skipped;

		if (!strstr(e->d_name, ".ncl"))
			continue;
		snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
		if ((n = cheats_load_ncl(path)) <= 0)
			continue;
		for (i = 0; i < n; i++) {
			cheat_t *c = cheats_get(i);

			mem_reset();
			read_left = SEARCH_MAX;
			run(&c->backup, c->list, c->len, 1);
			run(&c->backup, c->list, c->len, 0);
			cheats++;
			if (!norder)
				continue;
			wrote++;
			if (overflow || c->backup.full) {
				full++;
				backup_free(&c->backup);
				continue;
			}
			off(&c->backup, &skipped);
			skipped_total += skipped;
			if (!pristine()) {
				bad++;
				if (bad <= 10)
					printf("FAIL not back: %s: %.*s\n", e->d_name, CHEAT_NAME(c));
			}
		}
		cheats_free();
	}
	closedir(d);
	printf("%s %ld cheats, %ld write: %ld back as they were, %ld too big to back up, %ld not back; %ld records left alone\n",
	       bad ? "FAIL" : "ok  ", cheats, wrote, wrote - full - bad, full, bad, skipped_total);
	failures += bad != 0;
	if (backup_total() != 0) {
		printf("FAIL %u bytes of backups not freed\n", backup_total());
		failures++;
	}
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	keys = calloc(SLOTS, sizeof(*keys));
	vals = calloc(SLOTS, 1);
	used = calloc(SLOTS, 1);
	order = calloc(SLOTS, sizeof(*order));
	unit_tests();
	if (argc > 1)
		all_cheats(argv[1]);
	printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
	return failures != 0;
}
