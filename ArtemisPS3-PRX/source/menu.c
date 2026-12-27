/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The on-screen menu (menu.h).
 *
 *   Artemis PS3
 *   <status: attached / not attached / no game, cheat count>
 *   > Attach to the game          (or Detach from the game)
 *     Infinite Armor                                   CONST
 *     Max Score                                           ON
 *     Hit Anywhere                                       OFF
 *     ...                          (11 rows, scrolling)
 *
 * The cheats are what the GUI last wrote to art.txt: read when the menu
 * opens while not attached.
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

#ifdef ART_PAD_DEBUG
void art_debug(const char *fmt, ...);  /* main.c */
#define DEBUG(...) art_debug(__VA_ARGS__)
#else
#define DEBUG(...) do { } while (0)
#endif

#define ROWS            11
#define ITEM_ATTACH     0
#define ITEM_FILES      1               /* the cheat list in use: opens the file screen */
#define ITEM_TROPHIES   2               /* the running game's trophies: opens the trophy screen */
#define ITEM_CHEATS     3

/* Screens: the cheats, the running game's cheat files (item 0 is the GUI's
   selection, art.txt; item i the file i - 1), or its trophies. */
enum { SCREEN_CHEATS, SCREEN_FILES, SCREEN_TROPHIES };

/* Key repeat, when paf doesn't repeat key-down events itself. */
#define REPEAT_FIRST_MS 400
#define REPEAT_NEXT_MS  100
#define FOCUS_LOST_MS   500             /* close if the panel lost the focus this long */
#define CROSS_HELD_MS   600             /* opened with Cross: wait this long for its release */
#define CROSS_AGAIN_MS  300             /* and this long after each repeat of it */
#define KEYS            0x40            /* paf keycodes kept track of */

#define SELECTED_MARK   "\xEF\xA2\xB3"   /* U+F8B3, marks the selected row */

#define CODES_PATH      "/dev_hdd0/tmp/art.txt"

typedef struct {
	char text[CHEAT_NAME_MAX + 16];
	char mark[4];                   /* the selection column */
	char tag[8];                    /* the right column: cheat state, IN USE, "n files", "n/m", a star */
	float r, g, b;
} row_t;

typedef struct {
	char title[64], status[160], footer[128];
	row_t rows[ROWS];
} view_t;

static const menu_ops_t *ops;
static int ready, is_open, sel, top;
static int screen, nfiles, cheats_sel, cheats_top;
static int home_screen;                 /* the page it opened on: Circle there closes it */
static int repeat_key, paf_repeats, focused;
static u64 opened_at, cross_ignored;    /* Cross is ignored until then (0: no) */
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
	u32 panel, title, status, footer, rows[ROWS], marks[ROWS], tags[ROWS];
} w;

/* Rows: the selection arrow at the left edge, then the names; the state
   column ends at the right edge. */
#define ROW_LEFT        -420
#define NAME_LEFT       (ROW_LEFT + 36)
#define ROW_RIGHT       420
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
	if (len > max)
		snprintf(r->text, sizeof(r->text), "%.*s...", max - 3, name);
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

	snprintf(view.title, sizeof(view.title), "Artemis " GLYPH_PS3_LOGO "  cheat files");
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

/* The Trophies screen's own line (a confirmation, a description) instead of
   the agent's status, until the selection moves. */
static int confirm = -1;                /* the trophy a second Cross unlocks */
static char note[160];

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

	if (n <= NOTE_SHOWN) {
		snprintf(note, sizeof(note), "%s", text);
		return;
	}
	n = NOTE_SHOWN - 3;
	while (n > 0 && (text[n] & 0xC0) == 0x80)
		n--;
	snprintf(note, sizeof(note), "%.*s...", n, text);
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
   bright with a star on the right, locked ones dim. */
