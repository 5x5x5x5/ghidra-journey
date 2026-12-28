# Module 13: Capstone — Real-World Binary Analysis

## Why This Matters

You've built each skill in isolation — reconnaissance, navigation, struct recovery, decompiler annotation, scripting, diffing, and defeating anti-RE. This module puts them all together on a binary you've never seen before. No hints, no source code, no answer key.

This is the real test: can you take an unknown binary and produce a useful analysis? In a professional setting, this is the deliverable — not "I used Ghidra" but "here's what this binary does, how it works, and what to look for."

## The Professional Analysis Workflow

After 12 modules, you have a systematic approach. Here's how it comes together:

### Phase 1: Reconnaissance (5 minutes)

Before opening Ghidra:
```bash
file target_binary
readelf -h target_binary
strings -n 8 target_binary | head -50
readelf -d target_binary | grep NEEDED
```

What you learn:
- Architecture, linking type, stripped or not
- Interesting strings (URLs, IPs, file paths, error messages, crypto constants)
- Library dependencies (networking? crypto? GUI?)
- Size and rough complexity estimate

### Phase 2: Initial Ghidra Analysis (5-10 minutes)

1. Import and analyze with defaults
2. Find `main` (Symbol Tree if unstripped, `_start` technique if stripped)
3. Read `main`'s decompiler output — get the big picture
4. Check function count — how big is this binary?
5. Check Defined Strings — anything jump out?

### Phase 3: Triage (15-30 minutes)

This is where you decide what to analyze deeply and what to skip.

1. From `main`, identify the major code paths
2. Use the Function Call Graph to map the top-level architecture
3. Run the Dangerous Function Finder script for quick vulnerability scanning
4. Run the Function Census to identify orphan functions and major hubs
5. Search strings for keywords relevant to your analysis goal (network protocols, file operations, crypto terms, C2 indicators)

After triage, you should have:
- A mental map of the program's structure
- A prioritized list of functions to analyze deeply
- Initial hypotheses about what the binary does

### Phase 4: Deep Analysis (the bulk of the work)

For each prioritized function:
1. Read the decompiler output
2. Apply struct types where you see offset patterns
3. Override function signatures for library calls
4. Rename variables and functions as you understand them
5. Add comments documenting your understanding
6. Follow XREFs to understand how the function connects to the rest of the program

This is the iterative improvement loop from Module 7, applied at scale across the binary.

### Phase 5: Scripted Analysis (as needed)

For specific tasks:
- XOR string decoder for obfuscated strings
- Custom scripts for API hash resolution
- Emulation for complex decode routines
- Pattern search for crypto constants (RC4 S-box, AES tables)

### Phase 6: Reporting

A useful analysis report includes:
- **Summary**: one paragraph describing what the binary does
- **Technical details**: key functions and their purposes
- **Indicators of Compromise (IOCs)**: IPs, URLs, file paths, registry keys, mutexes
- **Behavioral summary**: what the binary does when executed (network connections, file operations, persistence mechanisms)
- **Recommendations**: detection signatures, cleanup procedures

## Exercise Options

Choose one of the three options below based on your interest and available resources. Each exercises the full workflow.

### Option A: Malware Analysis (Recommended)

**Prerequisites**: A VM or container. Never analyze malware on your host system.

1. Go to MalwareBazaar (bazaar.abuse.ch) and download a known malware sample
2. Choose something classified as a simple backdoor or RAT — avoid ransomware and wipers for a first attempt
3. Look for samples with published write-ups so you can check your work

**Your deliverable**: A brief analysis report covering:
- File classification (file type, architecture, linking, stripped?)
- String analysis (interesting strings found during recon)
- Program structure (main functions and their purposes)
- Capabilities (what can this malware do? C2? persistence? data exfiltration?)
- Anti-analysis techniques used (if any)
- IOCs (network indicators, file system artifacts)
- Comparison with the published write-up — what did you find that they didn't mention? What did you miss?

### Option B: CTF Challenge

Pick a reverse engineering challenge from a past CTF:
- **picoCTF**: beginner-friendly, good documentation
- **CSAW CTF**: moderate difficulty
- **crackmes.one**: user-submitted crackmes of varying difficulty

**Your deliverable**:
- The solution (flag or key)
- A write-up documenting your process: what tools and techniques from this guide did you use? Where did you get stuck? How did you get unstuck?

### Option C: Patch Analysis

1. Find a CVE affecting an open-source project that ships ELF binaries
2. Download the binary from before and after the patch
3. Use Version Tracking to match up the two builds, and Function Comparison to read the functions that changed. (Program Diff is the wrong tool here unless the two builds have the same layout. Module 11 explains why.)

**Your deliverable**:
- Identification of the vulnerable function(s)
- Description of the vulnerability (what was wrong?)
- Description of the fix (what changed?)
- Your assessment: was the fix complete, or does it introduce new issues?

## What Success Looks Like

After completing this capstone, you should be able to:

1. **Triage a binary in under 10 minutes** — determine what it is, what it links against, what strings it contains, and roughly how complex it is
2. **Navigate fluently in Ghidra** — find functions by string XREFs, trace call chains, switch between Listing and Decompiler without thinking about it
3. **Improve decompiler output systematically** — apply types, override signatures, rename variables in the iterative improvement loop
4. **Write scripts for repetitive tasks** — automate string decoding, function scanning, pattern matching
5. **Recognize compiler artifacts** — distinguish optimization patterns from program logic
6. **Defeat basic anti-analysis** — identify and patch anti-debug checks, decode XOR'd strings, recognize opaque predicates
7. **Produce actionable analysis** — not just "I looked at the binary" but "here's what it does and why it matters"

## Where to Go From Here

This guide covered Linux x86-64 ELF binaries. The next frontiers:

**Windows PE analysis**: different binary format, different calling conventions, different APIs. The Ghidra skills transfer directly — the tools work the same way on PE files. What changes is the ecosystem knowledge (Windows API, registry, services, COM).

**ARM and MIPS**: embedded systems and mobile. Ghidra supports these architectures. The disassembly looks different but the analysis methodology is identical.

**Ghidra extension development**: custom loaders, processor modules (SLEIGH language), analyzers, and plugins. This is for when you need Ghidra to understand a new file format or architecture.

**Advanced obfuscation**: virtualization-based protection (VMProtect, Themida), metamorphic code, and custom VM interpreters require specialized techniques beyond what this guide covers.

**Collaboration**: Ghidra Server enables team-based analysis with shared projects, version control, and concurrent editing.

## Further Reading

- The Ghidra Book, all chapters — you now have the context to read any chapter profitably
- MalwareBazaar (bazaar.abuse.ch) — tagged malware samples for practice
- crackmes.one — reverse engineering challenges
- Ghidra's own training materials: `$GHIDRA_HOME/docs/GhidraClass/`
