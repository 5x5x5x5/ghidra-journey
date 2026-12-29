# Module 13: Recognizing Algorithms — Crypto, Hashes, and Encodings

## Why This Matters

Malware authors rarely invent their own cryptography. They copy RC4, AES, or CRC-32 from somewhere, because it works. That's good news for you. If you can say "this function is RC4," you're finished with it: you know what it does, what its inputs are, and how to decrypt its output with three lines of Python. If you can't, you might spend an afternoon following array swaps that will never make sense on their own.

The same skill gets you past a common trick. Instead of storing a name like `connect` or `screenshot`, malware stores a *hash* of it. The strings are gone, and all you see is a number. Recognize the hash function, and you can turn the numbers back into names.

## Three Kinds of Evidence

| Evidence | Example | How to find it |
|----------|---------|----------------|
| **Magic constants** | `0xEDB88320` means CRC-32 | Search memory for the value |
| **Tables** | AES's 256-byte S-box | Search for its first few bytes |
| **Shape** | Fill an array with 0 to 255, then swap entries | Read the decompiler output |

Constants are quickest, so try those first. Shape takes practice, but it's the only evidence you can't remove without changing the algorithm.

### Constants Worth Knowing

| Constant | Algorithm |
|----------|-----------|
| `0xEDB88320` | CRC-32 (zip, gzip, PNG, Ethernet) |
| `0x811C9DC5` and `0x01000193` | FNV-1 and FNV-1a, 32-bit |
| `0x67452301` | MD5, SHA-1, and RIPEMD-160. They share it, so look for a second constant |
| `0xD76AA478` | MD5 |
| `0x5A827999` | SHA-1 and RIPEMD-160 |
| `0x6A09E667` and `0x428A2F98` | SHA-256 |
| `0x9E3779B9` or `0x61C88647` | TEA and XTEA. The second is the first one negated |
| `63 7C 77 7B F2 6B 6F C5` | AES S-box |
| `expand 32-byte k` | Salsa20 and ChaCha20, as readable text |

You don't have to memorize these. When you see a large, odd-looking number next to an XOR or a multiplication, search the web for it. Remember that Ghidra may show it as negative (Module 8), so convert it to unsigned hex first.

### Shapes Worth Knowing

**CRC with a table.** Shift right by 8, look up a byte, XOR:
```c
crc = crc >> 8 ^ table[(byte)crc ^ *data];
```

**A multiplicative hash.** One loop over a string, with a multiplication by a constant. FNV-1a XORs first and multiplies second:
```c
h = (h ^ *s) * 0x1000193;
```

**Base64.** Shifts by 6, 12, and 18, a mask of `0x3f` (6 bits), and a comparison with `=`:
```c
out[1] = alphabet[v >> 0xc & 0x3f];
```

**RC4.** Two loops of 256 passes. The first fills an array with 0, 1, 2, and so on. The second swaps its entries, guided by the key. Then a third loop swaps some more and XORs the data:
```c
do { s[i] = (byte)i; i = i + 1; } while (i != 0x100);
```

**A modern hash or cipher.** Many rotations (`x << 7 | x >> 0x19`) mixed with additions and XORs, and hardly any `if`s.

Some code doesn't even need a pattern. Modern processors have instructions for the job: `AESENC` is AES, and `SHA256RNDS2` is SHA-256. The `CRC32` instruction is a trap, though. It calculates CRC-32**C**, which uses a different polynomial and gives different results.

### Which Kind of Thing Is It?

Even when you don't recognize the exact algorithm, a few questions tell you what *role* it plays:

| Question | Encoding | Checksum or hash | Encryption |
|----------|----------|------------------|------------|
| Does it take a key? | No | No | Yes |
| How big is the output? | Grows with the input | Always the same | About the same as the input |
| Can it be undone? | By anybody | No | With the key |

The role is often what matters for your report. "Compares a hash of the input with a constant" already tells you there's something hidden that the program knows only indirectly.

### Hashed Names

Here's the trick in its simplest form:
```c
if (hash(command) == 0x758f29d0) { ... }
```

You can't run a hash backward. But you don't need to, because names aren't random. Take a list of likely words, hash each one the same way, and see which results match. Windows malware does this with the names of system functions, where it's called **API hashing**. The defense is identical: every name Windows exports is known, so you hash them all once and look up the answers.

