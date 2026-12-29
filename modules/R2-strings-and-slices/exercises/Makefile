RUSTC = rustc
# Optimize for size, so that loops keep their shape. See Module R1.
RUSTFLAGS = --edition 2024 -C opt-level=s -C codegen-units=1 -C panic=unwind \
            -C debuginfo=0

all: phrasebook phrasebook_named

# The one to analyze: no symbols at all
phrasebook: phrasebook.rs
	$(RUSTC) $(RUSTFLAGS) -C strip=symbols -o $@ $<

# The same code with function names, to check your work
phrasebook_named: phrasebook.rs
	$(RUSTC) $(RUSTFLAGS) -C strip=debuginfo -o $@ $<

clean:
	rm -f phrasebook phrasebook_named

.PHONY: all clean
