/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * ncl: the Artemis PS3 code engine (see ncl.h).
 *
 * The code types and their meaning are the original engine's (ArtemisPS3-PRX
 * main.c, "artemis r4").  This version reads each line into bounded buffers
 * and fixes what the original got wrong:
 *
 *  - stack overflows: values were copied into variable-length arrays sized
 *    from other fields (type 0 OR/AND/XOR read value-sized data into an
 *    arg-sized array, type 1/2 copied the text into half its length, the
 *    second line of types 4/B was parsed into arrays shorter than 4 bytes);
 *    a code line longer than 99 characters overflowed the line buffer;
 *  - type 2 wrote (digits - 1) bytes of the float instead of its 4 bytes;
 *  - type A copied 4 bytes into a zero-size block instead of "count" bytes;
 *  - type B: patterns shorter than 4 bytes never matched, a replacement
 *    longer than the pattern overflowed, the match limit counter was mixed
 *    up with the swapped start address, and without a forced write its
 *    second line ran as a code of its own;
 *  - type 4: a 1-byte value was incremented in the wrong byte;
 *  - a '#' anywhere (for example in a code name or a text value) started a
 *    new code; now only a line starting with '#' does;
 *  - a type 6 pointer left at the end of one code was used by the next code;
 *  - CR LF line ends shifted the second line of types 4/B by one character.
 *
 * MIT License, Copyright (c) 2020 Daniel Gerendasy (original engine);
 * PSL1GHT port and fixes 2026.
 */
#include <string.h>
#include "ncl.h"

/* ------------------------------------------------------------------------- */
/* Text helpers */

static int hex_digit(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return -1;
}

/* A hex number: the last 8 digits count (as the original's right-aligned
   4-byte read). */
static uint32_t hex_u32(const char *s, size_t len)
{
	uint32_t v = 0;
	size_t i;

	for (i = 0; i < len; i++) {
		int d = hex_digit(s[i]);

		if (d >= 0)
			v = (v << 4) | (uint32_t)d;
	}
	return v;
}

/* Hex digits to bytes, most significant first; an odd count gets a leading
   0 digit.  Returns the byte count (at most max). */
/* An address field: as the original, a field longer than 8 digits counts
   its first 8 (the original always read exactly 8 characters). */
static uint32_t hex_addr(const char *s, size_t len)
{
	return hex_u32(s, len > 8 ? 8 : len);
}

