# Module 11: Diffing and Comparison — Leveraging Prior Work

## Why This Matters

Analysis is expensive. If you spent 20 hours reverse engineering version 1 of a binary — naming functions, typing structures, adding comments — you don't want to redo all that work when version 2 comes out. You want to transfer your analysis and focus only on what changed.

This is the core use case for binary diffing: comparing two versions of the same binary to find what changed, transfer annotations, and focus analysis on the delta. In security, this is called **patch diffing** — comparing pre-patch and post-patch binaries to find the vulnerability that was fixed.

Ghidra provides four tools for this. The question that picks the right one is: *how far apart are the two binaries?*

| Situation | Tool |
|-----------|------|
| Same layout, a few bytes or annotations differ | **Program Diff** |
| New release of the same program, code has moved | **Version Tracking** |
| Two specific functions you want to read side by side | **Function Comparison** |
| Similar code somewhere in a pile of unrelated binaries | **BSim** |

## Program Diff

Program Diff compares two programs **address by address**. Whatever is at `00101236` in one is compared with whatever is at `00101236` in the other. That's exactly right in some cases:
- A binary before and after somebody patched a few bytes
- Two builds that differ only in a constant, like a key or a server address
- Two copies of the same binary, annotated by different people

It's exactly wrong when code has moved. Insert one function near the start of a program, and everything after it shifts. Program Diff then compares each function with some unrelated function that happens to have its old address, and reports that nearly everything changed.

### How to Use It

1. Open the first program in the CodeBrowser. This is the one that can receive changes
2. Tools > View Program Differences (2), and select the second program
3. Choose what to compare: bytes, code units, labels, functions, comments, and so on
4. Differences are highlighted in the Listing. Right-click for Next Difference, and press F5 for the details at the current location

### Applying Differences

You can copy differences from the second program **into the first**. Select them and use Apply Selection (F3).

**Check the settings before you press F3.** Right-click > Show Diff Apply Settings lists what gets copied, and by default that includes the **bytes**. If you only want the names and comments, set Bytes and Code Units to **Ignore**. Otherwise you'll overwrite the very change you're investigating with the old version, and nothing will warn you.

## Version Tracking

Version Tracking is made for the harder case, where the program was rebuilt and everything moved. It doesn't compare addresses. It pairs up functions with **correlators**, each looking for a different kind of evidence: identical bytes, identical instructions with different operands, the same strings referenced, and so on. Each proposed pair is a *match*. You accept the ones you believe, and Ghidra copies the **markup** (names, signatures, comments, types) across to the function's new address.

It's a separate tool. Start it from the Tool Chest in the Project window (the footprints icon):

1. File > New Session. The **source** is the program you've already analyzed, and the **destination** is the new one
2. Run **Automatic Version Tracking** from the toolbar. It tries the most reliable correlators first, accepts matches that are safe, and applies the markup
3. Work through what's left. The Version Tracking Functions window has a filter called **Show Only Unmatched Functions**

That leftover list is the best part. The automatic pass matches what stayed the same, so the functions it *can't* match are the ones that changed or are new. For patch analysis, that's your reading list.

## Function Comparison

Function Comparison shows two functions side by side, even from different programs. You use it on pairs you've already found.

### How to Use It

1. Right-click a function in the Listing (or select several in the Window > Functions table) and choose **Compare Function(s)**
2. Use the window's toolbar to add functions from the same or another program
3. Switch between the Decompiler and Listing tabs. Both highlight the differences

### Difference Filters

Not every difference matters, so you can hide the kinds you don't care about.

In the **Listing** tab, right-click for:
- Ignore Bytes As Differences
- Ignore Operand Constants As Differences
- Ignore Operand Registers As Differences

If a function was rebuilt and the compiler picked other registers, ignoring registers clears away the noise and leaves the real change.

In the **Decompiler** tab, a toolbar button toggles **exact constant matching**. Turn it on and a changed key or buffer size lights up. Turn it off to check whether anything *besides* the constants changed.

You can also copy a function's name or signature from one side to the other here.

## BSim — Behavioral Similarity

