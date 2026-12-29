CC = gcc
# -O2 and stripped, like most real samples.
# -fstack-protector-strong and -U_FORTIFY_SOURCE are spelled out because
# distributions disagree on the defaults, and both change what you see.
CFLAGS = -std=c11 -Wall -Wextra -O2 -fstack-protector-strong -U_FORTIFY_SOURCE

all: field_sample

field_sample: field_sample.c
	$(CC) $(CFLAGS) -s -o $@ $<

clean:
	rm -f field_sample

.PHONY: all clean
