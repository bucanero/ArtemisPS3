/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/* The paf (XMB widget toolkit) functions the plugin imports (xmbui.c).
   NIDs and names from VirtualShell's paf.hpp (demangled names in comments).
   The plugin imports paf only from here, not from PSL1GHT's libvsh, so the
   module has a single "paf" import record. */
EXPORT(paf_View_Find, 0xf21655f3);               /* paf::View::Find(char const*) */
EXPORT(paf_View_FindWidget, 0x794ceacb);         /* paf::View::FindWidget(char const*) const */
EXPORT(paf_PhPlane_ctor, 0xd0197a7d);            /* paf::PhPlane::PhPlane(PhWidget*, PhAppear*) */
EXPORT(paf_PhText_ctor, 0x7f0930c6);             /* paf::PhText::PhText(PhWidget*, PhAppear*) */
EXPORT(paf_PhWidget_SetLayoutPos, 0xafb4ecb9);   /* paf::PhWidget::SetLayoutPos(int, int, int, vec4) */
EXPORT(paf_PhWidget_SetLayoutSize, 0x6b2a00c5);  /* paf::PhWidget::SetLayoutSize(int, int, int, vec4) */
EXPORT(paf_PhWidget_SetText, 0x0241b884);        /* paf::PhWidget::SetText(std::wstring const&, int) */
EXPORT(paf_PhWidget_SetStyle_ii, 0x04ec636e);    /* paf::PhWidget::SetStyle(int, int) */
EXPORT(paf_PhWidget_DestroyWidget, 0x016a3b00);  /* paf::PhWidget::DestroyWidget() */
EXPORT(paf_PhHandler_KillTimerCB, 0x2cba5a33);   /* paf::PhHandler::KillTimerCB(int) */
EXPORT(paf_PhSText_SetStyle_f, 0x165ad4a6);      /* paf::PhSText::SetStyle(int, float) */
EXPORT(paf_GetDrawSurfW, 0xf476e8aa);            /* pafGuGetDrawSurfW() */
EXPORT(paf_GetDrawSurfH, 0xac984a12);            /* pafGuGetDrawSurfH() */
EXPORT(paf_Framework_Run, 0x85d1d23b);           /* paf::Framework::Run(float): only its code is read */
EXPORT(paf_CallQueue_Post, 0xcff699a0);          /* paf::CallQueue::Post(void (*)(void*), void*) */
EXPORT(paf_CallQueue_Check, 0x9f58adcf);         /* paf::CallQueue::Check(): only its address is used */
EXPORT(paf_InputDevice_Lock, 0x55ee69a7);        /* InputDevice_Lock() */
EXPORT(paf_InputDevice_Unlock, 0xe26bbde4);      /* InputDevice_Unlock() */
EXPORT(paf_PhWidget_SetFocus, 0xd2649242);       /* paf::PhWidget::SetFocus(PhEvent*, unsigned): checked against vtable slot 76 */
EXPORT(paf_PhHandler_SetCallBack, 0x986427a7);   /* paf::PhHandler::SetCallBack(int, void (*)(PhWidget*, PhEvent*, void*), void*) */
EXPORT(paf_GetFocusedWidget, 0x9a482757);        /* the widget with the input focus (focus table entry) */
EXPORT(paf_View_GetInterface, 0x23afb290);       /* paf::View::GetInterface(int) const */
EXPORT(paf_View_GetTexture, 0x3a8454fc);        /* paf::View::GetTexture(char const*) const (returns a SurfaceRCPtr: hidden first argument) */
