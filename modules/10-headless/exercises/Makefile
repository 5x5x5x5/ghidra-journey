# Builds binaries from earlier modules and gathers them in one directory
# for analyzeHeadless to import. There is no C source in this module.

MODULES = ../..
TARGETS = \
	$(MODULES)/02-reconnaissance/exercises/target_default \
	$(MODULES)/02-reconnaissance/exercises/target_stripped \
	$(MODULES)/03-first-contact/exercises/call_chain \
	$(MODULES)/05-data-types/exercises/network_structs \
	$(MODULES)/06-xrefs-and-graphs/exercises/mini_server_stripped \
	$(MODULES)/09-scripting/exercises/script_target

all: audit_targets

audit_targets: $(TARGETS)
	mkdir -p $@
	cp $(TARGETS) $@/

# Each binary is built by its own module's Makefile
$(TARGETS):
	$(MAKE) -C $(dir $@) $(notdir $@)

clean:
	rm -rf audit_targets

.PHONY: all clean
