/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * Artemis PS3 PRX, PSL1GHT port: a VSH plugin that applies NetCheat PS3
 * codes (ncl.h) to the running game, with an on-screen menu.
 *
 * Kept from the original (ArtemisPS3-PRX, "artemis r4") so ArtemisPS3-GUI
 * works unchanged:
 *  - module name "ART" (the GUI looks for it in the VSH plugin slots);
 *  - codes from /dev_hdd0/tmp/art.txt, written by the GUI;
 *  - while attached, constant-write codes are applied again and again;
 *  - it stops working when /dev_hdd0/tmp/turnoff is gone (shutting down).
 *
 * New: the menu (menu.h), opened from the Artemis folder in the XMB's Game
 * column (xmbitems.h) or with L1+R1, in the XMB or the in-game XMB.
 * Its tabs (L1/R1) are the cheats, the cheat finder (finder.h), the game's
 * trophies and the version.  The
 * first lists the cheats with their state, OFF / ON / CONST, which can be
 * changed one by one, and attaches or detaches.  Holding START (attach) or
 * SELECT (detach) in game, as in the original, only works if the GUI's
 * "Enable Legacy Hotkeys" setting is on (in CONFIG_PATH) or the menu
 * can't be shown (no XMB widgets): else games keep those buttons to
 * themselves.  A cheat switched on while
 * attached is written at once, and one switched OFF while attached gets the
 * game's own bytes back (backup.h).  Detaching leaves the game as it is.
 * Each cheat runs as a code list of its own (cheats.h).
 *
 * Changed from the original:
 *  - built with PSL1GHT (PRX support, libvsh, ps3mapi-lib) instead of the
 *    Cell SDK; XMB functions come from import stubs, not run-time lookups;
 *  - a plugin thread (vsh/plugin.h) that stops when the plugin is unloaded,
 *    instead of a thread that was never joined and a module_start that
 *    killed the loader's thread;
 *  - constant-write codes are applied every 100 ms while attached (the
 *    original applied them only when the pad state changed);
 *  - the code list is read into XMB heap blocks of their own size;
 *  - the DEX/CCAPI check compares with lv2's ENOSYS (0x80010003).
 *
 * MIT License, Copyright (c) 2020 Daniel Gerendasy (original);
 * PSL1GHT port and menu 2026.
 */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/file.h>
#include <sys/moduleexport.h>
#include <sys/systime.h>
#include <io/pad.h>
#include <vsh/vsh.h>
#include <vsh/plugin.h>
#include <ps3mapi.h>
#include "ncl.h"
#include "cheats.h"
#include "menu.h"
#include "xmbui.h"
#include "utf8.h"
#include "xmbitems.h"
#include "trophies.h"
#include "finder.h"

SYS_MODULE_INFO(ART, 0, 1, 0);
SYS_MODULE_START(art_start);
SYS_MODULE_STOP(art_stop);

#define VERSION         "Artemis plugin r7 (2027-01-01)"
#define CODES_PATH      "/dev_hdd0/tmp/art.txt"
#define CONFIG_PATH     "/dev_hdd0/game/ARTPS3001/USRDIR/plugin.cfg"   /* written by the GUI: see config_on */
#define TURNOFF_PATH    "/dev_hdd0/tmp/turnoff"
#ifdef ART_PAD_DEBUG                    /* test builds: kept across reboots (RPCS3 empties tmp) */
#define LOG_PATH        "/dev_hdd0/plugins/artemis_debug.log"
#else
#define LOG_PATH        "/dev_hdd0/tmp/artemis_plugin.log"
#endif

#define LV2_ENOSYS      ((int)0x80010003)

#define TICK_MS         50              /* pad polling */
#define MENU_TICK_MS    16              /* pad polling while the menu is open */
#define CONST_MS        100             /* constant writes */
#define HOLD_MS         1000            /* START/SELECT held in game this long */
#define NEW_GAME_MS     10000           /* let a game start before the hint */
#define TROPHIES_MS     250             /* the trophy agent's mailbox, while the menu is open */
#define TROPHIES_BUSY_MS 100            /* the same while it starts or reads */

static vsh_plugin_thread worker;
static ncl_ctx_t engine;

static u32 attached_pid;
static cheat_t *recording;              /* the cheat being written: its backup gets each write */
static int use_dex, use_ccapi;
static int have_menu;
static char status_line[160];
static int log_on;                      /* "log=1" in the GUI's file, read once at start */

