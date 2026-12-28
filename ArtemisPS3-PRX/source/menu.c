/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The on-screen menu (menu.h).
 *
 *   L1 [ Cheats ][ Finder ][ Trophies ][ About ] R1
 *   <status: attached / not attached / no game, cheat count>
 *   > Attach to the game          (or Detach from the game)
 *     Source: ...                 (the cheat list in use: opens the file screen)
 *     Infinite Armor                                   CONST
 *     Max Score                                           ON
 *     ...                         (11 rows, scrolling)
 *
 * The cheats are what the GUI last wrote to art.txt: read when the menu
 * opens while not attached.
 *   L1/R1: other tab
 *   Up/Down: select   Cross: change   Left/Right: state   Circle: close
 *   START: attach, SELECT: detach (the footer shows the one that applies)
 *   (the footer shows these with the button glyphs)
 *
 * The plugin thread builds what is to be shown (view) and posts the drawing
 * to paf's UI thread; widgets are only touched there.
 */
#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "xmbui.h"
#include "cheats.h"
#include "finder.h"
#include "utf8.h"

#ifdef ART_PAD_DEBUG
void art_debug(const char *fmt, ...);  /* main.c */
#define DEBUG(...) art_debug(__VA_ARGS__)
#else
#define DEBUG(...) do { } while (0)
#endif

#define ROWS            11
#define ITEM_ATTACH     0
#define ITEM_FILES      1               /* the cheat list in use: opens the file screen */
#define ITEM_CHEATS     2
/* the Finder tab's */
#define ITEM_NUMBER     0
#define ITEM_SIZE       1
#define ITEM_SEARCH     2
#define ITEM_NEW        3               /* forget the matches */
#define ITEM_MATCHES    4

/* Screens: one per tab (the same numbers), and the running game's cheat files
   (item 0 is the GUI's selection, art.txt; item i the file i - 1), which are
   part of the Cheats tab. */
enum { SCREEN_CHEATS = MENU_CHEATS, SCREEN_FINDER = MENU_FINDER, SCREEN_TROPHIES = MENU_TROPHIES, SCREEN_ABOUT = MENU_ABOUT,
       SCREEN_FILES = MENU_TABS, SCREENS };
static const char *const tab_name[MENU_TABS] = { "Cheats", "Finder", "Trophies", "About" };

/* Key repeat, when paf doesn't repeat key-down events itself. */
#define REPEAT_FIRST_MS 400
#define REPEAT_NEXT_MS  100
#define FOCUS_LOST_MS   500             /* close if the panel lost the focus this long */
#define HELD_MS         600             /* opened with a button: wait this long for its release */
#define HELD_AGAIN_MS   300             /* and this long after each repeat of it */
#define KEYS            0x40            /* paf keycodes kept track of */

#define SELECTED_MARK   "\xEF\xA2\xB3"   /* U+F8B3, marks the selected row */

#define CODES_PATH      "/dev_hdd0/tmp/art.txt"

typedef struct {
	char text[CHEAT_NAME_MAX * 2 + 16];     /* the names shown fit, in UTF-8 */
	char mark[4];                   /* the selection column */
	char tag[20];                   /* the right column: cheat state, IN USE, "n files", a number, a star */
	float r, g, b;
} row_t;

typedef struct {
	int tab;
	char status[200], footer[128];
	row_t rows[ROWS];
} view_t;

static const menu_ops_t *ops;
static int ready, is_open, sel, top;
static int screen, nfiles;
static struct { int sel, top; } saved[SCREENS];         /* the selection of the other screens */
static int trophies_asked;              /* load them: not just by passing through the tab */
static int opened_by_xmb;
static u32 find_number = 99;            /* the Finder's number and size (bytes) */
static int find_width = 4;
static struct {                         /* a number being typed on a row of the Finder */
	enum { EDIT_OFF, EDIT_NUMBER, EDIT_SET, EDIT_SAVE } what;
	int item, digit;                /* digit 0: the last one */
	u32 number;
} edit;
static int repeat_key, paf_repeats, focused;
static u64 opened_at;
static u64 ignored[KEYS];               /* a button that opened the menu, ignored until then (0: no) */
static u64 repeat_at, focus_lost_at;
static u8 key_down[KEYS];

/* Key events, from paf's UI thread (key_event) to the plugin thread
   (menu_poll): a single-producer, single-consumer ring. */
#define RING 64
static volatile struct { u8 code, down; u32 w8, w12; } ring[RING];
static volatile u32 ring_head, ring_tail;

static void key_event(int code, int down, u32 w8, u32 w12)      /* UI thread */
{
	u32 h = ring_head;

	if (h - ring_tail >= RING)
		return;                                 /* full: drop */
	ring[h % RING].code = (u8)code;
	ring[h % RING].down = (u8)down;
	ring[h % RING].w8 = w8;
	ring[h % RING].w12 = w12;
	__asm__ volatile ("lwsync" ::: "memory");
	ring_head = h + 1;
}

