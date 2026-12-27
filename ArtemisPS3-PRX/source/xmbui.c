/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * xmbui: drawing with the XMB's own widgets (paf).  See xmbui.h, and
 * PAF-NOTES.md for the facts used here (all checked on FW 4.92's
 * vsh.self, and checked again at run time where they are guesses).
 */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/systime.h>
#include "xmbui.h"

void *malloc(size_t size);      /* the XMB's allocator: also what paf's new/delete use */

/* paf imports (../paf/exports.h).  XMB objects are 32-bit addresses. */
typedef struct { float x, y, z, w; } vec4;

void *paf_View_Find(const char *name);
void *paf_View_FindWidget(void *view, const char *name);
void *paf_View_GetInterface(void *view, int id);
void paf_PhPlane_ctor(void *self, void *parent, void *appear);
void paf_PhText_ctor(void *self, void *parent, void *appear);
int paf_PhWidget_SetLayoutPos(void *w, int fx, int fy, int fz, vec4 pos);
int paf_PhWidget_SetLayoutSize(void *w, int fx, int fy, int fz, vec4 size);
int paf_PhHandler_KillTimerCB(void *w, int id);
int paf_PhSText_SetStyle_f(void *stext, int style, float value);
int paf_GetDrawSurfW(void);
int paf_GetDrawSurfH(void);
void paf_CallQueue_Post(void *queue, void *fn, void *arg);
void paf_InputDevice_Lock(void);
void paf_InputDevice_Unlock(void);
int paf_PhHandler_SetCallBack(void *w, int id, void *fn_desc32, void *data);
void *paf_GetFocusedWidget(void);
#ifdef XMBUI_NOTIFY_ICON
#include <vsh/vsh.h>                    /* paf_view_get_texture, vshNotifyIcon: need a PSL1GHT whose libvsh has them */
#endif

/* Each import's slot holds the address of the XMB's function descriptor. */
extern const u32 paf_PhWidget_DestroyWidget_stub, paf_PhWidget_SetLayoutPos_stub,
	paf_PhWidget_SetLayoutSize_stub, paf_PhWidget_SetStyle_ii_stub, paf_PhWidget_SetText_stub,
	paf_Framework_Run_stub, paf_CallQueue_Check_stub, paf_PhWidget_SetFocus_stub;

/* xmbcall.S: call through a 32-bit descriptor. */
u64 xmb_call(u32 desc32, u64 a1, u64 a2, u64 a3, u64 a4, u64 a5, u64 a6, u64 a7);

#define SLOT_DESTROY            4
#define SLOT_SET_LAYOUT_POS     22
#define SLOT_SET_LAYOUT_SIZE    23
#define SLOT_SET_STYLE_II       42
#define SLOT_SET_TEXT           70
#define SLOT_SET_FOCUS          76
#define APPEAR_SLOT_GET_STEXT   44

#define OFF_PARENT              0xD8
#define OFF_APPEAR              0xF0
#define OFF_COLOR               0x120
#define PHPLANE_SIZE            0x290
#define PHTEXT_SIZE             0x2A4

#define COLOR_HANDLER           0x1000002
#define STYLE_ANCHOR            0x12
#define STYLE_TEXT_ALIGN        0x31
/* values (paf::PhWidget's anchor and text alignment): 0 centre, 1 left, 2 right */
#define STEXT_LINE_HEIGHT       0x28

#define OFF_HANDLER_MASK        0x24    /* event classes the widget handles */
#define OFF_HANDLER_STATE       0x28    /* > 0 while being destroyed */
#define MASK_KEYCODE            0x10
#define MASK_FOCUS              0x80
#define MASK_STATE              0x100   /* set by the PhPlane constructor */
#define CB_KEY_DOWN             0x10001
#define CB_KEY_UP               0x10002
#define EV_KEY_DOWN             0x11

static xmbui_log_fn log_fn;

static void ulog(const char *fmt, ...)
{
	char line[256];
	va_list ap;

	if (!log_fn)
		return;
	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	log_fn(line);
}

static u32 rd32(u32 addr) { return *(volatile u32 *)(u64)addr; }
static u32 addr_of(const void *p) { return (u32)(u64)p; }
static void *ptr(u32 addr) { return (void *)(u64)addr; }

static u32 vslot(u32 obj, int slot)
{
	return rd32(rd32(obj) + 4 * slot);
}

/* ------------------------------------------------------------------------- */
/* paf's UI thread.  paf::Framework::Run drains a global CallQueue once per
   frame; CallQueue::Post is thread-safe.  No export gives the queue, so it is
   read from Run's code: one of its first calls is a wrapper that loads the
   queue's address (lis r3 / addi r3) and calls CallQueue::Check, whose
   address the export gives. */

