/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The running game's trophies, through the trophy agent (TROPHY-MENU.md):
 * the agent is loaded into the game the first time they're asked for, and
 * its mailbox (trophy_mailbox.h) read with PS3MAPI's process memory calls.
 * Called from the plugin's thread only.
 */
#ifndef TROPHIES_H
#define TROPHIES_H

#include <ppu-types.h>
#include "trophy_mailbox.h"

typedef void (*trophies_log_fn)(const char *fmt, ...);
typedef void (*trophies_notify_fn)(const char *text, int warning);

/* log: the plugin's log; notify: an XMB notification (unlock results);
   agent_log: the agent keeps a log too (TM_LOG_PATH). */
void trophies_init(trophies_log_fn log, trophies_notify_fn notify, int agent_log);

/* The Trophies screen opens for game process pid (title_id: "BLUS30287",
   or "" if unknown): trophies_work then reads the set's TROPCONF.SFM (names
   at once), and finds the agent in the game, or loads it, or asks it to
   read the states again.  0, or -1 (see trophies_status). */
int trophies_start(u32 pid, const char *title_id);

/* Called on every pass of the plugin's loop: the finding or loading that
   trophies_start asked for (so the screen is drawn before it). */
void trophies_work(void);

/* Is something still on its way (agent starting, searching, reading)? */
int trophies_busy(void);

/* Read the agent's mailbox again (the table only if it changed).  Returns 1
   if what trophies_data shows changed. */
int trophies_poll(void);

/* The game is gone: forget its agent and data. */
void trophies_forget(void);

/* The latest copy of the mailbox once trophies are known (all of them when
   READY, the first ones while READING), or NULL. */
const tm_mailbox_t *trophies_data(void);

/* Unlock trophy i (an index into trophies_data's table): the agent's answer
   comes in a later trophies_poll, as a notification.  0, or -1 if it can't
   be asked now (no agent, another unlock on its way). */
int trophies_unlock(int i);
int trophies_unlocking(void);

/* Trophy i's description from TROPCONF.SFM (read again for it), or NULL
   without the file. */
const char *trophies_describe(int i);

/* One line for the screen: what the agent is doing, or the progress. */
const char *trophies_status(void);

#endif
