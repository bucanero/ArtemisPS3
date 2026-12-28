/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * xmbitems: an "Artemis" folder in the XMB's Game column, in the XMB and
 * during a game, with shortcuts to the menu's pages.  See xmbitems.c for how.
 *
 * Needs xmbui_init.  Everything here is for the plugin's own thread.
 */
#ifndef XMBITEMS_H
#define XMBITEMS_H

#include <ppu-types.h>
#include "xmbui.h"

enum { XMBITEM_CHEATS, XMBITEM_FINDER, XMBITEM_TROPHIES, XMBITEM_ABOUT };

void xmbitems_init(xmbui_log_fn log);

/* Call often: follows the XMB's modules as they come and go.  menu_open: the
   plugin's menu has the input focus, don't rebuild the column under it. */
void xmbitems_poll(u64 now_ms, int menu_open);

/* The item pressed since the last call (XMBITEM_*), or -1. */
int xmbitems_pressed(void);

/* Undo everything: before the plugin is unloaded. */
void xmbitems_remove(void);

#ifdef ART_XMB_AUTO
int xmbitems_ready(void);
void xmbitems_command(const char *cmd);
#endif

#endif
