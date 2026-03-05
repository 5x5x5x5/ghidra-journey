# Module 10: Scaling Up — Headless Mode and Batch Analysis

## Why This Matters

The graphical Ghidra workflow — import, click Analyze, explore manually — works for one binary at a time. But real analysis scenarios often involve many binaries:
- A malware campaign with 20 samples you need to triage
- A firmware dump with 50 ELF binaries you need to audit
- A patch Tuesday where you need to diff 10 updated DLLs against their predecessors
- Building a Function ID database from a library archive with hundreds of object files

Ghidra's **headless analyzer** (`analyzeHeadless`) runs from the command line with no GUI. It imports binaries, runs the full analysis pipeline, and optionally executes scripts — all in batch mode. Combined with the scripts from Module 9, headless mode turns Ghidra into a scalable analysis engine.

## The analyzeHeadless Command

The headless analyzer lives in the Ghidra installation's `support/` directory:

```bash
$GHIDRA_HOME/support/analyzeHeadless
```

It has two main modes: **import** (add new binaries to a project) and **process** (re-analyze binaries already in a project).

### Import Mode

```bash
analyzeHeadless /path/to/projects MyProject \
    -import /path/to/binary
```

This creates (or opens) a Ghidra project at `/path/to/projects/MyProject.gpr`, imports the binary, and runs the default analyzers. The binary is now in the project, fully analyzed, ready to open in the GUI.

### Process Mode

```bash
analyzeHeadless /path/to/projects MyProject \
    -process binary_name
```

This re-analyzes a binary that's already in the project. Useful for re-running analysis after updating Ghidra or changing analysis options.

### Key Options

| Option | What It Does |
|--------|-------------|
| `-import <path>` | Import a file or directory |
| `-process <name>` | Process an already-imported binary |
| `-recursive` | Import all files in a directory tree |
| `-preScript <script>` | Run a script before analysis |
| `-postScript <script>` | Run a script after analysis |
| `-scriptPath <dir>` | Add a directory to the script search path |
| `-noanalysis` | Import without analyzing (fast, for batch import) |
| `-overwrite` | Overwrite if the file already exists in the project |
| `-processor <id>` | Specify the processor (e.g., `x86:LE:64:default`) |
| `-deleteProject` | Delete the project after processing (for one-shot scripts) |

### Practical Examples

**Import and analyze a single binary:**
```bash
analyzeHeadless ~/ghidra-projects BatchAnalysis \
    -import ./suspicious_binary
```

**Import a directory of binaries recursively:**
```bash
analyzeHeadless ~/ghidra-projects FirmwareAudit \
    -import ./firmware/bin/ \
    -recursive
```

**Run a script after analysis:**
```bash
analyzeHeadless ~/ghidra-projects Triage \
    -import ./samples/ \
    -recursive \
    -postScript DangerousFunctionFinder.java \
    -scriptPath ~/ghidra_scripts/
```

**Process an already-imported binary with a script:**
```bash
analyzeHeadless ~/ghidra-projects MyProject \
    -process malware.exe \
    -postScript xor_string_decoder.py \
    -scriptPath ~/ghidra_scripts/
```

## Script Execution in Headless Mode

Scripts run in headless mode work exactly like they do in the GUI, with a few differences:

**No GUI interaction**: Methods like `askString()`, `popup()`, or `goTo()` don't work in headless mode (there's no GUI to show dialogs or navigate). Your headless scripts should either hardcode parameters or accept them via `-scriptArg`:

```bash
analyzeHeadless ... -postScript MyScript.java arg1 arg2
```

Access script arguments in your code:
```java
String[] args = getScriptArgs();
String param = args[0]; // "arg1"
```

**Output goes to stdout/stderr**: `println()` writes to the terminal, not to a Console window. Redirect to a file for batch processing:

```bash
analyzeHeadless ... -postScript batch_audit.java > audit_results.txt 2>&1
```

**One execution per binary**: When importing a directory with `-recursive`, the postScript runs once per imported binary, with `currentProgram` set to each binary in turn.

## Building a Function ID Database

