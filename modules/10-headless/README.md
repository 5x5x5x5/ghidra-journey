# Module 10: Scaling Up — Headless Mode and Batch Analysis

## Why This Matters

The graphical Ghidra workflow — import, click Analyze, explore manually — works for one binary at a time. But real analysis scenarios often involve many binaries:
- A malware campaign with 20 samples you need to triage
- A firmware dump with 50 ELF binaries you need to audit
- A Patch Tuesday where you need to diff 10 updated DLLs against their predecessors
- Building a Function ID database from a library archive with hundreds of object files

Ghidra's **headless analyzer** (`analyzeHeadless`) runs from the command line with no GUI. It imports binaries, runs the full analysis pipeline, and optionally executes scripts — all in batch mode. Combined with the scripts from Module 9, headless mode turns Ghidra into a scalable analysis engine.

## The analyzeHeadless Command

The headless analyzer lives in the Ghidra installation's `support/` directory:

```bash
$GHIDRA_HOME/support/analyzeHeadless
```

The examples below leave the path off to stay readable. Two things to know before you start: the project directory has to exist already (the project itself is created for you), and a project can only be open in one place. If it's open in the Ghidra GUI, close it there first, or the headless run fails because the project is locked.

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
| `-scriptPath <dir>` | Add a directory to the script search path. Use an absolute path: with a relative one, Ghidra finds the script and then fails to load it |
| `-noanalysis` | Skip auto-analysis (fast batch imports, or running a script on a binary that's already analyzed) |
| `-readOnly` | Don't save any changes to the project |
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
    -process suspicious_binary \
    -noanalysis \
    -postScript FunctionCensus.java \
    -scriptPath ~/ghidra_scripts/
```

**Run a Python script.** `analyzeHeadless` can't run PyGhidra scripts: you get "Ghidra was not started with PyGhidra." Use the PyGhidra launcher with `-H` (headless). Everything after it is the same:
```bash
$GHIDRA_HOME/support/pyghidraRun -H ~/ghidra-projects MyProject \
    -process suspicious_binary \
    -noanalysis \
    -postScript xor_string_decoder.py 8 \
    -scriptPath ~/ghidra_scripts/
```

The `8` is the answer to the script's question about minimum string length. The next section explains how that works.

## Script Execution in Headless Mode

Scripts run in headless mode work exactly like they do in the GUI, with a few differences:

**Nobody is there to answer questions**: Put arguments after the script name, and they do the answering:

```bash
analyzeHeadless ... -postScript MyScript.java arg1 arg2
```

The `askXxx()` methods (`askInt()`, `askString()`, `askAddress()`, and so on) use those arguments in order, one per call. So a script written for the GUI usually runs headless without changes. If there's no argument for a question, the script stops with an error. For longer answers, you can put them in a `.properties` file named after the script. You can also read the arguments yourself:

```java
String[] args = getScriptArgs();
String param = args[0]; // "arg1"
```

**No windows**: `popup()` writes its message to the log, and `goTo()` does nothing and returns `false`, because there's no Listing to move.

**Output goes to the terminal**: Each `println()` line comes with a prefix and is mixed in with Ghidra's own log messages:

```
INFO  batch_audit.java> SUMMARY: call_chain — 12 functions, 1 dangerous calls, 0 interesting strings (GhidraScript)
```

Save it all to a file, then filter:

```bash
analyzeHeadless ... -postScript batch_audit.java > audit.log 2>&1
grep "batch_audit.java>" audit.log
```

**One execution per binary**: When importing a directory with `-recursive`, the postScript runs once per imported binary, with `currentProgram` set to each binary in turn.

## Building a Function ID Database

One of the most practical uses of headless mode: creating a custom Function ID (FidDb) database from a known library. This lets Ghidra automatically identify library functions in statically linked binaries.

The general workflow:
1. Get the library archive for the exact libc version your target uses. For glibc that's `libc.a`, from the `libc6-dev` package of the right distribution release
2. Unpack it (`ar x libc.a`) and import all the object files with `analyzeHeadless`. The project's folder layout matters: the database takes each library's name, version, and variant from the folders the files are in
3. In the CodeBrowser, use Tools > Function ID > Create new empty FidDb, then Populate FidDb from programs
4. Open your target, make sure the new database is ticked under Tools > Function ID > Choose active FidDbs, and run the Function ID analyzer again (Analysis > One Shot)

The key insight is that Function ID matches on hashes of instructions, not on symbol names, so it works even when the target binary is stripped. The flip side is that the instructions have to be the same: a database built from another glibc version, or the same version compiled differently, will miss a lot.

The book covers the process in detail. The scripts for doing all of it headless are in `Ghidra/Features/FunctionID/ghidra_scripts/`.

## Exercise: Batch Security Audit

### What to Build

This exercise uses the script at `exercises/batch_audit.java` and binaries from previous modules.

### Setup

```bash
cd modules/10-headless/exercises/
make
mkdir -p ~/ghidra-projects
```

There's nothing new to compile here. The Makefile builds six binaries from Modules 2, 3, 5, 6, and 9 and copies them into `audit_targets/`. Run the commands below from this same directory (they use `$PWD` to tell Ghidra where the script is), with `GHIDRA_HOME` set as in Module 0.

### What to Do

**Task 1 — Single Binary Analysis**:
```bash
$GHIDRA_HOME/support/analyzeHeadless ~/ghidra-projects HeadlessExercise \
    -import audit_targets/call_chain \
    -postScript batch_audit.java \
    -scriptPath "$PWD" \
    -overwrite
```

Read the output. How many functions, dangerous calls, and interesting strings did it find?

**Task 2 — Batch Analysis**:
```bash
$GHIDRA_HOME/support/analyzeHeadless ~/ghidra-projects HeadlessExercise \
    -import audit_targets/ \
    -recursive \
    -postScript batch_audit.java \
    -scriptPath "$PWD" \
    -overwrite \
    > audit_report.log 2>&1

grep SUMMARY audit_report.log
```

Compare the results across binaries:
- Which binary has the most functions?
- Which has the most dangerous function calls?
- Which has the most interesting strings?
- Based on this automated triage, which binary would you prioritize for manual analysis?
- `target_default` and `target_stripped` give the same numbers. If you stripped `script_target`, would the script still find its dangerous calls? Try it

**Task 3 — Chain Scripts**:
Run both `DangerousFunctionFinder.java` and `FunctionCensus.java` from Module 9 as postScripts:

```bash
$GHIDRA_HOME/support/analyzeHeadless ~/ghidra-projects HeadlessExercise/audit_targets \
    -process script_target \
    -noanalysis \
    -postScript FunctionCensus.java \
    -postScript DangerousFunctionFinder.java \
    -scriptPath "$(realpath ../../09-scripting/exercises)"
```

Both scripts run sequentially on the same binary. This one uses `-process`, because Task 2 already imported and analyzed `script_target`. Compare how long it takes with Task 1. Notice the project name, too: a recursive import keeps the directory structure, so the binaries from Task 2 are in a project folder called `audit_targets`, and you have to say so.

**Task 4 — Open Results in the GUI**:
After headless analysis, the binaries are in the Ghidra project with full analysis. Open the GUI, open the project at `~/ghidra-projects/HeadlessExercise`, and double-click any binary. All analysis is already done — you can browse immediately without waiting for analysis.

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- `mini_server_stripped` has the most functions (21) and the most interesting strings (5)
- `script_target` has the most dangerous calls (4)
- For manual analysis, `script_target` is a good first choice: it's small, and it has more dangerous calls than all the others together
- A stripped `script_target` still gives you 4 dangerous calls. `strcpy` and the others are imports, and stripping can't remove those names. The number of functions drops from 13 to 10, because Ghidra misses `main`, `cmd_status`, and `legacy_report`, which nothing calls directly

</details>

### Check Your Understanding

- What's the difference between `-import` and `-process`? When would you use each?

  <details>
  <summary>Answer</summary>

  `-import` reads a file from disk, adds it to the project, and analyzes it. `-process` works on a program that's already in the project. Import once, then process as often as you like, because the slow part is already done.

  </details>

- Your script calls `askString()` twice, and you pass one argument on the command line. What happens?

  <details>
  <summary>Answer</summary>

  The first call gets the argument. The second one has nothing left, and in headless mode there's nobody to ask, so the script stops with an error. Pass one argument for each question, in the same order.

  </details>

- `batch_audit.java` reports 0 dangerous calls for a binary. List three reasons that could be wrong. (Hint: look at how it finds them, and think about static linking and `-O2`)

  <details>
  <summary>Answer</summary>

  Any three of these. The binary is statically linked and stripped, so `strcpy` has no name. It was built with `-O2`, so the call is `__strcpy_chk`, or the compiler replaced it with a few `MOV`s. The author wrote their own copy loop. The function that contains the call was never found, because it's only reached through a pointer. Or the binary is packed, and Ghidra never saw the real code.

  </details>

- You have 100 firmware binaries to triage. You want to find which ones make network connections. How would you set up a headless pipeline for this?

  <details>
  <summary>Answer</summary>

  Write a script that lists each program's imported functions and reports any of `socket`, `connect`, `bind`, `listen`, `accept`, `send`, and `recv`. Also collect strings that look like addresses or URLs. Run it with `-import <directory> -recursive -postScript YourScript.java`, send the output to a file, and filter it. For static binaries, look for the system calls instead: `connect` is number 42 on x86-64. Firmware often runs on ARM or MIPS, so check that Ghidra picked the right processor.

  </details>

- Why might you use `-noanalysis` when importing, and then `-process` separately?

  <details>
  <summary>Answer</summary>

  Importing takes seconds, and analysis can take hours. Import everything first and run a cheap script to pick the interesting files, then analyze only those. It also lets you change analysis options first, or retry one file that failed without importing it again.

  </details>

- How does headless mode's `-postScript` interact with multiple binaries? Does the script run once or once per binary?

  <details>
  <summary>Answer</summary>

  Once per binary, after that binary's analysis. A script starts from scratch each time, so it can't add up totals in a variable. Print one line per file and combine them afterward, like the `SUMMARY` lines in this module.

  </details>

## Further Reading

- The Ghidra Book, Chapter 16 (Headless Analysis — full command reference, batch FidDb creation)
- `$GHIDRA_HOME/support/analyzeHeadlessREADME.html` — Ghidra's own headless documentation
