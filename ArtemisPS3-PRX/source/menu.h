/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * The on-screen menu: tabs with the cheats and their state, the cheat finder,
 * the game's trophies and the plugin's version, drawn with the XMB's widgets (xmbui.h).  Called from the
 * plugin's thread only.  While open it has the XMB's input focus: paf sends
 * it key events, the pad isn't read.
 */
#ifndef MENU_H
#define MENU_H

#include <ppu-types.h>
#include "trophy_mailbox.h"

/* Sony's private-use glyphs for the pad buttons (UTF-8); paf text and XMB
   notifications draw them */
#define GLYPH_CIRCLE    "\xEF\xA2\x80"
#define GLYPH_CROSS     "\xEF\xA2\x81"
#define GLYPH_SQUARE    "\xEF\xA2\x82"
#define GLYPH_TRIANGLE  "\xEF\xA2\x83"
#define GLYPH_UP        "\xEF\xA2\x84"
#define GLYPH_DOWN      "\xEF\xA2\x85"
#define GLYPH_LEFT      "\xEF\xA2\x86"
#define GLYPH_RIGHT     "\xEF\xA2\x87"
#define GLYPH_L1        "\xEF\xA2\x88"
#define GLYPH_L2        "\xEF\xA2\x89"
#define GLYPH_L3        "\xEF\xA2\x8A"
#define GLYPH_R1        "\xEF\xA2\x8B"
#define GLYPH_R2        "\xEF\xA2\x8C"
#define GLYPH_R3        "\xEF\xA2\x8D"
#define GLYPH_SELECT    "\xEF\xA2\x8E"
#define GLYPH_START     "\xEF\xA2\x8F"
#define GLYPH_PS        "\xEF\xA2\x92"   /* the PS button */
#define GLYPH_PS3_LOGO  "\xEF\xA2\x97"   /* "PS3" logo */
#define GLYPH_BRONZE    "\xEF\xA2\xAC"   /* trophy grades (firmware 2.50+) */
#define GLYPH_SILVER    "\xEF\xA2\xAD"
#define GLYPH_GOLD      "\xEF\xA2\xAE"
#define GLYPH_PLATINUM  "\xEF\xA2\xAF"
#define GLYPH_STAR      "\xE2\x98\x85"   /* U+2605 black star: an unlocked trophy */
/* the full list: GLYPHS.md, pictures:
   https://www.psdevwiki.com/ps3/XMB_Fonts#imagefont.bin */

/* Pad bits: digital word 1 (button[2]) | digital word 2 (button[3]) << 8. */
#define PAD_SELECT      (1 << 0)
#define PAD_START       (1 << 3)
#define PAD_UP          (1 << 4)
#define PAD_RIGHT       (1 << 5)
#define PAD_DOWN        (1 << 6)
#define PAD_LEFT        (1 << 7)
#define PAD_L2          (0x01 << 8)
#define PAD_R2          (0x02 << 8)
#define PAD_L1          (0x04 << 8)
#define PAD_R1          (0x08 << 8)
#define PAD_TRIANGLE    (0x10 << 8)
#define PAD_CIRCLE      (0x20 << 8)
#define PAD_CROSS       (0x40 << 8)
#define PAD_SQUARE      (0x80 << 8)

/* What the menu asks the plugin to do, and what it shows. */
typedef struct {
	int  (*game_running)(void);
	int  (*attached)(void);
	void (*attach)(void);
	void (*detach)(void);
	void (*cheat_changed)(int index);       /* its state changed */
	const char *(*status)(void);            /* one line under the title */
	int  (*files)(void);                    /* cheat files for the running game */
	const char *(*file_label)(int i);
	int  (*load)(int i);                    /* load file i, or art.txt (-1): cheats, or -1 */
	int  (*source)(void);                   /* the list in use: -1 art.txt, else a file */
	/* the cheat finder (finder.h) */
	int  (*find)(u32 value, int width);     /* search the running game; 0, or -1 */
	int  (*find_save)(int i, u32 value);    /* match i as a cheat, in the game's file; 0, or -1 */
	/* the running game's trophies (trophies.h) */
	int  (*trophies_open)(void);            /* find or load the agent, or read the states
	                                           again; no game: warns, -1 */
	const tm_mailbox_t *(*trophies)(void);  /* the trophies once read, or NULL */
	const char *(*trophies_status)(void);   /* one line: the agent's state or the progress */
	int  (*trophy_unlock)(int i);           /* unlock trophy i; the result comes as a notification */
	const char *(*trophy_describe)(int i);  /* trophy i's description, or NULL */
	const char *version;
} menu_ops_t;

/* Returns 0, or -1 if the XMB's widgets can't be used (then the menu never
   opens). */
int menu_init(const menu_ops_t *ops);

/* Open the menu on a tab; the trophies are loaded, as the user chose them.
   from_xmb: by an XMB item, with Cross; else with L1+R1 (the buttons may still
   be held: ignored until released).  0, or -1 if it couldn't be shown. */
enum { MENU_CHEATS, MENU_FINDER, MENU_TROPHIES, MENU_ABOUT, MENU_TABS };
int menu_open(int tab, int from_xmb);
void menu_close(void);
int menu_is_open(void);

/* While the menu is open: handle the key events paf delivered to it (it has
   the XMB's input focus), key repeat, and close it if it lost the focus.
   Call often (every ~16 ms). */
void menu_poll(u64 now_ms);

#if defined(ART_MENU_AUTO) || defined(ART_XMB_AUTO)
/* Test builds: a key event as if from paf. */
void menu_inject_key(int code, int down);
/* What the menu shows, to the log. */
void menu_dump(void (*log)(const char *fmt, ...));
#endif

/* Redraw if something changed (states, attach, ...). */
void menu_refresh(void);

#endif