static uint32_t hex_bytes(const char *s, size_t len, uint8_t *out, uint32_t max)
{
	uint32_t n = 0;
	size_t i = 0;

	if (len & 1) {
		if (max == 0)
			return 0;
		out[n++] = (uint8_t)(hex_digit(s[0]) & 0xf);
		i = 1;
	}
	for (; i + 1 < len && n < max; i += 2)          /* an even count is left */
		out[n++] = (uint8_t)(((hex_digit(s[i]) & 0xf) << 4) | (hex_digit(s[i + 1]) & 0xf));
	return n;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

double ncl_strtod(const char *s, const char **end)
{
	double ret = 0.0, sign = 1.0, d;
	int e = 0, esign = 1, digits = 0, i;

	while (*s == ' ' || (*s >= 0x09 && *s <= 0x0d))
		s++;
	if (*s == '-') {
		sign = -1.0;
		s++;
	} else if (*s == '+') {
		s++;
	}
	for (; *s >= '0' && *s <= '9'; s++, digits++)
		ret = ret * 10.0 + (double)(*s - '0');
	if (*s == '.')
		for (d = 0.1, s++; *s >= '0' && *s <= '9'; s++, digits++, d *= 0.1)
			ret += d * (double)(*s - '0');
	if (digits && (*s == 'e' || *s == 'E')) {
		s++;
		if (*s == '-') {
			esign = -1;
			s++;
		} else if (*s == '+') {
			s++;
		}
		for (; *s >= '0' && *s <= '9'; s++)
			e = e * 10 + (*s - '0');
		for (i = 0; i < e; i++)
			ret = esign > 0 ? ret * 10.0 : ret * 0.1;
	}
	if (end)
		*end = s;
	return ret * sign;
}

/* ------------------------------------------------------------------------- */
/* Lines */

/* A code line split at its spaces. */
typedef struct {
	const char *s;
	size_t      len;
	char        type;
	uint32_t    arg;            /* hex digits after the type */
	const char *t1;             /* second field (address) */
	size_t      t1_len;
	const char *last;           /* last field (value) */
	size_t      last_len;
	const char *rest;           /* everything after the second space (type 1 text) */
	size_t      rest_len;
} line_t;

static void split(line_t *l, const char *s, size_t len)
{
	size_t sp1, sp2, spl;

	memset(l, 0, sizeof(*l));
	l->s = s;
	l->len = len;
	l->type = len ? s[0] : 0;
	for (sp1 = 0; sp1 < len && s[sp1] != ' '; sp1++)
		;
	for (sp2 = sp1 + 1; sp2 < len && s[sp2] != ' '; sp2++)
		;
	for (spl = len; spl > 0 && s[spl - 1] != ' '; spl--)
		;
	l->arg = sp1 > 1 ? hex_u32(s + 1, sp1 - 1) : 0;
	if (sp1 < len) {
		l->t1 = s + sp1 + 1;
		l->t1_len = (sp2 < len ? sp2 : len) - (sp1 + 1);
	}
	if (spl > 0) {
		l->last = s + spl;
		l->last_len = len - spl;
	}
	if (sp2 < len) {
		l->rest = s + sp2 + 1;
		l->rest_len = len - (sp2 + 1);
	}
}

static int is_hex_or(char c, const char *extra)
{
	if (hex_digit(c) >= 0 || c == ' ')
		return 1;
	for (; *extra; extra++)
		if (c == *extra)
			return 1;
	return 0;
}

/* The original's isCodeLineValid(): type 1 (text) needs at least 2 spaces
   and hex in its first two fields; type 2 (float) also allows '.' and '-';
   the others need exactly 2 spaces and hex only. */
int ncl_line_valid(const char *line)
{
	size_t len = strlen(line), i;
	int spaces = 0;

	for (i = 0; i < len; i++)
		spaces += line[i] == ' ';
	if (len < 2)
		return 0;

	if (line[0] == '1' && line[1] == ' ') {
		int seen = 0;

		if (spaces < 2)
			return 0;
		for (i = 0; i < len; i++) {
			if (line[i] == ' ' && ++seen >= 2)
				break;
			if (!is_hex_or(line[i], ""))
				return 0;
		}
		return 1;
	}
	if (spaces != 2)
		return 0;
	for (i = 0; i < len; i++)
		if (!is_hex_or(line[i], line[0] == '2' && line[1] == ' ' ? ".-" : ""))
			return 0;
	return 1;
}

/* ------------------------------------------------------------------------- */
/* Memory */

static int mem_read(ncl_ctx_t *c, uint64_t addr, void *buf, uint32_t size)
{
	return c->read(c->user, addr, buf, size);
}

/* As the original: address 0 is never written (an unset pointer). */
static int mem_write(ncl_ctx_t *c, uint64_t addr, const void *buf, uint32_t size)
{
	if (addr == 0 || size == 0)
		return 0;
	return c->write(c->user, addr, buf, size);
}

static int mem_equal(ncl_ctx_t *c, uint64_t addr, const uint8_t *val, uint32_t n, int masked)
{
	uint8_t cur[NCL_VALUE_MAX];
	uint32_t i;

	if (mem_read(c, addr, cur, n) < 0)
		return 0;
	for (i = 0; i < n; i++)
		if ((masked ? (cur[i] & val[i]) : cur[i]) != val[i])
			return 0;
	return 1;
}

/* Add inc to an n-byte big-endian integer. */
static void add_be(uint8_t *v, uint32_t n, uint32_t inc)
{
	uint64_t carry = inc;

	while (n-- > 0 && carry) {
		carry += v[n];
		v[n] = (uint8_t)carry;
		carry >>= 8;
	}
}

/* ------------------------------------------------------------------------- */
/* Code types */

static void type_write(ncl_ctx_t *c, const line_t *l, uint64_t addr)
{
	uint8_t val[NCL_VALUE_MAX], cur[NCL_VALUE_MAX];
	uint32_t n = hex_bytes(l->last, l->last_len, val, sizeof(val)), i;

	if (l->arg >= 1 && l->arg <= 3) {
		if (mem_read(c, addr, cur, n) < 0)
			return;
		for (i = 0; i < n; i++)
			cur[i] = l->arg == 1 ? (cur[i] | val[i]) : l->arg == 2 ? (cur[i] & val[i]) : (cur[i] ^ val[i]);
		mem_write(c, addr, cur, n);
	} else {
		mem_write(c, addr, val, n);
	}
}

static void type_float(ncl_ctx_t *c, const line_t *l, uint64_t addr)
{
	char num[64];
	size_t n = l->last_len < sizeof(num) - 1 ? l->last_len : sizeof(num) - 1;
	float f;
	uint32_t bits;
	uint8_t out[4];

	memcpy(num, l->last, n);
	num[n] = 0;
	f = (float)ncl_strtod(num, NULL);
	memcpy(&bits, &f, 4);
	out[0] = bits >> 24;
	out[1] = bits >> 16;
	out[2] = bits >> 8;
	out[3] = bits;
	mem_write(c, addr, out, 4);
}

/* 4: write value count times, addr += step, value += inc (second line:
   "4<inc> <step> <count>"). */
static void type_condensed(ncl_ctx_t *c, const line_t *l, uint64_t addr, const line_t *l2)
{
	uint8_t val[NCL_VALUE_MAX];
	uint32_t n = hex_bytes(l->last, l->last_len, val, sizeof(val));
	uint32_t step = hex_u32(l2->t1, l2->t1_len), count = hex_u32(l2->last, l2->last_len), i;

	for (i = 0; i < count; i++) {
		mem_write(c, addr + (uint64_t)i * step, val, n);
		if (l2->arg)
			add_be(val, n, l2->arg);
	}
}

/* 6: the next line's address is the pointer at addr plus offset. */
static void type_pointer(ncl_ctx_t *c, const line_t *l, uint64_t addr)
{
	uint8_t p[4];

	if (mem_read(c, addr, p, 4) < 0) {
		c->ptr_addr = 0;
		return;
	}
	/* 32-bit arithmetic: an offset of FFFFFE88 is -0x178. */
	c->ptr_addr = (uint32_t)(be32(p) + hex_u32(l->last, l->last_len));
}

/* A1: copy count bytes from addr; A2: paste them at addr. */
static void type_copy_paste(ncl_ctx_t *c, const line_t *l, uint64_t addr)
{
	if (l->arg == 1) {
		uint32_t count = hex_u32(l->last, l->last_len);

		if (count > sizeof(c->copy))
			count = sizeof(c->copy);
		c->copy_size = mem_read(c, addr, c->copy, count) < 0 ? 0 : count;
	} else if (l->arg == 2) {
		mem_write(c, addr, c->copy, c->copy_size);
	}
}

/* B<max>: between addr and end, replace pattern with replacement (second
   line: "B <pattern> <replacement>"), at most max times (0: all).  Only on
   a forced write: searching is slow. */
static void type_find_replace(ncl_ctx_t *c, const line_t *l, uint64_t addr, const line_t *l2)
{
	uint8_t pat[NCL_VALUE_MAX], rep[NCL_VALUE_MAX];
	uint32_t np = hex_bytes(l2->t1, l2->t1_len, pat, sizeof(pat));
	uint32_t nr = hex_bytes(l2->last, l2->last_len, rep, sizeof(rep));
	uint64_t end = hex_addr(l->last, l->last_len), cur;
	uint32_t found = 0, step;

	if (!c->force_write || np == 0 || np > sizeof(c->scan))
		return;
	if (end < addr) {
		uint64_t t = addr;

		addr = end;
		end = t;
	}
	step = sizeof(c->scan) - np + 1;
	for (cur = addr; cur < end; cur += step) {
		uint32_t off;

		if (mem_read(c, cur, c->scan, sizeof(c->scan)) < 0)
			continue;
		for (off = 0; off < step && cur + off < end; off++) {
			if (memcmp(c->scan + off, pat, np) != 0)
				continue;
			mem_write(c, cur + off, rep, nr);
			if (l->arg && ++found >= l->arg)
				return;
			if (nr > 1)
				off += nr - 1;  /* do not match inside the replacement */
		}
	}
}

/* F<count>: copy count bytes from addr to the address in the value. */
static void type_copy(ncl_ctx_t *c, const line_t *l, uint64_t addr)
{
	uint64_t dest = hex_addr(l->last, l->last_len);
	uint32_t left = l->arg;

	while (left > 0) {
		uint32_t n = left < sizeof(c->scan) ? left : sizeof(c->scan);

		if (mem_read(c, addr, c->scan, n) < 0)
			return;
		mem_write(c, dest, c->scan, n);
		addr += n;
		dest += n;
		left -= n;
	}
}

/* Run one code line; returns how many following lines to skip (types D/E). */
static uint32_t run_line(ncl_ctx_t *c, const line_t *l, const line_t *l2)
{
	uint64_t addr = hex_addr(l->t1, l->t1_len);
	uint8_t val[NCL_VALUE_MAX];
	uint32_t n;

	if (c->ptr_addr) {
		addr = c->ptr_addr;
		c->ptr_addr = 0;
	}

	switch (l->type) {
	case '0':
	case '5':       /* Joker Select's "disable" code: a plain write here (turn the
			   "(OFF) ..." cheat on to write it; the menu does the rest) */
		type_write(c, l, addr);
		break;
	case '1':
		mem_write(c, addr, l->rest, l->rest_len);
		break;
	case '2':
		type_float(c, l, addr);
		break;
	case '4':
		if (l2)
			type_condensed(c, l, addr, l2);
		break;
	case '6':
		type_pointer(c, l, addr);
		break;
	case 'A':
		type_copy_paste(c, l, addr);
		break;
	case 'B':
		if (l2)
			type_find_replace(c, l, addr, l2);
		break;
	case 'D':
	case 'E':
		n = hex_bytes(l->last, l->last_len, val, sizeof(val));
		if (!mem_equal(c, addr, val, n, l->type == 'E'))
			return l->arg;
		break;
	case 'F':
		type_copy(c, l, addr);
		break;
	}
	return 0;
}

/* ------------------------------------------------------------------------- */
/* The list */

/* The next line of text: [*pos, end), without its CR LF; 0 at the end. */
static int next_line(const char *s, size_t len, size_t *pos, char *out, size_t *out_len)
{
	size_t start = *pos, e = start, n;

	if (start >= len)
		return 0;
	while (e < len && s[e] != '\n')
		e++;
	*pos = e < len ? e + 1 : e;
	n = e - start;
	/* drop CR, trailing spaces and tabs (some lists have them) */
	while (n > 0 && (s[start + n - 1] == '\r' || s[start + n - 1] == 0 || s[start + n - 1] == ' ' ||
			 s[start + n - 1] == '\t'))
		n--;
	if (n > NCL_LINE_MAX - 1)
		n = NCL_LINE_MAX - 1;
	memcpy(out, s + start, n);
	out[n] = 0;
	*out_len = n;
	return 1;
}

void ncl_run(ncl_ctx_t *c, const char *codes, size_t len)
{
	static char buf[NCL_LINE_MAX], buf2[NCL_LINE_MAX];
	size_t pos = 0, n, n2;
	int line_no = 0, constant = 0;
	uint32_t skip = 0;

	c->ptr_addr = 0;
	while (next_line(codes, len, &pos, buf, &n)) {
		line_t l, l2;

		if (buf[0] == '#') {            /* next code */
			line_no = 0;
			constant = 0;
			skip = 0;
			c->ptr_addr = 0;
			continue;
		}
		if (line_no == 0) {             /* name */
			line_no = 1;
			continue;
		}
		if (line_no == 1) {             /* constant write flag */
			if (n == 0)
				continue;
			constant = buf[0] == '1' || buf[0] == 'T';
			line_no = 2;
			continue;
		}
		if (!constant && !c->force_write)
			continue;
		if (!ncl_line_valid(buf))
			continue;
		if (skip) {
			skip--;
			continue;
		}

		split(&l, buf, n);
		if (l.type == '4' || l.type == 'B') {
			/* the second line belongs to this code */
			size_t save = pos;

			if (next_line(codes, len, &pos, buf2, &n2) && buf2[0] != '#' && ncl_line_valid(buf2)) {
				split(&l2, buf2, n2);
				run_line(c, &l, &l2);
			} else {
				pos = save;
			}
			continue;
		}
		skip = run_line(c, &l, NULL);
	}
}
