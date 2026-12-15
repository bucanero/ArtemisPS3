# Tests for the code engine (../source/ncl.c), run on this computer:
#   make -C tests      (or `make test' in the folder above)
CC      ?= cc
CFLAGS  ?= -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer

all: run

ncl_test: ncl_test.c ../source/ncl.c ../source/ncl.h
	$(CC) $(CFLAGS) -I../source -o $@ ncl_test.c ../source/ncl.c

# Loads every docs/codes file with the plugin's .ncl reader (cheats.c); shim/
# stands in for the PS3 file calls
cheats_test: cheats_test.c ../source/cheats.c ../source/cheats.h ../source/ncl.c shim/sys/file.h
	$(CC) $(CFLAGS) -Ishim -I../source -o $@ cheats_test.c ../source/cheats.c ../source/ncl.c

run: ncl_test cheats_test
	./ncl_test
	./cheats_test ../../docs/codes

clean:
	rm -rf ncl_test cheats_test *.dSYM

.PHONY: all run clean
