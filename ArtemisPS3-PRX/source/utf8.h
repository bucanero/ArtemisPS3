/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * utf8: reading and cutting UTF-8 text.
 */
#ifndef UTF8_H
#define UTF8_H

#include <stddef.h>
#include <stdint.h>

/* The character at s, of len bytes left (more than 0); *size is its length.
   A byte that is no valid UTF-8 is a '?'; the start of a character that len
   cuts returns 0. */
static inline uint32_t utf8_next(const char *s, size_t len, int *size)
{
	static const uint32_t first[4] = { 0, 0x80, 0x800, 0x10000 };  /* lower ones have a shorter form */
	const uint8_t *p = (const uint8_t *)s;
	int i, n = p[0] >= 0xF8 ? 0 : p[0] >= 0xF0 ? 3 : p[0] >= 0xE0 ? 2 : p[0] >= 0xC0 ? 1 : 0;
	uint32_t c;

	*size = 1;
	if (p[0] < 0x80)
		return p[0];
	if (!n)
		return '?';
	c = p[0] & (0x3F >> n);
	for (i = 1; i <= n; i++) {
		if ((size_t)i >= len || !p[i])
			return 0;
		if ((p[i] & 0xC0) != 0x80)
			return '?';
		c = (c << 6) | (p[i] & 0x3F);
	}
	if (c < first[n] || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000))
		return '?';
	*size = n + 1;
	return c;
}

/* The bytes of s (len of them) that fit in cols columns: East Asian
   characters take two.  Never ends inside a character. */
static inline int utf8_fit(const char *s, int len, int cols)
{
	int n = 0, size;

	while (n < len) {
		uint32_t c = utf8_next(s + n, len - n, &size);

		if (!c)
			break;
		cols -= c >= 0x1100 && c < 0xE000 && !(c >= 0x1E00 && c < 0x2E80) ? 2 : c >= 0xFF01 && c <= 0xFF60 ? 2 : 1;
		if (cols < 0)
			break;
		n += size;
	}
	return n;
}

#endif