static view_t view, drawn;              /* to draw / on screen */
static struct {
	u32 panel, tabs[MENU_TABS], tab_text[MENU_TABS], l1, r1, line, status, footer, rows[ROWS], marks[ROWS], tags[ROWS];
} w;

/* Rows: the selection arrow at the left edge, then the names; the state
   column ends at the right edge. */
#define ROW_LEFT        -420
#define NAME_LEFT       (ROW_LEFT + 36)
#define ROW_RIGHT       420
#define TAB_WIDTH       184             /* the tabs, between the L1 and R1 glyphs */
#define TAB_X(i)        (((i) * 2 - (MENU_TABS - 1)) * (TAB_WIDTH + 4) / 2)
#define NAME_SHOWN      52              /* characters of a name before "..." */
#define LABEL_SHOWN     44              /* the same for file names (wider: capitals, digits) */

static const char *const state_tag[] = { "OFF", "ON", "CONST" };   /* CHEAT_ONCE shows as ON */

static int item_count(void)
{
	const tm_mailbox_t *t;

	if (screen == SCREEN_FILES)
		return 1 + nfiles;
	if (screen == SCREEN_TROPHIES)
		return (t = ops->trophies()) && t->count ? (int)t->count : 1;
	if (screen == SCREEN_ABOUT)
		return 1;                       /* nothing to select */
	if (screen == SCREEN_FINDER)
		return ops->game_running() ? ITEM_MATCHES + finder_shown() : 1;
	return ITEM_CHEATS + cheats_count();
}

static void set_row(row_t *r, float red, float green, float blue, const char *text)
{
	snprintf(r->text, sizeof(r->text), "%s", text);
	r->r = red;
	r->g = green;
	r->b = blue;
}

static void select_row(row_t *r)
{
	snprintf(r->mark, sizeof(r->mark), "%s", SELECTED_MARK);
	r->r = 1;
	r->g = r->g > 0.9f ? 0.85f : r->g;
	r->b = 0.35f;
}

static void set_name(row_t *r, const char *name, int len, int max)
{
	if (utf8_fit(name, len, max) < len)
		snprintf(r->text, sizeof(r->text), "%.*s...", utf8_fit(name, len, max - 3), name);
	else
		snprintf(r->text, sizeof(r->text), "%.*s", len, name);
}

/* The footer's shortcut: START attaches, SELECT detaches (only the one that
   applies now; none without a game). */
static const char *shortcut(void)
{
	if (ops->attached())
		return "   " GLYPH_SELECT " detach";
	if (ops->game_running())
		return "   " GLYPH_START " attach";
	return "";
}

static void build_files_view(void)
{
	int i, n = item_count(), in_use = ops->source() + 1;

	snprintf(view.footer, sizeof(view.footer), GLYPH_UP GLYPH_DOWN " select   " GLYPH_CROSS " load%s   " GLYPH_CIRCLE " back", shortcut());
	for (i = 0; i < ROWS; i++) {
		int item = top + i;
		row_t *r = &view.rows[i];

		if (item >= n)
			break;
		if (item == 0) {
			set_row(r, 1, 1, 1, "GUI selection (" CODES_PATH ")");
		} else {
			const char *label = ops->file_label(item - 1);

			set_row(r, 1, 1, 1, "");
			set_name(r, label, strlen(label), LABEL_SHOWN);
		}
		if (item == in_use) {
			snprintf(r->tag, sizeof(r->tag), "IN USE");
			r->r = 0.55f; r->g = 1; r->b = 0.55f;
		}
		if (item == sel)
			select_row(r);
	}
}

/* The Trophies and Finder screens' own line (a confirmation, a description,
   a result) instead of the status, until the selection moves. */
static int confirm = -1;                /* the trophy a second Cross unlocks */
static char note[200];

static void clear_note(void)
{
	confirm = -1;
	note[0] = 0;
}

/* text into note, cut (on a UTF-8 boundary) to fit the line. */
#define NOTE_SHOWN      90
static void set_note(const char *text)
{
	int n = strlen(text);

	if (utf8_fit(text, n, NOTE_SHOWN) == n) {
		snprintf(note, sizeof(note), "%s", text);
		return;
	}
	snprintf(note, sizeof(note), "%.*s...", utf8_fit(text, n, NOTE_SHOWN - 3), text);
}

static const char *grade_glyph(int grade)
{
	switch (grade) {
	case 1: return GLYPH_PLATINUM;
	case 2: return GLYPH_GOLD;
	case 3: return GLYPH_SILVER;
	case 4: return GLYPH_BRONZE;
	}
	return " ";
}

