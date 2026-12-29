/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Damián Parrino (bucanero) */
/*
 * Loads every .ncl file of a folder with cheats_load_ncl() (../source/cheats.c)
 * and checks what the engine would get: cheats, runnable lines (ncl.c's
 * check), and option placeholders left unfilled.
 *   cheats_test ../../docs/codes
 * First, a made-up file with headings (a name with no code) and a doubled '#'.
 */
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "cheats.h"
#include "ncl.h"

/* Returns the number of differences from what it should give. */
static int check_headings(void)
{
	static const char text[] = "Heading\n#\nOne\n1\n0 00A1B2C4 00000063\n#\n#\nTwo\n0\n0 00A1B2C8 Z \n[Z]01=a;02=b[/Z]\n#\n";
	static const char *const want[] = { "Heading\n1\n", "One\n1\n0 00A1B2C4 00000063\n", "Two\n1\n0 00A1B2C8 01\n" };
	const char *path = "headings_test.tmp";
	FILE *f = fopen(path, "wb");
	int n, i, bad = 0;

	if (!f)
		return 1;
	fwrite(text, 1, sizeof(text) - 1, f);
	fclose(f);
	n = cheats_load_ncl(path);
	for (i = 0; i < 3; i++) {
		cheat_t *c = cheats_get(i);

		if (!c || strncmp(c->list, want[i], strlen(want[i])) != 0 || c->constant != (i == 1)) {
			printf("headings: cheat %d is wrong:\n%s\n", i, c ? c->list : "(none)");
			bad++;
		}
	}
	cheats_free();
	remove(path);
	printf("headings: %d cheats, %d wrong\n", n, bad + (n != 3));
	return bad + (n != 3);
}

int main(int argc, char **argv)
{
	const char *dir = argc > 1 ? argv[1] : "../../docs/codes";
	DIR *d = opendir(dir);
	struct dirent *e;
	long files = 0, big = 0, cheats = 0, lines = 0, empty = 0, leftz = 0;

	if (check_headings() != 0)
		return 1;
	if (!d) {
		perror(dir);
		return 1;
	}
	while ((e = readdir(d)) != NULL) {
		char path[1024];
		int n, i;

		if (!strstr(e->d_name, ".ncl"))
			continue;
		snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
		files++;
		n = cheats_load_ncl(path);
		if (n < 0) {
			printf("too big: %s\n", e->d_name);
			big++;
			continue;
		}
		for (i = 0; i < n; i++) {
			cheat_t *c = cheats_get(i);
			char *p = c->list, *q;
			int ok = 0;

			if (c->state != CHEAT_OFF)
				printf("not OFF: %s\n", e->d_name);
			while ((q = strchr(p, '\n')) != NULL) {
				char line[2048];
				size_t l = q - p < (long)sizeof(line) - 1 ? (size_t)(q - p) : sizeof(line) - 1;

				memcpy(line, p, l);
				line[l] = 0;
				if (l && line[l - 1] == '\r')     /* the engine reads lines without CR LF */
					line[l - 1] = 0;
				if (ncl_line_valid(line))
					ok++;
				else if (strchr(line, 'Z') && strlen(line) > 4 && strchr("0124 6ABDEF", line[0]) && line[1] == ' ')
					leftz++;
				p = q + 1;
			}
			lines += ok;
			if (!ok) {
				empty++;
				if (getenv("SHOW") && strpbrk(c->list + c->name_len + 3, "0123456789") && empty % 60 == 0)
					printf("--- %s: %.*s\n%s\n", e->d_name, CHEAT_NAME(c), c->list + c->name_len + 3);
			}
		}
		cheats += n;
		cheats_free();
	}
	closedir(d);
	printf("%ld files (%ld too big), %ld cheats, %ld runnable lines, %ld cheats without one, %ld code lines with Z left\n",
	       files, big, cheats, lines, empty, leftz);
	return 0;
}
