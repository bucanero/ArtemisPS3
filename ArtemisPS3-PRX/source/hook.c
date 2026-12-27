/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
#include <string.h>
#include <sys/prx.h>
#include <sys/systime.h>
#include "hook.h"

#define MAX_MODULES 128

static s32 ids[MAX_MODULES];
static sysPrxSegmentInfo segs[8];
static char filename[SYS_PRX_MODULE_FILENAME_SIZE];

/* For the buffers above: the XMB's threads and ours look modules up. */
static volatile u32 busy;

static void lock(void)
{
	while (!__sync_bool_compare_and_swap(&busy, 0, 1))
		sysUsleep(100);
}

static void unlock(void)
{
	__sync_synchronize();
	busy = 0;
}

static int find(const char *name, module_t *m)
{
	sysPrxModuleList list;
	u32 i;

	memset(&list, 0, sizeof(list));
	list.size = sizeof(list);
	list.max = MAX_MODULES;
	list.idlist = addr32(ids);
	if (sysPrxGetModuleList(0, &list) < 0)
		return -1;

	for (i = 0; i < list.count && i < MAX_MODULES; i++) {
		sysPrxModuleInfo info;

		memset(&info, 0, sizeof(info));
		memset(segs, 0, sizeof(segs));
		info.size = sizeof(info);
		info.filename = addr32(filename);
		info.filename_size = sizeof(filename);
		info.segments = addr32(segs);
		info.segments_num = 8;
		if (sysPrxGetModuleInfo(ids[i], 0, &info) < 0 || strcmp(info.name, name) != 0)
			continue;
		m->id = ids[i];
		m->text = (u32)segs[0].base;
		m->text_size = (u32)segs[0].memsize;
		m->data = (u32)segs[1].base;
		m->data_size = (u32)segs[1].memsize;
		return 0;
	}
	return -1;
}

int module_find(const char *name, module_t *m)
{
	int ret;

	lock();
	ret = find(name, m);
	unlock();
	return ret;
}

int module_loaded(s32 id)
{
	sysPrxModuleInfo info;
	int ret;

	lock();
	memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	info.filename = addr32(filename);
	info.filename_size = sizeof(filename);
	info.segments = addr32(segs);
	info.segments_num = 8;
	ret = sysPrxGetModuleInfo(id, 0, &info) >= 0;
	unlock();
	return ret;
}

static int in(u32 a, u32 base, u32 size)
{
	return a >= base && a - base < size;
}

u32 module_import_slot(const module_t *m, const char *lib, u32 fnid)
{
	u32 a, end = m->text + m->text_size - 0x2c, len = strlen(lib) + 1;

	/* An import record: size 0x2c, function count at 6, then the library
	 * name, the NIDs and the slots at 0x10, 0x14, 0x18. */
	for (a = m->text; a < end; a += 4) {
		u32 i, n, name, nids, slots;

		if ((rd32(a) >> 24) != 0x2c)
			continue;
		n = rd32(a + 4) & 0xffff;
		name = rd32(a + 0x10);
		nids = rd32(a + 0x14);
		slots = rd32(a + 0x18);
		if (n == 0 || !in(name, m->text, m->text_size - len) ||
		    !in(nids, m->text, m->text_size - n * 4) ||
		    !in(slots, m->data, m->data_size - n * 4) ||
		    memcmp((const void *)(u64)name, lib, len) != 0)
			continue;
		for (i = 0; i < n; i++)
			if (rd32(nids + i * 4) == fnid)
				return slots + i * 4;
	}
	return 0;
}

int module_linked(const module_t *m, u32 slot)
{
	return rd32(slot) && !in(rd32(slot), m->text, m->text_size);
}

int hook_slot(hook_t *h, u32 slot, const void *fn)
{
	const u64 *opd = (const u64 *)fn;

	if (!slot || h->slot)
		return -1;
	h->desc[0] = (u32)opd[0];
	h->desc[1] = (u32)opd[1];
	h->original = rd32(slot);
	__asm__ volatile("sync");
	h->slot = slot;
	wr32(slot, addr32(h->desc));
	return 0;
}

void unhook(hook_t *h)
{
	if (h->slot && rd32(h->slot) == addr32(h->desc))
		wr32(h->slot, h->original);
	h->slot = 0;
}
