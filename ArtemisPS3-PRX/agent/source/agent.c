/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * Artemis trophy agent (TROPHY-MENU.md).
 *
 * The plugin loads it into the running game (PS3MAPI).  It finds the trophy
 * context and handle the game uses, reads the game's trophy set into the
 * mailbox (trophy_mailbox.h), and runs the plugin's commands from there.
 * It writes the mailbox's address to TM_ADDR_PATH in module_start, so the
 * plugin can find it, and a short log to TM_LOG_PATH if that file exists
 * (the plugin makes it when logging is on).
 *
 * It runs in the game's process, so it uses only lv2 syscalls,
 * sysPrxForUser (threads) and sceNpTrophy (which every game with trophies
 * has loaded): no libc.  It must be signed as a game module (Makefile):
 * PS3HEN hangs loading a VSH-signed module into a game.
 */
#include <ppu-types.h>
#include <lv2/sysfs.h>
#include <sys/file.h>
#include <sys/process.h>
#include <sys/systime.h>
#include <lv2/systime.h>
#include <sys/moduleexport.h>
#include <vsh/plugin.h>
#include <sysutil/trophy.h>
#include "trophy_mailbox.h"

SYS_MODULE_INFO(ARTTROPHY, 0, 1, 0);
SYS_MODULE_START(agent_start);
SYS_MODULE_STOP(agent_stop);

#define ID_MAX          16      /* contexts and handles tried: 1..ID_MAX */
#define SEARCH_TRIES    60      /* 1 s apart: the game may not have registered yet */
#define POLL_US         50000   /* commands */

static vsh_plugin_thread worker;
static tm_mailbox_t mb __attribute__((aligned(16)));

/* ------------------------------------------------------------------------- */
/* Small helpers, without libc */

static u32 slen(const char *s)
{
	u32 n = 0;

	while (s[n])
		n++;
	return n;
}

static void copy(char *dst, const char *src, u32 size)
{
	u32 i;

	for (i = 0; i + 1 < size && src[i]; i++)
		dst[i] = src[i];
	dst[i] = 0;
}

static void wipe(void *p, u32 n)
{
	volatile u8 *b = p;

	while (n--)
		*b++ = 0;
}

/* The log: each line written and the file closed at once.  Never creates the
   file: without it, no log. */
static int log_on;
static char line[256];
static u32 line_len;

static void flush(void)
{
	u64 written;
	s32 fd;

	if (!line_len)
		return;
	if (log_on && sysLv2FsOpen(TM_LOG_PATH, SYS_O_WRONLY | SYS_O_APPEND, &fd, 0, NULL, 0) == 0) {
		sysLv2FsWrite(fd, line, line_len, &written);
		sysLv2FsClose(fd);
	}
	line_len = 0;
}

static void put(const char *s)
{
	u32 n = slen(s), i;

	for (i = 0; i < n; i++) {
		line[line_len++] = s[i];
		if (s[i] == '\n' || line_len == sizeof(line))
			flush();
	}
}

/* v in base, into buf (at least 24 bytes); returns buf's text. */
static const char *num(u64 v, int base, int width, char *buf)
{
	int i = 23;

	buf[i] = 0;
	do {
		int d = v % base;
		buf[--i] = d < 10 ? '0' + d : 'a' + d - 10;
		v /= base;
		width--;
	} while (v || width > 0);
	return buf + i;
}

static void put_dec(s64 v)
{
	char buf[24];

	if (v < 0) {
		put("-");
		v = -v;
	}
	put(num(v, 10, 0, buf));
}

static void put_hex(u64 v)
{
	char buf[24];

	put("0x");
	put(num(v, 16, 8, buf));
}

/* "<pid> <address>\n" in hex, for the plugin. */
static void write_addr(void)
{
	char text[48], buf[24];
	u64 written;
	s32 fd;
	u32 n = 0;
	const char *s;

	for (s = num(mb.pid, 16, 8, buf); *s; s++)
		text[n++] = *s;
	text[n++] = ' ';
	for (s = num((u32)(u64)&mb, 16, 8, buf); *s; s++)
		text[n++] = *s;
	text[n++] = '\n';
	if (sysLv2FsOpen(TM_ADDR_PATH, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC, &fd, 0666, NULL, 0) == 0) {
		sysLv2FsWrite(fd, text, n, &written);
		sysLv2FsClose(fd);
	}
}

