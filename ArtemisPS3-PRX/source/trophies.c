/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The running game's trophies, through the trophy agent (trophies.h).
 */
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/file.h>
#include <lv2/sysfs.h>
#include <sys/systime.h>
#include <lv2/systime.h>
#include <ps3mapi.h>
#include "trophies.h"
#include "tropconf.h"

void *malloc(size_t size);      /* the XMB's allocator (libvsh) */
void free(void *ptr);

/* The agent: the GUI installs it next to the plugin; /dev_hdd0/tmp for tests. */
static const char *const agent_paths[] = {
	"/dev_hdd0/game/ARTPS3001/USRDIR/artemis_trophy.sprx",
	"/dev_hdd0/tmp/artemis_trophy.sprx",
};

#define CHUNK           0x800   /* bytes per process memory read */

static trophies_log_fn plog;
static trophies_notify_fn notify;
static int agent_log;           /* the agent keeps a log */
static u32 pid;                 /* the game the data is for (0: none) */
static u32 mailbox;             /* the agent's mailbox in that game (0: not found yet) */
static tm_mailbox_t *data;      /* our copy (XMB heap) */
static int have_data;
static u32 last_seq, table_seq;
static char status[160 + 3];         /* base and the dots */
static int pending;              /* trophies_work has something to do */
static u32 unlock_seq;          /* the UNLOCK command waited for (0: none) */
static int unlock_index;

static const char *name_of(int i);
static void unlock_answer(const tm_mailbox_t *head);

/* Waiting states end in dots that come and go (the screen redraws when the
   text changes): ".", "..", "...". */
static char base[160];
static int animated;

static void set_status(int busy, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(base, sizeof(base), fmt, ap);
	va_end(ap);
	animated = busy;
}


/* The agent writes its log only if the file is there: a new, empty one if
   logging is on, none if not. */
static void prepare_agent_log(void)
{
	s32 fd;

	sysLv2FsUnlink(TM_LOG_PATH);
	if (!agent_log)
		return;
	if (sysLv2FsOpen(TM_LOG_PATH, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC, &fd, 0666, NULL, 0) != 0)
		return;
	sysLv2FsClose(fd);
	sysLv2FsChmod(TM_LOG_PATH, 0666);       /* the game's process writes it */
}

void trophies_init(trophies_log_fn log, trophies_notify_fn note, int with_agent_log)
{
	agent_log = with_agent_log;
	plog = log;
	notify = note;
}

static int read_mem(u32 addr, void *buf, u32 size)
{
	u32 done;

	for (done = 0; done < size; done += CHUNK) {
		u32 n = size - done < CHUNK ? size - done : CHUNK;

		if (ps3mapi_get_process_mem(pid, addr + done, (char *)buf + done, n) != 0)
			return -1;
	}
	return 0;
}

static int write_mem(u32 addr, const void *buf, u32 size)
{
	return ps3mapi_set_process_mem(pid, addr, (char *)buf, size) == 0 ? 0 : -1;
}

static int file_exists(const char *path)
{
	sysFSStat st;

	return sysLv2FsStat(path, &st) == 0;
}

/* Does the game's memory at addr hold this game's mailbox? */
static int mailbox_at(u32 addr)
{
	struct { char magic[8]; u32 version, pid; } head;

	if (!addr || read_mem(addr, &head, sizeof(head)) != 0)
		return 0;
	return !memcmp(head.magic, TM_MAGIC, 8) && head.version == TM_VERSION && head.pid == pid;
}

/* The agent's address file: its game and mailbox, if they're this game's. */
static u32 find_mailbox(void)
{
	char text[48];
	unsigned int file_pid = 0, addr = 0;
	u64 n = 0;
	s32 fd;

	if (sysLv2FsOpen(TM_ADDR_PATH, SYS_O_RDONLY, &fd, 0, NULL, 0) != 0)
		return 0;
	memset(text, 0, sizeof(text));
	sysLv2FsRead(fd, text, sizeof(text) - 1, &n);
	sysLv2FsClose(fd);
	if (sscanf(text, "%x %x", &file_pid, &addr) != 2 || file_pid != pid)
		return 0;
	return mailbox_at(addr) ? addr : 0;
}