/* ------------------------------------------------------------------------- */

static void log_line(const char *line)
{
	s32 fd;
	u64 written;

	if (!log_on)
		return;
	if (sysLv2FsOpen(LOG_PATH, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND, &fd, 0666, NULL, 0) != 0)
		return;
	sysLv2FsWrite(fd, line, strlen(line), &written);
	sysLv2FsClose(fd);
}

static void plog(const char *fmt, ...)
{
	char line[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	log_line(line);
}

#ifdef ART_PAD_DEBUG
/* Test builds: every pad report and menu move, with the time. */
void art_debug(const char *fmt, ...)
{
	char line[200];
	int n = snprintf(line, sizeof(line), "%8llu ", (unsigned long long)(sysGetSystemTime() / 1000));
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(line + n, sizeof(line) - n, fmt, ap);
	va_end(ap);
	log_line(line);
}
#endif

/* First line of every notification: "Artemis" and the PS3 logo glyph */
#define NOTIFY_TITLE    "Artemis " GLYPH_PS3_LOGO "\n"

static void notify(const char *text)
{
	vshNotify(text);
}

/* A warning: the default notification, like the others.  (With
   -DXMBUI_NOTIFY_ICON, xmbui_notify can show system_plugin's caution icon
   instead:
	if (!have_menu || xmbui_notify("tex_notification_caution", text) < 0)
		vshNotify(text);
   see xmbui.c.) */
static void warn(const char *text)
{
	vshNotify(text);
}

static int file_exists(const char *path)
{
	sysFSStat st;

	return sysLv2FsStat(path, &st) == 0;
}

static u64 now_ms(void)
{
	return sysGetSystemTime() / 1000;
}

/* ------------------------------------------------------------------------- */
/* The game's memory and the engine */

static int game_read(void *user, uint64_t addr, void *buf, uint32_t size)
{
	return get_process_mem(attached_pid, addr, buf, size, use_dex, use_ccapi);
}

static int game_write(void *user, uint64_t addr, const void *buf, uint32_t size)
{
	if (recording && !recording->backup.full &&
	    backup_write(&recording->backup, addr, buf, size, game_read, user) < 0)
		plog("\"%.*s\": too much to back up, it can't be restored\n", CHEAT_NAME(recording));
	return set_process_mem(attached_pid, addr, (char *)buf, size, use_dex, use_ccapi);
}

/* Which memory calls this console has: DEX's, CCAPI's, or Cobra/Mamba's. */
static void pick_memory_api(u32 pid)
{
	char elf[4] = { 0 };

	use_dex = dex_get_process_mem(pid, 0x10000, elf, 4) != LV2_ENOSYS && !memcmp(elf, "\x7f" "ELF", 4);
	use_ccapi = 0;
	if (!use_dex) {
		memset(elf, 0, sizeof(elf));
		use_ccapi = ccapi_get_process_mem(pid, 0x10000, elf, 4) != LV2_ENOSYS &&
			    !memcmp(elf, "\x7f" "ELF", 4);
	}
	plog("memory calls: %s\n", use_dex ? "DEX" : use_ccapi ? "CCAPI" : "Cobra/Mamba");
}

static void run_cheat(cheat_t *c, int force)
{
	engine.force_write = force;
	recording = c;
	ncl_run(&engine, c->list, c->len);
	recording = NULL;
}

/* A cheat switched OFF while attached: put back what it overwrote. */
static void restore_cheat(cheat_t *c)
{
	int skipped, n;

	if (!c->backup.len && !c->backup.full)
		return;                         /* it wrote nothing (yet) */
	n = backup_restore(&c->backup, game_read, game_write, NULL, &skipped);
	if (n < 0) {
		plog("\"%.*s\": not restored (too big)\n", CHEAT_NAME(c));
		warn(NOTIFY_TITLE "Too big to restore: the game keeps that cheat's values");
		return;
	}
	plog("\"%.*s\": %d writes restored, %d left (changed since)\n", CHEAT_NAME(c), n, skipped);
}

/* Write every cheat that is on (attach). */
static void apply_all(void)
{
	int i;

	for (i = 0; i < cheats_count(); i++)
		if (cheats_get(i)->state != CHEAT_OFF)
			run_cheat(cheats_get(i), 1);
}

/* A periodic pass: the constant cheats. */
static void apply_constant(void)
{
	int i;

	for (i = 0; i < cheats_count(); i++)
		if (cheats_get(i)->state == CHEAT_CONST)
			run_cheat(cheats_get(i), 0);
}

/* ------------------------------------------------------------------------- */
/* Attaching */

static int game_running(void) { return vshmain_get_game_process_id() != 0; }
static int is_attached(void) { return attached_pid != 0; }

static void load_cheats(void)
{
	int n = cheats_load(CODES_PATH);

	plog("%d cheats from %s\n", n, CODES_PATH);
}

/* fresh: read art.txt again (START); else keep the states set in the menu. */
static void attach(int fresh)
{
	u32 pid = vshmain_get_game_process_id();

	if (!pid) {
		plog("attach: no game running\n");
		warn(NOTIFY_TITLE "No game running");
		return;
	}
	if (fresh || !cheats_count())
		load_cheats();
	if (!cheats_count()) {
		warn(NOTIFY_TITLE "No codes (" CODES_PATH ")");
		return;
	}
	attached_pid = pid;
	pick_memory_api(pid);
	apply_all();
	plog("attached to 0x%08x\n", (unsigned)pid);
	notify(NOTIFY_TITLE "Attached and Wrote");
}

static void detach(const char *why)
{
	if (!attached_pid)
		return;
	plog("detached (%s)\n", why);
	attached_pid = 0;
}

/* ------------------------------------------------------------------------- */
/* The menu's view of the plugin */

static void menu_attach(void) { attach(0); }
static void menu_detach(void) { detach("menu"); notify(NOTIFY_TITLE "Detached"); }

static void menu_cheat_changed(int i)
{
	cheat_t *c = cheats_get(i);

	plog("cheat %d \"%.*s\" -> %d\n", i, CHEAT_NAME(c), c->state);
	if (!attached_pid)
		return;
	if (c->state == CHEAT_OFF)
		restore_cheat(c);
	else
		run_cheat(c, 1);                /* write it now */
}

/* The running game as "BLUS30287 After Burner Climax", from the XMB
   (xw_game_info), or "" if it can't be told.  Read once per game process;
   while it fails (game_plugin not loaded yet), at most every 2 s. */
#define GAME_RETRY_MS   2000

static struct {
	u32 pid;
	int known;
	u64 tried_ms;
	char id[16], name[96], label[112];
} game;

static void read_game(void *unused)
{
	game.known = xw_game_info(game.id, sizeof(game.id), game.name, sizeof(game.name)) == 0;
}

static const char *game_label(void)
{
	u32 pid = vshmain_get_game_process_id();
	u64 now = now_ms();
	char *c;

	if (!pid || !have_menu)
		return "";
	if (pid != game.pid) {
		memset(&game, 0, sizeof(game));
		game.pid = pid;
	}
	if (!game.known && (!game.tried_ms || now - game.tried_ms >= GAME_RETRY_MS)) {
		game.tried_ms = now;
		if (xmbui_run(read_game, NULL) == 0 && game.known) {
			for (c = game.name; *c; c++)            /* two-line titles */
				if (*c == '\n' || *c == '\r')
					*c = ' ';
			snprintf(game.label, sizeof(game.label), "%s %.*s", game.id,
			         utf8_fit(game.name, strlen(game.name), 50), game.name); /* fits the panel */
			plog("game: %s (process 0x%08x)\n", game.label, (unsigned)pid);
		} else {
			game.known = 0;
		}
	}
	return game.known ? game.label : "";
}

/* ------------------------------------------------------------------------- */
/* The running game's cheat files, from the GUI's index (ArtemisPS3-GUI
   writes it as it reads its cheat folder): a line "<title ID> <path>" for
   each title ID in each file's name. */

#define CHEATS_INDEX    "/dev_hdd0/game/ARTPS3001/USRDIR/cheats.idx"
#define FILES_MAX       16              /* more for one game: use the GUI */
#define FILE_PATH_MAX   256

static struct {
	u32 pid;                        /* the game they were looked up for */
	int count;
	char path[FILES_MAX][FILE_PATH_MAX];
} files;
static int source = -1;                 /* the list in use: -1 art.txt, else files.path[source] */

/* The lines of the index for title_id, read 4 KB at a time. */
static int find_files(const char *title_id)
{
	static char buf[4096];
	char line[FILE_PATH_MAX + 16];
	size_t l = 0, idlen = strlen(title_id);
	u64 got;
	s32 fd;
	int n = 0;

	if (idlen != 9 || sysLv2FsOpen(CHEATS_INDEX, SYS_O_RDONLY, &fd, 0, NULL, 0) != 0)
		return 0;
	while (n < FILES_MAX && sysLv2FsRead(fd, buf, sizeof(buf), &got) == 0 && got > 0) {
		u64 i;

		for (i = 0; i < got && n < FILES_MAX; i++) {
			if (buf[i] != '\n') {
				if (l < sizeof(line) - 1)
					line[l++] = buf[i];
				continue;
			}
			line[l] = 0;
			/* "<id> <path>", the path short enough to keep whole */
			if (l > idlen + 1 && l - idlen - 1 < FILE_PATH_MAX &&
			    memcmp(line, title_id, idlen) == 0 && line[idlen] == ' ')
				memcpy(files.path[n++], line + idlen + 1, l - idlen);    /* with the 0 */
			l = 0;
		}
	}
	sysLv2FsClose(fd);
	return n;
}

/* The files for the running game (looked up once per game). */
static int menu_files(void)
{
	u32 pid = vshmain_get_game_process_id();

	game_label();                           /* the title ID */
	if (!pid || !game.known)
		return 0;
	if (files.pid != pid) {
		files.pid = pid;
		files.count = find_files(game.id);
		plog("%d cheat files for %s in %s\n", files.count, game.id, CHEATS_INDEX);
	}
	return files.count;
}

/* A file as the menu shows it: its name without folder, extension and title
   IDs (the file was found by the running game's), i.e. name and version:
   "After Burner Climax 01.00". */
/* "XXXX00000" (4 letters, 5 digits) at p, standing alone */
static int is_title_id(const char *p, size_t n)
{
	int k;

	if (n < 9 || (n > 9 && p[9] != ' '))
		return 0;
	for (k = 0; k < 9; k++) {
		char c = p[k];

		if (k < 4 ? !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) : !(c >= '0' && c <= '9'))
			return 0;
	}
	return 1;
}

