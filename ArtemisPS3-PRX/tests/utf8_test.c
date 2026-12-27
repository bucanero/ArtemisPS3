/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/* The UTF-8 reader (../source/utf8.h), and .ncl files in UTF-8. */
#include <stdio.h>
#include <string.h>
#include "utf8.h"
#include "cheats.h"

static int failures;

static void check(const char *what, long got, long want)
{
	if (got != want) {
		printf("FAIL %s: %ld, not %ld\n", what, got, want);
		failures++;
	}
}

static long one(const char *s, size_t len)
{
	int size;
	uint32_t c = utf8_next(s, len, &size);

	return c ? (long)c * 10 + size : 0;     /* both in one number */
}

static void load(const char *what, const char *text, int bytes)
{
	FILE *f = fopen("utf8_test.ncl", "wb");
	cheat_t *c;

	fwrite(text, 1, bytes, f);
	fclose(f);
	check(what, cheats_load_ncl("utf8_test.ncl"), 1);
	c = cheats_get(0);
	check("its name", c && c->name_len == 12 && !memcmp(c->list, "无限生命", 12), 1);
	remove("utf8_test.ncl");
}

int main(void)
{
	check("1 byte", one("A", 1), 'A' * 10 + 1);
	check("2 bytes", one("é", 2), 0xE9 * 10 + 2);
	check("3 bytes", one("限", 3), 0x9650 * 10 + 3);
	check("4 bytes", one("😀", 4), 0x1F600 * 10 + 4);
	check("cut", one("限", 2), 0);
	check("cut by the string's end", one("\xE9\x99", 4), 0);
	check("Latin-1", one("\xE9 x", 3), '?' * 10 + 1);
	check("alone", one("\x99x", 2), '?' * 10 + 1);
	check("too long a form", one("\xC0\xAF", 2), '?' * 10 + 1);
	check("surrogate", one("\xED\xA0\x80", 3), '?' * 10 + 1);
	check("FF", one("\xFF\xFF\xFF\xFF", 4), '?' * 10 + 1);

	check("fits", utf8_fit("Infinite", 8, 8), 8);
	check("cut at a column", utf8_fit("Infinite", 8, 5), 5);
	check("Cyrillic is narrow", utf8_fit("Жизнь", 10, 3), 6);
	check("East Asian is wide", utf8_fit("无限生命", 12, 5), 6);
	check("Hangul is wide", utf8_fit("무한", 6, 4), 6);
	check("button glyphs are narrow", utf8_fit("\xEF\xA2\x80x", 4, 2), 4);
	check("a cut end is left out", utf8_fit("无限", 5, 10), 3);

	load("a .ncl file in UTF-8", "无限生命\n0\n0 00010000 60000000\n#\n", 36);
	load("the same with a mark and CR LF", "\xEF\xBB\xBF无限生命\r\n0\r\n0 00010000 60000000\r\n#\r\n", 43);

	printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
	return failures != 0;
}