BSim takes a fundamentally different approach from byte-level comparison. Instead of comparing raw instructions, it creates **behavioral signatures** based on what a function does — its control flow, data operations, and calling patterns.

### Why BSim Exists

Byte-level comparison fails when:
- The binary is recompiled (different register allocation, instruction ordering)
- The optimization level changes
- Minor refactoring rearranges code
- Obfuscation modifies surface-level instruction patterns

BSim gets its signatures from the decompiler's cleaned-up view of a function, so it tolerates these changes much better than anything based on bytes. Two compilations of the same source usually score as similar even if few of their bytes agree. Heavy obfuscation or a real rewrite still defeats it.

### How BSim Works

1. Ghidra generates a behavioral feature vector for each function
2. These vectors are stored in a BSim database (a local H2 file is enough to start; PostgreSQL and Elasticsearch are there for large collections)
3. You query the database: "find functions similar to this one"
4. BSim returns matches ranked by similarity score

### When to Use BSim

- **Malware family analysis**: find shared code across variants
- **Library identification**: match unknown functions against a database of known libraries
- **Cross-architecture comparison**: compare an x86 binary to an ARM binary (behavioral, not byte-level)

BSim requires more setup than the other three (you need to create and populate a database), but it's the only one that answers "have I seen this code before?" across thousands of binaries.

## Exercise: Patch Diffing a Cipher Tool

### What to Build

```bash
cd modules/11-diffing/exercises/
make
```

This compiles a simple cipher tool three times, all stripped:

| Binary | What it is |
|--------|------------|
| `cipher_v1` | The original. You'll annotate this one |
| `cipher_v1_rekeyed` | The same source with a different key. Same layout |
| `cipher_v2` | A real new release: code added, changed, and moved |

Your job is to carry your work from the first to the other two, and to find out what changed.

### What to Do in Ghidra

Import all three into the same Ghidra project. Open each one, analyze it with defaults, and save.

**Task 1 — Initial Exploration**:
1. Open `cipher_v1`. Find `main` (using the `_start` technique). Name the functions you find
2. Identify the encode function, the decode function, the checksum function, and the hex print function
3. Give every function a meaningful name and add comments
4. Save. Program Diff reads the saved version of the other file, not what you have open

**Task 2 — Program Diff on the Rekeyed Build**:
1. Open `cipher_v1_rekeyed`, the one *without* your names. Use Tools > View Program Differences and select `cipher_v1`
2. Compare bytes only. You should get three small spots, 22 bytes in all. One is 20 bytes long and isn't code. Which section is it in, and why would it differ? (Hint: `readelf -n`)
3. The other two are single bytes, inside two functions. What changed?
4. Get the differences again, this time with labels, functions, and comments included. Open the Diff Apply Settings, set Bytes and Code Units to **Ignore**, select everything, and press F3
5. Your names are now in the rekeyed build. Check that the key is still the new one. If it isn't, undo (Ctrl-Z) and look at step 4 again

**Task 3 — Program Diff on the New Release**:
1. Open `cipher_v2` and compare it with `cipher_v1`, bytes only
2. This time there are over 300 differing spots. Pick one of the functions you named, and look at what's at the same address in `cipher_v2`
3. What would have happened to your names if you'd pressed F3 here? Close the diff without applying anything

**Task 4 — Version Tracking**:
1. Start the Version Tracking tool and create a session with `cipher_v1` as the source and `cipher_v2` as the destination
2. Run Automatic Version Tracking
3. Look at `cipher_v2`. The checksum and hex-print functions have your names now, at their new addresses. Which functions didn't get one?
4. `main` is a special case. Version Tracking found a likely partner for it, because both call the same matched functions, but it isn't sure enough to accept the match on its own. Find the **Implied Match** in the matches table, check it, then accept it and apply its markup

**Task 5 — Read the Leftovers**:
1. In the Version Tracking Functions window, show only the unmatched functions. Skip the library stubs like `printf`, which have names already. That leaves encode and decode on the source side, and three `FUN_` functions on the destination side
2. Work out which belongs to which, and create a manual match for each pair. Apply the markup
3. Open each pair in Function Comparison. In the encode functions, find **two** changes. One is a constant. What's the other?
4. What does the third function on the destination side do? Who calls it? Name it

