// Searches the program for constants that give away well-known algorithms.
//
// Module 13 exercise script. Add your own entries to SIGNATURES as you meet
// new algorithms.
//
// What it can't find: algorithms without constants (RC4), tables that are
// built at runtime, and constants the author has changed. No hits doesn't
// mean no crypto.
//
//@author Ghidra Journey
//@category Analysis

import java.util.Set;
import java.util.TreeSet;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;

public class FindConstants extends GhidraScript {

    // How far before a match to look for the start of its table, in bytes
    private static final int MAX_TABLE = 2048;

    private record Signature(String algorithm, String what, byte[] bytes) {}

    private static final Signature[] SIGNATURES = {
        // 32-bit numbers. These turn up in instructions as well as in data.
        word("CRC-32", "polynomial", 0xEDB88320),
        word("CRC-32", "lookup table, entry 1", 0x77073096),
        word("CRC-32C", "polynomial", 0x82F63B78),
        word("FNV-1/FNV-1a", "offset basis", 0x811C9DC5),
        word("FNV-1/FNV-1a", "prime", 0x01000193),
        word("MD5, SHA-1, or RIPEMD-160", "initial state", 0x67452301),
        word("MD5", "round constant 0", 0xD76AA478),
        word("SHA-1", "round constant 0", 0x5A827999),
        word("SHA-256", "initial state", 0x6A09E667),
        word("SHA-256", "round constant 0", 0x428A2F98),
        word("TEA/XTEA", "delta", 0x9E3779B9),
        word("TEA/XTEA", "delta, negated", 0x61C88647),
        word("Blowfish", "first P-array entry", 0x243F6A88),
        // Byte sequences. These are nearly always in a data section.
        bytes("AES", "S-box", 0x63, 0x7C, 0x77, 0x7B, 0xF2, 0x6B, 0x6F, 0xC5),
        bytes("AES", "inverse S-box", 0x52, 0x09, 0x6A, 0xD5, 0x30, 0x36, 0xA5, 0x38),
        text("Salsa20/ChaCha20", "state constant", "expand 32-byte k"),
        text("Base64", "standard alphabet", "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdef"),
    };

    @Override
    public void run() throws Exception {
        int hits = 0;
        for (Signature signature : SIGNATURES) {
            for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
                if (!block.isInitialized() || !block.isLoaded()) {
                    continue;
                }
                Address at = find(block, block.getStart(), signature.bytes);
                while (at != null) {
                    monitor.checkCancelled();
                    println(String.format("%s  %s (%s) %s", at, signature.algorithm,
                        signature.what, describe(at)));
                    hits++;
                    at = at.equals(block.getEnd()) ? null : find(block, at.next(), signature.bytes);
                }
            }
        }
        println("Found " + hits + " known constant(s).");
    }

    private Address find(MemoryBlock block, Address from, byte[] wanted) {
        return currentProgram.getMemory()
            .findBytes(from, block.getEnd(), wanted, null, true, monitor);
    }

    // Inside code, name the function. In data, name the functions that use it.
    private String describe(Address at) {
        Function function = getFunctionContaining(at);
        if (function != null) {
            return "in " + function.getName();
        }
        if (currentProgram.getMemory().getBlock(at).isExecute()) {
            return "in code that isn't part of any function yet";
        }
        // Code refers to the start of a table, and the match may be further in.
        AddressIterator used =
            currentProgram.getReferenceManager().getReferenceDestinationIterator(at, false);
        Address start = used.hasNext() ? used.next() : null;
        if (start == null || !start.hasSameAddressSpace(at) || at.subtract(start) > MAX_TABLE) {
            return "in data, no references nearby";
        }
        Set<String> users = new TreeSet<>();
        for (Reference reference : getReferencesTo(start)) {
            Function user = getFunctionContaining(reference.getFromAddress());
            users.add(user != null ? user.getName() : reference.getFromAddress().toString());
        }
        return "in data at " + start + ", used by " + users;
    }

    // x86-64 stores numbers with the lowest byte first
    private static Signature word(String algorithm, String what, int value) {
        return bytes(algorithm, what, value, value >> 8, value >> 16, value >> 24);
    }

    private static Signature text(String algorithm, String what, String value) {
        return bytes(algorithm, what, value.chars().toArray());
    }

    private static Signature bytes(String algorithm, String what, int... values) {
        byte[] result = new byte[values.length];
        for (int i = 0; i < values.length; i++) {
            result[i] = (byte) values[i];
        }
        return new Signature(algorithm, what, result);
    }
}