/* The running game's trophies: a grade icon and the name; unlocked ones
   bright with a star on the right, locked ones dim.  They are read (which
   loads a module into the game) when the user asks: Cross, or the XMB's item. */
static void build_trophies_view(void)
{
	const tm_mailbox_t *t = ops->trophies();
	int i, n = item_count();

	if (!ops->game_running()) {
		trophies_asked = 0;
		set_row(&view.rows[0], 0.55f, 0.55f, 0.55f, "No game running");
		snprintf(view.footer, sizeof(view.footer), GLYPH_CIRCLE " close");
		return;
	}
	if (!t && !trophies_asked) {
		set_row(&view.rows[0], 1, 1, 1, "Load this game's trophies");
		select_row(&view.rows[0]);
		snprintf(view.footer, sizeof(view.footer), GLYPH_CROSS " load   " GLYPH_CIRCLE " close");
		return;
	}
	snprintf(view.status, sizeof(view.status), "%s", note[0] ? note : ops->trophies_status());
	snprintf(view.footer, sizeof(view.footer), GLYPH_UP GLYPH_DOWN " select   " GLYPH_CROSS " unlock   "
		 GLYPH_TRIANGLE " details   " GLYPH_CIRCLE " close");
	for (i = 0; i < ROWS; i++) {
		int item = top + i;
		row_t *r = &view.rows[i];
		const tm_trophy_t *tr;
		char text[TM_NAME + 16];

		if (item >= n)
			break;
		if (!t || !t->count) {
			if (item == 0)
				set_row(r, 0.55f, 0.55f, 0.55f, t ? "(this game has no trophies)" : "(waiting for the game's trophies)");
			continue;
		}
		tr = &t->trophy[item];
		snprintf(text, sizeof(text), "%s  %s", grade_glyph(tr->grade),
			 tr->info_ok && tr->name[0] ? tr->name : "(hidden trophy)");
		if (tr->unlocked) {
			set_row(r, 1, 1, 1, "");
			snprintf(r->tag, sizeof(r->tag), GLYPH_STAR);
		} else {
			set_row(r, 0.55f, 0.55f, 0.55f, "");
		}
		set_name(r, text, strlen(text), NAME_SHOWN + 4);
		if (item == sel)
			select_row(r);
	}
}

/* The largest number of the finder's size, and its digits. */
static u32 number_max(void)
{
	return find_width == 4 ? 0xFFFFFFFFu : (1u << (find_width * 8)) - 1;
}

static int number_digits(void)
{
	return find_width == 4 ? 10 : find_width == 2 ? 5 : 3;
}

/* The number being typed, with the digit that changes in brackets: "00[9]9" */
static void edit_text(char *text, int size)
{
	char digits[16];
	int n = number_digits(), at = n - 1 - edit.digit;

	snprintf(digits, sizeof(digits), "%0*u", n, (unsigned)edit.number);
	snprintf(text, size, "%.*s[%c]%s", at, digits, digits[at], digits + at + 1);
}

/* The cheat finder: the number, its size, search, then the matches with what
   the game has there now. */
static void build_finder_view(void)
{
	int i, n = item_count(), busy = finder_busy(), count = finder_count();

	if (!ops->game_running()) {
		set_row(&view.rows[0], 0.55f, 0.55f, 0.55f, "No game running");
		snprintf(view.footer, sizeof(view.footer), GLYPH_CIRCLE " close");
		return;
	}
	snprintf(view.status, sizeof(view.status), "%s", note[0] ? note : finder_status());
	if (edit.what)
		snprintf(view.footer, sizeof(view.footer), GLYPH_LEFT GLYPH_RIGHT " digit   " GLYPH_UP GLYPH_DOWN " change   "
			 GLYPH_CROSS " %s   " GLYPH_CIRCLE " cancel",
			 edit.what == EDIT_SET ? "write" : edit.what == EDIT_SAVE ? "save as a cheat" : "ok");
	else if (sel >= ITEM_MATCHES)
		snprintf(view.footer, sizeof(view.footer), GLYPH_UP GLYPH_DOWN " select   " GLYPH_CROSS " change it in the game   "
			 GLYPH_TRIANGLE " save as a cheat   " GLYPH_CIRCLE " close");
	else if (sel == ITEM_NUMBER)
		snprintf(view.footer, sizeof(view.footer), GLYPH_UP GLYPH_DOWN " select   " GLYPH_CROSS " type   "
			 GLYPH_LEFT GLYPH_RIGHT " one less, one more   " GLYPH_CIRCLE " close");
	else
		snprintf(view.footer, sizeof(view.footer), GLYPH_UP GLYPH_DOWN " select   " GLYPH_CROSS " %s   " GLYPH_CIRCLE " close",
			 sel == ITEM_SIZE ? "change" : "ok");
	for (i = 0; i < ROWS; i++) {
		int item = top + i;
		row_t *r = &view.rows[i];
		float g = 1;
		u32 v;

		if (item >= n)
			break;
		switch (item) {
		case ITEM_NUMBER:
			set_row(r, 1, 1, 1, "Number to find");
			snprintf(r->tag, sizeof(r->tag), "%u", (unsigned)find_number);
			break;
		case ITEM_SIZE:
			g = busy || count >= 0 ? 0.55f : 1;     /* the matches have their size */
			set_row(r, g, g, g, "Size");
			snprintf(r->tag, sizeof(r->tag), "%d byte%s", find_width, find_width == 1 ? "" : "s");
			break;
		case ITEM_SEARCH:
			g = busy ? 0.55f : 1;
			set_row(r, g, g, g, count < 0 ? "Search" : "Search in the matches");
			break;
		case ITEM_NEW:
			g = busy || count >= 0 ? 1 : 0.55f;
			set_row(r, g, g, g, busy ? "Cancel" : "New search");
			break;
		default:
			set_row(r, 0.8f, 0.9f, 1, "");
			snprintf(r->text, sizeof(r->text), "%08X", (unsigned)finder_address(item - ITEM_MATCHES));
			if (finder_value(item - ITEM_MATCHES, &v) == 0)
				snprintf(r->tag, sizeof(r->tag), "%u", (unsigned)v);
			else
				snprintf(r->tag, sizeof(r->tag), "?");
			break;
		}
		if (edit.what && item == edit.item)
			edit_text(r->tag, sizeof(r->tag));
		if (item == sel)
			select_row(r);
	}
}

