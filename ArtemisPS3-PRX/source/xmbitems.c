/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * xmbitems: the Artemis folder in the XMB's Game column (xmbitems.h).
 *
 * explore_plugin (the XMB's columns) reads each column from an XML file in
 * dev_flash.  The Game column's depends on the console type: category_game.xml
 * or, on debug consoles (and CFW in DEX mode), category_game_tool2.xml, which
 * also uses parts of the first.  Only data in the XMB's memory is changed, no
 * code and no files:
 *   - in xmb_plugin, which starts the columns: its import slot for
 *     paf::View::GetInterface.  It asks explore_plugin for its columns before
 *     they read anything: that is when we attach;
 *   - explore_plugin's import slots for cellFsStat/Open/Read/...: they go to
 *     the functions below, which serve the column's file from memory, with our
 *     items added;
 *   - its 'ACT0' interface, called when an item is pressed;
 *   - only when the plugin was loaded after the column was read: explore's list
 *     of URLs for the column.  Ours names a file that doesn't exist
 *     ("category_game.xml" becomes "inject01_game.xml"), so the XMB reads the
 *     column again.  Never during a game: the XMB then uses other modules
 *     (xmb_ingame, explore_category_game), and there the column ends up empty.
 *     They are loaded again each time the XMB opens, so the items come then.
 *
 * From PSL1GHT's xmb-inject prototype, whose README.md has the details.
 */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/systime.h>
#include "hook.h"
#include "xmbitems.h"

/* paf/exports.h */
void *paf_View_Find(const char *name);
void *paf_View_GetInterface(void *view, int id);

#define COLUMN        "game"
#define URL_PREFIX    "xmb://localhost/%flash/xmb/"
#define REAL_NAME     "category"                /* these two have the same length */
#define VIRTUAL_NAME  "inject"                  /* + two hex digits */
#define NAME_LEN      8
#define ACTION_PREFIX "artemis:"
#define ACT0          0x41435430

#define START_MS      6000      /* let the XMB start before the column is read again */
#define POLL_MS       50

#define ARG_(_1, _2, _3, _4, _5, _6, _7, ...) (u64)(_1), (u64)(_2), (u64)(_3), (u64)(_4), (u64)(_5), (u64)(_6), (u64)(_7)
#define CALL(desc, ...) xmb_call(desc, ARG_(__VA_ARGS__, 0, 0, 0, 0, 0, 0, 0))

static xmbui_log_fn log_fn;
static module_t explore;
static u32 explore_view;

static void ulog(const char *fmt, ...)
{
	char line[300];
	va_list ap;

	if (!log_fn)
		return;
	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	log_fn(line);
}

static u32 interface_of(u32 view, u32 id)
{
	return addr32(paf_View_GetInterface((void *)(u64)view, (int)id));
}

static u32 find_view(void)
{
	return addr32(paf_View_Find("explore_plugin"));
}

/* ---- the items ---- */

/* The icons.  In the normal XMB they are the theme's (`theme'), with one of
 * explore_plugin's textures (`texture') behind.  During a game explore_plugin
 * has a smaller set of textures, only for its column: the items have our own
 * PNG files there, which come in the package (ICON_FILE; drawn in ../icons).
 * `spare' is for when the file isn't there. */
typedef struct {
	const char *theme, *texture;    /* normal XMB */
	const char *spare;              /* in both sets of textures, or during a game */
} icon_t;

/* explore_plugin knows the theme's icons by these names, from a table of { icon
 * number, name } that has no name for Game Settings' icon.  This one is in the
 * table, but in none of the XMB's files: we give it that icon's number. */
#define SPARE_NAME         "WNT_XmbItemPlaylist"
#define SPARE_ICON         0x26
#define GAME_SETTINGS_ICON 0x0e

static const icon_t folder_icon = {     /* folder with a controller */
	"WNT_XmbItemSavePS3", "item_tex_ps3util", "item_tex_ps3util" };

/* The texts go in the XML as they are: no & or <. */
static const struct {
	const char *key, *title, *info;
	icon_t icon;
} items[] = {
	[XMBITEM_CHEATS] = { "cheats", "Cheats", "Open the cheats menu",
		/* controller and wrench: Settings, Game Settings */
		{ SPARE_NAME, "tex_game", "tex_game" } },
	[XMBITEM_FINDER] = { "finder", "Cheat Finder", "Find new cheats in the running game",
		/* magnifying glass: Network, Internet Search */
		{ "WNT_XmbItemInetSearch", "tex_kensaku", "tex_game" } },
	[XMBITEM_TROPHIES] = { "trophies", "Trophy Unlocker", "The running game's trophies",
		{ "WNT_XmbItemTrophy", "item_tex_trophy", "item_tex_ps3logo" } },
	[XMBITEM_ABOUT] = { "about", "About", "The plugin's version",
		/* Network, Online Instruction Manuals */
		{ "WNT_XmbItemOnlineManual", "tex_manual", "tex_manual" } },
};
#define ITEMS ((int)(sizeof(items) / sizeof(items[0])))

#define ICON_FILE "/dev_hdd0/game/ARTPS3001/USRDIR/icon_%s.png"

static volatile u32 spare_entry;        /* SPARE_NAME's, when it has our icon */
static volatile int normal_xmb;         /* the module we are attached to: not a game's */

/* ---- the edited XML ---- */

#define SEGMENT "seg_artemis"

static const char item_query[] =
	"\n\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"" SEGMENT "\" src=\"#" SEGMENT "\"/>\n";

/* The segment in the column: the folder; %s is its icon. */
static const char folder_view[] =
	"\n\t<View id=\"" SEGMENT "\">\n\t\t<Attributes>\n"
	"\t\t\t<Table key=\"artemis\">\n"
	"%s"
	"\t\t\t\t<Pair key=\"title\"><String>Artemis</String></Pair>\n"
	"\t\t\t\t<Pair key=\"info\"><String>Cheats and trophies</String></Pair>\n"
	"\t\t\t</Table>\n\t\t</Attributes>\n\t\t<Items>\n"
	"\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"artemis\" attr=\"artemis\" src=\"#" SEGMENT "_items\"/>\n"
	"\t\t</Items>\n\t</View>\n";

#define VIEW_MAX (sizeof(folder_view) + 256 + ITEMS * 1024)

/* The pairs that name an icon; item: whose PNG, or -1. */
static const char *icon_pairs(char *o, u32 max, const icon_t *icon, int item)
{
	char path[96];
	sysFSStat st;

	snprintf(path, sizeof(path), ICON_FILE, item >= 0 ? items[item].key : "");
	if (normal_xmb && (spare_entry || strcmp(icon->theme, SPARE_NAME) != 0))
		snprintf(o, max, "\t\t\t\t<Pair key=\"icon_rsc\"><String>%s</String></Pair>\n"
			 "\t\t\t\t<Pair key=\"icon_notation\"><String>%s</String></Pair>\n",
			 icon->texture, icon->theme);
	else if (item >= 0 && sysLv2FsStat(path, &st) == 0)
		snprintf(o, max, "\t\t\t\t<Pair key=\"icon\"><String>%s</String></Pair>\n", path);
	else {
		snprintf(o, max, "\t\t\t\t<Pair key=\"icon_rsc\"><String>%s</String></Pair>\n", icon->spare);
		if (item >= 0)
			ulog("xmbitems: no %s\n", path);
	}
	return o;
}

static u32 item_views(char *o, u32 max)
{
	char icon[256];
	u32 n;
	int i;

	n = snprintf(o, max, folder_view, icon_pairs(icon, sizeof(icon), &folder_icon, -1));
	n += snprintf(o + n, max - n, "\n\t<View id=\"" SEGMENT "_items\">\n\t\t<Attributes>\n");
	for (i = 0; i < ITEMS; i++) {
		n += snprintf(o + n, max - n,
			"\t\t\t<Table key=\"%s\">\n"
			"%s"
			"\t\t\t\t<Pair key=\"title\"><String>%s</String></Pair>\n"
			"\t\t\t\t<Pair key=\"info\"><String>%s</String></Pair>\n",
			items[i].key, icon_pairs(icon, sizeof(icon), &items[i].icon, i),
			items[i].title, items[i].info);
		n += snprintf(o + n, max - n,
			"\t\t\t\t<Pair key=\"module_name\"><String>explore_plugin</String></Pair>\n"
			"\t\t\t\t<Pair key=\"module_action\"><String>" ACTION_PREFIX "%s</String></Pair>\n"
			"\t\t\t\t<Pair key=\"bar_action\"><String>none</String></Pair>\n"
			"\t\t\t</Table>\n", items[i].key);
	}
	n += snprintf(o + n, max - n, "\t\t</Attributes>\n\t\t<Items>\n");
	for (i = 0; i < ITEMS; i++)
		n += snprintf(o + n, max - n,
			"\t\t\t<Item class=\"type:x-xmb/module-action\" key=\"%s\" attr=\"%s\"/>\n",
			items[i].key, items[i].key);
	n += snprintf(o + n, max - n, "\t\t</Items>\n\t</View>\n");
	return n;
}

/* Put our segment first in the <Items> of every root view (id "root...") and
 * its views before </XMBML>.  Returns a malloc'd copy, or NULL. */
static char *edit_xml(const char *in, u32 size, u32 *out_size)
{
	const char *p = in, *q, *end = strstr(in, "</XMBML>");
	char *out, *o;
	u32 roots = 0;

	for (q = in; (q = strstr(q, "<View id=\"root")); q++)
		roots++;
	if (!end || !roots) {
		ulog("xmbitems: unknown column file: %u roots, %s end\n", roots, end ? "an" : "no");
		return NULL;
	}
	out = malloc(size + roots * sizeof(item_query) + VIEW_MAX + 1);
	if (!out)
		return NULL;

	o = out;
	while ((q = strstr(p, "<View id=\"root")) && (q = strstr(q, "<Items>"))) {
		q += strlen("<Items>");
		memcpy(o, p, q - p);
		o += q - p;
		memcpy(o, item_query, sizeof(item_query) - 1);
		o += sizeof(item_query) - 1;
		p = q;
	}
	memcpy(o, p, end - p);
	o += end - p;
	o += item_views(o, VIEW_MAX);
	memcpy(o, end, in + size - end);
	o += in + size - end;
	*out_size = o - out;
	return out;
}

/* ---- files served from memory (the real file stays open behind each) ---- */

#define MAX_FILES 8

typedef struct {
	volatile u32 used;      /* 0 free, 1 being filled, 2 in use */
	s32 fd;
	char *data;
	u32 size;
	u64 pos;
} memfile_t;

static memfile_t files[MAX_FILES];
static hook_t h_open, h_read, h_close, h_lseek, h_fstat, h_stat, h_action;

static memfile_t *file_of(s32 fd)
{
	int i;

	for (i = 0; i < MAX_FILES; i++)
		if (files[i].used == 2 && files[i].fd == fd)
			return &files[i];
	return NULL;
}

/* The column's files, by console type: what follows "category". */
static const char *const file_ends[] = { "_" COLUMN ".xml", "_" COLUMN "_tool2.xml" };
#define FILE_ENDS ((int)(sizeof(file_ends) / sizeof(file_ends[0])))

static volatile int served_real[FILE_ENDS];     /* read by its own name, with our items */

/* One of the column's files, by its own name or by ours
 * (".../inject01_game.xml"): its real path, and which.  0 for other paths. */
static int real_path(const char *path, char *real, u32 max, int *which)
{
	int i;
	const char *name = path ? strrchr(path, '/') : NULL;

	if (!name || strlen(path) >= max || strlen(name + 1) <= NAME_LEN ||
	    (strncmp(name + 1, REAL_NAME, NAME_LEN) != 0 &&
	     strncmp(name + 1, VIRTUAL_NAME, sizeof(VIRTUAL_NAME) - 1) != 0))
		return 0;
	for (i = 0; strcmp(name + 1 + NAME_LEN, file_ends[i]) != 0; )
		if (++i == FILE_ENDS)
			return 0;
	*which = i;
	strcpy(real, path);
	memcpy(real + (name + 1 - path), REAL_NAME, NAME_LEN);
	return 1;
}

/* The edited copy of the real file `path' (malloc'd), or NULL. */
static char *edited_copy(const char *path, u32 *size)
{
	sysFSStat st;
	char *in, *out = NULL;
	u64 got = 0;
	s32 fd;

	if (sysLv2FsOpen(path, SYS_O_RDONLY, &fd, 0, NULL, 0) != 0)
		return NULL;
	if (sysLv2FsFStat(fd, &st) == 0 && st.st_size > 0 && st.st_size < 0x40000 &&
	    (in = malloc(st.st_size + 1)) != NULL) {
		if (sysLv2FsRead(fd, in, st.st_size, &got) == 0 && got == st.st_size) {
			in[got] = 0;
			out = edit_xml(in, (u32)got, size);
		}
		free(in);
	}
	sysLv2FsClose(fd);
	return out;
}

static s32 my_stat(const char *path, sysFSStat *st)
{
	char real[256], *out;
	u32 size;
	s32 ret;
	int which;

	if (!real_path(path, real, sizeof(real), &which))
		return (s32)CALL(h_stat.original, path, st);
	ret = (s32)CALL(h_stat.original, real, st);
	if (ret == 0 && (out = edited_copy(real, &size)) != NULL) {
		st->st_size = size;
		free(out);
	}
	return ret;
}

static s32 my_open(const char *path, s32 flags, s32 *fd, const void *arg, u64 argsize)
{
	char real[256], *out;
	u32 size = 0;
	s32 ret;
	int i, which;

	if (!real_path(path, real, sizeof(real), &which))
		return (s32)CALL(h_open.original, path, (s64)flags, fd, arg, argsize);
	ret = (s32)CALL(h_open.original, real, (s64)flags, fd, arg, argsize);
	if (ret != 0)
		return ret;
	out = edited_copy(real, &size);
	for (i = 0; out && i < MAX_FILES; i++)
		if (__sync_bool_compare_and_swap(&files[i].used, 0, 1)) {
			files[i].fd = *fd;
			files[i].data = out;
			files[i].size = size;
			files[i].pos = 0;
			__sync_synchronize();
			files[i].used = 2;
			if (strcmp(path, real) == 0)
				served_real[which] = 1;
			ulog("xmbitems: served %s, %u bytes\n", path, size);
			return 0;
		}
	free(out);
	return 0;               /* the real file, without our items */
}

static s32 my_read(s32 fd, void *buf, u64 n, u64 *got)
{
	memfile_t *f = file_of(fd);

	if (!f)
		return (s32)CALL(h_read.original, (s64)fd, buf, n, got);
	if (f->pos >= f->size)
		n = 0;
	else if (n > f->size - f->pos)
		n = f->size - f->pos;
	memcpy(buf, f->data + f->pos, n);
	f->pos += n;
	if (got)
		*got = n;
	return 0;
}

static s32 my_lseek(s32 fd, s64 off, s32 whence, u64 *pos)
{
	memfile_t *f = file_of(fd);

	if (!f)
		return (s32)CALL(h_lseek.original, (s64)fd, off, (s64)whence, pos);
	f->pos = (whence == 1 ? f->pos : whence == 2 ? f->size : 0) + off;
	if (pos)
		*pos = f->pos;
	return 0;
}

static s32 my_fstat(s32 fd, sysFSStat *st)
{
	memfile_t *f = file_of(fd);
	s32 ret = (s32)CALL(h_fstat.original, (s64)fd, st);

	if (f && ret == 0)
		st->st_size = f->size;
	return ret;
}

static s32 my_close(s32 fd)
{
	memfile_t *f = file_of(fd);

	if (f) {
		free(f->data);
		__sync_synchronize();
		f->used = 0;
	}
	return (s32)CALL(h_close.original, (s64)fd);
}

/* ---- a press: runs on the XMB's thread, so it is only noted ---- */

static volatile int pressed = -1;

static void my_action(const char *action)
{
	int i;

	if (action && strncmp(action, ACTION_PREFIX, sizeof(ACTION_PREFIX) - 1) == 0) {
		for (i = 0; i < ITEMS; i++)
			if (strcmp(action + sizeof(ACTION_PREFIX) - 1, items[i].key) == 0)
				pressed = i;
		return;
	}
	CALL(h_action.original, action);
}

int xmbitems_pressed(void)
{
	int i = pressed;

	if (i >= 0)
		pressed = -1;
	return i;
}

/* ---- the column's list of { console type, URL } ---- */

typedef struct {
	u32 type;               /* CEX, DEX, ...: explore_plugin picks by it */
	u32 url;
} entry_t;

#define MAX_ENTRIES 16
#define CAT0        0x43415430  /* 'CAT0': explore_plugin's columns interface */
#define CAT0_START  2           /* start(type, reason): rebuilds the columns whose URL changed */
#define REASON_NONE 0

static u32 column;              /* address of the column's { begin, end, ... } */
#define COLUMN_CURRENT 0x18     /* from there: the entry in use */
static entry_t *column_begin, *column_end;      /* the XMB's own list */
/* Two lists used in turn: the XMB compares the new entry with the one in use. */
static entry_t lists[2][MAX_ENTRIES];
static char list_urls[2][MAX_ENTRIES][96];
static u32 generation;

static int in_text(u32 a)
{
	return a >= explore.text && a - explore.text < explore.text_size - 96;
}

static int find_column(void)
{
	static const char want[] = URL_PREFIX REAL_NAME "_" COLUMN ".xml#root";
	u32 a, b, end = explore.data + explore.data_size - 0x20;

	for (a = explore.data; a < end; a += 4) {
		u32 url = rd32(a + 4);

		if (rd32(a) > 0xff || !in_text(url) || strcmp((const char *)(u64)url, want) != 0)
			continue;
		/* a is the first entry: who has a list that begins here? */
		for (b = explore.data; b < end; b += 4) {
			u32 stop = rd32(b + 4), current = rd32(b + COLUMN_CURRENT);

			/* the entry in use must be one of the list: checks the layout */
			if (rd32(b) == a && stop > a && stop - a <= sizeof(lists[0]) && (stop - a) % 8 == 0 &&
			    current >= a && current < stop && (current - a) % 8 == 0) {
				column = b;
				column_begin = (entry_t *)(u64)a;
				column_end = (entry_t *)(u64)stop;
				return 0;
			}
		}
	}
	return -1;
}

/* The URL the column comes from on this console. */
static const char *column_url(void)
{
	return (const char *)(u64)((entry_t *)(u64)rd32(column + COLUMN_CURRENT))->url;
}

static void start_columns(void)
{
	u32 cat0 = interface_of(explore_view, CAT0);
	u32 current = rd32(column + COLUMN_CURRENT);

	if (cat0 && current)
		CALL(rd32(cat0 + CAT0_START * 4), rd32(current), REASON_NONE);
}

/* These two run on the XMB's UI thread. */

static void ui_show_items(void *unused)
{
	u32 bank, i, n = column_end - column_begin;

	generation = (generation + 1) & 0xff;
	bank = generation & 1;
	for (i = 0; i < n; i++) {
		char *url = list_urls[bank][i], digits[4];

		strncpy(url, (const char *)(u64)column_begin[i].url, sizeof(list_urls[0][0]) - 1);
		snprintf(digits, sizeof(digits), "%02x", generation);
		memcpy(url + sizeof(URL_PREFIX) - 1, VIRTUAL_NAME, sizeof(VIRTUAL_NAME) - 1);
		memcpy(url + sizeof(URL_PREFIX) - 1 + NAME_LEN - 2, digits, 2);
		lists[bank][i].type = column_begin[i].type;
		lists[bank][i].url = addr32(url);
	}
	wr32(column, addr32(lists[bank]));
	wr32(column + 4, addr32(lists[bank] + n));
	start_columns();
}

static void ui_hide_items(void *unused)
{
	wr32(column, addr32(column_begin));
	wr32(column + 4, addr32(column_end));
	start_columns();
}

/* ---- attaching ---- */

static const struct {
	hook_t *h;
	u32 fnid;
	const void *fn;
} imports[] = {
	{ &h_read, 0x4D5FF8E2, my_read },       /* cellFsRead */
	{ &h_lseek, 0xA397D042, my_lseek },     /* cellFsLseek */
	{ &h_fstat, 0xEF3EFA34, my_fstat },     /* cellFsFstat */
	{ &h_close, 0x2CB51F0D, my_close },     /* cellFsClose */
	{ &h_stat, 0x7DE6DCED, my_stat },       /* cellFsStat */
	{ &h_open, 0x718BF5F8, my_open },       /* cellFsOpen */
};
#define IMPORTS (sizeof(imports) / sizeof(imports[0]))

static volatile int file_hooks;        /* 0: never attached, 1: attached, -1: can't be */
static volatile u32 attached;           /* counts the modules we attached to */

/* Whether this is the normal XMB's module, the only one that makes its own
 * heap, with this name.  In the ones used during a game, reading a column
 * again leaves it empty (seen on 4.84 and 4.92; why isn't known). */
static int is_normal(void)
{
	static const char name[] = "explore_plugin_sysmem";
	const char *p = (const char *)(u64)explore.text, *end = p + explore.text_size - sizeof(name);

	for (; p < end; p++)
		if (*p == 'e' && memcmp(p, name, sizeof(name)) == 0)
			return 1;
	return 0;
}

/* Give SPARE_NAME the Game Settings icon.  The table must have the numbers we
 * know, checked with two names; if not, the item has the PNG. */
static void name_icon(void)
{
	u32 a, b, end = explore.data + explore.data_size - 8;

	spare_entry = 0;
	for (a = explore.data; a < end; a += 4)
		if (rd32(a) == SPARE_ICON && in_text(rd32(a + 4)) &&
		    strcmp((const char *)(u64)rd32(a + 4), SPARE_NAME) == 0)
			break;
	for (b = a + 8; b < end && b < a + 64 * 8 && in_text(rd32(b + 4)); b += 8)
		if (strcmp((const char *)(u64)rd32(b + 4), "WNT_XmbItemTrophy") == 0) {
			if (rd32(b) == 0x28) {
				wr32(a, GAME_SETTINGS_ICON);
				spare_entry = a;
			}
			return;
		}
}

/* Attach to the explore_plugin now loaded, if not done yet.  Called on the
 * XMB's UI thread. */
static void attach_files(u32 view)
{
	u32 slots[IMPORTS], i;

	if (file_hooks && module_loaded(explore.id))
		return;
	if (module_find("explore_plugin_module", &explore) != 0)
		return;
	explore_view = view;
	memset((void *)served_real, 0, sizeof(served_real));
	normal_xmb = is_normal();
	spare_entry = 0;
	if (normal_xmb)
		name_icon();
	for (i = 0; i < IMPORTS; i++) {
		slots[i] = module_import_slot(&explore, "sys_fs", imports[i].fnid);
		if (!slots[i] || !module_linked(&explore, slots[i])) {
			file_hooks = -1;
			attached++;
			return;
		}
	}
	for (i = 0; i < IMPORTS; i++) {
		imports[i].h->slot = 0;
		hook_slot(imports[i].h, slots[i], imports[i].fn);
	}
	file_hooks = 1;
	__sync_synchronize();
	attached++;
}

/* The plugin was loaded after the XMB: the columns are already there. */
static void ui_attach_files(void *unused)
{
	u32 view = find_view();

	if (view && interface_of(view, CAT0))
		attach_files(view);
}

static module_t xmb;            /* xmb_plugin or, during a game, xmb_ingame: same name */
static hook_t h_interface;

static u32 my_get_interface(u32 view, s32 id)
{
	if (id == CAT0)
		attach_files(view);
	return (u32)CALL(h_interface.original, view, id);
}

static void hook_xmb(void)
{
	u32 slot;

	if (h_interface.slot && module_loaded(xmb.id))
		return;
	h_interface.slot = 0;
	if (module_find("xmb_plugin_module", &xmb) != 0)
		return;
	slot = module_import_slot(&xmb, "paf", 0x23AFB290);     /* paf::View::GetInterface */
	if (slot && module_linked(&xmb, slot))
		hook_slot(&h_interface, slot, my_get_interface);
}

/* Whether the explore_plugin we changed is still the one loaded: the XMB
 * unloads it when a game starts or ends and, during a game, each time it closes
 * and for each column.  Its memory is then no longer ours to write. */
static int still_loaded(void)
{
	return find_view() == explore_view && module_loaded(explore.id);
}

/* ---- the plugin's thread ---- */

static enum { IDLE, STARTING, READY } state;
static u32 seen;                /* the `attached' we are working with */
static u64 since, last_poll;

void xmbitems_init(xmbui_log_fn log)
{
	log_fn = log;
#ifdef ART_XMB_INGAME
	use_ingame_module();
#endif
}

void xmbitems_poll(u64 now_ms, int menu_open)
{
	const char *url;
	u32 act0;
	int i, served = 0;

	if (now_ms - last_poll < POLL_MS)
		return;
	last_poll = now_ms;
	hook_xmb();

	if (attached == seen && state == IDLE) {
		if (find_view())
			xmbui_run(ui_attach_files, NULL);
	} else if (attached == seen && !still_loaded()) {
		state = IDLE;
		column = 0;
	}
	if (attached != seen) {
		seen = attached;
		since = now_ms;
		column = 0;
		h_action.slot = 0;
		state = file_hooks == 1 ? STARTING : READY;
		if (file_hooks != 1)
			ulog("xmbitems: explore_plugin's file calls can't be changed: no XMB items\n");
	}
	if (state != STARTING)
		return;

	if (!h_action.slot && (act0 = interface_of(explore_view, ACT0)) != 0)
		hook_slot(&h_action, act0, my_action);
	if (now_ms - since < START_MS || menu_open)
		return;
	state = READY;
	if (normal_xmb && !spare_entry)
		ulog("xmbitems: no theme icon for Cheats\n");
	/* was the file this column comes from read with our items? */
	url = find_column() == 0 ? column_url() : NULL;
	for (i = 0; i < FILE_ENDS; i++)
		if (served_real[i] && (!url || strncmp(url + sizeof(URL_PREFIX) - 1 + NAME_LEN,
						       file_ends[i], strlen(file_ends[i])) == 0))
			served = 1;
	ulog("xmbitems: %s XMB, explore_plugin 0x%08x, actions %s, column %s, items %s\n",
	     normal_xmb ? "normal" : "in-game", explore.id, h_action.slot ? "ok" : "NOT found",
	     url ? url + sizeof(URL_PREFIX) - 1 : "not found", served ? "in the first read" : "not in the first read");
	if (served || !h_action.slot || !normal_xmb || !url) {
		column = 0;             /* its list stays as it is */
		return;
	}
	ulog("xmbitems: reading the Game column again: %d\n", xmbui_run(ui_show_items, NULL));
}

void xmbitems_remove(void)
{
	if (h_interface.slot && module_loaded(xmb.id))
		unhook(&h_interface);
	if (file_hooks != 1 || !still_loaded())
		return;
	if (column)
		xmbui_run(ui_hide_items, NULL);
	sysUsleep(500 * 1000);          /* let reads in progress end */
	unhook(&h_action);
	unhook(&h_open);
	unhook(&h_stat);
	unhook(&h_read);
	unhook(&h_lseek);
	unhook(&h_fstat);
	unhook(&h_close);
	if (spare_entry)
		wr32(spare_entry, SPARE_ICON);
}

#ifdef ART_XMB_AUTO
/* Test builds: explore_plugin's text commands (interface 1, entry 6), such as
 * "focus_category game" and "exec_push". */
int xmbitems_ready(void) { return state == READY; }

void xmbitems_command(const char *cmd)
{
	u32 ifc = interface_of(explore_view, 1);

	ulog("[test] %s\n", cmd);
	if (ifc)
		CALL(rd32(ifc + 6 * 4), cmd);
}
#endif