static int load_agent(void)
{
	unsigned i;
	int r;

	for (i = 0; i < sizeof(agent_paths) / sizeof(agent_paths[0]); i++) {
		if (!file_exists(agent_paths[i]))
			continue;
		prepare_agent_log();
		plog("trophies: loading %s into 0x%08x\n", agent_paths[i], (unsigned)pid);
		r = ps3mapi_load_process_modules(pid, (char *)agent_paths[i], NULL, 0);
		plog("trophies: load = 0x%08x\n", (unsigned)r);
		if (r < 0) {
			set_status(0, "The trophy agent couldn't be loaded (0x%08x)", (unsigned)r);
			return -1;
		}
		return 0;
	}
	set_status(0, "The trophy agent is missing (artemis_trophy.sprx)");
	return -1;
}

/* Ask the agent to do something (it answers in done_seq). */
/* Ask the agent to do something: returns the command's sequence number (the
   agent sets done_seq to it when done), or 0 if it couldn't be sent. */
static u32 command(u32 cmd, u32 arg)
{
	u32 words[2] = { cmd, arg }, seq;

	if (!mailbox || read_mem(mailbox + offsetof(tm_mailbox_t, cmd_seq), &seq, 4) != 0)
		return 0;
	if (++seq == 0)
		seq = 1;
	if (write_mem(mailbox + offsetof(tm_mailbox_t, cmd), words, 8) != 0 ||
	    write_mem(mailbox + offsetof(tm_mailbox_t, cmd_seq), &seq, 4) != 0)
		return 0;
	return seq;
}

/* ------------------------------------------------------------------------- */
/* The trophy set's TROPCONF.SFM: names, grades and hidden flags without a
   single (slow) trophy call. */

static int conf;                /* 0 not looked for, 1 read into data->trophy, -1 none */
static u32 conf_count;
static char conf_title[TM_TITLE];
static char title_id[16];
static int details_asked, title_match_tried;
static sysFSDirent dirent;

struct conf_read { s32 fd; };

static int conf_rd(void *user, void *buf, int size)
{
	u64 n = 0;

	if (sysLv2FsRead(((struct conf_read *)user)->fd, buf, size, &n) != 0)
		return -1;
	return (int)n;
}

static void conf_trophy(void *user, int id, int grade, int hidden, const char *name, const char *detail)
{
	tm_trophy_t *t;

	if (id < 0 || id >= TM_MAX)
		return;
	t = &data->trophy[id];
	snprintf(t->name, sizeof(t->name), "%s", name);
	t->id = id;
	t->grade = grade;
	t->hidden = hidden;
	t->info_ok = 1;
	if ((u32)id + 1 > conf_count)
		conf_count = id + 1;
}

/* The first entry of dir that isn't . or .., into name. */
static int first_entry(const char *dir, char *name, int size)
{
	s32 fd;
	u64 n;
	int found = 0;

	if (sysLv2FsOpenDir(dir, &fd) != 0)
		return 0;
	while (!found && sysLv2FsReadDir(fd, &dirent, &n) == 0 && n) {
		if (dirent.d_name[0] == '.')
			continue;
		snprintf(name, size, "%.31s", dirent.d_name);   /* an NP comm ID: 12 characters */
		found = 1;
	}
	sysLv2FsCloseDir(fd);
	return found;
}

static char conf_path[160];

static int parse_conf(const char *path)
{
	struct conf_read r;
	int n;

	if (sysLv2FsOpen(path, SYS_O_RDONLY, &r.fd, 0, NULL, 0) != 0)
		return -1;
	memset(data->trophy, 0, sizeof(data->trophy));
	conf_count = 0;
	n = tropconf_parse(conf_rd, conf_trophy, &r, conf_title, sizeof(conf_title));
	sysLv2FsClose(r.fd);
	plog("trophies: %s: %d trophies\n", path, n);
	if (n > 0)
		snprintf(conf_path, sizeof(conf_path), "%s", path);
	return n > 0 ? 0 : -1;
}

/* The set's TROPCONF.SFM in any user's trophy folder (the set's
   definitions are the same for every user). */
