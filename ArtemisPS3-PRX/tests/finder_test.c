/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * Tests for the cheat finder (../source/finder.c): searches of a fake game's
 * memory, laid out like the games measured, checked against a plain search of
 * the same memory.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cheats.h"
#include "finder.h"
#include "ncl.h"

static struct { uint32_t addr, size; uint8_t *p; } mem[] = {
	{ 0x00010000, 0x00600000, NULL },       /* the program */
	{ 0x10000000, 0x000b0000, NULL },
	{ 0x20000000, 0x00030000, NULL },
	{ 0x30000000, 0x00040000, NULL },
	{ 0x40000000, 0x00001000, NULL },       /* one 4 KB page */
	{ 0x40200000, 0x00004000, NULL },
	{ 0x50000000, 0x01000000, NULL },       /* Lightning Returns' main block */
	{ 0x70000000, 0x00200000, NULL },
};
#define N (sizeof(mem) / sizeof(mem[0]))
static int failures, reads, no_write;
static uint64_t clock_us;

#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static uint8_t *at(uint32_t a, uint32_t n)
{
	unsigned i;

	for (i = 0; i < N; i++)
		if (a >= mem[i].addr && (uint64_t)a + n <= (uint64_t)mem[i].addr + mem[i].size)
			return mem[i].p + (a - mem[i].addr);
	return NULL;
}
static int rd(uint32_t pid, uint32_t a, void *b, uint32_t n)
{
	uint8_t *p = at(a, n);

	reads++;
	clock_us += 19 + n / 400;
	if (pid != 7 || !p)
		return -1;
	memcpy(b, p, n);
	return 0;
}
static int wr(uint32_t pid, uint32_t a, const void *b, uint32_t n)
{
	uint8_t *p = at(a, n);

	if (pid != 7 || !p || no_write)
		return -1;
	memcpy(p, b, n);
	return 0;
}
static uint64_t now(void) { return clock_us += 1; }
static void logf_(const char *f, ...)
{
	va_list ap;

	if (!getenv("SHOW"))
		return;
	va_start(ap, f);
	vprintf(f, ap);
	va_end(ap);
}

static void put(uint32_t a, uint32_t v, int w)
{
	uint8_t *p = at(a, w);

	while (w--) {
		p[w] = v;
		v >>= 8;
	}
}
static uint32_t get(uint32_t a, int w)
{
	uint8_t *p = at(a, w);
	uint32_t v = 0;

	while (w--)
		v = v << 8 | *p++;
	return v;
}
static uint32_t plain(uint32_t v, int w)        /* the matches, the slow way */
{
	uint32_t i, a, n = 0;

	for (i = 0; i < N; i++)
		for (a = 0; a < mem[i].size; a += w)
			n += get(mem[i].addr + a, w) == v;
	return n;
}
static int search(uint32_t v, int w)
{
	int slices = 0;

	if (finder_search(7, v, w) != 0)
		return -1;
	while (finder_busy()) {
		finder_status();
		finder_work();
		slices++;
	}
	return slices;
}
static void fill(unsigned seed)                 /* like a game's: many zeros, some small numbers */
{
	unsigned i;
	uint32_t a;

	srand(seed);
	for (i = 0; i < N; i++)
		for (a = 0; a < mem[i].size; a++)
			mem[i].p[a] = rand() % 4 ? 0 : rand() % 3 ? rand() % 100 : rand();
}

