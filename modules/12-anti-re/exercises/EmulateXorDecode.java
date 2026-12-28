// Module 12 Exercise: EmulateXorDecode.java
//
// Runs the crackme's own decode routine inside Ghidra's p-code emulator
// and prints the result. The binary itself never executes.
//
// The routine takes three arguments, which System V passes like this:
//   RDI = encoded bytes, RSI = output buffer, EDX = key byte
//
// This script demonstrates:
//   - Copying a program's memory into an emulator
//   - Setting up registers and a stack for a single function call
//   - Stopping when the function returns, then reading its output
//
// It uses PcodeEmulator. Older write-ups use EmulatorHelper, which Ghidra
// deprecated in 12.1 and has marked for removal.
//
// @category Module12

import ghidra.app.plugin.processors.sleigh.SleighLanguage;
import ghidra.app.script.GhidraScript;
import ghidra.pcode.emu.PcodeEmulator;
import ghidra.pcode.emu.PcodeThread;
import ghidra.pcode.exec.PcodeExecutorState;
import ghidra.pcode.exec.PcodeExecutorStatePiece.Reason;
import ghidra.pcode.utils.Utils;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.mem.MemoryBlock;

public class EmulateXorDecode extends GhidraScript {

    // Scratch addresses for things the real program would get from the OS.
    // They only have to stay clear of the program's own memory.
    private static final long OUTPUT_BUFFER = 0x10000000L;
    private static final long STACK_TOP     = 0x20000000L;
    private static final long RETURN_TO     = 0x30000000L;

    private static final int MAX_STEPS = 100_000;
    private static final int MAX_OUTPUT = 256;

    private SleighLanguage language;
    private PcodeThread<byte[]> thread;

    @Override
    protected void run() throws Exception {
        Address decodeFunction = askAddress("Emulate decode", "Decode function:");
        Address encodedBytes = askAddress("Emulate decode", "Encoded bytes:");
        int key = askInt("Emulate decode", "Key byte (e.g. 0x42):");

        language = (SleighLanguage) currentProgram.getLanguage();
        PcodeEmulator emulator = new PcodeEmulator(language);
        PcodeExecutorState<byte[]> memory = emulator.getSharedState();
        AddressSpace ram = currentProgram.getAddressFactory().getDefaultAddressSpace();

        // 1. Copy the program into the emulator. It starts out empty.
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            if (block.isInitialized() && !block.isOverlay()) {
                int size = (int) block.getSize();
                memory.setVar(block.getStart(), size, false,
                    getBytes(block.getStart(), size));
            }
        }

        // 2. Zero the output buffer, and put a fake return address on the
        //    stack, as if some caller had just executed CALL.
        memory.setVar(ram, OUTPUT_BUFFER, MAX_OUTPUT, false, new byte[MAX_OUTPUT]);
        memory.setVar(ram, STACK_TOP, 8, false, Utils.longToBytes(RETURN_TO, 8, false));

        // 3. Load the arguments and point the thread at the function.
        thread = emulator.newThread();
        setRegister("RSP", STACK_TOP);
        setRegister("RBP", STACK_TOP);
        setRegister("RDI", encodedBytes.getOffset());
        setRegister("RSI", OUTPUT_BUFFER);
        setRegister("RDX", key);
        thread.overrideCounter(decodeFunction);
        thread.overrideContextWithDefault();

        // 4. Step until the function returns to our fake address.
        int steps = 0;
        while (thread.getCounter().getOffset() != RETURN_TO) {
            monitor.checkCancelled();
            if (++steps > MAX_STEPS) {
                printerr("Gave up after " + MAX_STEPS + " instructions");
                return;
            }
            thread.stepInstruction();
        }

        // 5. Read back what the function wrote, up to the terminator.
        byte[] output = memory.getVar(ram, OUTPUT_BUFFER, MAX_OUTPUT, false, Reason.INSPECT);
        StringBuilder text = new StringBuilder();
        for (byte b : output) {
            if (b == 0) {
                break;
            }
            text.append((char) (b & 0xFF));
        }
        println("Returned after " + steps + " instructions");
        println("Decoded: \"" + text + "\"");
    }

    private void setRegister(String name, long value) {
        thread.getState().setVar(language.getRegister(name),
            Utils.longToBytes(value, 8, false));
    }
}
