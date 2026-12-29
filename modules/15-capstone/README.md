# Module 15: Capstone — Real-World Binary Analysis

## Why This Matters

You've built each skill in isolation — reconnaissance, navigation, struct recovery, decompiler annotation, scripting, diffing, defeating anti-RE, recognizing algorithms, and checking your work in a debugger. This module puts them all together. You start with a practice sample that has a full answer key. Then you pick a real binary, with no hints, no source code, and nobody to tell you the answer.

This is the real test: can you take an unknown binary and produce a useful analysis? In a professional setting, this is the deliverable — not "I used Ghidra" but "here's what this binary does, how it works, and what to look for."

## The Professional Analysis Workflow

After 14 modules, you have a systematic approach. Here's how it comes together:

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
3. Correct the signatures of the program's own functions. Ghidra knows the library ones
4. Rename variables and functions as you understand them
5. Add comments documenting your understanding
6. Follow XREFs to understand how the function connects to the rest of the program

This is the iterative improvement loop from Module 7, applied at scale across the binary.

### Phase 5: Scripted Analysis (as needed)

For specific tasks:
- XOR string decoder for obfuscated strings
- Custom scripts for API hash resolution
- Emulation for complex decode routines
- Pattern search for crypto constants (Module 13). RC4 has none, so look for its shape

### Phase 6: Dynamic Confirmation (as needed)

Run the binary only in an isolated VM (Module 14), and only once you have questions for it:
- Confirm decoded strings, keys, and the targets of indirect calls
- Trigger the paths that Ghidra showed you and a normal run doesn't take
- Note every difference between what you read and what you saw. One of the two is wrong, or the binary noticed you

### Phase 7: Reporting

A useful analysis report includes:
- **Summary**: one paragraph describing what the binary does
- **Technical details**: key functions and their purposes
- **Indicators of Compromise (IOCs)**: IPs, URLs, file paths, registry keys, mutexes
- **Behavioral summary**: what the binary does when executed (network connections, file operations, persistence mechanisms)
- **Recommendations**: detection signatures, cleanup procedures

## Exercise: The Practice Sample

Do this one before you pick an option below. It has everything you'd look for in a small backdoor: an encoded configuration, a file format for its tasks, a table of commands, a trick against analysts, and a bug. It's also harmless by design. It never uses the network, never starts another program, and never writes a file. You don't need a VM.

### What to Build

```bash
cd modules/15-capstone/exercises/
make
```

This gives you `field_sample`, optimized and stripped. The source is the answer key, so leave it closed until the end.

```bash
./field_sample
# nothing to do
```

### What to Do in Ghidra

Give yourself two to four hours. Take notes as you go, because you'll need them for the report.

**Task 1 — Recon**: Go through Phase 1. What do the strings tell you? What would you expect to see in a program like this, and don't?