static u32 ui_queue;
static u32 dispatch_desc[2];            /* 32-bit descriptor {entry, toc} */
static struct {
	void (*fn)(void *arg);
	void *arg;
	volatile int done;
} req;

static u32 bl_target(u32 at)
{
	u32 w = rd32(at);
	s32 off;

	if ((w >> 26) != 18 || (w & 3) != 1)
		return 0;
	off = (s32)(w & 0x3FFFFFC);
	if (off & 0x2000000)
		off -= 0x4000000;
	return at + off;
}

static void find_queue(void)
{
	u32 run = rd32(paf_Framework_Run_stub), check = rd32(paf_CallQueue_Check_stub);
	int i, j;

	for (i = 0; i < 32 && !ui_queue; i++) {
		u32 t = bl_target(run + 4 * i);
		s32 hi = -1, lo = 0;

		if (!t)
			continue;
		for (j = 0; j < 8; j++) {
			u32 at = t + 4 * j, w = rd32(at);

			if ((w >> 26) == 15 && ((w >> 21) & 31) == 3 && ((w >> 16) & 31) == 0)
				hi = w & 0xFFFF;                        /* lis r3,hi */
			else if ((w >> 26) == 14 && ((w >> 21) & 31) == 3 && ((w >> 16) & 31) == 3)
				lo = (s16)(w & 0xFFFF);                 /* addi r3,r3,lo */
			else if (hi >= 0 && bl_target(at) == check) {
				ui_queue = ((u32)hi << 16) + lo;
				break;
			}
		}
	}
	if (ui_queue && rd32(ui_queue + 0x8C) > 16)
		ui_queue = 0;
	ulog("xmbui: Framework::Run 0x%08x, CallQueue::Check 0x%08x, UI queue 0x%08x\n", run, check, ui_queue);
}

/* Runs on the UI thread. */
static void ui_dispatch(u64 unused)
{
	req.fn(req.arg);
	req.done = 1;
}

int xmbui_init(xmbui_log_fn log)
{
	union { void (*fn)(u64); const u64 *opd; } u;

	log_fn = log;
	u.fn = ui_dispatch;
	dispatch_desc[0] = (u32)u.opd[0];
	dispatch_desc[1] = (u32)u.opd[1];
	find_queue();
	return ui_queue ? 0 : -1;
}

int xmbui_run(void (*fn)(void *arg), void *arg)
{
	int ms;

	if (!ui_queue)
		return -1;
	req.fn = fn;
	req.arg = arg;
	req.done = 0;
	paf_CallQueue_Post(ptr(ui_queue), ptr(addr_of(dispatch_desc)), NULL);
	for (ms = 0; ms < 3000 && !req.done; ms += 5)
		sysUsleep(5000);
	if (!req.done)
		ulog("xmbui: the UI thread didn't run the call within 3 s\n");
	return req.done ? 0 : -1;
}

void xmbui_input_lock(void) { paf_InputDevice_Lock(); }
void xmbui_input_unlock(void) { paf_InputDevice_Unlock(); }

/* ------------------------------------------------------------------------- */
/* Checks, made once with the first rectangle */

static struct {
	int done, ok;
	int ptr_word, size_word, res_word;      /* std::wstring layout, in words */
} chk;

static u32 parent;
static float sx, sy;

/* The XMB's std::string layout, from the parent widget's name. */
static int learn_string_layout(u32 widget, const char *expected)
{
	u32 obj = widget + 4, w[7], len = strlen(expected);
	int i;

	for (i = 0; i < 7; i++)
		w[i] = rd32(obj + 4 * i);
	chk.ptr_word = chk.size_word = -1;
	for (i = 0; i < 7; i++) {
		if (chk.ptr_word < 0 && w[i] >= 0x10000 && w[i] < 0x40000000 && memcmp(ptr(w[i]), expected, len) == 0)
			chk.ptr_word = i;
		else if (chk.size_word < 0 && w[i] == len)
			chk.size_word = i;
	}
	chk.res_word = chk.size_word + 1;
	return chk.ptr_word >= 0 && chk.size_word >= 0 && chk.res_word < 7 && w[chk.res_word] >= len &&
	       w[chk.res_word] < 0x10000;
}

