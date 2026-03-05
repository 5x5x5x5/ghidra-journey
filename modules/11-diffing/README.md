# Module 11: Diffing and Comparison — Leveraging Prior Work

## Why This Matters

Analysis is expensive. If you spent 20 hours reverse engineering version 1 of a binary — naming functions, typing structures, adding comments — you don't want to redo all that work when version 2 comes out. You want to transfer your analysis and focus only on what changed.

This is the core use case for binary diffing: comparing two versions of the same binary to find what changed, transfer annotations, and focus analysis on the delta. In security, this is called **patch diffing** — comparing pre-patch and post-patch binaries to find the vulnerability that was fixed.

Ghidra provides three tools at different granularity levels: **Program Diff** (whole-binary comparison), **Function Comparison Provider** (side-by-side function analysis), and **BSim** (behavioral similarity for finding similar code across different binaries).

## Program Diff

Program Diff compares two binaries that are related — typically two versions of the same program.

### How to Use It

1. Open the first binary in the CodeBrowser (this is your "active" program)
2. Go to Tools > Program Differences
3. Select the second binary from your project
4. Ghidra calculates the differences and highlights them in the Listing

### What It Compares

Program Diff checks for differences in:
- **Bytes**: raw instruction changes
- **Code units**: disassembly differences
- **Functions**: added, removed, or modified functions
- **Labels**: renamed symbols
- **Comments**: added or changed comments
- **Data types**: struct definitions and type annotations
- **References**: changes in cross-reference patterns

The Diff Details window shows a summary of all differences, categorized by type. You can filter to show only the categories you care about.

### Applying Differences

This is the real power: you can **apply** analysis from one binary to another.

1. In the Diff view, select the differences you want to transfer
2. Use Apply Selection (F3) to copy annotations from the second binary to the first
3. This transfers function names, comments, data types, and labels

This workflow is ideal for patch analysis: fully annotate the pre-patch binary, then apply your analysis to the post-patch binary and focus on the new code.

### Limitations

Program Diff works best when the binaries are closely related — compiled from similar source with similar compiler settings. If the binaries have very different layouts (different compilers, different optimization levels, or heavy refactoring), the diff may produce too many false positives to be useful.

## Function Comparison Provider (FCP)

FCP lets you compare individual functions side by side, even from different binaries. It's more surgical than Program Diff.

### How to Use It

1. Navigate to a function in one binary
2. Go to Window > Function Comparison
3. Add functions from the same or a different binary
4. FCP shows them side by side in both Listing (assembly) and Decompiler views

### Difference Filters

FCP highlights differences and lets you filter by type:
- **Byte differences**: actual instruction bytes changed
- **Constant differences**: same instruction but different immediate values (e.g., XOR key changed)
- **Register differences**: same operation but different register assignment

The **constant differences** filter is particularly useful for crypto analysis — it reveals key changes while ignoring register allocation differences that are irrelevant.

### Applying Signatures

From FCP, you can apply one function's signature (name, parameter types, return type) to another function. This is how you transfer analysis when Program Diff is too coarse.

## BSim — Behavioral Similarity

BSim takes a fundamentally different approach from byte-level comparison. Instead of comparing raw instructions, it creates **behavioral signatures** based on what a function does — its control flow, data operations, and calling patterns.

### Why BSim Exists

Byte-level comparison fails when:
- The binary is recompiled (different register allocation, instruction ordering)
- The optimization level changes
- Minor refactoring rearranges code
- Obfuscation modifies surface-level instruction patterns

BSim's behavioral signatures are resilient to these changes. Two functions that do the same thing will have similar BSim signatures even if their bytes are completely different.

### How BSim Works

1. Ghidra generates a behavioral feature vector for each function
2. These vectors are stored in a BSim database (H2 or PostgreSQL)
3. You query the database: "find functions similar to this one"
4. BSim returns matches ranked by similarity score

### When to Use BSim

- **Malware family analysis**: find shared code across variants
- **Library identification**: match unknown functions against a database of known libraries
- **Cross-architecture comparison**: compare an x86 binary to an ARM binary (behavioral, not byte-level)
- **Obfuscation resistance**: find the original function even after obfuscation

BSim requires more setup than Program Diff or FCP (you need to create and populate a database), but it's far more powerful for non-trivial comparisons.

## Exercise: Patch Diffing a Cipher Tool

### What to Build

```bash
cd modules/11-diffing/exercises/
make
```

This compiles two versions of a simple cipher tool — both stripped. Version 2 has several changes from version 1, and your job is to find them using Ghidra's comparison tools.

### What to Do in Ghidra

Import both `cipher_v1` and `cipher_v2` into the same Ghidra project. Analyze both with defaults.

**Task 1 — Initial Exploration**:
1. Open `cipher_v1`. Find `main` (using the `_start` technique). Name the functions you find
2. Identify the encode function, the decode function, the checksum function, and the hex print function
3. Give every function a meaningful name and add comments

**Task 2 — Program Diff**:
1. With `cipher_v1` open, go to Tools > Program Differences
2. Select `cipher_v2`
3. In the Diff Details, how many differences does Ghidra find?
4. Filter to show only byte/code unit differences. Which functions changed?
5. Can you spot the XOR key change from the diff highlighting?

**Task 3 — Function Comparison**:
1. Open the Function Comparison Provider
2. Add the encode function from `cipher_v1` and its counterpart from `cipher_v2`
3. Switch to the Decompiler view. What changed?
4. Use the constant differences filter. The XOR key change should be highlighted while register differences are hidden
5. Compare the decode functions. Find both the key change and the null terminator fix

**Task 4 — Find the New Function**:
1. `cipher_v2` has a function that `cipher_v1` doesn't: the checksum validation function
2. Can you find it using the diff? Look for functions in `cipher_v2` that have no match in `cipher_v1`
3. What does this new function do? How is it called?

**Task 5 — Transfer Analysis**:
1. Apply your function names and comments from `cipher_v1` to `cipher_v2` using the diff's Apply Selection feature
2. Verify that the transferred names are correct — do they still make sense with the code changes?
3. Name the new function that only exists in `cipher_v2`

### Check Your Understanding

- You diffed two versions and found that one function has a different constant value. What kinds of changes could this represent? (Hint: keys, buffer sizes, error codes, ...)
- Program Diff shows "no differences" for a function, but the function was recompiled with a different register allocation. Why doesn't Diff catch this? Would BSim?
- A malware author releases a new variant that does the same thing but was compiled with a different compiler. Which comparison tool would you use?
- When applying analysis from v1 to v2, what could go wrong? When would transferred annotations be incorrect?
- You have a library of 500 analyzed malware samples and receive a new sample. How would you use BSim to check if it shares code with any previous sample?

## Further Reading

- The Ghidra Book, Chapter 23 (Program Diff walkthrough, FCP crypto comparison, BSim)