static void build_about_view(void)
{
	static const char *const lines[] = {
		"",
		"Cheats and trophies for the running game",
		"",
		"Original Artemis plugin: Dnawrkshp",
		"PSL1GHT plugin and menu: Bucanero",
		"License: GPL-3.0-or-later",
		"",
		"github.com/bucanero/ArtemisPS3",
	};
	unsigned i;

	set_row(&view.rows[0], 1, 1, 1, "Artemis " GLYPH_PS3_LOGO);
	set_row(&view.rows[1], 1, 0.85f, 0.35f, ops->version);
	for (i = 0; i < sizeof(lines) / sizeof(lines[0]); i++)
		set_row(&view.rows[2 + i], 0.8f, 0.8f, 0.8f, lines[i]);
	snprintf(view.footer, sizeof(view.footer), GLYPH_CIRCLE " close");
}

static void build_view(void)
{
	int i, n = item_count();

	memset(&view, 0, sizeof(view));
	view.tab = screen == SCREEN_FILES ? MENU_CHEATS : screen;
	snprintf(view.status, sizeof(view.status), "%s", ops->status());
	if (screen == SCREEN_FILES) {
		build_files_view();
		return;
	}
	if (screen == SCREEN_FINDER) {
		build_finder_view();
		return;
	}
	if (screen == SCREEN_TROPHIES) {
		build_trophies_view();
		return;
	}
	if (screen == SCREEN_ABOUT) {
		build_about_view();
		return;
	}
	snprintf(view.footer, sizeof(view.footer), GLYPH_UP GLYPH_DOWN " select   " GLYPH_CROSS " change   " GLYPH_LEFT GLYPH_RIGHT " state%s   " GLYPH_CIRCLE " close", shortcut());

	for (i = 0; i < ROWS; i++) {
		int item = top + i;
		row_t *r = &view.rows[i];

		if (item == ITEM_ATTACH) {
			if (ops->attached())
				set_row(r, 1, 1, 1, "Detach from the game");
			else if (ops->game_running())
				set_row(r, 1, 1, 1, "Attach to the game");
			else
				set_row(r, 0.55f, 0.55f, 0.55f, "Attach (no game running)");
		} else if (item == ITEM_FILES) {
			int src = ops->source();
			char text[sizeof(r->text)];

			if (src < 0)
				snprintf(text, sizeof(text), "Source: GUI selection");
			else
				snprintf(text, sizeof(text), "Source: %s", ops->file_label(src));
			if (nfiles > 0) {
				set_row(r, 1, 1, 1, "");
				snprintf(r->tag, sizeof(r->tag), "%d file%s", nfiles, nfiles == 1 ? "" : "s");
			} else {
				set_row(r, 0.55f, 0.55f, 0.55f, "");
			}
			set_name(r, text, strlen(text), LABEL_SHOWN);
		} else if (item < n) {
			cheat_t *c = cheats_get(item - ITEM_CHEATS);
			float g = c->state == CHEAT_OFF ? 0.55f : 1;

			if (c->state == CHEAT_CONST)
				set_row(r, 0.55f, 1, 0.55f, "");
			else
				set_row(r, g, g, g, "");
			set_name(r, c->list, c->name_len, NAME_SHOWN);
			snprintf(r->tag, sizeof(r->tag), "%s", state_tag[c->state]);
		} else if (item == ITEM_CHEATS && !cheats_count()) {
			set_row(r, 0.55f, 0.55f, 0.55f, ops->source() < 0 ? "(no cheats in " CODES_PATH ")" : "(no cheats in this file)");
		}
		if (item == sel)
			select_row(r);
	}
}

