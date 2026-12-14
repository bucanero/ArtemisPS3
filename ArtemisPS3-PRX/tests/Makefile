# Tests for the code engine (../source/ncl.c), run on this computer:
#   make -C tests      (or `make test' in the folder above)
CC      ?= cc
CFLAGS  ?= -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer

all: run

ncl_test: ncl_test.c ../source/ncl.c ../source/ncl.h
	$(CC) $(CFLAGS) -I../source -o $@ ncl_test.c ../source/ncl.c

run: ncl_test
	./ncl_test

clean:
	rm -f ncl_test

.PHONY: all run clean
