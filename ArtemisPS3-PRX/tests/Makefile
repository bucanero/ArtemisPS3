# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Damián Parrino (bucanero)
# Tests for the code engine (../source/ncl.c), run on this computer:
#   make -C tests      (or `make test' in the folder above)
CC      ?= cc
CFLAGS  ?= -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer

all: run

ncl_test: ncl_test.c ../source/ncl.c ../source/ncl.h
	$(CC) $(CFLAGS) -I../source -o $@ ncl_test.c ../source/ncl.c

# Loads every docs/codes file with the plugin's .ncl reader (cheats.c); shim/
# stands in for the PS3 file calls
cheats_test: cheats_test.c ../source/cheats.c ../source/cheats.h ../source/backup.c ../source/ncl.c shim/sys/file.h
	$(CC) $(CFLAGS) -Ishim -I../source -o $@ cheats_test.c ../source/cheats.c ../source/backup.c ../source/ncl.c

# The cheat backups (backup.c): switching a cheat OFF puts the bytes back;
# then every docs/codes cheat ON and OFF on a fake game memory
backup_test: backup_test.c ../source/backup.c ../source/backup.h ../source/cheats.c ../source/cheats.h ../source/ncl.c shim/sys/file.h
	$(CC) $(CFLAGS) -Ishim -I../source -o $@ backup_test.c ../source/backup.c ../source/cheats.c ../source/ncl.c

# The TROPCONF.SFM reader (tropconf.c), with a made-up file read in pieces
tropconf_test: tropconf_test.c ../source/tropconf.c ../source/tropconf.h
	$(CC) $(CFLAGS) -I../source -o $@ tropconf_test.c ../source/tropconf.c

# The UTF-8 reader (utf8.h), and .ncl files in UTF-8
utf8_test: utf8_test.c ../source/utf8.h ../source/cheats.c ../source/cheats.h ../source/backup.c ../source/ncl.c shim/sys/file.h
	$(CC) $(CFLAGS) -Ishim -I../source -o $@ utf8_test.c ../source/cheats.c ../source/backup.c ../source/ncl.c

# The cheat finder (finder.c) on a fake game's memory
finder_test: finder_test.c ../source/finder.c ../source/finder.h ../source/cheats.c ../source/ncl.c ../source/backup.c shim/sys/file.h
	$(CC) $(CFLAGS) -Ishim -I../source -o $@ finder_test.c ../source/finder.c ../source/cheats.c ../source/ncl.c ../source/backup.c

run: ncl_test cheats_test backup_test tropconf_test utf8_test finder_test
	./ncl_test
	./cheats_test ../../docs/codes
	./backup_test ../../docs/codes
	./tropconf_test
	./utf8_test
	./finder_test

clean:
	rm -rf ncl_test cheats_test backup_test tropconf_test utf8_test finder_test *.dSYM

.PHONY: all run clean
