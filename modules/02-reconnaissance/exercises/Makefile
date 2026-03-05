CC = gcc
CFLAGS = -O0 -Wall

# Four builds of the same source, each revealing different information
# to reconnaissance tools.
#
#   target_default  — dynamic linking, symbols intact
#   target_static   — static linking, symbols intact
#   target_stripped  — dynamic linking, symbols removed
#   target_bare     — static linking, symbols removed (worst case)

all: target_default target_static target_stripped target_bare

target_default: recon_target.c
	$(CC) $(CFLAGS) -o $@ $<

target_static: recon_target.c
	$(CC) $(CFLAGS) -static -o $@ $<

target_stripped: recon_target.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

target_bare: recon_target.c
	$(CC) $(CFLAGS) -static -o $@ $< && strip $@

clean:
	rm -f target_default target_static target_stripped target_bare

.PHONY: all clean