static int check_layouts(u32 plane)
{
	static const struct { int slot; const u32 *want; } c[] = {
		{ SLOT_DESTROY, &paf_PhWidget_DestroyWidget_stub },
		{ SLOT_SET_LAYOUT_POS, &paf_PhWidget_SetLayoutPos_stub },
		{ SLOT_SET_LAYOUT_SIZE, &paf_PhWidget_SetLayoutSize_stub },
		{ SLOT_SET_STYLE_II, &paf_PhWidget_SetStyle_ii_stub },
		{ SLOT_SET_TEXT, &paf_PhWidget_SetText_stub },
		{ SLOT_SET_FOCUS, &paf_PhWidget_SetFocus_stub },
	};
	unsigned i;
	int strings = learn_string_layout(parent, "page_notification");
	int slots = 1, fields = rd32(plane + OFF_PARENT) == parent;

	for (i = 0; i < sizeof(c) / sizeof(c[0]); i++)
		slots &= vslot(plane, c[i].slot) == *c[i].want;
	ulog("xmbui: checks: vtable slots %s, widget fields %s, string layout %s (words %d/%d/%d)\n",
	     slots ? "ok" : "DIFFER", fields ? "ok" : "DIFFER", strings ? "ok" : "NOT UNDERSTOOD",
	     chk.ptr_word, chk.size_word, chk.res_word);
	return slots && fields && strings;
}

/* ------------------------------------------------------------------------- */
/* Widgets */

int xw_begin(int game_running)
{
	void *system_plugin = paf_View_Find("system_plugin");

	int surf_w = paf_GetDrawSurfW(), surf_h = paf_GetDrawSurfH();

	parent = system_plugin ? addr_of(paf_View_FindWidget(system_plugin, "page_notification")) : 0;
	if (!parent) {
		ulog("xmbui: no system_plugin/page_notification\n");
		return -1;
	}
	/* Positions are pixels of a 1280x720 screen.  On the home screen the
	   page lays out in draw-surface pixels (x1.5 at 1080p); over a running
	   game the in-game XMB's page stays in 720p units whatever the game's
	   surface (1280x720, 1280x1080 for 1080p games, 1920x1080), so no
	   scaling there (scaling made the menu huge over 1080p games). */
	if (game_running) {
		sx = sy = 1;
	} else {
		sx = surf_w / 1280.0f;
		sy = surf_h / 720.0f;
		if (sx <= 0 || sy <= 0)
			sx = sy = 1;
	}
	ulog("xmbui: surface %dx%d, game %s, scale %.3f x %.3f\n",
	     surf_w, surf_h, game_running ? "running" : "none", (double)sx, (double)sy);
	return 0;
}

static u32 new_widget(int text)
{
	u32 size = text ? PHTEXT_SIZE : PHPLANE_SIZE;
	void *mem;

	if (!parent || (chk.done && !chk.ok))
		return 0;
	mem = malloc(size);
	if (!mem)
		return 0;
	memset(mem, 0, size);
	if (text)
		paf_PhText_ctor(mem, ptr(parent), NULL);
	else
		paf_PhPlane_ctor(mem, ptr(parent), NULL);
	return addr_of(mem);
}

static void place(u32 w, float x, float y, float width, float height)
{
	vec4 pos = { x * sx, y * sy, 0, 0 };
	vec4 size = { width * sx, height * sy, 0, 0 };

	paf_PhWidget_SetLayoutPos(ptr(w), 6, 5, 0, pos);
	if (width > 0)
		paf_PhWidget_SetLayoutSize(ptr(w), 6, 5, 0, size);
}

void xw_set_color(u32 w, float r, float g, float b, float a)
{
	volatile float *c;

	if (!w || !chk.ok)
		return;
	c = (volatile float *)ptr(w + OFF_COLOR);
	c[0] = r; c[1] = g; c[2] = b; c[3] = a;
	paf_PhHandler_KillTimerCB(ptr(w), COLOR_HANDLER);
}

u32 xw_plane(float x, float y, float w, float h, float r, float g, float b, float a)
{
	u32 p = new_widget(0);

	if (!p)
		return 0;
	if (!chk.done) {
		chk.done = 1;
		chk.ok = check_layouts(p);
		if (!chk.ok)
			return 0;       /* can't be destroyed safely: left as an empty plane */
	}
	place(p, x, y, w, h);
	xw_set_color(p, r, g, b, a);
	return p;
}

