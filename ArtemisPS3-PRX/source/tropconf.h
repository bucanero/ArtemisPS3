/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * A trophy set's TROPCONF.SFM (in /dev_hdd0/home/<user>/trophy/<NP comm ID>/):
 * a 0x40-byte header, then XML:
 *
 *   <trophyconf ...><npcommid>NPWR01234_00</npcommid>
 *   <title-name>Game</title-name> ...
 *   <trophy id="000" hidden="no" ttype="B" pid="000"><name>...</name>
 *   <detail>...</detail></trophy> ...
 *
 * Read in a small window (the XMB has little memory to spare).  No PS3
 * dependency beyond the read callback: tests/ run it on a PC.
 */
#ifndef TROPCONF_H
#define TROPCONF_H

#include <stddef.h>

#define TROPCONF_HEADER         0x40
#define TROPCONF_WINDOW         0x2000  /* one <trophy> block must fit */

/* Fills up to size bytes of buf from the file; returns the bytes read, 0 at
   the end, < 0 on error. */
typedef int (*tropconf_read_fn)(void *user, void *buf, int size);

/* One trophy: id, grade (1 platinum .. 4 bronze, 0 unknown), hidden, name
   and detail (its description) as UTF-8, entities decoded. */
typedef void (*tropconf_trophy_fn)(void *user, int id, int grade, int hidden,
				   const char *name, const char *detail);

/* Parse the file from its start.  title (title_size bytes, may be 0) gets
   <title-name>.  Returns the number of trophies, or -1 if it isn't a
   TROPCONF.SFM. */
int tropconf_parse(tropconf_read_fn rd, tropconf_trophy_fn trophy, void *user,
		   char *title, int title_size);

#endif
