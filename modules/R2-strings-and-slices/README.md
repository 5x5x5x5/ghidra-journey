# Module R2: Strings and Slices — Text Without an End

## Why This Matters

Strings are where most analyses begin, and in Rust they lie to you. Run `strings` on this module's exercise, and one of the lines says:

```
measure twice, cut onceslow is smoothread the bytes
```

That's three strings. Now imagine they were a server name, a file path, and a command. If you copy them into a report as one, or cut them in the wrong place, your indicator of compromise is wrong and nobody finds anything with it. Ghidra has the same trouble: its Defined Strings window misses nearly all of the text that this program prints.

The information isn't lost, though. Rust always knows how long a string is, so the length is somewhere in the binary. This module shows you where.

## A String Is Two Values

C marks the end of a string with a zero byte. Rust stores the length instead. A reference to some text, written `&str`, is a pair:

```c
struct RustStr {
    char *ptr;
    ulong len;
};
```

There's no zero byte at the end, so the compiler packs constants tightly, one right after the other.

As an argument, a `&str` takes two registers: the pointer in RDI and the length in RSI, or the next two that are free. As a return value, it comes back in RAX (pointer) and RDX (length). Ghidra doesn't know that the two belong together, so a function that takes one `&str` seems to have two parameters. A function that returns one seems to return `undefined1 [16]`.

The same goes for a **slice** of anything else. `&[i64]` is a pointer and a number of *elements*, not bytes. You saw one in Module R1: `balance` got the address of a list and its length.

You can cut a piece out of a string without copying a single byte. Move the pointer forward, and make the length smaller:

```c
RVar4.len = uVar1 - uVar2;
RVar4.ptr = pcVar3 + uVar2;
return RVar4;
```

## Where to Find the Length

| Where the text is used | Where the length is |
|------------------------|---------------------|
| Passed to a function | In the next register: `LEA RDI, [text]` with `MOV ESI, 0x17` |
| Stored in a table | In the 8 bytes after the pointer |
| Printed with `println!` | In the byte before the text |

The last one needs an explanation.

### Format Strings

C's `printf` reads a format string with `%d` in it. Rust's compiler translates the format string into a compact form, a **template**:

```
07   77 6f 72 64 73 3a 20   c0   01   0a   00
|    w  o  r  d  s  :       |    |    \n   |
|                           |    |         the end
7 bytes of text follow      |    1 byte of text follows
                            a value goes here
```

| Byte | Meaning |
|------|---------|
| `01` to `7f` | This many bytes of text follow |
| `80` | Longer text. The length is in the next two bytes |
| `c0` and above | A value goes here. Some variants are followed by formatting options, such as a width |
| `00` | The end |

So this is `"words: {}\n"`. The values come separately, as a list of pairs: the address of the value, and the address of a function that knows how to print it. That second address is a useful hint about the value's type, once you know a few of these functions.

The length byte sometimes shows up in the output of `strings` as a stray character. If a text of 35 characters seems to begin with `#`, that's because 35 is the code for `#`.

If there are no values to fill in, the program skips the template. It passes the text itself, with the length times two, plus one. A length of `0x47` therefore means 35 characters. The odd number tells the library which form it's looking at.

All of this is how version 1.100 does it. Older versions stored the pieces of text in a table of pointers and lengths instead, so don't expect every sample to look the same.

## Comparing Without a Function Call

In C, you look for `strcmp` to find the commands that a program understands. Rust compares the lengths first, because strings of different lengths can't be equal. For short text, the rest fits in a register or two, so there's no function call at all:

```c
if (param_2 == 5) {
  if (*(char *)((long)param_1 + 4) == 't' && (int)*param_1 == 0x6e756f63) {
    return '\x01';
  }
```

`0x6e756f63` is text. x86-64 is little-endian, so read the bytes backward: `63 6f 75 6e` is `coun`. Together with the `t` it says `count`. Python does the conversion for you:

