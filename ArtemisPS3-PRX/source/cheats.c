/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The cheat list (cheats.h).  A code list is
 *
 *   Name
 *   1                  constant write: 1 or T
 *   <code lines>
 *   #
 *
 * Each cheat is kept as a code list of its own with the flag line "1", so the
 * engine runs it on a forced pass (attach, switched on) and on periodic
 * passes; the cheat's state decides which passes it gets.
 */
#include <string.h>
#include <sys/file.h>
#include "cheats.h"

void *malloc(size_t size);      /* the XMB's allocator (libvsh) */
void free(void *ptr);

#define FILE_MAX        (1024 * 1024)

static cheat_t *cheats;         /* count entries, allocated by cheats_load */
static int count;

void cheats_free(void)
{
	int i;

	for (i = 0; i < count; i++) {
		free(cheats[i].list);
		backup_free(&cheats[i].backup);
	}
	free(cheats);
	cheats = NULL;
	count = 0;
}

void cheats_drop_backups(void)
{
	int i;

	for (i = 0; i < count; i++)
		backup_free(&cheats[i].backup);
}

int cheats_count(void) { return count; }
cheat_t *cheats_get(int i) { return i >= 0 && i < count ? &cheats[i] : NULL; }

static char *read_file(const char *path, size_t *len)
{
	sysFSStat st;
	s32 fd;
	u64 got = 0;
	char *buf;

	*len = 0;
	if (sysLv2FsStat(path, &st) != 0 || st.st_size == 0 || st.st_size > FILE_MAX)
		return NULL;
	buf = malloc(st.st_size + 1);
	if (!buf)
		return NULL;
	if (sysLv2FsOpen(path, SYS_O_RDONLY, &fd, 0, NULL, 0) == 0) {
		sysLv2FsRead(fd, buf, st.st_size, &got);
		sysLv2FsClose(fd);
	}
	buf[got] = 0;
	*len = got;
	return buf;
}

/* The next line of [p, end): returns its start and length without the line
   end (\n, \r\n), and moves p past it. */
static const char *next_line(const char **p, const char *end, size_t *len)
{
	const char *s = *p, *e = s;

	while (e < end && *e != '\n')
		e++;
	*p = e < end ? e + 1 : e;
	*len = e - s;
	while (*len && (s[*len - 1] == '\r' || s[*len - 1] == ' ' || s[*len - 1] == '\t'))
		(*len)--;
	return s;
}

/* --- .ncl files ---------------------------------------------------------- */

#define NCL_OPTIONS     16

/* A .ncl code's text as the engine runs it: C-style comments removed, option
   lists ([Z...]...[/Z...]) removed, each run of as many Z's as an option
   list's tag replaced with that list's first value (as the GUI does with the
   values chosen).  out == NULL: only returns the length. */
static size_t ncl_body(const char *s, size_t n, char *tmp, char *out)
{
	struct { size_t id; const char *v; size_t vlen; } opt[NCL_OPTIONS];
	size_t i, k, t = 0, o = 0, nopt = 0;

	/* 1. without comments (a comment left open runs to the end) */
	for (i = 0; i < n; i++) {
		if (s[i] == '/' && i + 1 < n && s[i + 1] == '*') {
			for (i += 2; i + 1 < n && !(s[i] == '*' && s[i + 1] == '/'); i++)
				;
			i++;
			continue;
		}
		tmp[t++] = s[i];
	}

	/* 2. copy out, dropping option lists (after noting their first value)
	   and replacing Z runs */
	for (i = 0; i < t; ) {
		if (tmp[i] == '[' && i + 1 < t && tmp[i + 1] == 'Z') {
			size_t id = 0, j = i + 1, end;

			while (j < t && tmp[j] == 'Z')
				id++, j++;
			if (j < t && tmp[j] == ']') {
				for (end = j; end + 2 < t && !(tmp[end] == '[' && tmp[end + 1] == '/' && tmp[end + 2] == 'Z'); end++)
					;
				if (nopt < NCL_OPTIONS) {
					for (k = j + 1; k < end && tmp[k] != '=' && tmp[k] != ';' && tmp[k] != '\n'; k++)
						;
					if (k < end && tmp[k] == '=') {
						opt[nopt].id = id;
						opt[nopt].v = tmp + j + 1;
						opt[nopt].vlen = k - (j + 1);
						nopt++;
					}
				}
				while (end < t && tmp[end] != ']')      /* past "[/Z...]" */
					end++;
				i = end + 1;
				continue;
			}
		}
		i++;
	}
	for (i = 0; i < t; ) {
		if (tmp[i] == '[' && i + 1 < t && tmp[i + 1] == 'Z') {     /* skip the lists */
			size_t j = i + 1;

			while (j < t && tmp[j] == 'Z')
				j++;
			if (j < t && tmp[j] == ']') {
				while (j + 2 < t && !(tmp[j] == '[' && tmp[j + 1] == '/' && tmp[j + 2] == 'Z'))
					j++;
				while (j < t && tmp[j] != ']')
					j++;
				i = j + 1;
				continue;
			}
		}
		if (tmp[i] == 'Z') {
			size_t r = 0;

			while (i + r < t && tmp[i + r] == 'Z')
				r++;
			for (k = 0; k < nopt && opt[k].id != r; k++)
				;
			if (k < nopt) {
				if (out)
					memcpy(out + o, opt[k].v, opt[k].vlen);
				o += opt[k].vlen;
			} else {
				if (out)
					memset(out + o, 'Z', r);
				o += r;
			}
			i += r;
			continue;
		}
		if (out)
			out[o] = tmp[i];
		o++;
		i++;
	}
	return o;
}

