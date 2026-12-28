// Module 9 Exercise — Script 1: FunctionCensus.java
//
// Enumerate all functions in the current program. For each function,
// print its name, address, instruction count, and how many call sites
// reach it. Functions nobody calls directly are worth a second look:
// some are dead code, others are only reached through a pointer.
//
// This script demonstrates:
//   - Iterating over functions and their instructions
//   - Telling your target's code apart from thunks (import stubs)
//   - Telling call references apart from data references
//
// To run: Open in Ghidra's Script Manager, or place in
// ~/ghidra_scripts/ and run from the Script Manager toolbar.
//
// @category Module09

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;

public class FunctionCensus extends GhidraScript {

    @Override
    protected void run() throws Exception {
        int functionCount = 0;
        int thunkCount = 0;
        int orphanCount = 0;

        println("=== Function Census ===");
        println(String.format("%-40s %-12s %-6s %s",
                "Name", "Address", "Insns", "Callers"));
        println("-".repeat(80));

        for (Function func : currentProgram.getFunctionManager().getFunctions(true)) {
            monitor.checkCancelled();

            // Thunks are import stubs, not the author's code. Count them,
            // but keep them out of the table.
            if (func.isThunk()) {
                thunkCount++;
                continue;
            }
            functionCount++;

            // Count instructions in this function
            int instrCount = 0;
            InstructionIterator instrIter =
                currentProgram.getListing().getInstructions(func.getBody(), true);
            while (instrIter.hasNext()) {
                instrIter.next();
                instrCount++;
            }

            // Sort references TO the entry point into calls and data. A data
            // reference means some code or table holds this function's
            // address, so it may be called through a pointer.
            int callerCount = 0;
            boolean addressTaken = false;
            for (Reference ref : getReferencesTo(func.getEntryPoint())) {
                if (ref.getReferenceType().isCall()) {
                    callerCount++;
                } else if (ref.getReferenceType().isData() &&
                        isProgramData(ref.getFromAddress())) {
                    addressTaken = true;
                }
            }

            String marker = "";
            if (callerCount == 0) {
                orphanCount++;
                marker = addressTaken
                    ? " <-- NO DIRECT CALLERS (address is referenced)"
                    : " <-- NO CALLERS";
            }

            println(String.format("%-40s %-12s %-6d %d%s",
                    func.getName(),
                    func.getEntryPoint(),
                    instrCount,
                    callerCount,
                    marker));
        }

        println("-".repeat(80));
        println(String.format("Functions: %d (plus %d thunks, not listed)",
                functionCount, thunkCount));
        println(String.format("Functions with no direct callers: %d", orphanCount));
    }

    // Every function is referenced by ELF bookkeeping: symbol tables, which
    // Ghidra keeps in overlay blocks, and the .eh_frame unwind tables. Those
    // say nothing about whether the program uses the function.
    private boolean isProgramData(Address from) {
        MemoryBlock block = currentProgram.getMemory().getBlock(from);
        return block != null && !block.isOverlay() &&
            !block.getName().startsWith(".eh_frame");
    }
}
