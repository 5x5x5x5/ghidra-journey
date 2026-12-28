CC = gcc
CFLAGS = -O0 -Wall

# One target for all three scripts. Symbols are left in so the census
# output is easy to check against the source.

all: script_target

script_target: script_target.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f script_target

.PHONY: all clean