/* --- UI thread ---------------------------------------------------------- */

static void ui_update(void *unused)
{
	int i;

	for (i = 0; i < MENU_TABS; i++) {
		int on = i == view.tab;
		float c = on ? 1 : 0.7f;

		xw_set_color(w.tabs[i], on ? 0.09f : 0.17f, on ? 0.37f : 0.17f, on ? 0.65f : 0.21f, 1);
		xw_set_color(w.tab_text[i], c, c, c, 1);
	}
	xw_set_text(w.status, view.status);
	xw_set_text(w.footer, view.footer);
	for (i = 0; i < ROWS; i++) {
		xw_set_text(w.rows[i], view.rows[i].text);
		xw_set_color(w.rows[i], view.rows[i].r, view.rows[i].g, view.rows[i].b, 1);
		xw_set_text(w.marks[i], view.rows[i].mark);
		xw_set_color(w.marks[i], view.rows[i].r, view.rows[i].g, view.rows[i].b, 1);
		xw_set_text(w.tags[i], view.rows[i].tag);
		xw_set_color(w.tags[i], view.rows[i].r, view.rows[i].g, view.rows[i].b, 1);
	}
}

static void ui_create(void *unused)
{
	int i;

	if (xw_begin(ops->game_running()) != 0)
		return;
	w.panel = xw_plane(0, 0, 900, 580, 0.03f, 0.03f, 0.07f, 0.90f);
	if (!w.panel)
		return;
	for (i = 0; i < MENU_TABS; i++)
		w.tabs[i] = xw_plane(TAB_X(i), 254, TAB_WIDTH, 44, 0, 0, 0, 1);
	w.line = xw_plane(0, 231, ROW_RIGHT - ROW_LEFT, 3, 0.09f, 0.37f, 0.65f, 1);
	for (i = 0; i < MENU_TABS; i++) {
		w.tab_text[i] = xw_text(TAB_X(i), 254, XW_CENTER, 28);
		xw_set_text(w.tab_text[i], tab_name[i]);
	}
	w.l1 = xw_text(ROW_LEFT, 254, XW_LEFT, 28);
	w.r1 = xw_text(ROW_RIGHT, 254, XW_RIGHT, 28);
	xw_set_text(w.l1, GLYPH_L1);
	xw_set_text(w.r1, GLYPH_R1);
	w.status = xw_text(ROW_LEFT, 206, XW_LEFT, 24);
	xw_set_color(w.status, 0.6f, 0.8f, 1, 1);
	for (i = 0; i < ROWS; i++) {
		w.marks[i] = xw_text(ROW_LEFT, 165 - i * 37, XW_LEFT, 28);
		w.rows[i] = xw_text(NAME_LEFT, 165 - i * 37, XW_LEFT, 28);
		w.tags[i] = xw_text(ROW_RIGHT, 165 - i * 37, XW_RIGHT, 28);
	}
	w.footer = xw_text(ROW_LEFT, -262, XW_LEFT, 22);
	xw_set_color(w.footer, 0.6f, 0.6f, 0.6f, 1);
	ui_update(NULL);
	focused = xw_take_focus(w.panel, key_event) == 0;
}

static void ui_destroy(void *unused)
{
	int i;

	if (focused)
		xw_return_focus();
	focused = 0;
	xw_destroy(w.footer);
	for (i = ROWS - 1; i >= 0; i--) {
		xw_destroy(w.tags[i]);
		xw_destroy(w.rows[i]);
		xw_destroy(w.marks[i]);
	}
	xw_destroy(w.status);
	xw_destroy(w.r1);
	xw_destroy(w.l1);
	for (i = MENU_TABS - 1; i >= 0; i--)
		xw_destroy(w.tab_text[i]);
	xw_destroy(w.line);
	for (i = MENU_TABS - 1; i >= 0; i--)
		xw_destroy(w.tabs[i]);
	xw_destroy(w.panel);
	memset(&w, 0, sizeof(w));
}

/* --- plugin thread ------------------------------------------------------- */

static void show_screen(int s);

int menu_init(const menu_ops_t *o)
{
	ops = o;
	ready = 1;
	return 0;
}

int menu_is_open(void) { return is_open; }

