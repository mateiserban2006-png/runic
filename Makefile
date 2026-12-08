# Compiler setup.
CC=gcc
CFLAGS=-Wall -Wextra -std=c99

TARGETS=runic

build: $(TARGETS)

runic: runic.c
	$(CC) $(CFLAGS) runic.c -o runic -lm

clean:
	rm -f $(TARGETS)

.PHONY: build clean