static const char *menu_file_label(int i)
{
	static char label[FILE_PATH_MAX];
	const char *p, *slash;
	size_t n, k, o = 0;

	if (i < 0 || i >= files.count)
		return "";
	p = files.path[i];
	slash = strrchr(p, '/');
	if (slash)
		p = slash + 1;
	n = strlen(p);
	if (n > 4 && strcmp(p + n - 4, ".ncl") == 0)
		n -= 4;
	for (k = 0; k < n && o < sizeof(label) - 1; ) {
		if (is_title_id(p + k, n - k) && (k == 0 || p[k - 1] == ' ')) {
			k += 9;                         /* a title ID and the space after it */
			if (k < n && p[k] == ' ')
				k++;
			continue;
		}
		label[o++] = p[k++];
	}
	while (o > 0 && label[o - 1] == ' ')
		o--;
	label[o] = 0;
	return label;
}

/* Load the list: file i, or art.txt (-1).  Returns the number of cheats, or
   -1 if the file is too big for the plugin. */
static int menu_load(int i)
{
	int n;

	if (i < 0 || i >= files.count) {
		source = -1;
		load_cheats();
		return cheats_count();
	}
	n = cheats_load_ncl(files.path[i]);
	plog("%d cheats from %s\n", n, files.path[i]);
	if (n < 0) {
		warn(NOTIFY_TITLE "That file is too big for the plugin: load it with the Artemis app");
		source = -1;
		load_cheats();
		return -1;
	}
	source = i;
	return n;
}