### Don't Trust, Verify

Recognition gives you a guess. Authors make small changes on purpose: a different alphabet, a changed constant, an extra XOR at the end. So always test your guess. Reimplement the algorithm (Python has most of them), give both versions the same input, and compare the outputs. If they agree, you're done. If they don't, the difference between them is what the author changed.

Context matters too. A program can contain AES because it includes a library that does, and never use it. Check who calls it before you write "encrypts files" in a report.

## When Ghidra Misses a Function

The binary in this module is optimized *and* stripped, and that brings a new problem. Find `main` the usual way, and `entry` shows you this:

```c
(*PTR___libc_start_main_00103fd8)(&LAB_0010159a, ...);
```

It says `LAB_`, not `FUN_`. Ghidra disassembled the code but didn't make a function out of it. With optimization on, functions often don't start with the familiar `PUSH RBP; MOV RBP, RSP`, and nothing in the program calls `main` directly. So `main` is missing from the Functions window, the decompiler shows nothing useful there, and scripts skip it.

The fix takes a second: double-click the label, then press F (Create Function). Get into the habit of checking for this. The same thing happens to any function that's only reached through a pointer.

## Exercise: The Algorithm Box

### What to Build

```bash
cd modules/13-algorithms/exercises/
make
```

This compiles and strips `algo_box`. It takes a command and some text:
```bash
./algo_box
# usage: ./algo_box <command> [text]
./algo_box help
# unknown command
```

It has three commands, and it won't tell you what they're called. Your goal: identify the four algorithms inside, and recover the names of all three commands. The source file is the answer key, so leave it closed for now.

### What to Do in Ghidra

Import `algo_box` and analyze with defaults.

**Task 1 — Find main**:
1. Go to `entry`, follow the first argument of `__libc_start_main`, and create the function with F
2. Read `main`. It compares one value with three constants. Write them down as unsigned hex
3. Which function produces that value?

**Task 2 — Search for Constants**:
1. Add this module's `exercises/` directory in the Script Manager, and run `FindConstants.java`
2. It names two algorithms. Go to each hit, and read the function around it. Do you agree?
3. Open the script and look at how it works. It searches for raw bytes, so why does it find numbers inside instructions as well?

**Task 3 — Identify What the Script Missed**:
1. Look at Defined Strings. One string has exactly 64 different characters. What is it for, and what's odd about it?
2. Find the function with two loops of `0x100` passes. Which algorithm is it? There's a call to it with an 8-byte array. What is that?
3. The script knows the CRC-32 lookup table too, but doesn't report it. Go to the table that the CRC function uses. What's in it, and why?

**Task 4 — Verify**:
1. You think you have CRC-32. You'll know the command name after Task 5, so come back then and compare its result with Python's:

```bash
python3 -c "import zlib; print('%08x' % zlib.crc32(b'hello'))"
```

**Task 5 — Recover the Command Names**:
1. Write a short Python script with the hash function from Task 1. Remember that Python's integers don't overflow, so cut the result down to 32 bits after each multiplication
2. Hash every word in `wordlist.txt`, and compare with your three constants
3. Try the commands on the real program

**Task 6 — Decrypt the Hidden Message**:
1. One command prints a message that isn't in the strings. Follow its function: which steps does it apply to the long string, and in which order?
2. Do the same steps in Python and get the message without running the program. You'll need to deal with the odd alphabet

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results for Tasks 1 to 4</summary>

Addresses are from GCC 13.

- **Task 1**: `main` is at `0010159a`. The constants are `0x6015cb92`, `0x7fdbf4a5`, and `0x758f29d0`. The value comes from `001011c9`
- **Task 2**: FNV-1a at `001011c9`, and the CRC-32 table builder at `001011f2`. The script finds numbers in instructions because an instruction like `XOR EAX, 0xedb88320` stores the number as four plain bytes
- **Task 3**: the 64 characters are a Base64 alphabet, but both groups of letters start at N instead of A. Ordinary Base64 tools give you garbage. The function at `00101380` is RC4, and the 8 bytes at `00102080` are its key. The CRC table at `00104040` is empty in the file. It's in `.bss`, and the program fills it when it starts
- **Task 4**: both print `3610a686`

</details>

<details>
<summary>Show the results for Task 5</summary>

