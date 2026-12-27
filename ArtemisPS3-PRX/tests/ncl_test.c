/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/* Tests for the code engine (ncl.c): each code type against a fake 64 KB
   game memory at 0x10000. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ncl.h"

#define BASE 0x10000u
#define SIZE 0x10000u

static unsigned char mem[SIZE];
static int writes, failures;

static int rd(void *u, uint64_t a, void *b, uint32_t n)
{
	(void)u;
	if (a < BASE || a + n > BASE + SIZE)
		return -1;
	memcpy(b, mem + (a - BASE), n);
	return 0;
}

static int wr(void *u, uint64_t a, const void *b, uint32_t n)
{
	(void)u;
	if (a < BASE || a + n > BASE + SIZE)
		return -1;
	memcpy(mem + (a - BASE), b, n);
	writes++;
	return 0;
}

static void run(const char *codes, int force)
{
	static ncl_ctx_t ctx;

	memset(&ctx, 0, sizeof(ctx));
	ctx.read = rd;
	ctx.write = wr;
	ctx.force_write = force;
	writes = 0;
	ncl_run(&ctx, codes, strlen(codes));
}

static void expect(const char *what, uint32_t addr, const char *hex)
{
	size_t n = strlen(hex) / 2, i;
	unsigned v;

	for (i = 0; i < n; i++) {
		sscanf(hex + 2 * i, "%2x", &v);
		if (mem[addr - BASE + i] != v) {
			printf("FAIL %s: byte %zu at 0x%x is %02x, want %02x\n", what, i, addr, mem[addr - BASE + i], v);
			failures++;
			return;
		}
	}
	printf("ok   %s\n", what);
}

static void expect_writes(const char *what, int want)
{
	if (writes != want) {
		printf("FAIL %s: %d writes, want %d\n", what, writes, want);
		failures++;
	} else
		printf("ok   %s\n", what);
}

static void put(uint32_t addr, const char *hex)
{
	size_t i;
	unsigned v;

	for (i = 0; i < strlen(hex) / 2; i++) {
		sscanf(hex + 2 * i, "%2x", &v);
		mem[addr - BASE + i] = (unsigned char)v;
	}
}

int main(void)
{
	/* 0: write, OR, AND, XOR */
	memset(mem, 0, SIZE);
	run("Write\n1\n0 00010000 11223344\n#\n", 0);
	expect("0 write", 0x10000, "11223344");
	put(0x10010, "F0F0F0F0");
	run("Ops\n1\n01 00010010 0000000F\n02 00010010 FF00FFFF\n03 00010010 000000FF\n#\n", 0);
	expect("0 OR, AND, XOR of 4 bytes (the original overflowed: arg-sized buffer)", 0x10010, "F000F000");

	/* 5: written like 0 (Joker Select's "(OFF)" codes, issue #22) */
	memset(mem, 0xEE, SIZE);
	run("No Collision\n1\n0 00010008 01\n#\n(OFF) No Collision\n1\n5 00010008 00\n#\n", 0);
	expect("5 written like 0", 0x10008, "00");
	memset(mem, 0, SIZE);
	put(0x10010, "F0F0F0F0");
	run("Ops\n1\n51 00010010 0000000F\n#\n", 0);
	expect("5 with an OR argument, like 0", 0x10010, "F0F0F0FF");

	/* constant flag: 0 runs only when forced */
	memset(mem, 0, SIZE);
	run("Once\n0\n0 00010000 AA\n#\n", 0);
	expect_writes("0-flag code not run on a periodic pass", 0);
	run("Once\n0\n0 00010000 AA\n#\n", 1);
	expect("0-flag code run when forced", 0x10000, "AA");

	/* 1: text, with spaces and a '#' */
	memset(mem, 0, SIZE);
	run("Text\n1\n1 00010020 hello #1 world\n#\n", 0);
	expect("1 text (a '#' in it no longer starts a new code)", 0x10020, "68656c6c6f20233120776f726c64");

	/* 2: float, 4 bytes */
	memset(mem, 0xEE, SIZE);
	run("Float\n1\n2 00010030 100\n2 00010034 -1.5\n#\n", 0);
	expect("2 float 100 (4 bytes; the original wrote 3)", 0x10030, "42C80000");
	expect("2 float -1.5", 0x10034, "BFC00000");

	/* 4: condensed write, with increment */
	memset(mem, 0, SIZE);
	run("Cond\n1\n4 00010040 FFFF\n4 00000004 00000004\n#\n", 0);
	expect("4 write FFFF 4 times every 4 bytes", 0x10040, "FFFF0000FFFF0000FFFF0000FFFF0000");
	memset(mem, 0, SIZE);
	run("Inc\n1\n4 00010050 01\n41 00000001 00000004\n#\n", 0);
	expect("4 one byte, +1 each time (the original added to the wrong byte)", 0x10050, "01020304");

	/* 6: pointer */
	memset(mem, 0, SIZE);
	put(0x10060, "00010100");
	run("Ptr\n1\n6 00010060 00000010\n0 00000000 CAFEBABE\n#\n", 0);
	expect("6 pointer + offset, then write there", 0x10110, "CAFEBABE");
	memset(mem, 0, SIZE);
	put(0x10060, "00010200");
	run("Neg\n1\n6 00010060 FFFFFE88\n0 00000000 77\n#\n", 0);
	expect("6 negative offset wraps at 32 bits", 0x10200 - 0x178, "77");
	memset(mem, 0, SIZE);
	put(0x10060, "00010100");
	run("A\n1\n6 00010060 00000010\n#\nB\n1\n0 00010070 11\n#\n", 0);
	expect("6 pointer does not carry into the next code", 0x10070, "11");

	/* A: copy and paste */
	memset(mem, 0, SIZE);
	put(0x10080, "0102030405060708");
	run("CP\n1\nA1 00010080 00000008\nA2 00010090 00000000\n#\n", 0);
	expect("A copy 8 bytes and paste (the original copied 4 into a 0-byte block)", 0x10090, "0102030405060708");

	/* B: find/replace, forced only */
	memset(mem, 0, SIZE);
	put(0x10200, "DEAD");
	put(0x10300, "DEAD");
	run("FR\n1\nB 00010000 00020000\nB DEAD BEEF\n#\n", 0);
	expect_writes("B does nothing on a periodic pass", 0);
	run("FR\n1\nB 00010000 00020000\nB DEAD BEEF\n#\n", 1);
	expect("B 2-byte pattern found (the original needed 4+)", 0x10200, "BEEF");
	expect("B every match replaced", 0x10300, "BEEF");
	memset(mem, 0, SIZE);
	put(0x10200, "DEAD");
	put(0x10300, "DEAD");
	run("FR1\n1\nB1 00010000 00020000\nB DEAD BEEF\n#\n", 1);
	expect("B1 first match replaced", 0x10200, "BEEF");
	expect("B1 stops after one", 0x10300, "DEAD");
	memset(mem, 0, SIZE);
	put(0x10400, "AABB");
	run("FRlong\n1\nB 00010000 00020000\nB AABB 0102030405060708\n#\n", 1);
	expect("B replacement longer than the pattern (the original overflowed)", 0x10400, "0102030405060708");

	/* D/E: conditionals */
	memset(mem, 0, SIZE);
	put(0x10500, "1234");
	run("D\n1\nD1 00010500 1234\n0 00010510 01\nD1 00010500 9999\n0 00010520 01\n0 00010530 01\n#\n", 0);
	expect("D equal: next line runs", 0x10510, "01");
	expect("D not equal: next line skipped", 0x10520, "00");
	expect("D skip is one line", 0x10530, "01");
	run("E\n1\nE1 00010500 1030\n0 00010540 01\n#\n", 0);
	expect("E masked equal: next line runs", 0x10540, "01");

	/* F: copy bytes */
	memset(mem, 0, SIZE);
	put(0x10600, "A1A2A3A4");
	run("F\n1\nF4 00010600 00010610\n#\n", 0);
	expect("F copy 4 bytes", 0x10610, "A1A2A3A4");

	/* robustness */
	memset(mem, 0, SIZE);
	{
		static char big[8192];
		size_t i;

		strcpy(big, "Long\n1\n0 00010700 ");
		for (i = strlen(big); i < sizeof(big) - 8; i++)
			big[i] = 'A';
		strcpy(big + i, "\n#\n");
		run(big, 1);
		expect_writes("a 8 KB code line does not overflow (the original's line buffer was 100 bytes)", 1);
	}
	run("CRLF\r\n1\r\n4 00010800 01\r\n4 00000001 00000002\r\n#\r\n", 0);
	expect("CR LF line ends", 0x10800, "0101");
	memset(mem, 0, SIZE);
	put(0x10900, "DEAD");
	run("Trailing\n1\n0 00010910 AB \nB 00010000 00020000 \nB DEAD BEEF \n#\n", 1);
	expect("trailing spaces after the value", 0x10910, "AB");
	expect("trailing spaces after a find/replace pair", 0x10900, "BEEF");
	run("Lower\n1\n0 00010a2c 0c\n#\n", 0);
	expect("lowercase hex (the original misread a-f)", 0x10a2c, "0C");
	memset(mem, 0, SIZE);
	run("Long address\n1\n0 0001100A0 5A\n#\n", 0);
	expect("an address with more than 8 digits uses the first 8 (as the original)", 0x1100A, "5A");
	memset(mem, 0, SIZE);
	run("NoInc\n1\n4 00010b00 0000000A\n4 00000004 00000003\n#\n", 0);
	expect("4 without an increment writes the same value (the original added stale bytes)", 0x10b00,
	       "0000000A0000000A0000000A");
	run("", 1);
	run("Name only", 1);
	run("Name\n1\n", 1);
	run("Bad\n1\nZZ ZZ ZZ\n0 0001\n4 00010000 01\n#\n", 1);
	expect_writes("malformed lines are ignored", 0);

	printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
	return failures != 0;
}