static int menu_source(void) { return source; }

/* ------------------------------------------------------------------------- */
/* The cheat finder (finder.h) */

#define USERLIST_USB    "/dev_usb000/USERLIST"  /* where the GUI looks for cheat files: here if it exists, */
#define USERLIST_HDD    "/dev_hdd0/game/ARTPS3001/USRDIR/USERLIST"      /* else here */

static int finder_read(uint32_t pid, uint32_t addr, void *buf, uint32_t size)
{
	return get_process_mem(pid, addr, buf, size, use_dex, use_ccapi);
}

static int finder_write(uint32_t pid, uint32_t addr, const void *buf, uint32_t size)
{
	return set_process_mem(pid, addr, (char *)buf, size, use_dex, use_ccapi);
}

static uint64_t finder_now(void) { return sysGetSystemTime(); }

static const finder_io_t finder_io = {
	.read = finder_read,
	.write = finder_write,
	.now_us = finder_now,
	.log = plog,
	.tmp = "/dev_hdd0/tmp/artemis_find",
};

static int menu_find(u32 value, int width)
{
	u32 pid = vshmain_get_game_process_id();

	if (!pid)
		return -1;
	if (finder_count() < 0)
		pick_memory_api(pid);
	return finder_search(pid, value, width);
}

/* Match i as a cheat in the game's own file, which the GUI's index gets too. */
static int menu_find_save(int i, u32 value)
{
	char path[FILE_PATH_MAX], line[FILE_PATH_MAX + 16];
	int k, n, known = 0;
	u64 done = 0;
	s32 fd;

	if (!vshmain_get_game_process_id() || !*game_label())
		return -1;
	menu_files();
	sysLv2FsMkdir(USERLIST_HDD, 0777);
	finder_file(path, sizeof(path), file_exists(USERLIST_USB) ? USERLIST_USB "/" : USERLIST_HDD "/", game.id, game.name);
	if (finder_save(i, value, path) != 0)
		return -1;
	for (k = 0; k < files.count; k++)
		known |= strcmp(files.path[k], path) == 0;
	if (!known && sysLv2FsOpen(CHEATS_INDEX, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND, &fd, 0666, NULL, 0) == 0) {
		n = snprintf(line, sizeof(line), "%s %s\n", game.id, path);
		sysLv2FsWrite(fd, line, n, &done);
		sysLv2FsClose(fd);
		files.pid = 0;                  /* look them up again: it's the last one */
	}
	return 0;
}