One of the most practical uses of headless mode: creating a custom Function ID (FidDb) database from a known library. This lets Ghidra automatically identify library functions in statically linked binaries.

The general workflow:
1. Obtain the library archive (`.a` file) for the specific libc version used by your target
2. Use `analyzeHeadless` to import all the object files
3. Run the FidDb creation scripts to build a signature database
4. Apply the database to your target binary

This is covered in detail in the book. The key insight is that Function ID matching is based on instruction patterns, not symbol names — so it works even when the target binary is stripped.

## Exercise: Batch Security Audit

### What to Build

This exercise uses the script at `exercises/batch_audit.java` and binaries from previous modules.

### Setup

1. Copy `batch_audit.java` to `~/ghidra_scripts/`
2. Create a directory with several exercise binaries from previous modules:

```bash
mkdir -p /tmp/audit_targets
cd /home/danny/ghidra-journey

# Build binaries from previous modules
(cd modules/02-reconnaissance/exercises && make)
(cd modules/05-data-types/exercises && make)
(cd modules/06-xrefs-and-graphs/exercises && make)

# Copy a selection of binaries
cp modules/02-reconnaissance/exercises/target_default /tmp/audit_targets/
cp modules/02-reconnaissance/exercises/target_stripped /tmp/audit_targets/
cp modules/05-data-types/exercises/network_structs /tmp/audit_targets/
cp modules/06-xrefs-and-graphs/exercises/mini_server /tmp/audit_targets/
cp modules/06-xrefs-and-graphs/exercises/mini_server_stripped /tmp/audit_targets/
```

### What to Do

**Task 1 — Single Binary Analysis**:
```bash
$GHIDRA_HOME/support/analyzeHeadless ~/ghidra-projects HeadlessExercise \
    -import /tmp/audit_targets/mini_server \
    -postScript batch_audit.java \
    -scriptPath ~/ghidra_scripts/ \
    -overwrite
```

Read the output. How many functions, dangerous calls, and interesting strings did it find?

**Task 2 — Batch Analysis**:
```bash
$GHIDRA_HOME/support/analyzeHeadless ~/ghidra-projects HeadlessExercise \
    -import /tmp/audit_targets/ \
    -recursive \
    -postScript batch_audit.java \
    -scriptPath ~/ghidra_scripts/ \
    -overwrite \
    > /tmp/audit_report.txt 2>&1
```

Open `/tmp/audit_report.txt`. Compare the results across binaries:
- Which binary has the most functions?
- Which has the most dangerous function calls?
- Which has the most interesting strings?
- Based on this automated triage, which binary would you prioritize for manual analysis?

**Task 3 — Chain Scripts**:
Run both `DangerousFunctionFinder.java` and `FunctionCensus.java` from Module 9 as postScripts:

```bash
$GHIDRA_HOME/support/analyzeHeadless ~/ghidra-projects HeadlessExercise \
    -import /tmp/audit_targets/mini_server \
    -postScript FunctionCensus.java \
    -postScript DangerousFunctionFinder.java \
    -scriptPath ~/ghidra_scripts/ \
    -overwrite
```

Both scripts run sequentially on the same binary. The output shows both reports.

**Task 4 — Open Results in the GUI**:
After headless analysis, the binaries are in the Ghidra project with full analysis. Open the GUI, open the project at `~/ghidra-projects/HeadlessExercise`, and double-click any binary. All analysis is already done — you can browse immediately without waiting for analysis.

### Check Your Understanding

- What's the difference between `-import` and `-process`? When would you use each?
- If your headless script uses `askString()` to get user input, what happens? How would you fix it?
- You have 100 firmware binaries to triage. You want to find which ones make network connections. How would you set up a headless pipeline for this?
- Why might you use `-noanalysis` when importing, and then `-process` separately?
- How does headless mode's `-postScript` interact with multiple binaries? Does the script run once or once per binary?

## Further Reading

- The Ghidra Book, Chapter 16 (Headless Analysis — full command reference, batch FidDb creation)
- `$GHIDRA_HOME/docs/analyzeHeadlessREADME.html` — Ghidra's own headless documentation