/* ------------------------------------------------------------------------- */
/* Trophies */

static sysTrophyGameDetails game;
static sysTrophyGameData progress;
static sysTrophyDetails details;
static sysTrophyData data;
static sysTrophyFlagArray flags;

static void changed(void)
{
	mb.seq++;
}

/* The game's context and handle: the first pair GetGameInfo answers. */
static int find(int first)
{
	s32 seen[8];
	int nseen = 0, c, h, i;

	for (c = 1; c <= ID_MAX; c++)
		for (h = 1; h <= ID_MAX; h++) {
			s32 r;

			wipe(&game, sizeof(game));
			wipe(&progress, sizeof(progress));
			r = sysTrophyGetGameInfo(c, h, &game, &progress);
			if (r == 0) {
				mb.context = c;
				mb.handle = h;
				return 0;
			}
			mb.error = r;
			if (!first)
				continue;
			for (i = 0; i < nseen && seen[i] != r; i++)
				;
			if (i == nseen && nseen < 8) {     /* each kind of failure once */
				seen[nseen++] = r;
				put("  GetGameInfo(");
				put_dec(c);
				put(", ");
				put_dec(h);
				put(") = ");
				put_hex((u32)r);
				put("\n");
			}
		}
	return -1;
}

/* Title and counts from GetGameInfo (the search's answer, in game/progress). */
static void take_game_info(void)
{
	copy(mb.title, game.title, sizeof(mb.title));
	mb.total[0] = game.numTrophies;
	mb.total[1] = game.numPlatinum;
	mb.total[2] = game.numGold;
	mb.total[3] = game.numSilver;
	mb.total[4] = game.numBronze;
	mb.unlocked[0] = progress.unlockedTrophies;
	mb.unlocked[1] = progress.unlockedPlatinum;
	mb.unlocked[2] = progress.unlockedGold;
	mb.unlocked[3] = progress.unlockedSilver;
	mb.unlocked[4] = progress.unlockedBronze;
}

/* Every trophy's state, in one call. */
static void read_states(void)
{
	u32 count = 0, i, n = 0;
	s32 r;

	wipe(&flags, sizeof(flags));
	r = sysTrophyGetTrophyUnlockState(mb.context, mb.handle, &flags, &count);
	if (r != 0) {
		mb.error = r;
		return;
	}
	for (i = 0; i < 4; i++) {
		u32 b = flags.flag_bits[i];

		mb.flags[i] = b;
		for (; b; b &= b - 1)
			n++;
	}
	mb.unlocked[0] = n;
	for (i = 0; i < mb.count; i++)
		mb.trophy[i].unlocked = SYS_TROPHY_FLAG_ISSET(i, &flags);
	mb.states_seq = ++mb.seq;
}

/* Names, grades and hidden flags, one GetTrophyInfo each (slow: only when
   the plugin has no TROPCONF.SFM).  The table fills as they come. */
static void read_details(void)
{
	u32 i, n = mb.total[0] < TM_MAX ? mb.total[0] : TM_MAX;
	s32 r;

	for (i = mb.count; i < n && !vshPluginShouldStop(&worker); i++) {
		tm_trophy_t *t = &mb.trophy[i];

		wipe(&details, sizeof(details));
		wipe(&data, sizeof(data));
		r = sysTrophyGetTrophyInfo(mb.context, mb.handle, i, &details, &data);
		t->id = i;
		t->info_ok = r == 0;
		t->unlocked = SYS_TROPHY_FLAG_ISSET(i, (sysTrophyFlagArray *)mb.flags);
		if (r == 0) {
			copy(t->name, details.name, sizeof(t->name));
			t->grade = details.trophyGrade;
			t->hidden = details.hidden;
		} else {
			put("  GetTrophyInfo(");
			put_dec(i);
			put(") = ");
			put_hex((u32)r);
			put("\n");
		}
		mb.count = i + 1;
		changed();
	}
}

