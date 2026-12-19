/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The cheat list: art.txt (ncl.h's format) split into cheats, each with a
 * state the menu can change.
 */
#ifndef CHEATS_H
#define CHEATS_H

#include <stddef.h>
#include "backup.h"

#define CHEATS_MAX      1024    /* the table is allocated for what the file holds */
#define CHEAT_NAME_MAX  80      /* shown in the menu (longer names are cut there) */

enum {
	CHEAT_OFF,      /* not written */
	CHEAT_ONCE,     /* written when attaching (or when switched on while attached) */
	CHEAT_CONST,    /* written when attaching, then again and again */
};

typedef struct {
	char           *list;   /* this cheat alone as a code list: "name\n1\n<code>#" */
	unsigned int    len;
	unsigned short  name_len; /* the name is the list's first line: print with %.*s */
	unsigned char   state;
	unsigned char   constant; /* the file's constant-write flag */
	backup_t        backup;   /* what it overwrote in the game (put back when switched OFF) */
} cheat_t;

#define CHEAT_NAME(c)   (int)(c)->name_len, (c)->list

/* Read path (replacing the current list).  Initial states from the file:
   flag 1/T -> CONST, else ONCE.  Returns the number of cheats (0 if none or
   no file). */
int cheats_load(const char *path);

/* Read a cheat file as the GUI keeps them (the .ncl files of docs/codes): comments,
   author lines and option lists ([Z...]value=name;...[/Z...], the first
   value is used).  Every cheat starts OFF.  Returns the number of cheats,
   0 if none, or -1 if the file is too big for the plugin (NCL_FILE_MAX). */
#define NCL_FILE_MAX    (256 * 1024)
int cheats_load_ncl(const char *path);
void cheats_free(void);

/* Forget every cheat's backup (the game they were taken in is gone). */
void cheats_drop_backups(void);

int cheats_count(void);
cheat_t *cheats_get(int i);

#endif