**Task 2 — Structure**: Find `main` (it isn't a function until you make it one). What does the program need in order to do anything?

**Task 3 — Configuration**: `main` copies a block of data and decodes it. Find the block, the key, and the algorithm, and decode it yourself. Then build a struct for the result and apply it. Which format string tells you what the fields mean?

**Task 4 — The Trick**: Something in the decoding step is aimed at people like you. What does it check, and what happens if the check succeeds? How would you notice?

**Task 5 — The Task Format**: The program reads a file. Work out its header, field by field: offset, size, and what the program compares it with. Which algorithm protects the contents?

**Task 6 — Commands**: Find the table of commands. For each one, write down its number and what it does. The decompiler may show the numbers as characters like `'!'`

**Task 7 — The Bug**: One command handler has a serious memory bug. Which one, and why? Run the Dangerous Function Finder from Module 9. Does it help?

**Task 8 — Prove It**: Now check your work. Write a short script that creates valid task files, and run them. If the program accepts your files, you've understood the format. One command checks for a certain word, and prints a flag if you get it right. You already know the word, if you did Task 3.

**Task 9 — Report**: Write the report from Phase 7, one page at most. Write it for somebody who has to protect a network and has never opened Ghidra.

### Checkpoints

Open these one at a time. Each one gives away only its own tasks. Addresses are from GCC 13.

<details>
<summary>Tasks 1 and 2: recon and structure</summary>

- The strings contain `%s:%u every %us [%s]`, which looks like a host, a port, and an interval. But there's no host name anywhere. That mismatch is the most useful result of your recon: something is encoded
- The only library is libc. The imports include `fopen`, `fread`, and `clock_gettime`, and nothing for networking. `clock_gettime` in a program that prints no times is suspicious
- `main` is at `00101120`. It needs exactly one argument, the name of a file. It also needs its configuration to decode correctly

</details>

<details>
<summary>Task 3: configuration</summary>

- The data is 56 bytes at `00102040`. The key is the 4 bytes at `00104010`: `4B D1 A7 62`. Each byte is XORed with `key[i & 3]`
- You could have found the key without reading any code. The end of the host field is all zeros, and zero XOR key is the key, so `4B D1 A7 62` repeats in the middle of the data. Always look for that
- The script from Module 9 finds nothing here, because it only tries single-byte keys
- The struct is `magic` (uint32, 0), `port` (uint16, 4), `interval` (uint16, 6), `host` (char[32], 8), and `campaign` (char[16], 0x28)

```python
data = bytes.fromhex(
    "0C97E053B0F18B633EA1C3033FB4D44C2EA9C60F3BBDC24C28BECA62"
    "4BD1A7624BD1A7624BD1A76223B0D50024A38A0422BFC40A4BD1A762")
key = bytes.fromhex("4BD1A762")
print(bytes(b ^ key[i % 4] for i, b in enumerate(data)))
```

- The values are `updates.example.com`, port 8443, every 300 seconds, campaign `harbor-finch`. The magic number is `GFG1`, and `main` uses it to check that the decoding worked

</details>

<details>
<summary>Task 4: the trick</summary>

It reads the clock before and after copying the data. If more than a second passed, it inverts the first byte of the key. A person who stops there in a debugger takes longer than that. The configuration then decodes to garbage, the magic number is wrong, and you see "nothing to do," as if you had started it without a file.

There's no error message, and that's the point. You'd notice it only because the result under GDB differs from the result without it. To get around it, set your breakpoints after the check. Or don't use a debugger for this part, because you can decode the data by hand.

</details>

<details>
<summary>Tasks 5 and 6: format and commands</summary>

A 12-byte header, followed by the payload:

| Offset | Size | Meaning |
|--------|------|---------|
| 0 | 4 | Magic number, `TASK` |
| 4 | 1 | Version, must be 2 |
| 5 | 1 | Command number |
| 6 | 2 | Payload length |
| 8 | 4 | FNV-1a hash of the payload, in its encoded form |

The payload is XORed with the same 4-byte key as the configuration.

The command table is at `00103d40`: four entries of 16 bytes, each with a number and a pointer.

| Command | Handler | What it does |
|---------|---------|--------------|
| `0x10` | `00101490` | Prints the configuration |
| `0x21` (`'!'`) | `00101560` | Sets a new interval from 2 bytes |
| `0x32` (`'2'`) | `001014d0` | Prints the payload as a note |
| `0x43` (`'C'`) | `001015c0` | Hashes the payload and compares it with `0x54c15ee8`. Prints the flag if they match |

</details>

<details>
<summary>Task 7: the bug</summary>

Command `0x32`. It decodes the payload into a 64-byte buffer on the stack, and uses the length from the file without checking it against the buffer. The file can be up to 1024 bytes, so an attacker can write far past the end.

The Dangerous Function Finder reports nothing, because the copy is an ordinary loop, not a call to `strcpy`. "The script found nothing" and "there is nothing" are different statements.

A payload of 200 bytes ends with `*** stack smashing detected ***`. The compiler's stack protector catches the overflow when the function returns, and stops the program. That limits the damage. It doesn't fix the bug.

</details>

<details>
<summary>Task 8: a script that creates task files</summary>

```python
import struct

KEY = bytes.fromhex("4BD1A762")

def xor(data):
    return bytes(b ^ KEY[i % 4] for i, b in enumerate(data))

def fnv1a(data):
    h = 0x811C9DC5
    for byte in data:
        h = ((h ^ byte) * 0x01000193) & 0xFFFFFFFF
    return h

def write_task(name, command, payload):
    encoded = xor(payload)
    header = struct.pack("<4sBBHI", b"TASK", 2, command, len(encoded), fnv1a(encoded))
    with open(name, "wb") as f:
        f.write(header + encoded)

write_task("status.task", 0x10, b"")
write_task("interval.task", 0x21, struct.pack("<H", 60))
write_task("note.task", 0x32, b"hello")
write_task("crash.task", 0x32, b"A" * 200)
write_task("unlock.task", 0x43, b"harbor-finch")
```

`./field_sample unlock.task` prints `FLAG{read_it_then_prove_it}`.

</details>

<details>
<summary>Task 9: an example report</summary>

> **Summary.** `field_sample` is a small Linux program (x86-64, stripped) that carries out commands from a file. It contains an encoded configuration with a server address, but this version has no networking code and can't contact it. We found no persistence and no way to run other programs.
>
> **Configuration.** Server `updates.example.com`, port 8443, interval 300 seconds, campaign name `harbor-finch`. Encoded with a repeating 4-byte XOR key, `4B D1 A7 62`.
>
> **Commands.** Show configuration (0x10), change interval (0x21), print a note (0x32), and print a hidden text if given the campaign name (0x43).
>
> **Anti-analysis.** If decoding the configuration takes longer than a second, the program damages its own key and exits with "nothing to do." Results from a debugger may be misleading.
>
> **Weakness.** Command 0x32 doesn't check the length of its input and overflows a 64-byte stack buffer.
>
> **Indicators.** The host name above. Files that start with the bytes `54 41 53 4B 02` (`TASK`, version 2). The encoded configuration, which starts with `0C 97 E0 53`.
>
> **Confidence.** High. We confirmed every command by running the program with files we created. We didn't look for other versions.

Notice what the report does besides listing facts. It says what the program *can't* do, how the results were checked, and what wasn't examined.

</details>

## Pick a Real Binary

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
3. **Improve decompiler output systematically** — apply types, correct signatures, rename variables in the iterative improvement loop
4. **Write scripts for repetitive tasks** — automate string decoding, function scanning, pattern matching
5. **Recognize compiler artifacts** — distinguish optimization patterns from program logic
6. **Defeat basic anti-analysis** — identify and patch anti-debug checks, decode XOR'd strings, recognize opaque predicates
7. **Recognize standard algorithms** — from their constants, their tables, or the shape of their loops
8. **Confirm your findings** — get a program to show you what you worked out by reading, and know what a clean run doesn't prove
9. **Produce actionable analysis** — not just "I looked at the binary" but "here's what it does and why it matters"

## Where to Go From Here

This guide covered Linux x86-64 ELF binaries. The next frontiers:

**Windows PE analysis**: different binary format, different calling conventions, different APIs. The Ghidra skills transfer directly — the tools work the same way on PE files. What changes is the ecosystem knowledge (Windows API, registry, services, COM).

**Rust**: continue with [Module R1](../R1-rust-runtime/README.md). Five modules cover its runtime, strings, enums, and vtables, and end with a practice sample of their own.

**C++ and Go**: classes, virtual function tables, and large runtimes. Most of the work is learning what the compiler generates, as in Module 8.

**ARM and MIPS**: embedded systems and mobile. Ghidra supports these architectures. The disassembly looks different but the analysis methodology is identical.

**Ghidra extension development**: custom loaders, processor modules (SLEIGH language), analyzers, and plugins. This is for when you need Ghidra to understand a new file format or architecture.

**Advanced obfuscation**: virtualization-based protection (VMProtect, Themida), metamorphic code, and custom VM interpreters require specialized techniques beyond what this guide covers.

**Collaboration**: Ghidra Server enables team-based analysis with shared projects, version control, and concurrent editing.

## Further Reading

- The Ghidra Book, all chapters — you now have the context to read any chapter profitably
- MalwareBazaar (bazaar.abuse.ch) — tagged malware samples for practice
- crackmes.one — reverse engineering challenges
- Ghidra's own training materials: `$GHIDRA_HOME/docs/GhidraClass/`
