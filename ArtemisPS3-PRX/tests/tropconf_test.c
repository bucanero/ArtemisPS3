/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/* Tests for the TROPCONF.SFM reader (../source/tropconf.c): a made-up file
   (0x40-byte header, then XML), read in pieces of different sizes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tropconf.h"

static char file[200000];
static int file_len, pos, piece, failures;
static struct { int seen, grade, hidden; char name[256], detail[1024]; } got[200];
static int calls;

static int rd(void *u, void *buf, int size)
{
	int n = file_len - pos;

	(void)u;
	if (n > size) n = size;
	if (n > piece) n = piece;
	memcpy(buf, file + pos, n);
	pos += n;
	return n;
}

static void on_trophy(void *u, int id, int grade, int hidden, const char *name, const char *detail)
{
	(void)u;
	calls++;
	if (id < 0 || id >= 200) return;
	got[id].seen++;
	got[id].grade = grade;
	got[id].hidden = hidden;
	snprintf(got[id].name, sizeof(got[id].name), "%s", name);
	snprintf(got[id].detail, sizeof(got[id].detail), "%s", detail);
}

static void check(const char *what, int ok)
{
	if (!ok) {
		printf("FAIL %s\n", what);
		failures++;
	}
}

int main(void)
{
	static const int pieces[] = { 1, 7, 64, 333, 4096, 0x2000, 100000 };
	char title[128], want[64], detail[2000];
	unsigned k;
	int i, n;

	memset(file, 'H', 0x40);                /* the binary header */
	file_len = 0x40;
	memset(detail, 'd', sizeof(detail) - 1);
	detail[sizeof(detail) - 1] = 0;
	file_len += snprintf(file + file_len, sizeof(file) - file_len,
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<trophyconf version=\"1.0\" policy=\"large\">\n"
		"<npcommid>NPWR01234_00</npcommid>\n<trophyset-version>01.00</trophyset-version>\n"
		"<title-name>ULTRA STREET FIGHTER&#x00AE; IV &amp; friends</title-name>\n"
		"<title-detail>x</title-detail>\n");
	for (i = 0; i < 128; i++)
		file_len += snprintf(file + file_len, sizeof(file) - file_len,
			"<trophy id=\"%03d\" hidden=\"%s\" ttype=\"%c\" pid=\"000\">\n"
			"\t<name>Trophy %d &lt;&quot;quoted&quot;&gt; &#233;t&#xE9;</name>\n"
			"\t<detail>%s</detail>\n</trophy>\n",
			i, i == 5 ? "yes" : "no", "PGSB"[i % 4], i, i == 7 ? detail : "short");
	file_len += snprintf(file + file_len, sizeof(file) - file_len, "</trophyconf>\n");

	for (k = 0; k < sizeof(pieces) / sizeof(pieces[0]); k++) {
		memset(got, 0, sizeof(got));
		calls = 0;
		pos = 0;
		piece = pieces[k];
		n = tropconf_parse(rd, on_trophy, NULL, title, sizeof(title));
		check("count 128", n == 128 && calls == 128);
		check("title", !strcmp(title, "ULTRA STREET FIGHTER\xC2\xAE IV & friends"));
		for (i = 0; i < 128; i++) {
			snprintf(want, sizeof(want), "Trophy %d <\"quoted\"> \xC3\xA9t\xC3\xA9", i);
			if (got[i].seen != 1 || got[i].grade != 1 + i % 4 || got[i].hidden != (i == 5) ||
			    strcmp(got[i].name, want) ||
			    (i == 7 ? strlen(got[i].detail) != 1023 : strcmp(got[i].detail, "short"))) {
				printf("FAIL piece %d: trophy %d seen %d grade %d hidden %d name \"%s\"\n",
				       piece, i, got[i].seen, got[i].grade, got[i].hidden, got[i].name);
				failures++;
				break;
			}
		}
		printf("%s pieces of %d: %d trophies\n", failures ? "    " : "ok  ", piece, n);
	}

	/* not a TROPCONF.SFM */
	strcpy(file + 0x40, "<?xml version=\"1.0\"?><something/>");
	file_len = 0x40 + strlen(file + 0x40);
	pos = 0;
	piece = 4096;
	check("not a TROPCONF -> -1", tropconf_parse(rd, on_trophy, NULL, title, sizeof(title)) == -1);

	printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
	return failures != 0;
}
