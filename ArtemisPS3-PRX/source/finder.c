/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The cheat finder (finder.h).
 *
 * First search: probe for the game's memory, then read all of it in 64 KB
 * blocks (PS3MAPI's small reads are up to 7 times slower).  The next ones
 * only read around the matches.  The list of matches (addresses, in order)
 * is in memory up to LIST_MAX, else in a file: a search for a 1-byte number
 * can give hundreds of thousands, and VSH memory is small.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/file.h>
#include "finder.h"
#include "utf8.h"

void *malloc(size_t size);      /* the XMB's allocator (libvsh) */
void free(void *ptr);

/* Where a game's memory can be.  Below HIGH: the program and small blocks, in
   64 KB pages.  Above: blocks that start on 1 MB boundaries (all of them in the games
   measured).  0xC0000000 is graphics memory, 0xD0000000 the threads' stacks. */
#define MEM_START       0x00010000u
#define MEM_HIGH        0x20000000u
#define MEM_END         0xC0000000u
#define PAGE            0x10000u
#define BLOCK_ALIGN     0x100000u

#define BUF             0x10000u        /* bytes read at a time */
#define SMALL           0x1000u         /* the same when a big read fails, or for a lone match */
#define LIST_MAX        4096            /* matches kept in memory */
#define REGIONS         256
#define SLICE_US        80000           /* one finder_work */
#define VALUE_US        250000          /* read a listed value again after this long */

static finder_io_t io;

static enum { IDLE, PROBE, SCAN, NEXT } state;
static uint32_t pid, value;
static int width;
static char status[160];

static struct { uint32_t addr, size; } region[REGIONS];
static int regions;
static uint32_t cursor;                 /* PROBE: address; SCAN: offset in region; NEXT: match */
static int cur_region;
static uint32_t total_kb, done_kb, failed;
static uint64_t started, probe_us;

static uint8_t *buf;                    /* the game's memory at win, win_len bytes */
static uint32_t win, win_len;

static uint32_t *list;                  /* the matches, or the part of the file being read */
static int count = -1;
static int in_file, file_no;            /* the matches are in <tmp><file_no> */
static uint32_t list_at, list_n;        /* NEXT: list[] holds matches list_at.. */
static int32_t in_fd = -1;

static uint32_t *out;                   /* the new matches */
static uint32_t out_n, out_buf;         /* all of them, and those in out[] */
static int32_t out_fd = -1;
static const char *fail;                /* why the search can't go on */

static struct { uint32_t value; int ok; uint64_t at; } shown[FINDER_SHOWN];

/* ------------------------------------------------------------------------- */

void finder_init(const finder_io_t *functions)
{
	io = *functions;
}

static void file_name(char *path, int size, int no)
{
	snprintf(path, size, "%s%d", io.tmp, no);
}

static void close_fd(int32_t *fd)
{
	if (*fd >= 0)
		sysLv2FsClose(*fd);
	*fd = -1;
}

/* What only a running search needs. */
static void release(void)
{
	close_fd(&in_fd);
	close_fd(&out_fd);
	free(buf);
	free(out);
	buf = NULL;
	out = NULL;
	win_len = 0;
	state = IDLE;
}

void finder_reset(void)
{
	char path[64];
	int i;

	if (count >= 0 || state != IDLE)
		for (i = 0; i < 2; i++) {
			file_name(path, sizeof(path), i);
			sysLv2FsUnlink(path);
		}
	release();
	free(list);
	list = NULL;
	count = -1;
	in_file = 0;
	status[0] = 0;
}

/* "1,234,567" */
static const char *number(uint32_t n)
{
	static char text[2][16];
	static int turn;
	char *s = text[turn ^= 1] + 15;
	int digits = 0;

	*s = 0;
	do {
		if (digits && digits % 3 == 0)
			*--s = ',';
		*--s = '0' + n % 10;
		n /= 10;
		digits++;
	} while (n);
	return s;
}

/* ------------------------------------------------------------------------- */
/* The new list */

static int write_out(void)
{
	char path[64];
	uint64_t done = 0;

	if (out_fd < 0) {
		file_name(path, sizeof(path), !file_no);
		if (sysLv2FsOpen(path, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC, &out_fd, 0666, NULL, 0) != 0) {
			out_fd = -1;
			fail = "Can't write the list of matches to the HDD";
			return -1;
		}
	}
	if (sysLv2FsWrite(out_fd, out, out_buf * 4, &done) != 0 || done != out_buf * 4) {
		fail = "Can't write the list of matches: is the HDD full?";
		return -1;
	}
	out_buf = 0;
	return 0;
}

static void add_match(uint32_t addr)
{
	if (fail)
		return;
	if (out_n >= FINDER_MAX) {
		fail = width == 4 ? "Too many matches: search when the number isn't so common (not 0)" :
		       "Too many matches: try a bigger size, or a number that isn't so common";
		return;
	}
	if (out_buf == LIST_MAX && write_out() != 0)
		return;
	out[out_buf++] = addr;
	out_n++;
}

static void finish(void)
{
	uint32_t ms = (uint32_t)((io.now_us() - started) / 1000);
	int first = state == SCAN;

	if (!fail && out_fd >= 0 && out_buf)
		write_out();
	if (first)
		io.log("finder: %u KB in %d parts, %u ms to find them; %u KB read in %u ms = %u KB/s, %u reads failed\n",
		       (unsigned)total_kb, regions, (unsigned)(probe_us / 1000), (unsigned)done_kb, (unsigned)ms,
		       (unsigned)(ms ? (uint64_t)done_kb * 1000 / ms : 0), (unsigned)failed);
	io.log("finder: %u (%d bytes): %u matches%s%s, %u ms\n", (unsigned)value, width, (unsigned)out_n,
	       fail ? ", given up: " : "", fail ? fail : "", (unsigned)ms);
	if (first && !fail && !done_kb)
		fail = "The game's memory can't be read";
	if (fail) {
		release();
		if (first)
			finder_reset();         /* a later search keeps the list it had */
		snprintf(status, sizeof(status), "%s", fail);
		return;
	}
	if (!out_n && !first) {
		release();
		snprintf(status, sizeof(status), "%s not found: the %s match%s before %s kept", number(value),
		         number(count), count == 1 ? "" : "es", count == 1 ? "is" : "are");
		return;
	}
	if (out_fd >= 0) {
		file_no = !file_no;
		in_file = 1;
	} else {
		uint32_t *t = list;

		list = out;
		out = t;
		in_file = 0;
	}
	count = out_n;
	release();
	memset(shown, 0, sizeof(shown));
	if (!count) {
		finder_reset();
		snprintf(status, sizeof(status), "%s not found: try another size", number(value));
	} else {
		status[0] = 0;
	}
}

/* ------------------------------------------------------------------------- */
/* Searching */

int finder_search(uint32_t process, uint32_t number_wanted, int bytes)
{
	char path[64];

	if (state != IDLE)
		return -1;
	if (count >= 0 && process != pid)
		finder_reset();
	pid = process;
	value = number_wanted;
	if (count < 0)
		width = bytes;
	buf = malloc(BUF);
	out = malloc(LIST_MAX * 4);
	if (!list)
		list = malloc(LIST_MAX * 4);
	if (!buf || !out || !list) {
		release();
		if (count < 0)
			finder_reset();
		snprintf(status, sizeof(status), "Not enough memory to search now");
		return -1;
	}
	out_n = out_buf = 0;
	fail = NULL;
	failed = 0;
	done_kb = 0;
	win_len = 0;
	started = io.now_us();
	if (count < 0) {
		regions = 0;
		total_kb = 0;
		cursor = MEM_START;
		state = PROBE;
		return 0;
	}
	cursor = list_at = 0;
	list_n = in_file ? 0 : count;
	if (in_file) {
		file_name(path, sizeof(path), file_no);
		if (sysLv2FsOpen(path, SYS_O_RDONLY, &in_fd, 0, NULL, 0) != 0) {
			in_fd = -1;
			release();
			snprintf(status, sizeof(status), "The list of matches is gone: start a new search");
			return -1;
		}
	}
	state = NEXT;
	return 0;
}

/* One page: is it the game's? */
static void probe(void)
{
	uint8_t test[16];
	int ok = io.read(pid, cursor, test, sizeof(test)) >= 0;

	if (ok) {
		if (regions && region[regions - 1].addr + region[regions - 1].size == cursor) {
			region[regions - 1].size += PAGE;
			total_kb += PAGE / 1024;
		} else if (regions < REGIONS) {
			region[regions].addr = cursor;
			region[regions++].size = PAGE;
			total_kb += PAGE / 1024;
		}
	}
	if (cursor < MEM_HIGH || ok)
		cursor += PAGE;
	else
		cursor = (cursor + BLOCK_ALIGN) & ~(BLOCK_ALIGN - 1);
	if (cursor >= MEM_END) {
		probe_us = io.now_us() - started;
		started = io.now_us();
		cur_region = 0;
		cursor = 0;
		state = SCAN;
	}
}

/* The number as the game has it in memory (big endian), in this CPU's words */
static uint32_t key(void)
{
	uint8_t b[4] = { value >> 24, value >> 16, value >> 8, value };
	uint32_t k4;
	uint16_t k2;

	if (width == 4) {
		memcpy(&k4, b, 4);
		return k4;
	}
	if (width == 2) {
		memcpy(&k2, b + 2, 2);
		return k2;
	}
	return b[3];
}

static void scan_bytes(uint32_t addr, uint32_t size)
{
	uint32_t i, k = key();

	if (width == 4) {
		const uint32_t *p = (const uint32_t *)buf;

		for (i = 0; i < size / 4; i++)
			if (p[i] == k)
				add_match(addr + i * 4);
	} else if (width == 2) {
		const uint16_t *p = (const uint16_t *)buf;

		for (i = 0; i < size / 2; i++)
			if (p[i] == k)
				add_match(addr + i * 2);
	} else {
		for (i = 0; i < size; i++)
			if (buf[i] == k)
				add_match(addr + i);
	}
}

static void scan(void)
{
	uint32_t addr, size, i;

	if (cur_region >= regions) {
		finish();
		return;
	}
	addr = region[cur_region].addr + cursor;
	size = region[cur_region].size - cursor;
	if (size > BUF)
		size = BUF;
	if (io.read(pid, addr, buf, size) >= 0) {
		scan_bytes(addr, size);
		done_kb += size / 1024;
	} else {
		/* only a part of it is the game's */
		for (i = 0; i < size; i += SMALL) {
			if (io.read(pid, addr + i, buf, SMALL) < 0) {
				failed++;
				continue;
			}
			scan_bytes(addr + i, SMALL);
			done_kb += SMALL / 1024;
		}
	}
	cursor += size;
	if (cursor >= region[cur_region].size) {
		cur_region++;
		cursor = 0;
	}
}

/* Match i of list[] into the window: the 64 KB around it if several of the
   next matches are there too, else 4 KB. */
static int load_window(uint32_t i)
{
	uint32_t addr = list[i];

	if (win_len && addr - win < win_len)
		return 0;
	if (i + 4 < list_n && list[i + 4] / BUF == addr / BUF) {
		win = addr & ~(BUF - 1);
		win_len = BUF;
		if (io.read(pid, win, buf, win_len) >= 0)
			return 0;
	}
	win = addr & ~(SMALL - 1);
	win_len = SMALL;
	if (io.read(pid, win, buf, win_len) >= 0)
		return 0;
	win_len = 0;
	failed++;
	return -1;
}

static void next(void)
{
	uint32_t i, end, k = key();

	if (cursor >= (uint32_t)count) {
		finish();
		return;
	}
	if (cursor >= list_at + list_n) {               /* the next part of the file */
		uint64_t got = 0;

		list_at += list_n;
		if (sysLv2FsRead(in_fd, list, LIST_MAX * 4, &got) != 0 || got < 4) {
			fail = "Can't read the list of matches from the HDD";
			finish();
			return;
		}
		list_n = got / 4;
	}
	i = cursor - list_at;
	end = i + 256 < list_n ? i + 256 : list_n;
	for (; i < end && !fail; i++) {
		const uint8_t *p;
		int same;

		if (load_window(i) != 0)
			continue;                       /* the game gave that memory back */
		p = buf + (list[i] - win);
		if (width == 4)
			same = *(const uint32_t *)p == k;
		else if (width == 2)
			same = *(const uint16_t *)p == k;
		else
			same = *p == k;
		if (same)
			add_match(list[i]);
	}
	cursor = list_at + end;
}

void finder_work(void)
{
	uint64_t t;

	if (state == IDLE)
		return;
	t = io.now_us();
	while (state != IDLE && io.now_us() - t < SLICE_US) {
		if (fail)
			finish();
		else if (state == PROBE)
			probe();
		else if (state == SCAN)
			scan();
		else
			next();
	}
}

/* ------------------------------------------------------------------------- */

int finder_busy(void) { return state != IDLE; }
int finder_count(void) { return count; }
int finder_width(void) { return width; }

int finder_shown(void)
{
	return state == IDLE && count > 0 && count <= FINDER_SHOWN ? count : 0;
}

uint32_t finder_address(int i)
{
	return i >= 0 && i < finder_shown() ? list[i] : 0;
}

int finder_value(int i, uint32_t *v)
{
	uint64_t now = io.now_us();
	uint8_t b[4];
	int k;

	if (i < 0 || i >= finder_shown())
		return -1;
	if (!shown[i].at || now - shown[i].at >= VALUE_US) {
		shown[i].at = now;
		shown[i].ok = io.read(pid, list[i], b, width) >= 0;
		shown[i].value = 0;
		for (k = 0; shown[i].ok && k < width; k++)
			shown[i].value = shown[i].value << 8 | b[k];
	}
	*v = shown[i].value;
	return shown[i].ok ? 0 : -1;
}

int finder_set(int i, uint32_t v)
{
	uint8_t b[4] = { v >> 24, v >> 16, v >> 8, v };
	int r;

	if (i < 0 || i >= finder_shown())
		return -1;
	r = io.write(pid, list[i], b + 4 - width, width);
	io.log("finder: 0x%08x = %u (%d bytes): %s\n", (unsigned)list[i], (unsigned)v, width, r < 0 ? "failed" : "written");
	shown[i].at = 0;
	return r < 0 ? -1 : 0;
}

const char *finder_status(void)
{
	static char line[160];
	uint32_t pct;

	switch (state) {
	case PROBE:
		return "Searching...";
	case SCAN:
	case NEXT:
		pct = state == SCAN ? (total_kb ? (uint64_t)(done_kb + failed * 4) * 100 / total_kb : 0) :
		      (uint32_t)((uint64_t)cursor * 100 / count);
		snprintf(line, sizeof(line), "Searching... %u%%", (unsigned)(pct > 100 ? 100 : pct));
		return line;
	default:
		break;
	}
	if (status[0])
		return status;
	if (count < 0)
		return "Search for a number you see in the game, such as your lives";
	if (count > FINDER_SHOWN)
		snprintf(line, sizeof(line), "%s matches: change it in the game, then search for the new number", number(count));
	else
		snprintf(line, sizeof(line), "%d match%s: change it in the game and search again, or try one", count, count == 1 ? "" : "es");
	return line;
}

/* ------------------------------------------------------------------------- */
/* Saving */

void finder_file(char *path, int size, const char *dir, const char *title_id, const char *name)
{
	char clean[100];
	int i, n = utf8_fit(name, strlen(name), 60);

	if (n > (int)sizeof(clean) - 1)
		n = 0;
	for (i = 0; i < n; i++)         /* what a USB drive's file names can't have */
		clean[i] = (unsigned char)name[i] < ' ' || strchr("/\\:*?\"<>|", name[i]) ? ' ' : name[i];
	while (n > 0 && clean[n - 1] == ' ')
		n--;
	clean[n] = 0;
	for (i = 0; clean[i] == ' '; i++)
		;
	snprintf(path, size, "%s%s%s(found) %s.ncl", dir, clean + i, clean[i] ? " " : "", title_id);
}

int finder_save(int i, uint32_t v, const char *path)
{
	char text[128], last = '\n';
	uint64_t done = 0, pos;
	int32_t fd;
	int n, ok;

	if (i < 0 || i >= finder_shown())
		return -1;
	if (sysLv2FsOpen(path, SYS_O_RDONLY, &fd, 0, NULL, 0) == 0) {
		if (sysLv2FsLSeek64(fd, -1, SEEK_END, &pos) == 0 && sysLv2FsRead(fd, &last, 1, &done) == 0 && done != 1)
			last = '\n';
		sysLv2FsClose(fd);
	}
	n = snprintf(text, sizeof(text), "%sFound %08X = %u\n1\n0 %08X %0*X\n#\n", last == '\n' ? "" : "\n",
	             (unsigned)list[i], (unsigned)v, (unsigned)list[i], width * 2, (unsigned)v);
	if (sysLv2FsOpen(path, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND, &fd, 0666, NULL, 0) != 0) {
		io.log("finder: can't write %s\n", path);
		return -1;
	}
	done = 0;
	ok = sysLv2FsWrite(fd, text, n, &done) == 0 && done == (uint64_t)n;
	sysLv2FsClose(fd);
	io.log("finder: 0x%08x = %u %s %s\n", (unsigned)list[i], (unsigned)v, ok ? "saved in" : "NOT saved in", path);
	return ok ? 0 : -1;
}