static int conf_for(const char *npcommid)
{
	char path[160];
	s32 fd;
	u64 n;
	int ok = -1;

	if (sysLv2FsOpenDir("/dev_hdd0/home", &fd) != 0)
		return -1;
	while (ok != 0 && sysLv2FsReadDir(fd, &dirent, &n) == 0 && n) {
		if (dirent.d_name[0] == '.')
			continue;
		snprintf(path, sizeof(path), "/dev_hdd0/home/%.16s/trophy/%.31s/TROPCONF.SFM", dirent.d_name, npcommid);
		if (file_exists(path))
			ok = parse_conf(path);
	}
	sysLv2FsCloseDir(fd);
	return ok;
}

/* The game's NP communication ID: the folder in its TROPDIR (HDD game, or
   the disc / a mounted backup); then its TROPCONF.SFM. */
static void load_conf(void)
{
	char dir[96], npcommid[32];

	conf = -1;
	if (title_id[0]) {
		snprintf(dir, sizeof(dir), "/dev_hdd0/game/%s/TROPDIR", title_id);
		if ((first_entry(dir, npcommid, sizeof(npcommid)) ||
		     first_entry("/dev_bdvd/PS3_GAME/TROPDIR", npcommid, sizeof(npcommid))) &&
		    conf_for(npcommid) == 0)
			conf = 1;
	}
	plog("trophies: TROPCONF.SFM for %s: %s (%u)\n", title_id[0] ? title_id : "?",
	     conf > 0 ? "found" : "not found", (unsigned)conf_count);
}

/* No TROPDIR: the user's trophy folders, by title (the agent's
   GetGameInfo gives it).  Reads the first 1 KB of each set's file. */
static void load_conf_by_title(const char *title)
{
	char path[160], head[1024 + 1], *a, *b, user[64];
	s32 ufd, tfd, fd;
	u64 n;
	int found = 0;

	if (sysLv2FsOpenDir("/dev_hdd0/home", &ufd) != 0)
		return;
	while (!found && sysLv2FsReadDir(ufd, &dirent, &n) == 0 && n) {
		if (dirent.d_name[0] == '.')
			continue;
		snprintf(user, sizeof(user), "%.16s", dirent.d_name);     /* a user ID: 8 digits */
		snprintf(path, sizeof(path), "/dev_hdd0/home/%.16s/trophy", user);
		if (sysLv2FsOpenDir(path, &tfd) != 0)
			continue;
		while (!found && sysLv2FsReadDir(tfd, &dirent, &n) == 0 && n) {
			if (dirent.d_name[0] == '.')
				continue;
			snprintf(path, sizeof(path), "/dev_hdd0/home/%.16s/trophy/%.31s/TROPCONF.SFM", user, dirent.d_name);
			if (sysLv2FsOpen(path, SYS_O_RDONLY, &fd, 0, NULL, 0) != 0)
				continue;
			n = 0;
			sysLv2FsRead(fd, head, sizeof(head) - 1, &n);
			sysLv2FsClose(fd);
			head[n] = 0;
			if ((a = strstr(head + (n > 0x40 ? 0x40 : 0), "<title-name>")) && (b = strstr(a, "</title-name>"))) {
				a += 12;
				if ((size_t)(b - a) == strlen(title) && !strncmp(a, title, b - a))
					found = parse_conf(path) == 0;
			}
		}
		sysLv2FsCloseDir(tfd);
	}
	sysLv2FsCloseDir(ufd);
	if (found)
		conf = 1;
	plog("trophies: TROPCONF.SFM by title \"%s\": %s\n", title, found ? "found" : "not found");
}

/* ------------------------------------------------------------------------- */

void trophies_forget(void)
{
	pid = mailbox = 0;
	have_data = 0;
	last_seq = table_seq = 0;
	base[0] = 0;
	animated = 0;
	pending = 0;
	conf = 0;
	conf_count = 0;
	conf_title[0] = 0;
	details_asked = title_match_tried = 0;
	unlock_seq = 0;
	conf_path[0] = 0;
	if (data) {
		free(data);
		data = NULL;
	}
}

/* The screen opens: the work is done by trophies_work, on the plugin's next
   pass, so the screen is drawn first. */
int trophies_start(u32 game_pid, const char *game_title_id)
{
	if (game_pid != pid)
		trophies_forget();
	pid = game_pid;
	snprintf(title_id, sizeof(title_id), "%s", game_title_id ? game_title_id : "");
	if (!data) {
		if (!(data = malloc(sizeof(*data)))) {
			set_status(0, "Out of memory");
			return -1;
		}
		memset(data, 0, sizeof(*data));
	}
	if (!mailbox)
		set_status(1, "Starting the trophy agent");
	pending = 1;
	return 0;
}

