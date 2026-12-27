/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * A trophy set's TROPCONF.SFM (tropconf.h).
 *
 * The file goes through a window of TROPCONF_WINDOW bytes: complete
 * <trophy ...>...</trophy> blocks are handed out, the unfinished tail moves
 * to the window's start, and more is read after it.
 */
#include <string.h>
#include "tropconf.h"

static char win[TROPCONF_WINDOW + 1];

/* Content between from and to, entities decoded, as UTF-8 into out (size
   bytes, always ended with 0). */
static void decode(const char *from, const char *to, char *out, int size)
{
	int o = 0;

	while (from < to && o < size - 1) {
		unsigned int c = (unsigned char)*from;
		const char *semi;
		int n;

		if (c != '&' || !(semi = memchr(from, ';', to - from)) || semi - from > 10) {
			out[o++] = *from++;
			continue;
		}
		n = semi - from + 1;
		if (n == 5 && !strncmp(from, "&amp;", 5))
			c = '&';
		else if (n == 4 && !strncmp(from, "&lt;", 4))
			c = '<';
		else if (n == 4 && !strncmp(from, "&gt;", 4))
			c = '>';
		else if (n == 6 && !strncmp(from, "&quot;", 6))
			c = '"';
		else if (n == 6 && !strncmp(from, "&apos;", 6))
			c = '\'';
		else if (from[1] == '#') {
			const char *p = from + 2;
			int hex = *p == 'x' || *p == 'X';

			c = 0;
			for (p += hex; p < semi; p++)
				c = c * (hex ? 16 : 10) + (*p <= '9' ? *p - '0' : (*p | 0x20) - 'a' + 10);
		} else {
			out[o++] = *from++;     /* not an entity we know: keep it */
			continue;
		}
		from += n;
		if (c < 0x80) {
			out[o++] = c;
		} else if (c < 0x800) {
			if (o + 2 > size - 1)
				break;
			out[o++] = 0xC0 | c >> 6;
			out[o++] = 0x80 | (c & 0x3F);
		} else {
			if (o + 3 > size - 1)
				break;
			out[o++] = 0xE0 | (c >> 12 & 0x0F);
			out[o++] = 0x80 | (c >> 6 & 0x3F);
			out[o++] = 0x80 | (c & 0x3F);
		}
	}
	out[o] = 0;
}

/* The value of attribute name="..." in the tag [tag, end). */
static int attribute(const char *tag, const char *end, const char *name, char *out, int size)
{
	int len = strlen(name);
	const char *p;

	for (p = tag + 1; p + len + 2 < end; p++) {
		const char *v, *q;

		if (strncmp(p, name, len) || p[len] != '=' || p[len + 1] != '"' ||
		    (p[-1] != ' ' && p[-1] != '\t' && p[-1] != '\n' && p[-1] != '\r'))
			continue;
		v = p + len + 2;
		q = memchr(v, '"', end - v);
		if (!q)
			return -1;
		decode(v, q, out, size);
		return 0;
	}
	return -1;
}

/* <name>text</name> inside [from, to). */
static int element(const char *from, const char *to, const char *open, const char *close,
		   char *out, int size)
{
	const char *a = strstr(from, open), *b;

	if (!a || a >= to)
		return -1;
	a += strlen(open);
	b = strstr(a, close);
	if (!b || b > to)
		return -1;
	decode(a, b, out, size);
	return 0;
}

static int grade_of(char t)
{
	switch (t) {
	case 'P': return 1;
	case 'G': return 2;
	case 'S': return 3;
	case 'B': return 4;
	}
	return 0;
}

int tropconf_parse(tropconf_read_fn rd, tropconf_trophy_fn trophy, void *user,
		   char *title, int title_size)
{
	static char name[256], detail[1024];
	char value[16];
	int len = 0, skip = TROPCONF_HEADER, count = 0, checked = 0, eof = 0;
	int want_title = title && title_size > 0;

	if (want_title)
		title[0] = 0;
	while (!eof) {
		const char *p, *a = NULL, *b, *keep;
		int n = rd(user, win + len, TROPCONF_WINDOW - len);

		if (n < 0)
			return -1;
		eof = n == 0;
		len += n;
		if (skip) {                             /* the binary header */
			int s = skip < len ? skip : len;

			memmove(win, win + s, len - s);
			len -= s;
			skip -= s;
			if (skip)
				continue;
		}
		win[len] = 0;
		if (!checked) {
			if (len < 64 && !eof)
				continue;
			if (!strstr(win, "<trophyconf"))
				return -1;
			checked = 1;
		}
		/* the title: before the trophies, maybe cut across two reads */
		if (want_title && !count &&
		    element(win, win + len, "<title-name>", "</title-name>", title, title_size) == 0)
			want_title = 0;

		/* every complete <trophy ...>...</trophy> */
		for (p = win; (a = strstr(p, "<trophy ")) && (b = strstr(a, "</trophy>")); p = b + 9) {
			const char *gt = memchr(a, '>', b - a);
			int id, hidden = 0;

			if (!gt || attribute(a, gt, "id", value, sizeof(value)) != 0)
				continue;
			id = 0;
			for (n = 0; value[n] >= '0' && value[n] <= '9'; n++)
				id = id * 10 + value[n] - '0';
			if (attribute(a, gt, "hidden", value, sizeof(value)) == 0)
				hidden = !strcmp(value, "yes");
			value[0] = 0;
			attribute(a, gt, "ttype", value, sizeof(value));
			if (element(gt, b, "<name>", "</name>", name, sizeof(name)) != 0)
				name[0] = 0;
			if (element(gt, b, "<detail>", "</detail>", detail, sizeof(detail)) != 0)
				detail[0] = 0;
			trophy(user, id, grade_of(value[0]), hidden, name, detail);
			count++;
		}

		/* keep what isn't done: an unfinished block, or the last bytes (a
		   tag may be cut in two) */
		if (a)
			keep = a;
		else
			keep = len > 16 ? win + len - 16 : win;
		if (keep < p && !a)
			keep = p;
		if (want_title && !count) {             /* an unfinished <title-name> stays */
			const char *t = strstr(win, "<title-name>");

			if (t && t < keep)
				keep = t;
		}
		if (keep == win && len == TROPCONF_WINDOW)
			keep = win + 8;                 /* a block larger than the window: skip it */
		len -= keep - win;
		memmove(win, keep, len);
	}
	return checked ? count : -1;
}