**Task 6 — Write the Change Log**:
1. Describe every difference between v1 and v2 in a few lines, as if you were writing release notes
2. Compare with the comment at the top of `cipher_v2.c`. One item on that list can't be seen in the stripped binaries at all. Which one, and why?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- **Task 2**: the 20-byte difference is the build ID, in `.note.gnu.build-id`. It's a hash of the file's contents, so any change alters it. The two single bytes are the key, `0x5A` in v1 and `0x3C` in the rekeyed build, once in encode and once in decode
- **Task 3**: at the addresses of your functions, `cipher_v2` has something else, often the middle of another function. F3 would have put your names there
- **Task 4**: encode, decode, `main`, and one new function didn't get a name
- **Task 5**: besides the key, the encode function now writes a zero byte after the output. The new function computes a checksum, compares it with an expected value, and prints an error if they differ. `main` calls it when you pass a third argument to `decode`
- **Task 6**: the renamed function, `encode_buffer` to `transform_buffer`. The binaries are stripped, so neither name is in them

</details>

### Check Your Understanding

- You diffed two versions and found that one function has a different constant value. What kinds of changes could this represent? (Hint: keys, buffer sizes, error codes, ...)

  <details>
  <summary>Answer</summary>

  A key, a buffer size, a limit, a timeout, a port, an error code, a version number, or a struct that grew (which changes `malloc` sizes and offsets). To find out, see where the value goes. If it's in an XOR, it's probably a key. If it's compared with a length, it's a limit, and a changed limit in a security update deserves a close look.

  </details>

- A function was recompiled and does the same thing, but the compiler picked different registers. What does Program Diff show? What would BSim show?

  <details>
  <summary>Answer</summary>

  Program Diff shows different bytes all through the function, because the register is part of the instruction's encoding. BSim shows a very high similarity, because it works on the data flow after decompilation, where register names no longer exist. In between, Function Comparison can ignore operand registers.

  </details>

- v2 writes a null terminator after the encoded text and v1 doesn't. Is that a bug in v1? (Look at how each version prints the result.) What would you need to know before you called it a vulnerability?

  <details>
  <summary>Answer</summary>

  Not by itself. v1 prints with `%.*s` and passes the length, so it never looks for a terminator. It would be a bug if some other code treated that buffer as an ordinary string. Before you call it a vulnerability, you'd need to show that such code exists, that an attacker can reach it, and what they'd gain.

  </details>

- A malware author releases a new variant that does the same thing but was compiled with a different compiler. Which comparison tool would you use?

  <details>
  <summary>Answer</summary>

  BSim. A different compiler changes nearly every instruction, so anything that compares bytes or mnemonics finds little. Version Tracking can still help through shared strings and unusual constants. Once BSim proposes pairs, check them in Function Comparison, in the decompiler view.

  </details>

- When transferring analysis from v1 to v2, what could go wrong? When would transferred annotations be incorrect?

  <details>
  <summary>Answer</summary>

  A name can end up on the wrong function, especially a small one, because short functions often look alike. A correct match can carry an outdated comment: "key is 0x5A" is wrong in v2. A struct may have gained a field, so every offset after it is off. Treat transferred comments as claims about the *old* version until you've checked them.

  </details>

- You have a library of 500 analyzed malware samples and receive a new sample. How would you use BSim to check if it shares code with any previous sample?

  <details>
  <summary>Answer</summary>

  Generate BSim signatures for the 500 samples and store them in one database. Analyze the new sample, then query the database with its functions and sort by similarity. Leave out tiny functions and well-known library code, which match everything. A few large, unusual functions in common mean more than a hundred small ones. Shared code isn't proof of a shared author, though. People copy code, and leaked source code spreads.

  </details>

## Further Reading

- The Ghidra Book, Chapter 23 (Program Diff walkthrough, Function Comparison, BSim)
- Help > Contents > Version Tracking, in Ghidra itself: a full workflow and a description of each correlator
