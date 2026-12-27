/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/* Find a loaded module's import slots and swap them: no code is patched. */
#ifndef HOOK_H
#define HOOK_H

#include <ppu-types.h>

typedef struct {
	s32 id;
	u32 text, text_size;    /* segment 0: code, import/export records, strings */
	u32 data, data_size;    /* segment 1: writable data, import slots */
} module_t;

typedef struct {
	u32 slot;               /* address of the import slot, 0 when not hooked */
	u32 original;           /* the descriptor it held: call it with xmb_call() */
	u32 desc[2];            /* ours: { code, toc } */
} hook_t;

/* xmbcall.S: call through a 32-bit descriptor. */
u64 xmb_call(u32 desc32, u64 a1, u64 a2, u64 a3, u64 a4, u64 a5, u64 a6, u64 a7);

#define rd32(a) (*(volatile u32 *)(u64)(u32)(a))
#define wr32(a, v) (*(volatile u32 *)(u64)(u32)(a) = (u32)(v))
#define addr32(p) ((u32)(u64)(p))

/* The loaded module called `name' (its SYS_MODULE_INFO name); 0 if found. */
int module_find(const char *name, module_t *m);

/* Whether the module with this id is still loaded. */
int module_loaded(s32 id);

/* The address of m's import slot for function `fnid' of library `lib', or 0. */
u32 module_import_slot(const module_t *m, const char *lib, u32 fnid);

/* Whether the system has filled in an import slot of m: before that it points
 * into the module itself. */
int module_linked(const module_t *m, u32 slot);

/* Point a slot (an import slot or an interface table entry) at `fn'. */
int hook_slot(hook_t *h, u32 slot, const void *fn);
void unhook(hook_t *h);

#endif
