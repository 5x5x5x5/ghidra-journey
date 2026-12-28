// Module 10 Exercise: batch_audit.java
//
// A headless postScript that runs a security audit on each imported
// binary. Designed to be used with analyzeHeadless in import mode.
//
// Reports:
//   - Function count (import stubs counted separately)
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
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.symbol.Reference;
import ghidra.program.util.DefinedStringIterator;

import java.util.ArrayList;
import java.util.List;
import java.util.Set;
import java.util.regex.Pattern;

public class batch_audit extends GhidraScript {

    private static final Set<String> DANGEROUS_FUNCS = Set.of(
        "strcpy", "strcat", "sprintf", "vsprintf", "gets", "scanf");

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

        FunctionManager funcMgr = currentProgram.getFunctionManager();

        // 1. Count functions, keeping import stubs (thunks) separate, and
        // 2. collect calls to dangerous functions along the way.
        int funcCount = 0;
        int thunkCount = 0;
        List<String> dangerousCalls = new ArrayList<>();

        for (Function func : funcMgr.getFunctions(true)) {
            monitor.checkCancelled();

            if (func.isThunk()) {
                thunkCount++;
            } else {
                funcCount++;
            }

            // glibc redirects scanf to __isoc99_scanf or __isoc23_scanf
            String name = func.getName().replaceFirst("^__isoc\\d+_", "");
            if (!DANGEROUS_FUNCS.contains(name)) {
                continue;
            }

            for (Reference ref : getReferencesTo(func.getEntryPoint())) {
                Function caller =
                    funcMgr.getFunctionContaining(ref.getFromAddress());
                if (!ref.getReferenceType().isCall() ||
                    (caller != null && caller.isThunk())) {
                    continue;
                }
                dangerousCalls.add(String.format("  [!] %s() called from %s @ %s",
                    name, (caller != null) ? caller.getName() : "???",
                    ref.getFromAddress()));
            }
        }

        println("Functions identified: " + funcCount +
            " (plus " + thunkCount + " thunks)");

        println("");
        println("--- Dangerous Function Calls ---");
        dangerousCalls.forEach(this::println);
        println("  Total: " + dangerousCalls.size());

        // 3. Scan defined strings for interesting patterns
        println("");
        println("--- Interesting Strings ---");
        int stringCount = 0;

        for (Data data : DefinedStringIterator.forProgram(currentProgram)) {
            monitor.checkCancelled();

            String value = data.getDefaultValueRepresentation();
            List<String> reasons = new ArrayList<>();
            if (URL_PATTERN.matcher(value).find()) {
                reasons.add("URL");
            }
            if (IP_PATTERN.matcher(value).find()) {
                reasons.add("IP address");
            }
            if (PATH_PATTERN.matcher(value).find()) {
                reasons.add("file path");
            }

            if (!reasons.isEmpty()) {
                println(String.format("  [%s] %s @ %s",
                    String.join(", ", reasons), value, data.getAddress()));
                stringCount++;
            }
        }
        println("  Total: " + stringCount);

        // Summary
        println("");
        println(String.format("SUMMARY: %s — %d functions, %d dangerous calls, %d interesting strings",
                progName, funcCount, dangerousCalls.size(), stringCount));
        println("");
    }
}
