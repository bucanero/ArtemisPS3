/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * xmbui: drawing with the XMB's own widgets (paf) from a VSH plugin.
 * See PAF-NOTES.md for how paf works and what is checked.
 *
 * Threads: xmbui_init and xmbui_run are for the plugin's own thread.
 * Widget functions (xw_*) may only run on paf's UI thread: call them from a
 * function passed to xmbui_run.
 */
#ifndef XMBUI_H
#define XMBUI_H

#include <ppu-types.h>

typedef void (*xmbui_log_fn)(const char *line);

/* Find paf's UI call queue (and set the log).  Returns 0 or -1. */
int xmbui_init(xmbui_log_fn log);

/* Run fn(arg) on paf's UI thread at its next frame and wait for it (up to
   3 s).  Returns 0, or -1 if it didn't run. */
int xmbui_run(void (*fn)(void *arg), void *arg);

/* Mute / unmute the XMB's handling of the pad (nested). */
#ifdef XMBUI_NOTIFY_ICON
/* A notification with one of system_plugin's icons, e.g.
   "tex_notification_caution" (the plugin's own thread).  -1 if it couldn't
   be shown (then use vshNotify).  Kept for reference: the plugin uses the
   default notification. */
int xmbui_notify(const char *texture, const char *utf8);
#endif

void xmbui_input_lock(void);
void xmbui_input_unlock(void);

/* --- UI thread only ---------------------------------------------------- */

/* Coordinates are in a 1280x720 screen, origin at the centre, y up. */

/* Find the parent widget (system_plugin's page_notification) and the screen
   scale: the draw surface's on the home screen, 1 over a running game (the
   in-game XMB lays out in 720p units).  Returns 0, or -1 (nothing can be
   drawn). */
int xw_begin(int game_running);

/* A plain rectangle.  The first one also checks paf's layouts (vtable slots,
   widget fields, string layout); if they don't match, it is not created and
   no widget can be made.  Returns the widget, or 0. */
u32 xw_plane(float x, float y, float w, float h, float r, float g, float b, float a);

/* A line of text at x: XW_CENTER (centred on x), XW_LEFT (starts at x) or
   XW_RIGHT (ends at x); line height in pixels of the 720-line screen.
   Returns the widget, or 0. */
#define XW_CENTER       0
#define XW_LEFT         1
#define XW_RIGHT        2
u32 xw_text(float x, float y, int align, float height);

void xw_set_text(u32 widget, const char *utf8);
void xw_set_color(u32 widget, float r, float g, float b, float a);
void xw_destroy(u32 widget);

/* Input.  A key callback runs on the UI thread: keycode (paf's: see
   XW_KEY_*), down = 1 for key down (also paf's key repeat), 0 for key up.
   It must only record the key. */
typedef void (*xw_key_fn)(int keycode, int down, u32 word8, u32 word12);

/* Keycodes as paf delivers them to widgets (after its key assignment;
   measured in RPCS3 with FW 4.92).  Cross and Circle are paf's "enter" and
   "back": on consoles set to Circle-as-enter they are expected to swap. */
#define XW_KEY_UP       0x01
#define XW_KEY_DOWN     0x02
#define XW_KEY_LEFT     0x03
#define XW_KEY_RIGHT    0x04
#define XW_KEY_CROSS    0x1B    /* enter */
#define XW_KEY_CIRCLE   0x1C    /* back */
#define XW_KEY_TRIANGLE 0x1D
#define XW_KEY_SQUARE   0x1E
#define XW_KEY_L1       0x1F
#define XW_KEY_R1       0x20
#define XW_KEY_L2       0x21
#define XW_KEY_R2       0x22
#define XW_KEY_L3       0x23
#define XW_KEY_R3       0x24
#define XW_KEY_START    0x25
#define XW_KEY_SELECT   0x26

/* Give widget w (a rectangle from xw_plane) the XMB's input focus and send
   its key events to key.  The widget that had the focus is remembered.
   Returns 0, or -1 (nothing changed, or the focus restored). */
int xw_take_focus(u32 w, xw_key_fn key);

/* Give the focus back to the widget that had it (if it still exists). */
void xw_return_focus(void);

/* --- any thread ---------------------------------------------------------- */

/* The widget with the input focus now (0 if none). */
u32 xw_focused(void);

/* The running game's title ID (e.g. "BLUS30287") and name, from the XMB's
   game_plugin.  Returns 0, or -1 if there is none (no game, or game_plugin
   isn't loaded). */
int xw_game_info(char *title_id, int id_size, char *name, int name_size);

#endif
