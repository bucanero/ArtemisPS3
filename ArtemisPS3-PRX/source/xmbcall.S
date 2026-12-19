/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * xmb_call(desc32, a1, ..., a7): call an XMB function through its 32-bit
 * function descriptor { u32 entry, u32 toc } (a vtable entry, an export).
 * a1..a7 arrive in r4..r10 and are passed on in r3..r9; float arguments
 * (f1...) pass through untouched.  Returns the callee's r3.
 *
 * In assembly because a C version (a 64-bit descriptor built on the stack and
 * called through a function pointer) lets GCC drop the stores that fill the
 * descriptor: it can't see the indirect call reading them.
 */
	.section ".text"
	.align 2
	.globl .xmb_call
.xmb_call:
	mflr	%r0
	std	%r0,16(%r1)
	std	%r2,40(%r1)
	stdu	%r1,-112(%r1)
	clrldi	%r11,%r3,32
	lwz	%r0,0(%r11)
	lwz	%r2,4(%r11)
	mtctr	%r0
	mr	%r3,%r4
	mr	%r4,%r5
	mr	%r5,%r6
	mr	%r6,%r7
	mr	%r7,%r8
	mr	%r8,%r9
	mr	%r9,%r10
	bctrl
	addi	%r1,%r1,112
	ld	%r2,40(%r1)
	ld	%r0,16(%r1)
	mtlr	%r0
	blr

	.section ".opd","aw"
	.align 3
	.globl xmb_call
xmb_call:
	.quad	.xmb_call,.TOC.@tocbase,0
