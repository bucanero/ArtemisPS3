/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The cheat finder: searches the running game's memory for a number, then
 * searches the matches again until few are left (MENU.md, Finder).
 *
 * A search runs in slices, from finder_work, so the menu keeps answering.
 * Called from the plugin's thread only.  The game's memory is reached
 * through the caller's functions, so it also runs on a PC (tests/).
 */
#ifndef FINDER_H
#define FINDER_H

#include <stdint.h>

#define FINDER_SHOWN    200     /* matches can be listed when there are no more than this */
#define FINDER_MAX      2000000 /* a search with more matches is given up */

typedef struct {
	/* size bytes at addr of process pid; < 0 on error */
	int (*read)(uint32_t pid, uint32_t addr, void *buf, uint32_t size);
	int (*write)(uint32_t pid, uint32_t addr, const void *buf, uint32_t size);
	uint64_t (*now_us)(void);
	void (*log)(const char *fmt, ...);
	const char *tmp;                /* long lists go to the files <tmp>0 and <tmp>1 */
} finder_io_t;

void finder_init(const finder_io_t *io);

/* Search process pid for value, a number of width (1, 2 or 4) bytes: its
   whole memory the first time, then only the matches of the search before.
   0, or -1 (busy, or no memory: see finder_status). */
int finder_search(uint32_t pid, uint32_t value, int width);

/* Forget the search and its matches (a new search, or the game is gone). */
void finder_reset(void);

/* Called on every pass of the plugin's loop: the next slice of a search. */
void finder_work(void);
int finder_busy(void);

/* Matches of the last search; -1 before the first one. */
int finder_count(void);
int finder_width(void);

/* Matches that can be listed: all of them, or 0 if there are too many. */
int finder_shown(void);
uint32_t finder_address(int i);
int finder_value(int i, uint32_t *value);       /* what the game has there now; -1: unreadable */
int finder_set(int i, uint32_t value);          /* write it; 0, or -1 */

/* One line for the screen: the progress, or the result and what to do next. */
const char *finder_status(void);

/* Add "value at match i" as a cheat to the .ncl file path (made if needed).
   0, or -1. */
int finder_save(int i, uint32_t value, const char *path);

/* The file for a game's found cheats: "<dir><name> (found) <title ID>.ncl". */
void finder_file(char *out, int size, const char *dir, const char *title_id, const char *name);

#endif
