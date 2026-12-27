/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * Backups of what a cheat overwrote, so turning it OFF puts the game's own
 * bytes back.
 *
 * Every write a cheat makes is recorded once per address range: the bytes
 * that were there before (read just before the first write) and the bytes
 * the cheat wrote last.  Restoring goes back from the newest record to the
 * oldest, and puts a record's original bytes back only if the game still
 * holds what the cheat wrote there: if the game (or another cheat) changed
 * them since, they are left alone, so restoring can't undo the game's own
 * work or write into memory that is now used for something else.
 *
 * Almost every cheat writes a few bytes (median 4, 99% of the docs/codes
 * cheats 180 or less).  A cheat whose records would pass BACKUP_CHEAT_MAX,
 * or all records together BACKUP_TOTAL_MAX, stops recording and is not
 * restored at all (half a code patch put back is worse than none).
 *
 * No PS3 dependency: it builds and runs on a PC for tests (see tests/).
 */
#ifndef BACKUP_H
#define BACKUP_H

#include <stddef.h>
#include <stdint.h>

#define BACKUP_CHEAT_MAX        (16 * 1024)     /* bytes of records for one cheat */
#define BACKUP_TOTAL_MAX        (64 * 1024)     /* for all cheats */

typedef int (*backup_read_fn)(void *user, uint64_t addr, void *buf, uint32_t size);
typedef int (*backup_write_fn)(void *user, uint64_t addr, const void *buf, uint32_t size);

typedef struct {
	uint8_t  *data;         /* records: addr (8), size (4), original[size], written[size] */
	uint32_t  len, cap;
	uint8_t   full;         /* a write was not recorded: can't be restored */
} backup_t;

/* A cheat is about to write size bytes (buf) at addr: record what is there
   (read with rd) unless this range is already recorded, then the written
   bytes.  Returns 0, or -1 if it couldn't be recorded (b->full set). */
int backup_write(backup_t *b, uint64_t addr, const void *buf, uint32_t size,
		 backup_read_fn rd, void *user);

/* Put the original bytes back (see above) and empty the backup.  Returns the
   number of records put back, or -1 if the backup is full (nothing written).
   *skipped (if not NULL): the records left alone because memory changed. */
int backup_restore(backup_t *b, backup_read_fn rd, backup_write_fn wr, void *user, int *skipped);

/* Forget it (the game is gone, or the cheat list replaced). */
void backup_free(backup_t *b);

/* Bytes held by all backups (for the log). */
uint32_t backup_total(void);

#endif
