/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The trophy agent's mailbox (TROPHY-MENU.md): a block in the agent's data,
 * in the game's process, that the plugin reads and writes with PS3MAPI's
 * process memory calls.  Shared by the agent (agent/) and the plugin
 * (trophies.c).  Fixed-size fields only, no pointers: both sides are
 * big-endian, 4-byte aligned.
 *
 * Finding it: in module_start the agent writes TM_ADDR_PATH, the text
 * "<game process ID> <mailbox address>\n" (hex).  The plugin trusts it only
 * if the address, in the running game, holds TM_MAGIC and that process ID:
 * a file left by an earlier game fails the check, and the agent is loaded
 * again.
 *
 * Commands: the plugin writes cmd and arg, then cmd_seq + 1; the agent runs
 * the command, writes result, then sets done_seq = cmd_seq.  seq goes up
 * every time the agent changes the data the screen shows.
 *
 * Every trophy call can be slow (2.4 s each in Ultra Street Fighter IV), so
 * the agent makes as few as it can: the search (GetGameInfo), then the
 * states (GetTrophyUnlockState) into flags[].  Names and grades come from
 * the trophy set's TROPCONF.SFM, read by the plugin; only if that file isn't
 * found does the plugin ask for TM_CMD_DETAILS (GetTrophyInfo for each).
 */
#ifndef TROPHY_MAILBOX_H
#define TROPHY_MAILBOX_H

#include <ppu-types.h>

#define TM_ADDR_PATH    "/dev_hdd0/tmp/artemis_trophy.addr"
#define TM_LOG_PATH     "/dev_hdd0/tmp/artemis_trophy.log"      /* made by the plugin if logging is on */
#define TM_MAGIC        "ARTTRPH1"
#define TM_VERSION      3
#define TM_MAX          128     /* trophies kept (a set has at most 128) */
#define TM_NAME         128
#define TM_TITLE        128

enum {                          /* tm_mailbox_t.state */
	TM_STARTING,
	TM_SEARCHING,           /* looking for the game's context and handle */
	TM_READING,             /* found: reading the states (or, on request, the details) */
	TM_READY,
	TM_NOT_FOUND,           /* no context after a while: no trophies, or not registered */
	TM_STOPPED,             /* QUIT, or module_stop */
};

enum {                          /* tm_mailbox_t.cmd */
	TM_CMD_NONE,
	TM_CMD_REFRESH,         /* read the states again */
	TM_CMD_QUIT,            /* end the agent's thread (the plugin then unloads it) */
	TM_CMD_DETAILS,         /* fill trophy[] with GetTrophyInfo (no TROPCONF.SFM) */
	TM_CMD_UNLOCK,          /* UnlockTrophy(arg); result, platinum; then the states again */
};

typedef struct {
	char name[TM_NAME];     /* empty if GetTrophyInfo failed (hidden?) */
	s32 id;
	u8 grade;               /* 1 platinum, 2 gold, 3 silver, 4 bronze, 0 unknown */
	u8 hidden;
	u8 unlocked;
	u8 info_ok;             /* GetTrophyInfo answered */
} tm_trophy_t;

typedef struct {
	char magic[8];          /* TM_MAGIC, no 0 */
	u32 version;            /* TM_VERSION */
	u32 pid;                /* the game's process ID */
	u32 state;
	s32 error;              /* the last trophy call's error, if any */
	u32 context, handle;
	u32 seq;
	u32 count;              /* trophies in trophy[] (TM_CMD_DETAILS) */
	u32 total[5];           /* by grade: [0] all, [1] platinum .. [4] bronze (GetGameInfo) */
	u32 unlocked[5];        /* the same, unlocked; [0] updated with every state read */
	u32 flags[4];           /* unlocked: bit (id & 31) of flags[id >> 5] */
	u32 states_seq;         /* seq when flags[] was last read */
	char title[TM_TITLE];

	u32 cmd, arg, cmd_seq, done_seq;
	s32 result;
	s32 platinum;           /* TM_CMD_UNLOCK: the platinum that came with it, or -1 */
	u32 reserved[2];

	tm_trophy_t trophy[TM_MAX];
} tm_mailbox_t;

/* The header: everything before the table (read on every poll). */
#define TM_HEADER_SIZE  ((u32)(unsigned long)&((tm_mailbox_t *)0)->trophy)

#endif