```bash
python3 -c "print((0x6e756f63).to_bytes(4, 'little'))"
```

When the length isn't a power of two, the compiler often uses two overlapping pieces. A 19-byte phrase is compared as bytes 0 to 15 and bytes 3 to 18. The middle is checked twice, and that's still faster than a loop. When you write down the text, count the overlap only once.

## String: Three Values

A `&str` only points to text that belongs to somebody else. When a program builds new text, it uses a `String`, which owns memory on the heap:

```c
struct RustString {
    ulong capacity;   // size of the heap block
    char *ptr;
    ulong len;        // how much of it is used
};
```

A growing list, `Vec<T>`, has the same three fields. The order isn't guaranteed. This is what version 1.100 does, and you can check it in any binary: the length is the field that goes up by one, and the pointer is the one that gets dereferenced.

Three values don't fit in two registers. So a function that returns a `String` gets a hidden first argument, the address where the caller wants the result. C does the same with large structs. In the decompiler it looks like a function that takes a pointer, fills it, and returns it.

## Exercise: The Phrasebook

### What to Build

```bash
cd modules/R2-strings-and-slices/exercises/
make
```

You get `phrasebook` (stripped, for the analysis) and `phrasebook_named` (to check your work).

```bash
./phrasebook
# usage: phrasebook <command> <text>
```

It doesn't tell you its commands. There are five.

### What to Do in Ghidra

Import `phrasebook`, and analyze it twice, as in Module R1. Find the real `main` and create the functions you need along the way.

**Task 1 — See the Problem**:
1. Run `strings phrasebook | grep -E 'sesame|measure'` in a terminal
2. Open Window > Defined Strings, and filter for `cave`. Then use Search > Memory with the format set to String, and search for `the cave says`. What do you find in each case?

**Task 2 — Decode a Template**:
1. In `main`, find the call that uses `DAT_00109334`. Go to that address, and decode the bytes by hand with the table above
2. Run `FindRustText.java` from this module's `exercises/` directory. It searches all three places for the length, and stores what it finds as comments
3. Find the entries used by addresses around `00115xxx`. What can this program print?

**Task 3 — Recover the Commands**:
1. `main` passes a pointer and a length to a function, and then switches over the result. Go to that function
2. Work out all five commands. The longest one is compared as two pieces of 16 bytes. Go to both of them, and put the phrase together
3. Try them on the real program

**Task 4 — Teach Ghidra About Slices**:
1. In the Data Type Manager, create `RustStr` with a `char *` named `ptr` and a `ulong` named `len`
2. Edit the signature of the function behind command 3, so that it reads `RustStr middle(RustStr text)`. Compare the output before and after
3. Command 5 reads from a table at `00151bb8`. Apply `RustStr[3]` there. What's in the table?
4. How does that function choose an entry? Module 8 has the answer to the strange multiplication

**Task 5 — Follow a String**:
1. Create `RustString` as shown above
2. The function behind command 2 has a hidden first argument. Set its signature to `RustString * shout(RustString *out, RustStr text)`
3. What does the loop in the middle do to each byte?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results for Tasks 1 and 2</summary>

- **Task 1**: `strings` runs the three mottoes together. It shows the secret phrase in two halves, and one of them is glued to an unrelated message: `connection resetn sesame, please`. Defined Strings has no `cave`. The memory search finds the text at `00109cea`, one byte after the start of a template
- **Task 2**: `words: {}` and a line break. The script finds these texts for `main`:

```
00108777  template: "{}\n"
00108bc9  template: "middle: {}\n"
00108f6f  template: "{} bytes ready, nowhere to send them\n"
00109334  template: "words: {}\n"
00109ce9  template: "the cave says: {}\n"
00109df2  code: "usage: phrasebook <command> <text>\n"
```

It also finds the three mottoes as slices. They're in the table from Task 4, so no code refers to them directly.

</details>

<details>
<summary>Show the results for Task 3</summary>

The function is at `001154d7`:

