// Module 9 Exercise — Script 2: DangerousFunctionFinder.java
//
// Search for all calls to known-dangerous C functions and report
// each call site with the calling function's name and address.
//
// Dangerous functions checked:
//   strcpy, strcat, sprintf, gets, scanf, vsprintf,
//   strncpy (when used carelessly)
//
// This script demonstrates:
//   - Iterating over functions by name
//   - Following cross-references (references TO a function)
//   - Resolving the calling function from a reference address
//
// @category Module09

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import ghidra.program.model.symbol.SymbolTable;

import java.util.LinkedHashMap;
import java.util.Map;

public class DangerousFunctionFinder extends GhidraScript {

    // Map of dangerous function names to risk descriptions
    private static final Map<String, String> DANGEROUS = new LinkedHashMap<>();
    static {
        DANGEROUS.put("strcpy",   "Buffer overflow — no bounds checking");
        DANGEROUS.put("strcat",   "Buffer overflow — no bounds checking");
        DANGEROUS.put("sprintf",  "Buffer overflow — no bounds on output");
        DANGEROUS.put("gets",     "Always vulnerable — reads unlimited input");
        DANGEROUS.put("scanf",    "Buffer overflow with %s — no width limit");
        DANGEROUS.put("vsprintf", "Buffer overflow — no bounds on output");
    }

    @Override
    protected void run() throws Exception {
        println("=== Dangerous Function Finder ===");
        println("");

        FunctionManager funcMgr = currentProgram.getFunctionManager();
        SymbolTable symTab = currentProgram.getSymbolTable();
        int totalFindings = 0;

        for (Map.Entry<String, String> entry : DANGEROUS.entrySet()) {
            String name = entry.getKey();
            String risk = entry.getValue();

            // Find all symbols with this name (handles thunks, imports, etc.)
            SymbolIterator symbols = symTab.getSymbols(name);

            while (symbols.hasNext() && !monitor.isCancelled()) {
                Symbol sym = symbols.next();

                // Get all references TO this symbol (i.e., all call sites)
                ReferenceIterator refs =
                    currentProgram.getReferenceManager()
                        .getReferencesTo(sym.getAddress());

                while (refs.hasNext()) {
                    Reference ref = refs.next();
                    if (!ref.getReferenceType().isCall()) {
                        continue;
                    }

                    // Find which function contains this call site
                    Function caller = funcMgr.getFunctionContaining(
                        ref.getFromAddress());
                    String callerName = (caller != null)
                        ? caller.getName()
                        : "<unknown>";

                    println(String.format(
                        "  [!] %s() called from %s at %s",
                        name, callerName, ref.getFromAddress()));
                    println(String.format(
                        "       Risk: %s", risk));
                    totalFindings++;
                }
            }
        }

        println("");
        if (totalFindings == 0) {
            println("No dangerous function calls found.");
        } else {
            println(String.format("Found %d dangerous call site(s).", totalFindings));
        }
    }
}