int menu_open(int tab, int from_xmb)
{
	if (!ready || is_open)
		return is_open ? 0 : -1;
	saved[screen].sel = sel;
	saved[screen].top = top;
	saved[SCREEN_TROPHIES].sel = saved[SCREEN_TROPHIES].top = 0;
#ifdef ART_MENU_AUTO
	saved[SCREEN_CHEATS].sel = saved[SCREEN_CHEATS].top = 0;        /* the test script starts at the top */
#endif
	nfiles = ops->files();
	trophies_asked = tab == MENU_TROPHIES;
	show_screen(tab);
	build_view();
	ring_tail = ring_head;
	memset(key_down, 0, sizeof(key_down));
	repeat_key = 0;
	focus_lost_at = 0;
	memset(ignored, 0, sizeof(ignored));
	opened_by_xmb = from_xmb;       /* menu_poll sets what it ignores */
	opened_at = 0;
	if (xmbui_run(ui_create, NULL) != 0 || !w.panel || !focused) {
		xmbui_run(ui_destroy, NULL);            /* no input: don't stay open */
		return -1;
	}
	drawn = view;
	is_open = 1;
	return 0;
}

void menu_close(void)
{
	if (!is_open)
		return;
	xmbui_run(ui_destroy, NULL);
	is_open = 0;
}

void menu_refresh(void)
{
	if (!is_open)
		return;
	if (sel >= item_count()) {
		sel = item_count() - 1;
		edit.what = EDIT_OFF;
	}
	if (top > sel)
		top = sel;
	build_view();
	if (memcmp(&view, &drawn, sizeof(view)) == 0)
		return;
	if (xmbui_run(ui_update, NULL) == 0)
		drawn = view;
}

static void move(int delta)
{
	int n = item_count();

	clear_note();
	sel += delta;
	if (sel < 0)
		sel = n - 1;            /* wrap */
	if (sel >= n)
		sel = 0;
	if (sel < top)
		top = sel;
	if (sel >= top + ROWS)
		top = sel - ROWS + 1;
}

static void set_state(int item, int state)
{
	cheat_t *c = cheats_get(item - ITEM_CHEATS);

	if (!c || state < CHEAT_OFF || state > CHEAT_CONST || state == c->state)
		return;
	c->state = state;
	ops->cheat_changed(item - ITEM_CHEATS);
}

static void show_screen(int s)
{
	if (s != screen) {
		saved[screen].sel = sel;
		saved[screen].top = top;
	}
	screen = s;
	edit.what = EDIT_OFF;
	sel = saved[s].sel;
	top = saved[s].top;
	clear_note();
	if (s == SCREEN_FILES) {
		nfiles = ops->files();
		sel = ops->source() + 1;        /* the list in use */
		top = sel >= ROWS ? sel - ROWS + 1 : 0;
	} else if (s == SCREEN_TROPHIES && ops->game_running() && (trophies_asked || ops->trophies())) {
		trophies_asked = 1;
		ops->trophies_open();           /* finds or loads the agent, reads the states again */
	}
	if (sel >= item_count())
		sel = top = 0;
}

/* L1/R1: the next tab, around the ends. */
static void change_tab(int delta)
{
	int tab = screen == SCREEN_FILES ? MENU_CHEATS : screen;

	if (screen == SCREEN_FILES)
		show_screen(SCREEN_CHEATS);
	show_screen((tab + delta + MENU_TABS) % MENU_TABS);
}

/* --- the Finder tab ------------------------------------------------------- */

static void edit_start(int what, u32 number)
{
	clear_note();
	edit.what = what;
	edit.item = sel;
	edit.digit = 0;
	edit.number = number;
}

/* Up/Down on a digit: 0 to 9 and around, as far as the size allows. */
static void edit_change(int delta)
{
	u32 unit = 1;
	int i, digit;
	u64 rest;

	for (i = 0; i < edit.digit; i++)
		unit *= 10;
	digit = edit.number / unit % 10;
	rest = edit.number - digit * unit;
	do
		digit = (digit + delta + 10) % 10;
	while (rest + (u64)digit * unit > number_max());
	edit.number = rest + digit * unit;
}

static void edit_done(void)
{
	int what = edit.what, i = edit.item - ITEM_MATCHES;
	char text[80];

	edit.what = EDIT_OFF;
	if (what == EDIT_NUMBER) {
		find_number = edit.number;
		sel = ITEM_SEARCH;
	} else if (what == EDIT_SET) {
		if (finder_set(i, edit.number) == 0)
			snprintf(text, sizeof(text), "Written: see if it changed in the game");
		else
			snprintf(text, sizeof(text), "The game's memory can't be written there");
		set_note(text);
	} else if (what == EDIT_SAVE) {
		if (ops->find_save(i, edit.number) == 0)
			snprintf(text, sizeof(text), "Saved: pick the \"(found)\" file in Cheats, Source");
		else
			snprintf(text, sizeof(text), "The cheat can't be saved");
		set_note(text);
		nfiles = ops->files();
	}
}

