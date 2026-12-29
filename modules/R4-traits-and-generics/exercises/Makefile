RUSTC = rustc
# Everything except the optimization level, which differs below
RUSTFLAGS = --edition 2024 -C codegen-units=1 -C panic=unwind -C debuginfo=0

all: workshop workshop_named workshop_fast

# The one to analyze: optimized for size, no symbols
workshop: workshop.rs
	$(RUSTC) $(RUSTFLAGS) -C opt-level=s -C strip=symbols -o $@ $<

# The same code with function names, to check your work
workshop_named: workshop.rs
	$(RUSTC) $(RUSTFLAGS) -C opt-level=s -C strip=debuginfo -o $@ $<

# Optimized for speed, for the task about vectorized loops
workshop_fast: workshop.rs
	$(RUSTC) $(RUSTFLAGS) -C opt-level=3 -C strip=debuginfo -o $@ $<

clean:
	rm -f workshop workshop_named workshop_fast

.PHONY: all clean