static const char *menu_status(void)
{
	int n = cheats_count();
	const char *g = game_label();
	const char *sep = *g ? " - " : "";

	if (attached_pid)
		snprintf(status_line, sizeof(status_line), "%s%sattached, %d cheats", g, sep, n);
	else if (game_running())
		snprintf(status_line, sizeof(status_line), "%s%snot attached, %d cheats", g, sep, n);
	else
		snprintf(status_line, sizeof(status_line), "No game running - %d cheats", n);
	if (!*g && status_line[0] >= 'a' && status_line[0] <= 'z')
		status_line[0] -= 'a' - 'A';                    /* "Attached, ..." */
	return status_line;
}

/* The running game's trophies (trophies.h): the Trophies screen. */
static void trophy_notify(const char *text, int warning)
{
	char line[240];

	snprintf(line, sizeof(line), NOTIFY_TITLE "%s", text);
	if (warning)
		warn(line);
	else
		notify(line);
}

static int menu_trophies_open(void)
{
	u32 pid = vshmain_get_game_process_id();

	if (!pid) {
		warn(NOTIFY_TITLE "No game running");
		return -1;
	}
	game_label();                           /* the title ID, for the trophy files */
	return trophies_start(pid, game.known ? game.id : "");
}

static const menu_ops_t menu_ops = {
	.game_running = game_running,
	.attached = is_attached,
	.attach = menu_attach,
	.detach = menu_detach,
	.cheat_changed = menu_cheat_changed,
	.status = menu_status,
	.files = menu_files,
	.file_label = menu_file_label,
	.load = menu_load,
	.source = menu_source,
	.find = menu_find,
	.find_save = menu_find_save,
	.trophies_open = menu_trophies_open,
	.trophies = trophies_data,
	.trophies_status = trophies_status,
	.trophy_unlock = trophies_unlock,
	.trophy_describe = trophies_describe,
	.version = VERSION,
};

/* ------------------------------------------------------------------------- */
/* The pad */

#ifndef ART_MENU_AUTO
/* The XMB's pad reports data only when the pad changed (and only while the
   XMB has the pad); returns -1 when there is nothing new. */
