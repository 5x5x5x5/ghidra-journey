// Module 9 Exercise — Script 2: DangerousFunctionFinder.java
//
// Search for all calls to known-dangerous C functions and report
// each call site with the calling function's name and address.
//
// Dangerous functions checked:
//   strcpy, strcat, sprintf, vsprintf, gets, scanf
//
// This script demonstrates:
//   - Iterating over functions and resolving thunks (PLT stubs)
//   - Following cross-references (references TO a function)
//   - Resolving the calling function from a reference address
//
// Why not just look the name up in the symbol table? Because
// SymbolTable.getSymbols("strcpy") skips default thunks, and in a
// dynamically linked binary every call goes through a thunk. You would
// get zero results and a false sense of security.
//
// @category Module09

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.symbol.Reference;

import java.util.LinkedHashMap;
import java.util.Map;

public class DangerousFunctionFinder extends GhidraScript {

    // Map of dangerous function names to risk descriptions
    private static final Map<String, String> DANGEROUS = new LinkedHashMap<>();
    static {
        DANGEROUS.put("strcpy",   "Buffer overflow — no bounds checking");
        DANGEROUS.put("strcat",   "Buffer overflow — no bounds checking");
        DANGEROUS.put("sprintf",  "Buffer overflow — no bounds on output");
        DANGEROUS.put("vsprintf", "Buffer overflow — no bounds on output");
        DANGEROUS.put("gets",     "Always vulnerable — reads unlimited input");
        DANGEROUS.put("scanf",    "Buffer overflow if the format has a bare %s");
    }

    // glibc's headers quietly redirect scanf to a versioned name such as
    // __isoc99_scanf or __isoc23_scanf. Strip that prefix before matching.
    private static String baseName(String name) {
        return name.replaceFirst("^__isoc\\d+_", "");
    }

    @Override
    protected void run() throws Exception {
        println("=== Dangerous Function Finder ===");

        FunctionManager funcMgr = currentProgram.getFunctionManager();
        int totalFindings = 0;

        // getFunctions(true) includes the PLT thunks. A thunk reports the
        // name of the function it forwards to, so matching on getName()
        // works for dynamic and static binaries alike.
        for (Function func : funcMgr.getFunctions(true)) {
            monitor.checkCancelled();

            String risk = DANGEROUS.get(baseName(func.getName()));
            if (risk == null) {
                continue;
            }

            // Every reference TO the function's entry point
            for (Reference ref : getReferencesTo(func.getEntryPoint())) {
                if (!ref.getReferenceType().isCall()) {
                    continue;
                }

                // Which function contains this call site?
                Function caller =
                    funcMgr.getFunctionContaining(ref.getFromAddress());
                if (caller != null && caller.isThunk()) {
                    continue;  // one stub forwarding to another
                }
                String callerName =
                    (caller != null) ? caller.getName() : "<no function>";

                println(String.format("  [!] %s() called from %s at %s",
                    func.getName(), callerName, ref.getFromAddress()));
                println("       Risk: " + risk);
                totalFindings++;
            }
        }

        if (totalFindings == 0) {
            println("No dangerous function calls found.");
        } else {
            println(String.format("Found %d dangerous call site(s).", totalFindings));
        }
    }
}
