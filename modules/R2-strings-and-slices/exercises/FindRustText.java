// Finds the text in a Rust binary that Ghidra's string search misses.
//
// Module R2 exercise script. Rust strings have no zero byte at the end, so
// Ghidra can't tell where one stops and the next begins. The length is always
// somewhere, though. This script looks in three places:
//
//   template  the format string of println! and similar macros. A length byte
//             comes before each piece of text, and 0xC0 or above stands for a value
//   slice     a pointer and a length next to each other in data
//   code      an instruction that loads the address of some text, with an
//             instruction that loads the length close to it
//
// The results are printed and stored as comments, which also show up in the
// Listing next to the instructions that use the text. The template format is
// the one in rustc 1.100. Other versions store it differently.
//
// @category Rust
// @author Ghidra Journey

import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.StandardCharsets;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressIterator;
import ghidra.program.model.address.AddressOutOfBoundsException;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.MemoryAccessException;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.Reference;

public class FindRustText extends GhidraScript {

    private static final int MAX_TEXT = 2000;
    private static final int NEARBY = 6; // instructions to check on each side

    // The register for the length comes right after the one for the pointer.
    // RAX and RDX are the pair for a returned slice.
    private static final Map<String, String> LENGTH_REGISTER = Map.of("RDI", "RSI", "RSI", "RDX",
        "RDX", "RCX", "RCX", "R8", "R8", "R9", "RAX", "RDX");

    private final Map<Address, String> found = new TreeMap<>();

    @Override
    public void run() throws Exception {
        if (currentProgram.getDefaultPointerSize() != 8) {
            printerr("This script expects a 64-bit program.");
            return;
        }
        findInData();
        findInCode();
        for (Map.Entry<Address, String> entry : found.entrySet()) {
            println(entry.getKey() + "  " + entry.getValue() + "  used by " +
                usersOf(entry.getKey()));
            setPreComment(entry.getKey(), entry.getValue());
        }
        println("Found " + found.size() + " piece(s) of text.");
    }

    private void findInData() throws Exception {
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            if (!block.isInitialized() || !block.getName().startsWith(".data")) {
                continue;
            }
            for (Address at = block.getStart(); block.getEnd().subtract(at) >= 15; at =
                at.add(8)) {
                monitor.checkCancelled();
                Address target = toAddr(getLong(at));
                long length = getLong(at.add(8));
                String text = length >= 2 ? readText(target, length) : null;
                // File names are the business of FindRustSource.java.
                if (text != null && !text.endsWith(".rs")) {
                    found.putIfAbsent(target, "slice: " + quote(text));
                }
            }
        }
    }

    private void findInCode() throws Exception {
        for (Instruction load : currentProgram.getListing().getInstructions(true)) {
            monitor.checkCancelled();
            if (!load.getMnemonicString().equals("LEA") || load.getRegister(0) == null) {
                continue;
            }
            for (Reference reference : load.getReferencesFrom()) {
                Address target = reference.getToAddress();
                MemoryBlock block = currentProgram.getMemory().getBlock(target);
                if (block == null || !block.getName().equals(".rodata")) {
                    continue;
                }
                String text = readTemplate(target);
                if (text != null) {
                    found.put(target, "template: " + quote(text));
                    continue;
                }
                long length = findLength(load);
                text = readText(target, length);
                // Without values, println! passes the length times 2, plus 1.
                // It's that form if the text ends in a line break at half the
                // length, or if the full length runs into other text.
                String half = (length & 1) == 1 ? readText(target, length >> 1) : null;
                if (half != null &&
                    (text == null || half.endsWith("\n") || runsIntoNext(target, length))) {
                    text = half;
                }
                if (text != null) {
                    found.putIfAbsent(target, "code: " + quote(text));
                }
            }
        }
    }

    // True if something else in the program points into this text.
    private boolean runsIntoNext(Address text, long length) {
        AddressIterator used = currentProgram.getReferenceManager()
                .getReferenceDestinationIterator(text.add(1), true);
        return used.hasNext() && used.next().compareTo(text.add(length)) < 0;
    }

    // Looks for "MOV <length register>, <number>" around the given instruction.
    private long findLength(Instruction load) {
        String wanted = LENGTH_REGISTER.get(load.getRegister(0).getName());
        if (wanted == null) {
            return -1;
        }
        Instruction before = load;
        Instruction after = load;
        for (int i = 0; i < NEARBY; i++) {
            after = after == null ? null : after.getNext();
            before = before == null ? null : before.getPrevious();
            for (Instruction candidate : new Instruction[] { after, before }) {
                if (candidate == null || !candidate.getMnemonicString().equals("MOV")) {
                    continue;
                }
                Register register = candidate.getRegister(0);
                Scalar value = candidate.getScalar(1);
                if (register != null && value != null &&
                    register.getBaseRegister().getName().equals(wanted)) {
                    return value.getUnsignedValue();
                }
            }
        }
        return -1;
    }

    // Decodes a format template. Returns null if the bytes don't follow the
    // rules, or if there is no text in it.
    private String readTemplate(Address start) {
        StringBuilder out = new StringBuilder();
        boolean hasText = false;
        boolean hasValue = false;
        boolean afterText = false;
        try {
            Address at = start;
            while (out.length() < MAX_TEXT) {
                int kind = getByte(at) & 0xFF;
                at = at.add(1);
                if (kind == 0) {
                    return hasText && hasValue ? out.toString() : null;
                }
                if (kind <= 0x80) {
                    // The compiler joins neighboring pieces of text. Two in a
                    // row mean that these bytes are something else.
                    if (afterText) {
                        return null;
                    }
                    afterText = true;
                    int length = kind;
                    if (kind == 0x80) { // long text: the length is in the next 2 bytes
                        length = getShort(at) & 0xFFFF;
                        at = at.add(2);
                    }
                    String text = readText(at, length);
                    if (text == null) {
                        return null;
                    }
                    out.append(text);
                    hasText = true;
                    at = at.add(length);
                }
                else if (kind >= 0xC0) {
                    out.append("{}");
                    hasValue = true;
                    afterText = false;
                    // Bit 0: flags (4 bytes). Bits 1 to 3: width, precision,
                    // argument number (2 bytes each).
                    at = at.add(((kind & 1) != 0 ? 4 : 0) + 2 * Integer.bitCount(kind & 0x0E));
                }
                else {
                    return null;
                }
            }
        }
        catch (MemoryAccessException | AddressOutOfBoundsException e) {
            // Ran off the end of the block
        }
        return null;
    }

    private Set<String> usersOf(Address text) {
        Set<String> users = new TreeSet<>();
        for (Reference reference : getReferencesTo(text)) {
            Address from = reference.getFromAddress();
            Function function = getFunctionContaining(from);
            if (function != null || getInstructionAt(from) != null) {
                users.add(function != null ? function.getName() : from.toString());
            }
        }
        return users;
    }

    // Returns the text if all of its bytes are readable UTF-8, or null.
    private String readText(Address at, long length) {
        if (length < 1 || length > MAX_TEXT) {
            return null;
        }
        try {
            byte[] raw = getBytes(at, (int) length);
            String text =
                StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(raw)).toString();
            boolean readable =
                text.chars().allMatch(c -> c >= 0x20 && c != 0x7F || c == '\n' || c == '\t');
            return readable ? text : null;
        }
        catch (MemoryAccessException | AddressOutOfBoundsException | CharacterCodingException e) {
            return null;
        }
    }

    private String quote(String text) {
        return '"' + text.replace("\n", "\\n").replace("\t", "\\t") + '"';
    }
}