static int read_pad(u32 *buttons)
{
	padInfo2 info;
	padData data;

	memset(&data, 0, sizeof(data));
	if (ioPadGetInfo2(&info) != 0 || !info.port_status[0])
		return -1;
	if (ioPadGetData(0, &data) != 0 || data.len == 0)
		return -1;
	*buttons = (u32)(data.button[2] & 0xff) | ((u32)(data.button[3] & 0xff) << 8);
	return 0;
}
#else
/* Test build for runs without a pad (RPCS3): a scripted session. */
static const struct { u32 at_ms, buttons; } script[] = {
	{ 15000, PAD_L1 | PAD_R1 }, { 15300, 0 },              /* open */
	{ 15800, PAD_DOWN }, { 15950, 0 },                      /* Cheat list */
	{ 16500, PAD_DOWN }, { 16650, 0 },                      /* cheat 0 */
	{ 17000, PAD_CROSS }, { 17150, 0 },                     /* ONCE -> CONST */
	{ 17500, PAD_DOWN }, { 17650, 0 },                      /* cheat 1 */
	{ 18000, PAD_LEFT }, { 18150, 0 },                      /* ONCE -> OFF */
	{ 18500, PAD_DOWN }, { 19800, 0 },                      /* held: repeats */
	{ 20500, PAD_UP }, { 20650, 0 },
	{ 21000, PAD_CROSS }, { 21150, 0 },
	{ 22000, PAD_UP }, { 22150, 0 },
	{ 23000, PAD_CIRCLE }, { 23150, 0 },                    /* close */
	{ 25000, PAD_L1 | PAD_R1 }, { 25150, 0 },               /* open again */
	{ 26000, PAD_UP }, { 26150, 0 },                        /* wraps to the end */
	{ 26300, PAD_R1 }, { 26400, 0 },                        /* Trophies: not loaded */
	{ 26600, PAD_CROSS }, { 26700, 0 },                     /* load them */
	{ 27000, PAD_CIRCLE }, { 27150, 0 },
	{ 28000, PAD_L1 | PAD_R1 }, { 28150, 0 },               /* open */
	{ 29000, PAD_DOWN }, { 29150, 0 },                      /* Cheat list */
	{ 29600, PAD_CROSS }, { 29750, 0 },                     /* -> files */
	{ 30200, PAD_DOWN }, { 30350, 0 },                      /* file 1 */
	{ 30800, PAD_CROSS }, { 30950, 0 },                     /* load it */
	{ 31400, PAD_CROSS }, { 31550, 0 },                     /* first cheat: OFF -> ON */
	{ 32000, PAD_CIRCLE }, { 32150, 0 },
};
static u64 script_start;
static unsigned script_pos;

static int read_pad(u32 *buttons)
{
	if (!script_start)
		script_start = now_ms();
	if (script_pos >= sizeof(script) / sizeof(script[0]) ||
	    now_ms() - script_start < script[script_pos].at_ms)
		return -1;
	*buttons = script[script_pos].buttons;
	plog("[script] pad %04x\n", (unsigned)*buttons);
	script_pos++;
	return 0;
}
#endif

static void open_menu(int tab, int from_xmb)
{
	if (!attached_pid && source < 0)
		load_cheats();                  /* what the GUI wrote last (unless a file was picked) */
	if (menu_open(tab, from_xmb) != 0)
		warn(NOTIFY_TITLE "The menu can't be shown");
}

/* An item of the Artemis folder was pressed in the XMB. */
static void handle_item(int item)
{
	plog("XMB item %d\n", item);
	switch (item) {
	case XMBITEM_CHEATS:
		open_menu(MENU_CHEATS, 1);
		break;
	case XMBITEM_FINDER:
		open_menu(MENU_FINDER, 1);
		break;
	case XMBITEM_TROPHIES:
		open_menu(MENU_TROPHIES, 1);
		break;
	case XMBITEM_ABOUT:
		open_menu(MENU_ABOUT, 1);
		break;
	}
}

/* One pad report while the menu is closed: pressed = buttons that went down. */
static void handle_pad(u32 pressed, u32 held)
{
	if (have_menu && (held & (PAD_L1 | PAD_R1)) == (PAD_L1 | PAD_R1) && (pressed & (PAD_L1 | PAD_R1))) {
		open_menu(MENU_CHEATS, 0);
	}
}

/* A setting in the GUI's file, lines like "hotkeys=1": is it on?  Read each
   time, so a change in the GUI needs no restart.  No file or line: off. */