`checksum`, `wrap`, and `reveal`:

```python
def fnv1a(data):
    h = 0x811C9DC5
    for byte in data:
        h = ((h ^ byte) * 0x01000193) & 0xFFFFFFFF
    return h

wanted = {0x6015CB92, 0x7FDBF4A5, 0x758F29D0}
for word in open("wordlist.txt").read().split():
    if fnv1a(word.encode()) in wanted:
        print(f"{fnv1a(word.encode()):08x}  {word}")
```

</details>

<details>
<summary>Show the results for Task 6</summary>

Base64 decoding, then RC4, then a CRC-32 check. Translate the odd alphabet to the standard one first, and Python's own decoder does the rest:

```python
import base64

STANDARD = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
CUSTOM = b"NOPQRSTUVWXYZABCDEFGHIJKLMnopqrstuvwxyzabcdefghijklm0123456789+/"
BLOB = b"ABa8iDS6UbJ2Zu9qW5laRX88dJ+QzliStod4TpZzH1EHMjBGk0+u9Cd9RUba0ziJ"
KEY = bytes([0x9C, 0x41, 0xE7, 0x05, 0xB2, 0xD8, 0x13, 0x6F])

def rc4(key, data):
    s = list(range(256))
    j = 0
    for i in range(256):
        j = (j + s[i] + key[i % len(key)]) % 256
        s[i], s[j] = s[j], s[i]
    i = j = 0
    out = bytearray()
    for byte in data:
        i = (i + 1) % 256
        j = (j + s[i]) % 256
        s[i], s[j] = s[j], s[i]
        out.append(byte ^ s[(s[i] + s[j]) % 256])
    return bytes(out)

data = base64.b64decode(BLOB.translate(bytes.maketrans(CUSTOM, STANDARD)))
print(rc4(KEY, data).decode())
```

It prints `Constants find CRC-32. Only the shape finds RC4.`

</details>

### Check Your Understanding

- `FindConstants.java` reports nothing for a binary. Can you write "contains no cryptography" in your report?

  <details>
  <summary>Answer</summary>

  No. RC4 has no constants. Tables may be built at runtime, as in this module, and a careful author changes the constants. The binary could also be packed, or use the processor's AES instructions, or call a shared library to do the work. Write what you did: "no known constants found."

  </details>

- You find `0x67452301` in a binary. Which algorithm is it?

  <details>
  <summary>Answer</summary>

  You can't tell yet. MD5, SHA-1, and RIPEMD-160 all start with it. Look for a second constant: `0xD76AA478` means MD5, and `0x5A827999` means SHA-1 or RIPEMD-160. The output size helps as well: 16 bytes for MD5, and 20 for the other two.

  </details>

- The wordlist found all three commands. What would you do if it had found only two?

  <details>
  <summary>Answer</summary>

  First check that your hash function is right. It is, because it found two. Then build a better list: strings from the binary itself, words from similar malware, and combinations like `get_file`. You can also try every short combination of letters, since FNV-1a is very fast. With a 32-bit hash you'd get false matches that way, so prefer results that are real words. And you can always skip the name: read what the code behind it does, and describe that.

  </details>

- RC4 is considered broken. Why does malware still use it?

  <details>
  <summary>Answer</summary>

  It isn't trying to protect secrets from cryptographers. It wants to hide strings and traffic from simple scanners, and RC4 does that in about 20 lines, with no tables to recognize. The key has to be somewhere in the binary anyway, so a stronger cipher wouldn't stop *you* either.

  </details>

### Going Further

Run `FindConstants.java` on programs that you know contain these algorithms. `/usr/bin/gzip` should report CRC-32, with its table this time. Then look at the hit for the polynomial there. It's inside the table, not in code. Can you work out why? (Hint: which entry is it?)

<details>
<summary>Answer</summary>

It's entry 128. The table holds the CRC of every possible byte. For 128 (`0x80`), only the last of the eight steps does an XOR, and it does it on zero. So the entry is the polynomial itself.

</details>

## Further Reading

- The Ghidra Book, Chapter 14 (scripting, for extending `FindConstants.java`)
- Python's `zlib` and `hashlib` documentation, for test values to compare with. Don't use the `cksum` command for CRC-32: by default it calculates a different CRC, and the results won't match