static void change_size(int delta)
{
	static const u8 widths[] = { 4, 2, 1 };
	int i = find_width == 4 ? 0 : find_width == 2 ? 1 : 2;

	if (finder_busy() || finder_count() >= 0) {
		set_note("The matches have this size: pick New search to change it");
		return;
	}
	find_width = widths[(i + delta + 3) % 3];
	if (find_number > number_max())
		find_number = number_max();
}

static void finder_cross(void)
{
	u32 v;

	if (!ops->game_running())
		return;
	if (edit.what) {
		edit_done();
		return;
	}
	clear_note();
	switch (sel) {
	case ITEM_NUMBER:
		edit_start(EDIT_NUMBER, find_number);
		break;
	case ITEM_SIZE:
		change_size(1);
		break;
	case ITEM_SEARCH:
		if (!finder_busy() && ops->find(find_number, find_width) == 0)
			sel = ITEM_NUMBER;      /* what changes for the next search */
		break;
	case ITEM_NEW:
		finder_reset();
		break;
	default:
		if (finder_value(sel - ITEM_MATCHES, &v) == 0)
			edit_start(EDIT_SET, v);
		break;
	}
}

static void finder_left_right(int delta)
{
	if (!ops->game_running())
		return;
	if (edit.what) {
		edit.digit = (edit.digit - delta + number_digits()) % number_digits();
	} else if (sel == ITEM_NUMBER) {
		if (delta < 0 ? find_number > 0 : find_number < number_max())
			find_number += delta;
	} else if (sel == ITEM_SIZE) {
		change_size(delta);
	}
}

/* Triangle on a match: save it, with the number to write. */
static void finder_triangle(void)
{
	u32 v;

	if (!edit.what && sel >= ITEM_MATCHES && finder_value(sel - ITEM_MATCHES, &v) == 0)
		edit_start(EDIT_SAVE, v);
}

/* Up/Down: the selection, or the digit being changed. */
static void up_down(int delta)
{
	if (edit.what)
		edit_change(-delta);
	else
		move(delta);
}

/* Cross on a trophy: the first press asks, the second unlocks. */
static void trophy_cross(void)
{
	const tm_mailbox_t *t = ops->trophies();
	const tm_trophy_t *tr;
	char text[200];

	if (!t || sel < 0 || (u32)sel >= t->count)
		return;
	tr = &t->trophy[sel];
	if (t->state != TM_READY || !t->states_seq) {
		set_note("Wait for the trophies' states");
		return;
	}
	if (tr->unlocked) {
		set_note("Already unlocked");
		return;
	}
	if (tr->grade == 1) {
		set_note("The platinum comes with the last trophy");
		return;
	}
	if (confirm != sel) {
		confirm = sel;
		snprintf(text, sizeof(text), GLYPH_CROSS " again to unlock: %s", tr->name[0] ? tr->name : "(hidden trophy)");
		set_note(text);
		return;
	}
	clear_note();
	if (ops->trophy_unlock(sel) != 0)
		set_note("Can't unlock now (another one on its way?)");
}

/* Triangle on a trophy: its description. */
static void trophy_triangle(void)
{
	const tm_mailbox_t *t = ops->trophies();
	const char *d;

	if (!t || sel < 0 || (u32)sel >= t->count)
		return;
	confirm = -1;
	d = ops->trophy_describe(sel);
	set_note(d && d[0] ? d : "(no description)");
}

static void activate(void)
{
	if (screen == SCREEN_FILES) {
		int n = ops->load(sel - 1);     /* item 0: art.txt (-1) */

		show_screen(SCREEN_CHEATS);
		sel = n > 0 ? ITEM_CHEATS : ITEM_FILES;
		top = 0;
		return;
	}
	if (screen == SCREEN_FINDER) {
		finder_cross();
		return;
	}
	if (screen == SCREEN_TROPHIES) {
		if (ops->trophies()) {
			trophy_cross();
		} else if (ops->game_running()) {
			trophies_asked = 1;
			ops->trophies_open();
		}
		return;
	}
	if (screen == SCREEN_ABOUT)
		return;
	if (sel == ITEM_FILES) {
		show_screen(SCREEN_FILES);
		return;
	}
	if (sel == ITEM_ATTACH) {
		if (ops->attached())
			ops->detach();
		else
			ops->attach();
	} else if (sel >= ITEM_CHEATS) {
		cheat_t *c = cheats_get(sel - ITEM_CHEATS);

		if (c)
			set_state(sel, (c->state + 1) % 3);
	}
}

