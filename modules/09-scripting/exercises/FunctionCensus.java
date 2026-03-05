// Module 9 Exercise — Script 1: FunctionCensus.java
//
// Enumerate all functions in the current program. For each function,
// print its name, address, instruction count, and whether it has
// any callers (references to it). Functions with no callers are
// potentially dead code or callback functions.
//
// To run: Open in Ghidra's Script Manager, or place in
// ~/ghidra_scripts/ and run from the Script Manager toolbar.
//
// @category Module09

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.address.AddressSetView;

public class FunctionCensus extends GhidraScript {

    @Override
    protected void run() throws Exception {
        int totalFunctions = 0;
        int orphanCount = 0;

        println("=== Function Census ===");
        println(String.format("%-40s %-12s %-6s %s",
                "Name", "Address", "Insns", "Callers"));
        println("-".repeat(80));

        FunctionIterator iter = currentProgram.getFunctionManager().getFunctions(true);

        while (iter.hasNext() && !monitor.isCancelled()) {
            Function func = iter.next();
            totalFunctions++;

            // Count instructions in this function
            int instrCount = 0;
            AddressSetView body = func.getBody();
            InstructionIterator instrIter =
                currentProgram.getListing().getInstructions(body, true);
            while (instrIter.hasNext()) {
                instrIter.next();
                instrCount++;
            }

            // Count callers (references TO this function's entry point)
            int callerCount = 0;
            ReferenceIterator refIter =
                currentProgram.getReferenceManager()
                    .getReferencesTo(func.getEntryPoint());
            while (refIter.hasNext()) {
                Reference ref = refIter.next();
                if (ref.getReferenceType().isCall()) {
                    callerCount++;
                }
            }

            String orphanMarker = (callerCount == 0) ? " <-- NO CALLERS" : "";
            if (callerCount == 0) {
                orphanCount++;
            }

            println(String.format("%-40s %-12s %-6d %d%s",
                    func.getName(),
                    func.getEntryPoint().toString(),
                    instrCount,
                    callerCount,
                    orphanMarker));
        }

        println("-".repeat(80));
        println(String.format("Total functions: %d", totalFunctions));
        println(String.format("Functions with no callers (orphans): %d", orphanCount));
    }
}