static int config_on(const char *name)
{
	char buf[256], *p;
	size_t len = strlen(name);
	u64 got = 0;
	s32 fd;

	if (sysLv2FsOpen(CONFIG_PATH, SYS_O_RDONLY, &fd, 0, NULL, 0) != 0)
		return 0;
	if (sysLv2FsRead(fd, buf, sizeof(buf) - 1, &got) != 0)
		got = 0;
	sysLv2FsClose(fd);
	buf[got] = 0;
	for (p = buf; p; p = strchr(p, '\n')) {
		if (*p == '\n')
			p++;
		if (strncmp(p, name, len) == 0 && p[len] == '=')
			return p[len + 1] == '1';
	}
	return 0;
}

/* The original plugin's keys: only if the GUI's setting is on, or without a menu. */
static int hotkeys_on(void)
{
	return !have_menu || config_on("hotkeys");
}

/* START held in game: attach with the codes in art.txt (already attached:
   write the cheats again); SELECT held: detach.  Held alone for HOLD_MS, once
   per press, so pausing the game or other plugins' combos don't trigger them. */
static void poll_hotkeys(u64 ms, u32 held, u32 pid)
{
	static u32 last_held, last_pid;
	static u64 since;
	static int done;

	if (held != last_held || pid != last_pid) {
		last_held = held;
		last_pid = pid;
		since = ms;
		done = 0;
	}
	if (done || !pid || (held != PAD_START && held != PAD_SELECT) || ms - since < HOLD_MS)
		return;
	done = 1;
	if (!hotkeys_on())
		return;
	plog("%s held\n", held == PAD_START ? "START" : "SELECT");
	if (held == PAD_SELECT) {
		if (attached_pid) {
			detach("select");
			notify(NOTIFY_TITLE "Detached");
		}
	} else if (attached_pid) {
		apply_all();
		notify(NOTIFY_TITLE "Cheats written again");
	} else {
		source = -1;                    /* art.txt, not a file picked in the menu */
		attach(1);
	}
}

#ifdef ART_MENU_AUTO
/* Test builds: scripted pad changes while the menu is open become key
   events, as paf would send them. */
static void inject_keys(u32 old, u32 now)
{
	static const struct { u32 bit; int code; } map[] = {
		{ PAD_UP, XW_KEY_UP }, { PAD_DOWN, XW_KEY_DOWN }, { PAD_LEFT, XW_KEY_LEFT },
		{ PAD_RIGHT, XW_KEY_RIGHT }, { PAD_CROSS, XW_KEY_CROSS }, { PAD_CIRCLE, XW_KEY_CIRCLE },
		{ PAD_L1, XW_KEY_L1 }, { PAD_R1, XW_KEY_R1 },
	};
	unsigned i;

	menu_dump(plog);                        /* what the change before led to */
	for (i = 0; i < sizeof(map) / sizeof(map[0]); i++)
		if ((old ^ now) & map[i].bit)
			menu_inject_key(map[i].code, (now & map[i].bit) != 0);
}
#endif

/* ------------------------------------------------------------------------- */