/* One key event.  Returns 0 if the menu closed. */
static int key(int code, int down, u64 now_ms)
{
	int again = code < KEYS && key_down[code] && down;     /* paf's own repeat */

	if (code < KEYS && ignored[code]) {
		if (!down || now_ms > ignored[code]) {
			ignored[code] = 0;              /* released, or a new press */
		} else {
			ignored[code] = now_ms + HELD_AGAIN_MS;
			return 1;
		}
	}
	if (code < KEYS)
		key_down[code] = (u8)down;
	DEBUG("key %02x %s%s\n", code, down ? "down" : "up", again ? " (repeat)" : "");
	if (!down) {
		if (code == repeat_key)
			repeat_key = 0;
		return 1;
	}
	if (again)
		paf_repeats = 1;
	switch (code) {
	case XW_KEY_CIRCLE:
		if (!again && screen == SCREEN_FILES) {
			show_screen(SCREEN_CHEATS);     /* back */
		} else if (!again && edit.what) {
			edit.what = EDIT_OFF;           /* cancel */
		} else if (!again) {
			menu_close();
			return 0;
		}
		break;
	case XW_KEY_L1:
	case XW_KEY_R1:
		if (!again) {
			change_tab(code == XW_KEY_L1 ? -1 : 1);
			repeat_key = 0;
		}
		break;
	case XW_KEY_UP:
	case XW_KEY_DOWN:
		up_down(code == XW_KEY_UP ? -1 : 1);
		DEBUG("move -> %d\n", sel);
		repeat_key = code;
		repeat_at = now_ms + REPEAT_FIRST_MS;
		break;
	case XW_KEY_CROSS:
		if (!again)
			activate();
		break;
	case XW_KEY_TRIANGLE:
		if (!again && screen == SCREEN_TROPHIES)
			trophy_triangle();
		else if (!again && screen == SCREEN_FINDER)
			finder_triangle();
		break;
	case XW_KEY_START:                      /* shortcuts, as in the original plugin */
		if (!again && !edit.what && !ops->attached() && ops->game_running())
			ops->attach();
		break;
	case XW_KEY_SELECT:
		if (!again && !edit.what && ops->attached())
			ops->detach();
		break;
	case XW_KEY_LEFT:
	case XW_KEY_RIGHT:
		if (!again && screen == SCREEN_CHEATS && sel >= ITEM_CHEATS) {
			cheat_t *c = cheats_get(sel - ITEM_CHEATS);

			if (c)
				set_state(sel, c->state + (code == XW_KEY_RIGHT ? 1 : -1));
		} else if (!again && screen == SCREEN_FINDER) {
			finder_left_right(code == XW_KEY_RIGHT ? 1 : -1);
		}
		break;
	}
	return 1;
}

void menu_poll(u64 now_ms)
{
	if (!is_open)
		return;
	if (!opened_at) {
		opened_at = now_ms;
		if (opened_by_xmb)
			ignored[XW_KEY_CROSS] = now_ms + HELD_MS;
		else
			ignored[XW_KEY_L1] = ignored[XW_KEY_R1] = now_ms + HELD_MS;
	}
	while (ring_tail != ring_head) {
		int code, down;

		__asm__ volatile ("lwsync" ::: "memory");
		code = ring[ring_tail % RING].code;
		down = ring[ring_tail % RING].down;
		DEBUG("event words %08x %08x\n", (unsigned)ring[ring_tail % RING].w8, (unsigned)ring[ring_tail % RING].w12);
		ring_tail++;
		if (!key(code, down, now_ms))
			return;
	}
	/* our own key repeat, unless paf repeats key-down itself */
	if (!paf_repeats && repeat_key && key_down[repeat_key] && now_ms >= repeat_at) {
		up_down(repeat_key == XW_KEY_UP ? -1 : 1);
		DEBUG("move (repeat) -> %d\n", sel);
		repeat_at = now_ms + REPEAT_NEXT_MS;
	}
	/* the panel lost the focus (PS button, the XMB took it back): close */
	if (xw_focused() != w.panel) {
		if (!focus_lost_at)
			focus_lost_at = now_ms;
		else if (now_ms - focus_lost_at > FOCUS_LOST_MS) {
			DEBUG("focus lost (now 0x%08x)\n", (unsigned)xw_focused());
			focused = 0;                    /* don't give it back: someone took it */
			menu_close();
		}
	} else {
		focus_lost_at = 0;
	}
}

#if defined(ART_MENU_AUTO) || defined(ART_XMB_AUTO)
void menu_inject_key(int code, int down)
{
	key_event(code, down, 0, 0);
}

void menu_dump(void (*log)(const char *fmt, ...))
{
	int i;

	if (!is_open)
		return;
	log("[menu] tab %s | %s\n", tab_name[drawn.tab], drawn.status);
	for (i = 0; i < ROWS; i++)
		if (drawn.rows[i].text[0])
			log("[menu] %s %s | %s\n", drawn.rows[i].mark[0] ? ">" : " ", drawn.rows[i].text, drawn.rows[i].tag);
}
#endif
