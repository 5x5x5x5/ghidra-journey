CC = gcc
# -O1 is closer to real code than -O0. -fno-inline keeps the decoder in a
# function of its own, so there is one place to put a breakpoint.
CFLAGS = -std=c11 -Wall -Wextra -O1 -fno-inline

all: runtime_target

runtime_target: runtime_target.c
	$(CC) $(CFLAGS) -s -o $@ $<

clean:
	rm -f runtime_target

.PHONY: all clean