static void add_cheat(const char *name, size_t name_len, int constant, const char *body, size_t body_len)
{
	cheat_t *c = &cheats[count];

	memset(&c->backup, 0, sizeof(c->backup));
	if (name_len > 0xFFFF)
		name_len = 0xFFFF;
	/* name \n 1 \n body (code lines, then the "#" line) */
	c->list = malloc(name_len + 3 + body_len + 1);
	if (!c->list)
		return;
	memcpy(c->list, name, name_len);
	memcpy(c->list + name_len, "\n1\n", 3);
	memcpy(c->list + name_len + 3, body, body_len);
	c->len = name_len + 3 + body_len;
	c->list[c->len] = 0;
	c->name_len = name_len;
	c->constant = constant;
	c->state = constant ? CHEAT_CONST : CHEAT_ONCE;
	count++;
}

/* Spaces, tabs and CRs at the end of each line removed in place (not in
   type 1 lines, whose text may end with a space): a code line with one more
   space than its three fields is no code line for the engine.  Returns the
   new length. */
static size_t trim_lines(char *s, size_t n)
{
	size_t i, o = 0, start = 0;

	for (i = 0; i <= n; i++) {
		if (i == n || s[i] == '\n') {
			size_t e = i;

			if (!(e - start >= 2 && s[start] == '1' && s[start + 1] == ' '))
				while (e > start && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r'))
					e--;
			memmove(s + o, s + start, e - start);
			o += e - start;
			if (i < n)
				s[o++] = '\n';
			start = i + 1;
		}
	}
	return o;
}

/* A .ncl cheat: the body processed by ncl_body(), the cheat OFF. */
static void add_ncl_cheat(const char *name, size_t name_len, int constant, const char *body, size_t body_len)
{
	char *tmp = malloc(body_len + 1), *out;
	size_t n;

	if (!tmp)
		return;
	n = ncl_body(body, body_len, tmp, NULL);
	out = malloc(n + 1);
	if (out) {
		ncl_body(body, body_len, tmp, out);
		n = trim_lines(out, n);
		add_cheat(name, name_len, constant, out, n);
		if (count && cheats[count - 1].list)
			cheats[count - 1].state = CHEAT_OFF;
		free(out);
	}
	free(tmp);
}

/* Walk the cheats of [text, text+len).  With cheats == NULL it only counts
   them; otherwise it adds them (up to max). */
/* The cheats of [text, text+len): art.txt (ncl == 0) or a .ncl file, where a
   '#' anywhere ends the code (the GUI's reading) and the text before it in
   that line still belongs to it. */
static int parse(const char *text, size_t len, int max, int ncl)
{
	const char *p = text, *end = text + len, *line;
	size_t l;
	int n = 0;

	if (len >= 3 && memcmp(p, "\xEF\xBB\xBF", 3) == 0)
		p += 3;         /* the UTF-8 mark some editors put at the start */
	while (p < end && n < max) {
		const char *name, *body;
		size_t name_len;
		int constant;

		name = next_line(&p, end, &name_len);           /* name (skip blank lines) */
		if (!name_len || (name_len == 1 && name[0] == '#'))     /* or a second "#" */
			continue;
		line = next_line(&p, end, &l);                  /* flag */
		if (l == 1 && line[0] == '#') {                 /* a heading, without code */
			if (cheats)
				(ncl ? add_ncl_cheat : add_cheat)(name, name_len, 0, line, p - line);
			n++;
			continue;
		}
		constant = l > 0 && (line[0] == '1' || line[0] == 'T' || line[0] == 't');
		body = p;
		while (p < end) {                               /* code lines up to "#" */
			const char *hash;

			line = next_line(&p, end, &l);
			if (l == 1 && line[0] == '#')
				break;
			if (ncl && (hash = memchr(line, '#', l)) != NULL) {
				if (cheats)
					add_ncl_cheat(name, name_len, constant, body, hash - body);
				body = NULL;
				break;
			}
		}
		if (cheats && body)
			(ncl ? add_ncl_cheat : add_cheat)(name, name_len, constant, body, p - body);
		n++;
	}
	return n;
}

int cheats_load(const char *path)
{
	size_t len;
	char *text = read_file(path, &len);
	int n;

	cheats_free();
	if (!text)
		return 0;
	n = parse(text, len, CHEATS_MAX, 0);            /* count, then allocate */
	if (n > 0)
		cheats = malloc(n * sizeof(cheat_t));
	if (cheats)
		parse(text, len, n, 0);
	free(text);
	return count;
}

int cheats_load_ncl(const char *path)
{
	sysFSStat st;
	size_t len;
	char *text;
	int n;

	if (sysLv2FsStat(path, &st) == 0 && st.st_size > NCL_FILE_MAX)
		return -1;
	text = read_file(path, &len);
	cheats_free();
	if (!text)
		return 0;
	n = parse(text, len, CHEATS_MAX, 1);
	if (n > 0)
		cheats = malloc(n * sizeof(cheat_t));
	if (cheats)
		parse(text, len, n, 1);
	free(text);
	return count;
}
