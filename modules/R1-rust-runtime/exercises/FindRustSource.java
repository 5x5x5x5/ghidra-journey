// Lists the source locations that Rust left in the binary, and the code that uses them.
//
// Module R1 exercise script. Every operation that can panic points to a small
// structure with the place in the source code:
//
//     pointer to the file name | length of the name | line (4 bytes) | column (4 bytes)
//
// The structures survive stripping, because the panic message needs them.
// This script finds them, labels each one like src_ledger_rs_18_27, and prints
// which function uses it. The standard library has hundreds of its own, so
// those are only counted.
//
// @category Rust
// @author Ghidra Journey

import java.nio.charset.StandardCharsets;
import java.util.Set;
import java.util.TreeSet;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressOutOfBoundsException;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryAccessException;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.SourceType;

public class FindRustSource extends GhidraScript {

    private static final int LOCATION_SIZE = 24;
    private static final int MAX_NAME = 300;

    @Override
    public void run() throws Exception {
        if (currentProgram.getDefaultPointerSize() != 8) {
            printerr("This script expects a 64-bit program.");
            return;
        }
        int own = 0;
        int library = 0;
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            // The structures contain pointers, so the system has to adjust
            // them when it loads the program. Those live in .data.rel.ro.
            if (!block.isInitialized() || !block.getName().startsWith(".data")) {
                continue;
            }
            Address at = block.getStart();
            while (at.compareTo(block.getEnd()) < 0 &&
                block.getEnd().subtract(at) >= LOCATION_SIZE - 1) {
                monitor.checkCancelled();
                String file = readFileName(at);
                if (file == null) {
                    at = at.add(8);
                    continue;
                }
                int line = getInt(at.add(16));
                int column = getInt(at.add(20));
                // The library's paths start like this on every computer.
                if (file.startsWith("/rustc/") || file.startsWith("/cargo/registry/")) {
                    library++;
                }
                else {
                    own++;
                    println(file + ":" + line + ":" + column + "  at " + at + "  used by " +
                        usersOf(at));
                }
                label(at, file, line, column);
                at = at.add(LOCATION_SIZE);
            }
        }
        println(own + " location(s) in the program's own code, " + library +
            " in the standard library and its dependencies.");
    }

    // Returns the file name if a location structure starts here, or null.
    private String readFileName(Address at) {
        try {
            long length = getLong(at.add(8));
            int line = getInt(at.add(16));
            int column = getInt(at.add(20));
            if (length < 4 || length > MAX_NAME || line < 1 || line > 1_000_000 || column < 1 ||
                column > 10_000) {
                return null;
            }
            byte[] raw = getBytes(toAddr(getLong(at)), (int) length);
            String name = new String(raw, StandardCharsets.UTF_8);
            return name.endsWith(".rs") ? name : null;
        }
        catch (MemoryAccessException | AddressOutOfBoundsException e) {
            return null; // The first value wasn't a pointer
        }
    }

    private Set<String> usersOf(Address location) {
        Set<String> users = new TreeSet<>();
        for (Reference reference : getReferencesTo(location)) {
            Address from = reference.getFromAddress();
            Function function = getFunctionContaining(from);
            users.add(function != null ? function.getName() : "code at " + from +
                " (not in a function)");
        }
        return users;
    }

    private void label(Address at, String file, int line, int column) throws Exception {
        String name = file.substring(file.lastIndexOf('/') + 1).replaceAll("[^A-Za-z0-9]", "_");
        createLabel(at, "src_" + name + "_" + line + "_" + column, true, SourceType.USER_DEFINED);
    }
}
