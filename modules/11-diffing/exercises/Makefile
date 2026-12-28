CC = gcc
CFLAGS = -O0 -Wall

# All three are stripped, so the student has to match functions up
# without names.
#
#   cipher_v1          — the original
#   cipher_v1_rekeyed  — same source, different XOR key (same layout)
#   cipher_v2          — a real new release (functions added and moved)

all: cipher_v1 cipher_v1_rekeyed cipher_v2

cipher_v1: cipher_v1.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

cipher_v1_rekeyed: cipher_v1.c
	$(CC) $(CFLAGS) -DXOR_KEY=0x3C -o $@ $< && strip $@

cipher_v2: cipher_v2.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

clean:
	rm -f cipher_v1 cipher_v1_rekeyed cipher_v2

.PHONY: all clean
