RUSTC = rustc
# Optimize for size. Loops keep their shape that way, which makes them easier
# to read than at the usual opt-level=3. Many real programs do the same.
RUSTFLAGS = --edition 2024 -C opt-level=s -C codegen-units=1 -C panic=unwind \
            -C debuginfo=0

all: ledger ledger_named

# The one to analyze: no symbols at all
ledger: ledger.rs
	$(RUSTC) $(RUSTFLAGS) -C strip=symbols -o $@ $<

# The same code with function names, to check your work
ledger_named: ledger.rs
	$(RUSTC) $(RUSTFLAGS) -C strip=debuginfo -o $@ $<

clean:
	rm -f ledger ledger_named

.PHONY: all clean
