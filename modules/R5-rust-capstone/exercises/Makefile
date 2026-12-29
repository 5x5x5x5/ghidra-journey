RUSTC = rustc
# panic=abort leaves out the cleanup code for panics. Many malware authors
# choose it, because the file gets smaller.
RUSTFLAGS = --edition 2024 -C opt-level=s -C codegen-units=1 -C panic=abort \
            -C debuginfo=0

# A trick on the analyst. You'll find out what it does in the exercise.
COMMIT = $(shell $(RUSTC) -vV | sed -n 's/^commit-hash: //p')
DISGUISE = --remap-path-prefix courier.rs=/rustc/$(COMMIT)/library/std/src/sys/relay.rs

all: courier

courier: courier.rs
	$(RUSTC) $(RUSTFLAGS) $(DISGUISE) -C strip=symbols -o $@ $<

clean:
	rm -f courier *.parcel

.PHONY: all clean