u32 xw_text(float x, float y, int align, float height)
{
	u32 t = new_widget(1), appear, opd, stext = 0, set_style;

	if (!t)
		return 0;
	set_style = vslot(t, SLOT_SET_STYLE_II);        /* PhText's own (overridden) */
	xmb_call(set_style, t, 0x13, 0x70, 0, 0, 0, 0);
	if (align == XW_LEFT || align == XW_RIGHT) {
		xmb_call(set_style, t, STYLE_ANCHOR, align, 0, 0, 0, 0);
		xmb_call(set_style, t, STYLE_TEXT_ALIGN, align, 0, 0, 0, 0);
	}
	appear = rd32(t + OFF_APPEAR);
	opd = appear && rd32(appear) ? vslot(appear, APPEAR_SLOT_GET_STEXT) : 0;
	if (opd && rd32(opd)) {
		xmb_call(opd, appear, addr_of(&stext), 0, 0, 0, 0, 0);
		if (stext)
			paf_PhSText_SetStyle_f(ptr(stext), STEXT_LINE_HEIGHT, height * sy);
	}
	place(t, x, y, 0, 0);
	return t;
}

/* The XMB's std::wstring (UTF-16), pointing at our own buffer. */
#define TEXT_MAX 120

/* UTF-8 (up to 3-byte sequences: the button glyphs) to paf's UTF-16, at most
   max characters and a 0.  Returns the length. */
static u32 utf16(u16 *buf, u32 max, const char *utf8)
{
	const u8 *s = (const u8 *)utf8;
	u32 n = 0;

	while (*s && n < max) {
		u32 c = *s++;

		if (c >= 0xE0 && s[0] && s[1]) {
			c = ((c & 0x0F) << 12) | ((s[0] & 0x3F) << 6) | (s[1] & 0x3F);
			s += 2;
		} else if (c >= 0xC0 && s[0]) {
			c = ((c & 0x1F) << 6) | (s[0] & 0x3F);
			s += 1;
		} else if (c >= 0x80) {
			c = '?';
		}
		buf[n++] = (u16)c;
	}
	buf[n] = 0;
	return n;
}

void xw_set_text(u32 t, const char *utf8)
{
	u32 obj[8];
	u16 buf[TEXT_MAX + 1];
	u32 n;

	if (!t || !chk.ok)
		return;
	n = utf16(buf, TEXT_MAX, utf8);
	memset(obj, 0, sizeof(obj));
	obj[chk.ptr_word] = addr_of(buf);
	obj[chk.size_word] = n;
	obj[chk.res_word] = n < 31 ? 31 : n;
	xmb_call(vslot(t, SLOT_SET_TEXT), t, addr_of(obj), 0, 0, 0, 0, 0);
}

void xw_destroy(u32 w)
{
	if (w && chk.ok)
		xmb_call(vslot(w, SLOT_DESTROY), w, 0, 0, 0, 0, 0, 0);    /* paf frees it */
}

/* ------------------------------------------------------------------------- */
/* Input focus and key events (PAF-NOTES.md, section 7).  paf delivers key
   events to the focused widget; its HandlerProc runs the callbacks set
   for 0x10001 (key down) and 0x10002 (key up).  The keycode is the byte at
   event+11, the event type's low half (+6) is 0x11 (down) or 0x12 (up). */

static xw_key_fn key_fn;
static u32 key_desc[2];
static u32 prev_focus, prev_vtable;

/* Runs on the UI thread: callback(PhWidget*, PhEvent*, void*). */
static void key_callback(u64 widget, u64 event, u64 data)
{
	u32 ev = (u32)event;
	int type = *(volatile u16 *)ptr(ev + 6);
	int code = *(volatile u8 *)ptr(ev + 11);

	if (key_fn)
		key_fn(code, type == EV_KEY_DOWN, *(volatile u32 *)ptr(ev + 8), *(volatile u32 *)ptr(ev + 12));
}

u32 xw_focused(void)
{
	return addr_of(paf_GetFocusedWidget());
}

int xw_take_focus(u32 w, xw_key_fn key)
{
	union { void (*fn)(u64, u64, u64); const u64 *opd; } u;
	u32 mask, now;
	int r1, r2, rf;

	if (!w || !chk.ok)
		return -1;
	mask = rd32(w + OFF_HANDLER_MASK);
	if (!(mask & MASK_STATE)) {
		ulog("xmbui: focus: handler mask 0x%08x not as expected\n", mask);
		return -1;
	}
	u.fn = key_callback;
	key_desc[0] = (u32)u.opd[0];
	key_desc[1] = (u32)u.opd[1];
	key_fn = key;
	*(volatile u32 *)ptr(w + OFF_HANDLER_MASK) = mask | MASK_FOCUS | MASK_KEYCODE;
	r1 = paf_PhHandler_SetCallBack(ptr(w), CB_KEY_DOWN, ptr(addr_of(key_desc)), NULL);
	r2 = paf_PhHandler_SetCallBack(ptr(w), CB_KEY_UP, ptr(addr_of(key_desc)), NULL);

	prev_focus = xw_focused();
	prev_vtable = prev_focus ? rd32(prev_focus) : 0;
	rf = (int)xmb_call(vslot(w, SLOT_SET_FOCUS), w, 0, 0, 0, 0, 0, 0);
	now = xw_focused();
	ulog("xmbui: focus: mask 0x%08x, callbacks %d %d, previous 0x%08x, SetFocus -> %d, focused 0x%08x\n",
	     mask, r1, r2, prev_focus, rf, now);
	if (now != w) {
		xw_return_focus();
		return -1;
	}
	return 0;
}

