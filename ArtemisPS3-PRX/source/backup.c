/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * Backups of what a cheat overwrote (backup.h).
 *
 * Records are kept oldest first.  A write whose range lies inside the
 * newest record that touches it only updates that record's written bytes
 * (a constant cheat writing again); any other write gets a new record, its
 * original bytes read just before the write.  So for every byte, the newest
 * record holding it has what the cheat wrote last, and each older record's
 * written bytes are what the next newer one found there: going back from
 * newest to oldest, each record finds its own bytes unless something else
 * changed them.
 */
#include <string.h>
#include "backup.h"

void *malloc(size_t size);      /* the XMB's allocator (libvsh) */
void free(void *ptr);

#define HEAD    12              /* addr (8, big-endian), size (4) */

static uint32_t total;          /* bytes of records in all backups */

uint32_t backup_total(void) { return total; }

static uint64_t get_addr(const uint8_t *r)
{
	uint64_t a = 0;
	int i;

	for (i = 0; i < 8; i++)
		a = a << 8 | r[i];
	return a;
}

static uint32_t get_size(const uint8_t *r)
{
	return (uint32_t)r[8] << 24 | (uint32_t)r[9] << 16 | (uint32_t)r[10] << 8 | r[11];
}

static void put_head(uint8_t *r, uint64_t addr, uint32_t size)
{
	int i;

	for (i = 7; i >= 0; i--, addr >>= 8)
		r[i] = (uint8_t)addr;
	r[8] = (uint8_t)(size >> 24);
	r[9] = (uint8_t)(size >> 16);
	r[10] = (uint8_t)(size >> 8);
	r[11] = (uint8_t)size;
}

/* The records' offsets, oldest first; returns how many (at most max). */
static uint32_t offsets(const backup_t *b, uint32_t *off, uint32_t max)
{
	uint32_t o = 0, n = 0;

	while (o + HEAD <= b->len && n < max) {
		off[n++] = o;
		o += HEAD + 2 * get_size(b->data + o);
	}
	return n;
}

/* A record is at least HEAD + 2 bytes. */
#define RECORDS_MAX     (BACKUP_CHEAT_MAX / (HEAD + 2) + 1)
static uint32_t off[RECORDS_MAX];       /* one caller at a time (the plugin thread) */

static int grow(backup_t *b, uint32_t need)
{
	uint32_t cap = b->cap ? b->cap : 64;
	uint8_t *d;

	while (cap < b->len + need)
		cap *= 2;
	if (cap > BACKUP_CHEAT_MAX)
		cap = BACKUP_CHEAT_MAX;
	if (cap == b->cap)
		return 0;
	d = malloc(cap);
	if (!d)
		return -1;
	if (b->data) {
		memcpy(d, b->data, b->len);
		free(b->data);
	}
	total += cap - b->cap;
	b->data = d;
	b->cap = cap;
	return 0;
}

int backup_write(backup_t *b, uint64_t addr, const void *buf, uint32_t size,
		 backup_read_fn rd, void *user)
{
	uint32_t n, i, need = HEAD + 2 * size;
	uint8_t *r;

	if (b->full)
		return -1;
	if (size == 0)
		return 0;

	/* the newest record touching the range */
	n = offsets(b, off, RECORDS_MAX);
	for (i = n; i-- > 0;) {
		uint64_t ra;
		uint32_t rs;

		r = b->data + off[i];
		ra = get_addr(r);
		rs = get_size(r);
		if (addr + size <= ra || ra + rs <= addr)
			continue;
		if (addr >= ra && addr + size <= ra + rs) {     /* inside it: written again */
			memcpy(r + HEAD + rs + (addr - ra), buf, size);
			return 0;
		}
		break;                                          /* overlaps: a new record */
	}

	/* a new record */
	if (b->len + need > BACKUP_CHEAT_MAX || total - b->cap + b->len + need > BACKUP_TOTAL_MAX ||
	    (b->len + need > b->cap && grow(b, need) < 0)) {
		b->full = 1;
		return -1;
	}
	r = b->data + b->len;
	if (rd(user, addr, r + HEAD, size) < 0)
		return 0;                       /* can't be read: the write fails too */
	put_head(r, addr, size);
	memcpy(r + HEAD + size, buf, size);
	b->len += need;
	return 0;
}

int backup_restore(backup_t *b, backup_read_fn rd, backup_write_fn wr, void *user, int *skipped)
{
	uint8_t cur[256];
	uint32_t n, i, k, step;
	int done = 0, skip = 0;

	if (b->full) {
		backup_free(b);
		if (skipped)
			*skipped = 0;
		return -1;
	}
	n = offsets(b, off, RECORDS_MAX);
	for (i = n; i-- > 0;) {
		uint8_t *r = b->data + off[i];
		uint64_t ra = get_addr(r);
		uint32_t rs = get_size(r);
		int same = 1;

		for (k = 0; k < rs && same; k += step) {
			step = rs - k < sizeof(cur) ? rs - k : sizeof(cur);
			same = rd(user, ra + k, cur, step) == 0 && !memcmp(cur, r + HEAD + rs + k, step);
		}
		if (!same) {
			skip++;
			continue;
		}
		if (wr(user, ra, r + HEAD, rs) == 0)
			done++;
	}
	backup_free(b);
	if (skipped)
		*skipped = skip;
	return done;
}

void backup_free(backup_t *b)
{
	if (b->data) {
		free(b->data);
		total -= b->cap;
	}
	b->data = NULL;
	b->len = b->cap = 0;
	b->full = 0;
}