static void build_trophies_view(void)
{
	const tm_mailbox_t *t = ops->trophies();
	int i, n = item_count();

	snprintf(view.title, sizeof(view.title), "Artemis " GLYPH_PS3_LOGO "  trophies");
	snprintf(view.status, sizeof(view.status), "%s", note[0] ? note : ops->trophies_status());
	snprintf(view.footer, sizeof(view.footer), GLYPH_UP GLYPH_DOWN " select   " GLYPH_CROSS " unlock   "
		 GLYPH_TRIANGLE " details   " GLYPH_CIRCLE " %s", home_screen == SCREEN_TROPHIES ? "close" : "back");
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

static void build_view(void)
{
	int i, n = item_count();

	memset(&view, 0, sizeof(view));
	snprintf(view.status, sizeof(view.status), "%s", ops->status());
	if (screen == SCREEN_FILES) {
		build_files_view();
		return;
	}
	if (screen == SCREEN_TROPHIES) {
		build_trophies_view();
		return;
	}
	snprintf(view.title, sizeof(view.title), "Artemis " GLYPH_PS3_LOGO);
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
			char text[CHEAT_NAME_MAX + 16];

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
		} else if (item == ITEM_TROPHIES) {
			const tm_mailbox_t *t = ops->trophies();

			if (!ops->game_running()) {
				set_row(r, 0.55f, 0.55f, 0.55f, "Trophies (no game running)");
			} else {
				set_row(r, 1, 1, 1, "Trophies");
				if (t)
					snprintf(r->tag, sizeof(r->tag), "%u/%u", (unsigned)t->unlocked[0], (unsigned)t->total[0]);
			}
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

	xw_set_text(w.title, view.title);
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
	w.title = xw_text(ROW_LEFT, 250, XW_LEFT, 34);
	w.status = xw_text(ROW_LEFT, 212, XW_LEFT, 24);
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
	xw_destroy(w.title);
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

int menu_open(int page, int from_xmb)
{
	if (!ready || is_open)
		return is_open ? 0 : -1;
	if (screen != SCREEN_CHEATS) {          /* closed on another page: its selection */
		sel = cheats_sel;
		top = cheats_top;
	}
	screen = home_screen = SCREEN_CHEATS;
	clear_note();
	nfiles = ops->files();
	if (sel >= item_count())
		sel = top = 0;
	if (page == MENU_TROPHIES) {
		home_screen = SCREEN_TROPHIES;
		show_screen(SCREEN_TROPHIES);
	}
	build_view();
	ring_tail = ring_head;
	memset(key_down, 0, sizeof(key_down));
	repeat_key = 0;
	focus_lost_at = 0;
	cross_ignored = from_xmb;       /* menu_poll sets the time */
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
	if (sel >= item_count())
		sel = item_count() - 1;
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
	if (s == SCREEN_TROPHIES) {
		if (screen == SCREEN_CHEATS) {
			cheats_sel = sel;
			cheats_top = top;
		}
		screen = SCREEN_TROPHIES;
		sel = top = 0;
		clear_note();
		ops->trophies_open();           /* finds or loads the agent: may take a moment */
		return;
	}
	if (s == SCREEN_FILES) {
		cheats_sel = sel;
		cheats_top = top;
		nfiles = ops->files();
		screen = SCREEN_FILES;
		sel = ops->source() + 1;        /* the list in use */
		top = sel >= ROWS ? sel - ROWS + 1 : 0;
	} else {
		screen = SCREEN_CHEATS;
		sel = cheats_sel;
		top = cheats_top;
		if (sel >= item_count())
			sel = top = 0;
	}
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
	if (screen == SCREEN_TROPHIES) {
		trophy_cross();
		return;
	}
	if (sel == ITEM_FILES) {
		show_screen(SCREEN_FILES);
		return;
	}
	if (sel == ITEM_TROPHIES) {
		if (ops->game_running())
			show_screen(SCREEN_TROPHIES);
		else
			ops->trophies_open();   /* no game: it says so, as Attach does */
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

	if (code == XW_KEY_CROSS && cross_ignored) {
		if (!down || now_ms > cross_ignored) {
			cross_ignored = 0;              /* released, or a new press */
		} else {
			cross_ignored = now_ms + CROSS_AGAIN_MS;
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
		if (!again && screen != home_screen) {
			show_screen(SCREEN_CHEATS);     /* back */
		} else if (!again) {
			menu_close();
			return 0;
		}
		break;
	case XW_KEY_UP:
	case XW_KEY_DOWN:
		move(code == XW_KEY_UP ? -1 : 1);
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
		break;
	case XW_KEY_START:                      /* shortcuts, as in the original plugin */
		if (!again && !ops->attached() && ops->game_running())
			ops->attach();
		break;
	case XW_KEY_SELECT:
		if (!again && ops->attached())
			ops->detach();
		break;
	case XW_KEY_LEFT:
	case XW_KEY_RIGHT:
		if (!again && screen == SCREEN_CHEATS && sel >= ITEM_CHEATS) {
			cheat_t *c = cheats_get(sel - ITEM_CHEATS);

			if (c)
				set_state(sel, c->state + (code == XW_KEY_RIGHT ? 1 : -1));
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
		if (cross_ignored)
			cross_ignored = now_ms + CROSS_HELD_MS;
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
		move(repeat_key == XW_KEY_UP ? -1 : 1);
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
#endif