void trophies_work(void)
{
	if (!pending || !pid)
		return;
	pending = 0;
	if (!conf)
		load_conf();                    /* the names at once, before the agent answers */
	if (!mailbox)
		mailbox = find_mailbox();
	if (!mailbox) {
		if (load_agent() != 0)
			return;
		mailbox = find_mailbox();
		if (!mailbox) {
			set_status(0, "The trophy agent doesn't answer");
			plog("trophies: no mailbox after loading\n");
			return;
		}
		plog("trophies: mailbox at 0x%08x\n", (unsigned)mailbox);
	} else {
		command(TM_CMD_REFRESH, 0);     /* states may have changed in game */
	}
	trophies_poll();
}

/* Counts by grade and the system's percentage (points: bronze 15, silver
   30, gold 90, platinum 180), from the table and the states. */
static void tally(u32 *total, u32 *unlocked, int *pct)
{
	static const u32 points[5] = { 0, 180, 90, 30, 15 };
	u32 i, all = 0, got = 0, n = data->count;
	int graded = 1;

	memset(total, 0, 5 * sizeof(u32));
	memset(unlocked, 0, 5 * sizeof(u32));
	for (i = 0; i < n; i++) {
		const tm_trophy_t *t = &data->trophy[i];

		if (t->grade < 1 || t->grade > 4) {
			graded = 0;
			continue;
		}
		total[t->grade]++;
		all += points[t->grade];
		if (t->unlocked) {
			unlocked[t->grade]++;
			got += points[t->grade];
		}
	}
	total[0] = n;
	unlocked[0] = unlocked[1] + unlocked[2] + unlocked[3] + unlocked[4];
	*pct = graded && all ? (int)(got * 100 / all) : -1;
}

int trophies_poll(void)
{
	tm_mailbox_t head;
	u32 i, n, total[5], unlocked[5];
	int pct, states;

	if (!pid || !data)
		return 0;
	if (!mailbox) {
		if (conf > 0 && data->count != conf_count) {
			data->count = conf_count;       /* names from the file, states not yet */
			return 1;
		}
		return 0;
	}
	if (read_mem(mailbox, &head, TM_HEADER_SIZE) != 0 || memcmp(head.magic, TM_MAGIC, 8) || head.pid != pid) {
		set_status(0, "The trophy agent is gone");
		mailbox = 0;
		have_data = 0;
		return 1;
	}
	if (unlock_seq && head.done_seq == unlock_seq) {
		unlock_answer(&head);
		last_seq = 0;                   /* redraw: the status changes */
	}
	if (have_data && head.seq == last_seq)
		return 0;
	memcpy(data, &head, TM_HEADER_SIZE);
	states = head.states_seq != 0;

	if (conf > 0) {
		data->count = conf_count;
	} else {
		/* no file: the agent's table (TM_CMD_DETAILS) */
		if (head.state == TM_READY && !title_match_tried) {
			title_match_tried = 1;
			load_conf_by_title(head.title);
			if (conf > 0)
				data->count = conf_count;
		}
		if (conf <= 0) {
			if (head.state == TM_READY && !details_asked) {
				details_asked = 1;
				plog("trophies: no TROPCONF.SFM: asking the agent for the details\n");
				command(TM_CMD_DETAILS, 0);
			}
			n = head.count < TM_MAX ? head.count : TM_MAX;
			if (n && head.seq != table_seq &&
			    read_mem(mailbox + TM_HEADER_SIZE, data->trophy, n * sizeof(tm_trophy_t)) == 0)
				table_seq = head.seq;
			data->count = n;
		}
	}
	for (i = 0; i < data->count; i++)
		data->trophy[i].unlocked = states && (head.flags[i >> 5] >> (i & 31) & 1);
	last_seq = head.seq;
	have_data = 1;

	tally(total, unlocked, &pct);
	switch (head.state) {
	case TM_STARTING:
	case TM_SEARCHING:
		set_status(1, "Looking for the game's trophies");
		break;
	case TM_READING:
		if (states)
			set_status(1, "Reading the trophies: %u of %u", (unsigned)data->count, (unsigned)head.total[0]);
		else
			set_status(1, "Reading the trophies' states");
		break;
	case TM_READY:
		if (!data->count && head.total[0]) {
			set_status(1, "Reading the trophies");
			break;
		}
		if (pct >= 0)
			set_status(0, "%s  -  %u/%u unlocked (%d%%)", conf > 0 ? conf_title : head.title,
				   (unsigned)head.unlocked[0], (unsigned)head.total[0], pct);
		else
			set_status(0, "%s  -  %u/%u unlocked", conf > 0 ? conf_title : head.title,
				   (unsigned)head.unlocked[0], (unsigned)head.total[0]);
		break;
	case TM_NOT_FOUND:
		set_status(0, "No trophies found for this game (0x%08x)", (unsigned)head.error);
		break;
	default:
		set_status(0, "The trophy agent stopped");
	}
	if (unlock_seq)
		set_status(1, "Unlocking: %s", name_of(unlock_index));
	return 1;
}