void xw_return_focus(void)
{
	u32 p = prev_focus;
	int r;

	prev_focus = 0;
	key_fn = NULL;
	if (!p)
		return;
	if (rd32(p) != prev_vtable || (s32)rd32(p + OFF_HANDLER_STATE) > 0) {
		ulog("xmbui: focus: previous widget 0x%08x is gone, not restored\n", p);
		return;
	}
	r = (int)xmb_call(vslot(p, SLOT_SET_FOCUS), p, 0, 0, 0, 0, 0, 0);
	ulog("xmbui: focus back to 0x%08x: SetFocus -> %d, focused 0x%08x\n", p, r, xw_focused());
}

/* The running game, from the XMB's game_plugin (interface 1, slot 8): it
   fills a 0x114-byte block, the title ID at +0x04 and the name at +0x14.
   That is how the XMB's own code calls it (vsh.self 4.92, e.g. 0xe6b08:
   memset 0x114, slot 8, strncpy 9 from +4); webMAN MOD reads the same two
   fields.  game_plugin is loaded while a game runs, not on the home screen. */
#define GAME_IFACE              1
#define GAME_SLOT_INFO          8
#define GAME_INFO_SIZE          0x114
#define GAME_INFO_ID            0x04
#define GAME_INFO_NAME          0x14

int xw_game_info(char *title_id, int id_size, char *name, int name_size)
{
	static u8 info[GAME_INFO_SIZE + 4] __attribute__((aligned(16)));
	void *view = paf_View_Find("game_plugin");
	u32 iface = view ? addr_of(paf_View_GetInterface(view, GAME_IFACE)) : 0;
	u32 desc = iface ? rd32(iface + GAME_SLOT_INFO * 4) : 0;

	if (!desc || !rd32(desc))
		return -1;
	memset(info, 0, sizeof(info));
	xmb_call(desc, addr_of(info), 0, 0, 0, 0, 0, 0);
	snprintf(title_id, id_size, "%.9s", (const char *)info + GAME_INFO_ID);
	snprintf(name, name_size, "%s", (const char *)info + GAME_INFO_NAME);
	return title_id[0] ? 0 : -1;
}

#ifdef XMBUI_NOTIFY_ICON
/* Kept for reference (the plugin uses the default notification): build with
   -DXMBUI_NOTIFY_ICON to have it.  Tested on the PS3 (caution icon). */
/* ------------------------------------------------------------------------- */
/* A notification with another icon (VirtualShell's vshcommon.hpp,
   ShowNotificationBySurfaceTexture).  vshtask's notify (vsh.self 0x16dd1c)
   makes the same call: GetTexture(&tex, system_plugin,
   "tex_notification_info"), a null second texture, "" strings, 0.0f, the
   UTF-16 text, then 0, 0, 0; afterwards it releases both texture handles
   (a SurfaceRCPtr destructor with no export: here the system texture keeps
   one more reference per warning).  The text is read during the call (vsh
   passes a stack buffer).  Run on the UI thread.  Both calls are PSL1GHT
   libvsh's (paf_view_get_texture, vshNotifyIcon). */

static struct {
	const char *texture, *utf8;
	int ret;
} note;

static void notify_on_ui(void *unused)
{
	static u16 text[256];
	void *system_plugin = paf_View_Find("system_plugin");
	u32 tex = 0;

	note.ret = -1;
	if (!system_plugin)
		return;
	paf_view_get_texture(&tex, (u32)(u64)system_plugin, note.texture);
	if (!tex)
		return;                         /* no such texture: the caller falls back */
	utf16(text, 255, note.utf8);
	note.ret = vshNotifyIcon(tex, text);
}

int xmbui_notify(const char *texture, const char *utf8)
{
	note.texture = texture;
	note.utf8 = utf8;
	note.ret = -1;
	if (xmbui_run(notify_on_ui, NULL) < 0)
		return -1;
	ulog("xmbui: notify with %s: %d\n", texture, note.ret);
	return note.ret < 0 ? -1 : 0;
}
#endif /* XMBUI_NOTIFY_ICON */