/* One trophy; then every state again (a platinum may have come with it). */
static s32 unlock(u32 id)
{
	sysTrophyId platinum = SYS_TROPHY_INVALID_TROPHY_ID;
	s32 r;

	mb.platinum = -1;
	if (!mb.context)
		return SYS_TROPHY_ERROR_INVALID_CONTEXT;
	r = sysTrophyUnlockTrophy(mb.context, mb.handle, id, &platinum);
	put("unlock ");
	put_dec(id);
	put(" = ");
	put_hex((u32)r);
	put(", platinum ");
	put_dec(platinum);
	put("\n");
	if (r == 0)
		mb.platinum = platinum;
	read_states();
	return r;
}

static u64 now_ms(void)
{
	return sysGetSystemTime() / 1000;
}

static void put_ms(const char *what, u64 ms)
{
	put(what);
	put_dec(ms);
	put(" ms");
}

static void run(vsh_plugin_thread *t)
{
	u64 t0 = now_ms(), t1;
	int tries;

	mb.state = TM_SEARCHING;
	changed();
	for (tries = 0; tries < SEARCH_TRIES && !vshPluginShouldStop(t); tries++) {
		if (find(tries == 0) == 0)
			break;
		sysUsleep(1000000);
	}
	if (!mb.context) {
		mb.state = TM_NOT_FOUND;
		changed();
		put("no trophy context found\n");
	} else {
		put("context ");
		put_dec(mb.context);
		put(", handle ");
		put_dec(mb.handle);
		put(" (after ");
		put_dec(tries);
		put(" retries)");
		put_ms(", search ", now_ms() - t0);
		put("\n");
		take_game_info();
		mb.state = TM_READING;
		changed();
		t1 = now_ms();
		read_states();
		mb.state = TM_READY;
		changed();
		put("ready: ");
		put_dec(mb.total[0]);
		put(" trophies, ");
		put_dec(mb.unlocked[0]);
		put(" unlocked");
		put_ms(", states in ", now_ms() - t1);
		put("\n");
	}

	/* the plugin's commands */
	while (!vshPluginShouldStop(t)) {
		u32 seq = mb.cmd_seq;

		if (seq != mb.done_seq) {
			s32 result = 0;

			switch (mb.cmd) {
			case TM_CMD_REFRESH:
				if (mb.context)
					read_states();
				break;
			case TM_CMD_DETAILS:
				if (mb.context && mb.state == TM_READY) {
					u64 t2 = now_ms();

					mb.state = TM_READING;
					changed();
					read_details();
					mb.state = TM_READY;
					changed();
					put("details: ");
					put_dec(mb.count);
					put_ms(" trophies in ", now_ms() - t2);
					put("\n");
				}
				break;
			case TM_CMD_QUIT:
				break;
			case TM_CMD_UNLOCK:
				result = unlock(mb.arg);
				break;
			default:
				result = -1;
			}
			mb.result = result;
			mb.done_seq = seq;
			if (mb.cmd == TM_CMD_QUIT)
				break;
		}
		sysUsleep(POLL_US);
	}
	mb.state = TM_STOPPED;
	changed();
	put("stopped\n");
}

int agent_start(size_t args, void *argp)
{
	s32 fd, r;
	u32 i;

	if (sysLv2FsOpen(TM_LOG_PATH, SYS_O_WRONLY, &fd, 0, NULL, 0) == 0) {
		log_on = 1;
		sysLv2FsClose(fd);
	}
	for (i = 0; i < 8; i++)
		mb.magic[i] = TM_MAGIC[i];
	mb.version = TM_VERSION;
	mb.pid = sysProcessGetPid();
	mb.state = TM_STARTING;
	write_addr();
	put("artemis trophy agent: process ");
	put_hex(mb.pid);
	put(", mailbox ");
	put_hex((u32)(u64)&mb);
	put("\n");
	r = vshPluginThreadStart(&worker, run, 1000, 0x4000, "art_trophy");
	if (r != 0) {
		put("thread create = ");
		put_hex((u32)r);
		put("\n");
		mb.state = TM_STOPPED;
	}
	return 0;       /* SYS_PRX_RESIDENT */
}

int agent_stop(size_t args, void *argp)
{
	vshPluginThreadStop(&worker);
	mb.state = TM_STOPPED;
	return 0;       /* SYS_PRX_STOP_OK */
}