/* What the screen shows: the trophies known so far (from the file even
   before the agent answers). */
const tm_mailbox_t *trophies_data(void)
{
	if (!data)
		return NULL;
	if (conf > 0 && !have_data)
		data->count = conf_count;
	if (data->count && (conf > 0 || (have_data && (data->state == TM_READY || data->state == TM_READING))))
		return data;
	return NULL;
}

/* ------------------------------------------------------------------------- */
/* Unlocking, descriptions */

static const char *name_of(int i)
{
	const tm_trophy_t *t = &data->trophy[i];

	return t->name[0] ? t->name : "(hidden trophy)";
}

int trophies_unlock(int i)
{
	if (!data || !mailbox || unlock_seq || i < 0 || (u32)i >= data->count)
		return -1;
	unlock_seq = command(TM_CMD_UNLOCK, data->trophy[i].id);
	if (!unlock_seq)
		return -1;
	unlock_index = i;
	plog("trophies: unlocking %d \"%s\"\n", (int)data->trophy[i].id, name_of(i));
	set_status(1, "Unlocking: %s", name_of(i));
	return 0;
}

/* The answer to the UNLOCK command, if it came (head: the mailbox just read). */
static void unlock_answer(const tm_mailbox_t *head)
{
	char text[200];
	const char *name;
	s32 r;

	if (!unlock_seq || head->done_seq != unlock_seq)
		return;
	unlock_seq = 0;
	r = head->result;
	name = name_of(unlock_index);
	plog("trophies: unlock = 0x%08x, platinum %d\n", (unsigned)r, (int)head->platinum);
	if (r == 0)
		return;                 /* the system shows its own pop-up (with the trophy's icon) */
	if ((u32)r == 0x80022915)
		snprintf(text, sizeof(text), "Already unlocked: %s", name);
	else if ((u32)r == 0x80022914)
		snprintf(text, sizeof(text), "The platinum comes with the last trophy");
	else
		snprintf(text, sizeof(text), "Not unlocked (0x%08x): %s", (unsigned)r, name);
	if (notify)
		notify(text, r != 0);
}

int trophies_unlocking(void) { return unlock_seq != 0; }

static char description[1024];
static int describe_id;

static void conf_detail(void *user, int id, int grade, int hidden, const char *name, const char *detail)
{
	if (id == describe_id)
		snprintf(description, sizeof(description), "%s", detail);
}

const char *trophies_describe(int i)
{
	struct conf_read r;

	if (!data || i < 0 || (u32)i >= data->count || conf <= 0 || !conf_path[0])
		return NULL;
	description[0] = 0;
	describe_id = data->trophy[i].id;
	if (sysLv2FsOpen(conf_path, SYS_O_RDONLY, &r.fd, 0, NULL, 0) != 0)
		return NULL;
	tropconf_parse(conf_rd, conf_detail, &r, NULL, 0);
	sysLv2FsClose(r.fd);
	return description;
}

int trophies_busy(void)
{
	return unlock_seq || pending || (mailbox && have_data && data && data->state != TM_READY &&
			   data->state != TM_NOT_FOUND && data->state != TM_STOPPED) ||
	       (mailbox && !have_data);
}

const char *trophies_status(void)
{
	int dots = animated ? 1 + (int)(sysGetSystemTime() / 400000 % 3) : 0;

	snprintf(status, sizeof(status), "%s%.*s", base, dots, "...");
	return status;
}
