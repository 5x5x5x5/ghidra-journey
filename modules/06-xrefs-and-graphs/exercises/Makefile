CC = gcc
CFLAGS = -O0 -Wall

# Two builds:
#   mini_server          — with symbols (for reference)
#   mini_server_stripped  — stripped (the main exercise target)
#
# The student should analyze the stripped build first, pretending
# they don't have the source. The unstripped build is for checking
# their work afterward.

all: mini_server mini_server_stripped

mini_server: mini_server.c
	$(CC) $(CFLAGS) -o $@ $<

mini_server_stripped: mini_server.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

clean:
	rm -f mini_server mini_server_stripped

.PHONY: all clean