| Result | Length | Compared with | Command |
|--------|--------|---------------|---------|
| 1 | 5 | `0x6e756f63` and `t` | `count` |
| 2 | 5 | `0x756f6873` and `t` | `shout` |
| 3 | 6 | `0x6464696d` and `0x656c` | `middle` |
| 4 | 8 | `0x74696d736e617274` | `transmit` |
| 5 | 19 | `open sesame, ple` and `n sesame, please` | `open sesame, please` |

The last one needs quotes in the shell, because of the spaces: `./phrasebook "open sesame, please" abcd` prints `the cave says: slow is smooth`.

</details>

<details>
<summary>Show the results for Tasks 4 and 5</summary>

`middle` is at `001156d9`. With the right signature, it's nearly the original source:

```c
RustStr middle(RustStr text)
{
  uVar2 = text.len >> 2;
  uVar1 = text.len - uVar2;
  if ((uVar1 < uVar2) || ((uVar2 != 0 && ((pcVar3[uVar2] < -0x40 || (pcVar3[uVar1] < -0x40)))))) {
    /* panic */
  }
  RVar4.len = uVar1 - uVar2;
  RVar4.ptr = pcVar3 + uVar2;
  return RVar4;
}
```

It cuts a quarter off both ends.

The table has the three mottoes, with lengths `0x17`, `0xe`, and `0xe`. The function at `00115591` divides by 3 through multiplication, multiplies the result by 3 again, and subtracts. That's the remainder: `day % 3`. The day is the length of your text.

`shout` is at `001155bc`. It copies the text, and for every byte between `a` and `z` it flips bit 5 (`0x20`), which turns it into a capital letter. The comparison `(byte)(b + 0x9f) < 0x1a` is a compact way to write `b >= 'a' && b <= 'z'`. At the end, it adds `!` (`0x21`).

</details>

### Check Your Understanding

- `strings` finds `transmit` and most of the long phrase, but neither `count` nor `middle`. Why?

  <details>
  <summary>Answer</summary>

  They aren't stored as text. The first four letters are part of one instruction, and the rest is part of another, with other bytes in between. All that `strings` shows is `coun3` and `midd3`, and you'd never notice those in a long list. `transmit` fits into a single 8-byte number, and the long phrase is stored as two 16-byte constants in `.rodata`. If you search a Rust binary for a command and don't find it, that doesn't mean it isn't there.

  </details>

- What does the test `pcVar3[uVar2] < -0x40` in `middle` check?

  <details>
  <summary>Answer</summary>

  Whether the cut goes through the middle of a character. Rust text is always UTF-8, where a letter like `é` takes two bytes. All bytes after the first are between `0x80` and `0xbf`, and as signed numbers they're below -0x40. Cutting there would leave half a character, so Rust panics instead. Try it: `./phrasebook middle éé`. The pattern is worth remembering, because it tells you that a function cuts *text* and not just bytes.

  </details>

- You see `MOV EDX, 0x1b` right after `LEA RSI, [DAT_0010a2f0]`, and the bytes there look like text. What do you do?

  <details>
  <summary>Answer</summary>

  RSI and RDX are a pair here, so the text has 27 (`0x1b`) characters. Go to the address, select 27 bytes, and create a string of that length. Everything after it belongs to a different string, however well it seems to continue.

  </details>

- A function starts with a comparison of its second argument with 4, 6, and 9. Each case leads to comparisons with large constants. What is it, probably?

  <details>
  <summary>Answer</summary>

  A `match` on a string, with options of 4, 6, and 9 characters. In malware, that's typically the command dispatcher, or the code that reads a configuration. The lengths alone help you guess: exactly 4, 6, and 9 letters could be `exec`, `upload`, and `uninstall`.

  </details>

## Further Reading

- The Ghidra Book, Chapter 8 (Data types — structs, and how to apply them)
- The Ghidra Book, Chapter 6 (Search features)
- The Ghidra Book, Chapter 19 (Decompiler — how type information improves output)