static void run(vsh_plugin_thread *t)
{
	u32 pid, last_pid = 0, held = 0, now;
	u64 game_seen = 0, last_const = 0, last_turnoff = 0, last_trophies = 0;
	int hinted = 0, drained, menu_was_open = 0;

#if defined(ART_PAD_DEBUG) || defined(ART_MENU_AUTO) || defined(ART_XMB_AUTO)
	log_on = 1;                     /* test builds */
#else
	log_on = config_on("log");
#endif
	sysLv2FsUnlink(LOG_PATH);       /* the last start's */
	plog("%s started\n", VERSION);
	engine.read = game_read;
	engine.write = game_write;
	trophies_init(plog, trophy_notify, log_on);
	finder_init(&finder_io);
	have_menu = xmbui_init(log_line) == 0 && menu_init(&menu_ops) == 0;
	plog("menu %s\n", have_menu ? "available" : "NOT available (XMB widgets not found)");
	xmbitems_init(log_line);
#ifdef ART_MENU_AUTO
	u64 auto_start = now_ms();
	int auto_notes = 0;
#endif

	while (!vshPluginShouldStop(t)) {
		u64 ms = now_ms();

#ifdef ART_MENU_AUTO
		/* notifications once the XMB is up: plain text, then with glyphs */
		if (auto_notes == 0 && ms - auto_start > 6000) {
			notify(NOTIFY_TITLE "Test notification (text)");
			plog("notify: text\n");
			auto_notes = 1;
		} else if (auto_notes == 1 && ms - auto_start > 10000) {
			notify(NOTIFY_TITLE "Open XMB " GLYPH_PS " then " GLYPH_L1 " + " GLYPH_R1 ": menu");
			plog("notify: glyphs\n");
			auto_notes = 2;
			plog("game: %s\n", game_label());     /* no game in RPCS3: "" */
		} else if (auto_notes == 2 && ms - auto_start > 14000) {
			warn(NOTIFY_TITLE "Test warning");
			plog("notify: warning\n");
			auto_notes = 3;
		}
#endif

		/* the game */
		pid = vshmain_get_game_process_id();
		if (pid != last_pid) {
			detach(pid ? "new game" : "game exited");
			trophies_forget();
			finder_reset();
			cheats_drop_backups();  /* they were that game's bytes */
			if (source >= 0) {
				source = -1;    /* that game's file: back to the GUI's list */
				cheats_free();
			}
			last_pid = pid;
			game_seen = ms;
			hinted = 0;
		}
		if (pid && !hinted && ms - game_seen > NEW_GAME_MS) {
			if (!config_on("silent"))
				notify(hotkeys_on() ? NOTIFY_TITLE "Hold " GLYPH_START " To Attach" :
				       NOTIFY_TITLE "Open XMB " GLYPH_PS " then " GLYPH_L1 " + " GLYPH_R1 ": menu");
			hinted = 1;
		}

		/* shutting down? */
		if (ms - last_turnoff >= 1000) {
			last_turnoff = ms;
			if (!file_exists(TURNOFF_PATH)) {
				menu_close();
				finder_reset();
				detach("shutting down");
			}
		}

		/* the Artemis folder in the XMB */
		if (have_menu) {
			int item;

			xmbitems_poll(ms, menu_is_open());
			item = xmbitems_pressed();
			if (item >= 0 && !menu_is_open())
				handle_item(item);
		}

		if (menu_is_open()) {
			/* paf sends the menu its key events: don't read the pad, the
			   reports would be taken away from paf */
#ifdef ART_MENU_AUTO
			if (read_pad(&now) == 0) {
				inject_keys(held, now);
				held = now;
			}
#endif
			menu_poll(ms);
		} else {
			/* the pad: every report waiting */
			drained = 0;
			while (drained < 32 && read_pad(&now) == 0) {
				drained++;
#ifdef ART_PAD_DEBUG
				if (now & (PAD_L1 | PAD_R1))
					art_debug("pad %04x\n", (unsigned)now);
#endif
				handle_pad(now & ~held, now);
				held = now;
				if (menu_is_open())
					break;          /* the rest is paf's now */
			}
			if (!menu_is_open())
				poll_hotkeys(ms, held, pid);
		}
		/* After the menu closes, a button counts as pressed only after it
		   was released (L1+R1 still held after Circle mustn't open it again). */
		if (menu_was_open && !menu_is_open())
			held = 0xFFFF;
		menu_was_open = menu_is_open();
		if (menu_is_open() && ms - last_trophies >= (trophies_busy() ? TROPHIES_BUSY_MS : TROPHIES_MS)) {
			last_trophies = ms;
			trophies_poll();                /* what the agent read (Trophies screen) */
		}

		/* constant writes */
		if (attached_pid && ms - last_const >= CONST_MS) {
			last_const = ms;
			apply_constant();
		}
		finder_work();                          /* the next part of a search */
		menu_refresh();                         /* status changes (attach, game exit) */
		if (menu_is_open())
			trophies_work();                /* after drawing: "Starting the trophy agent" shows first */
		sysUsleep((menu_is_open() ? MENU_TICK_MS : TICK_MS) * 1000);
	}
	menu_close();
	if (have_menu)
		xmbitems_remove();
	finder_reset();
	detach("plugin stopped");
	cheats_free();
	plog("stopped\n");
}

int art_start(size_t args, void *argp)
{
	vshPluginThreadStart(&worker, run, 1000, 0x8000, "artt");
	return SYS_PRX_RESIDENT;
}

int art_stop(size_t args, void *argp)
{
	vshPluginThreadStop(&worker);
	return SYS_PRX_STOP_OK;
}