int main(void)
{
	finder_io_t io = { rd, wr, now, logf_, "/tmp/finder_test." };
	char path[] = "/tmp/finder_testXXXXXX", name[300];
	uint32_t lives = 0x50abcdec, v;
	int w, i, n, step;
	unsigned k;

	for (k = 0; k < N; k++)
		mem[k].p = malloc(mem[k].size);
	finder_init(&io);
	CHECK(finder_count() == -1 && finder_shown() == 0);

	/* each size, narrowed down to one, as when playing */
	for (w = 4; w; w /= 2) {
		fill(w);
		put(lives, 99, w);
		CHECK(search(99, w) > 1);                       /* in slices */
		CHECK((uint32_t)finder_count() == plain(99, w));
		for (step = 1; step < 9 && finder_count() > 1; step++) {
			uint32_t was = finder_count(), left = 0;

			/* the game goes on: most other matches change too */
			for (k = 0; k < N; k++) {
				uint32_t a;

				for (a = 0; a < mem[k].size; a += w)
					if (mem[k].addr + a != lives && get(mem[k].addr + a, w) == 99u - step + 1)
						put(mem[k].addr + a, rand() % 5 ? 0 : 99 - step, w);
			}
			put(lives, 99 - step, w);
			/* what must be left: known only by its count's bounds, and lives in it */
			search(99 - step, w);
			left = finder_count();
			CHECK(left >= 1 && left < was + 1);
		}
		for (i = n = 0; i < finder_shown(); i++) {
			CHECK(finder_value(i, &v) == 0 && v == get(finder_address(i), w));
			n += finder_address(i) == lives;
		}
		CHECK(n == 1);
		printf("%d bytes: %d left after %d searches\n", w, finder_count(), step);
		CHECK(finder_width() == w);
		finder_reset();
		CHECK(finder_count() == -1);
	}

	/* the exact matches, through the file and in memory; the same again keeps all */
	fill(5);
	search(7, 1);
	n = finder_count();
	CHECK(n > 4096 && (uint32_t)n == plain(7, 1));
	reads = 0;
	search(7, 1);
	CHECK(finder_count() == n && reads < 2000);
	search(1234567, 1);                             /* 1234567 & 0xff: as many bytes as asked */
	finder_reset();

	/* nothing found: the matches before are kept */
	fill(6);
	put(lives, 123456789, 4);
	put(0x40000ffc, 123456789, 4);                  /* the end of a lone page */
	put(0x00010000, 123456789, 4);                  /* the first and the last word */
	put(0x701ffffc, 123456789, 4);
	search(123456789, 4);
	CHECK(finder_count() == 4 && finder_address(0) == 0x10000 && finder_address(1) == 0x40000ffc &&
	      finder_address(2) == lives && finder_address(3) == 0x701ffffc);
	search(55555555, 4);
	CHECK(finder_count() == 4 && strstr(finder_status(), "kept"));
	printf("%s\n", finder_status());

	/* trying a value, and saving it */
	CHECK(finder_set(2, 999) == 0 && get(lives, 4) == 999 && finder_value(2, &v) == 0 && v == 999);
	no_write = 1;
	CHECK(finder_set(2, 1) < 0);
	no_write = 0;
	CHECK(finder_set(4, 1) < 0 && finder_set(-1, 1) < 0);
	close(mkstemp(path));
	CHECK(finder_save(2, 999, path) == 0 && finder_save(0, 50, path) == 0);
	CHECK(cheats_load_ncl(path) == 2);
	if (cheats_count() == 2) {
		CHECK(!strcmp(cheats_get(0)->list, "Found 50ABCDEC = 999\n1\n0 50ABCDEC 000003E7\n#\n"));
		CHECK(ncl_line_valid("0 50ABCDEC 000003E7"));
		CHECK(!strncmp(cheats_get(1)->list, "Found 00010000 = 50\n", 20));
	}
	cheats_free();
	{                                               /* a file edited on a PC, no line end */
		FILE *f = fopen(path, "wb");

		fputs("Other\r\n0\r\n0 00010000 01\r\n#", f);
		fclose(f);
		CHECK(finder_save(0, 50, path) == 0 && cheats_load_ncl(path) == 2);
		cheats_free();
	}
	unlink(path);
	CHECK(finder_save(0, 50, "/nonexistent/x.ncl") < 0);

	/* the game is another one: a search starts over */
	finder_search(8, 5, 4);
	CHECK(finder_count() == -1);
	while (finder_busy())
		finder_work();
	CHECK(finder_count() == -1);
	printf("%s\n", finder_status());

	/* too many: given up; the next one works */
	for (k = 0; k < N; k++)
		memset(mem[k].p, 0, mem[k].size);
	search(0, 1);
	CHECK(finder_count() == -1 && strstr(finder_status(), "Too many"));
	put(lives, 5, 2);
	search(5, 2);
	CHECK(finder_count() == 1 && finder_address(0) == lives);

	/* stopped halfway (the game exits) */
	finder_search(7, 5, 2);
	finder_reset();
	CHECK(!finder_busy() && finder_count() == -1);
	finder_search(7, 5, 4);
	finder_work();
	CHECK(finder_search(7, 6, 4) < 0);              /* busy */
	finder_reset();
	CHECK(access("/tmp/finder_test.0", F_OK) && access("/tmp/finder_test.1", F_OK));

	finder_file(name, sizeof(name), "/d/", "BLES00001", "What: A \"Game\"?");
	CHECK(!strcmp(name, "/d/What  A  Game (found) BLES00001.ncl"));
	finder_file(name, sizeof(name), "/d/", "BLES00001", "");
	CHECK(!strcmp(name, "/d/(found) BLES00001.ncl"));
	for (k = 0; k < N; k++)
		free(mem[k].p);
	printf("finder: %d failures\n", failures);
	return failures != 0;
}
