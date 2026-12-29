// Finds the vtables of Rust trait objects, and the functions in them.
//
// Module R4 exercise script. A vtable is an array of 8-byte values:
//
//     drop function (or 0) | size of the type | alignment | method 1 | method 2 | ...
//
// Most of these functions are only reached through the vtable, so Ghidra often
// hasn't made functions of them. The script creates the missing ones, labels
// each vtable, and prints what it found. The standard library's vtables come
// out as well. Look at who uses a vtable to tell them apart.
//
// @category Rust
// @author Ghidra Journey

import java.util.Set;
import java.util.TreeSet;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;

public class FindVtables extends GhidraScript {

    private static final long MAX_SIZE = 0x10000;
    private static final long MAX_ALIGN = 64;

    @Override
    public void run() throws Exception {
        if (currentProgram.getDefaultPointerSize() != 8) {
            printerr("This script expects a 64-bit program.");
            return;
        }
        int count = 0;
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            if (!block.getName().equals(".data.rel.ro")) {
                continue;
            }
            for (Address at = block.getStart(); block.getEnd().subtract(at) >= 31; at = at.add(8)) {
                monitor.checkCancelled();
                if (isHeader(block, at) && isCode(getLong(at.add(24)))) {
                    report(block, at);
                    count++;
                }
            }
        }
        println("Found " + count + " vtable(s).");
    }

    // Drop function, size, and alignment. An alignment is always a power of
    // two, and the size is always a multiple of it. A type of size 0 has
    // nothing to drop. That rule matters: without it, the last method of one
    // vtable and the start of the next would look like a header.
    private boolean isHeader(MemoryBlock block, Address at) throws Exception {
        if (block.getEnd().subtract(at) < 31) {
            return false;
        }
        long drop = getLong(at);
        long size = getLong(at.add(8));
        long align = getLong(at.add(16));
        return (drop == 0 || isCode(drop) && size > 0) && size >= 0 && size <= MAX_SIZE && align >= 1 &&
            align <= MAX_ALIGN && Long.bitCount(align) == 1 && size % align == 0;
    }

    private boolean isCode(long value) {
        MemoryBlock block = currentProgram.getMemory().getBlock(toAddr(value));
        return value != 0 && block != null && block.isExecute();
    }

    private void report(MemoryBlock block, Address table) throws Exception {
        StringBuilder methods = new StringBuilder();
        Address slot = table.add(24);
        // The methods end where something else starts: a value that isn't an
        // address in code, or the header of the next vtable.
        while (block.getEnd().subtract(slot) >= 7 && isCode(getLong(slot)) &&
            !isHeader(block, slot)) {
            methods.append(String.format("  +0x%x %s", slot.subtract(table), nameAt(getLong(slot))));
            slot = slot.add(8);
        }
        String drop = getLong(table) == 0 ? "none" : nameAt(getLong(table));
        createLabel(table, "vtable_" + table, true);
        println("vtable_" + table + "  size " + getLong(table.add(8)) + "  drop " + drop +
            "  methods:" + methods + "  used by " + usersOf(table));
    }

    private String nameAt(long value) {
        Address entry = toAddr(value);
        if (getFunctionAt(entry) == null) {
            disassemble(entry);
            createFunction(entry, null);
        }
        Function function = getFunctionAt(entry);
        return function != null ? function.getName() : entry.toString();
    }

    private Set<String> usersOf(Address table) {
        Set<String> users = new TreeSet<>();
        for (Reference reference : getReferencesTo(table)) {
            Address from = reference.getFromAddress();
            Function function = getFunctionContaining(from);
            if (function != null || getInstructionAt(from) != null) {
                users.add(function != null ? function.getName() : from.toString());
            }
        }
        return users;
    }
}
