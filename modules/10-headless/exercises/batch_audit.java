// Module 10 Exercise: batch_audit.java
//
// A headless postScript that runs a security audit on each imported
// binary. Designed to be used with analyzeHeadless in import mode.
//
// Reports:
//   - Function count
//   - Calls to dangerous functions (strcpy, sprintf, gets, etc.)
//   - Interesting strings (URLs, file paths, IP addresses)
//
// Usage with analyzeHeadless:
//   analyzeHeadless /path/to/project ProjectName \
//       -import /path/to/binaries/ \
//       -recursive \
//       -postScript batch_audit.java
//
// Output goes to stdout (or a log file if redirected).
//
// @category Module10

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

import java.util.regex.Pattern;
import java.util.regex.Matcher;

public class batch_audit extends GhidraScript {

    private static final String[] DANGEROUS_FUNCS = {
        "strcpy", "strcat", "sprintf", "gets", "scanf", "vsprintf"
    };

    // Simple patterns for interesting strings
    private static final Pattern URL_PATTERN =
        Pattern.compile("https?://[\\w./\\-]+");
    private static final Pattern IP_PATTERN =
        Pattern.compile("\\b\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\b");
    private static final Pattern PATH_PATTERN =
        Pattern.compile("/(?:etc|tmp|var|home|usr|bin|dev)/[\\w./\\-]+");

    @Override
    protected void run() throws Exception {
        String progName = currentProgram.getName();
        println("");
        println("========================================");
        println("AUDIT: " + progName);
        println("========================================");

        // 1. Function count
        int funcCount = currentProgram.getFunctionManager().getFunctionCount();
        println("Functions identified: " + funcCount);

        // 2. Check for dangerous function calls
        println("");
        println("--- Dangerous Function Calls ---");
        int dangerCount = 0;

        for (String name : DANGEROUS_FUNCS) {
            if (monitor.isCancelled()) return;

            SymbolIterator symbols =
                currentProgram.getSymbolTable().getSymbols(name);

            while (symbols.hasNext()) {
                Symbol sym = symbols.next();
                ReferenceIterator refs =
                    currentProgram.getReferenceManager()
                        .getReferencesTo(sym.getAddress());

                while (refs.hasNext()) {
                    Reference ref = refs.next();
                    if (ref.getReferenceType().isCall()) {
                        Function caller =
                            currentProgram.getFunctionManager()
                                .getFunctionContaining(ref.getFromAddress());
                        String callerName = (caller != null)
                            ? caller.getName() : "???";
                        println(String.format("  [!] %s() called from %s @ %s",
                                name, callerName, ref.getFromAddress()));
                        dangerCount++;
                    }
                }
            }
        }

        if (dangerCount == 0) {
            println("  (none found)");
        } else {
            println(String.format("  Total: %d dangerous call(s)", dangerCount));
        }

        // 3. Scan defined strings for interesting patterns
        println("");
        println("--- Interesting Strings ---");
        int stringCount = 0;

        DataIterator dataIter =
            currentProgram.getListing().getDefinedData(true);

        while (dataIter.hasNext() && !monitor.isCancelled()) {
            Data data = dataIter.next();
            if (!data.hasStringValue()) continue;

            String value = data.getDefaultValueRepresentation();
            // Strip quotes from Ghidra's representation
            if (value.startsWith("\"") && value.endsWith("\"")) {
                value = value.substring(1, value.length() - 1);
            }

            boolean interesting = false;
            String reason = "";

            Matcher urlMatch = URL_PATTERN.matcher(value);
            if (urlMatch.find()) {
                interesting = true;
                reason = "URL";
            }

            Matcher ipMatch = IP_PATTERN.matcher(value);
            if (ipMatch.find()) {
                interesting = true;
                reason += (reason.isEmpty() ? "" : ", ") + "IP address";
            }

            Matcher pathMatch = PATH_PATTERN.matcher(value);
            if (pathMatch.find()) {
                interesting = true;
                reason += (reason.isEmpty() ? "" : ", ") + "file path";
            }

            if (interesting) {
                println(String.format("  [%s] %s @ %s",
                        reason, value, data.getAddress()));
                stringCount++;
            }
        }

        if (stringCount == 0) {
            println("  (none found)");
        } else {
            println(String.format("  Total: %d interesting string(s)", stringCount));
        }

        // Summary
        println("");
        println(String.format("SUMMARY: %s — %d functions, %d dangerous calls, %d interesting strings",
                progName, funcCount, dangerCount, stringCount));
        println("");
    }
}
