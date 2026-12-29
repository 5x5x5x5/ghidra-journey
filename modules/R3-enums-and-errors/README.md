# Module R3: Enums and Errors — Option, Result, and match

## Why This Matters

Look at any Rust function that can fail, and you'll see code like this:

```c
if (local_30 == 0x8000000000000003) { ... }
if (local_98[0] != -1) { ... }
```

Nobody wrote these numbers. They come from the compiler, which uses them to store *which kind of thing* a value is. Rust has one language feature for that, the enum, and it's everywhere: every function that may fail returns one, every value that may be missing is one, and a malware author's list of commands is almost certainly one as well.

Once you can read enums, these odd constants turn into a map. They show you every kind of message a program understands, every way it can fail, and where it decides between them.

## An Enum Is a Tag and a Union

In C, an enum is only a number. In Rust, each variant can carry its own data:

```rust
enum Message {
    Ping,
    Move { x: i16, y: i16 },
    Text(String),
    Alarm { code: u32, urgent: bool },
}
```

In C you'd write this as a struct with two parts: a **tag** that says which variant it is, and a **union** with room for the largest one. That's what the compiler does, too. All code that uses the value looks at the tag first, and only then at the rest. So the same offset can mean different things in different branches: at offset 8, this program keeps `x` for `Move`, a pointer for `Text`, and `code` for `Alarm`.

### The Tag Hides in Impossible Values

A separate tag costs memory. The compiler avoids that whenever it can find a value that the data can never have. This trick is called a **niche**. Some examples:

| Type | Impossible value | So this means |
|------|------------------|---------------|
| `Option<&str>` | A null pointer | `None` |
| `Option<String>` | A capacity of 2^63 or more | `None`, stored as `0xffffffffffffffff` |
| `Message` above | The same | `Ping`, `Move`, or `Alarm` |

No list can use more than half of the address space, so the top bit of a capacity is always 0. If it's 1, the field isn't a capacity at all. In `Message`, the lower bits then say which variant it is:

| First 8 bytes | Variant |
|---------------|---------|
| `0x8000000000000000` | `Ping` (variant 0) |
| `0x8000000000000001` | `Move` (variant 1) |
| anything below `0x8000000000000000` | `Text` (variant 2), and this is its capacity |
| `0x8000000000000003` | `Alarm` (variant 3) |

The decompiler often shows these numbers as signed, so `0x8000000000000003` can look like `-0x7ffffffffffffffd`. The check for `Text` then becomes "not negative". When you see a constant close to `0x8000000000000000` in Rust code, think of an enum with a string or a list inside.

### Option

`Option<T>` is either `Some` value or `None`. There are three common forms:

- **A niche exists**, as with references. `None` is a null pointer, and the code looks just like a NULL check in C.
- **No niche, small value.** A `u8` uses all 256 values, so there's no room for `None`. The function returns the tag in AL and the value in DL.
- **No niche, large value.** The result goes to memory, with the tag in front.

### Result

`Result<T, E>` is either `Ok` with a value or `Err` with an error. It works the same way. Most of the time it's too big for registers, so the function gets a hidden first argument for the result, like the ones in Module R2.

Errors are usually enums themselves, so expect two levels of tags: one for `Ok` or `Err`, and one for the kind of error.

## The ? Operator

Rust programmers put a `?` behind a call that may fail. It means: "if this is an error, return it to my caller." In the binary, that's a comparison followed by copying the error and returning:

```c
FUN_00115a46(local_38);
if (local_38[0] == 1) {
  param_1[2] = local_20;
  *param_1 = local_30;
  param_1[1] = uStack_28;
}
else {
  /* the function continues here */
}
```

A function with five of these looks deeply nested, but it isn't complicated. Skip the error branches, and read only the path where everything goes well.

## match and Jump Tables

`match` on an enum is Rust's `switch`. In release builds it becomes a jump table, as in Module 8. Sometimes the calculation of the tag confuses Ghidra, and you get this:

```c
/* WARNING: Could not recover jumptable at 0x00115d88. Too many branches */
/* WARNING: Treating indirect jump as call */
(*(code *)(&DAT_001085cc + *(int *)(&DAT_001085cc + lVar1 * 4)))();
```

Each entry of the table is the distance from the start of the table to the code, as a signed 4-byte number. Ghidra can read the table once it knows how many entries there are, and you know that: one per variant. This module's `ApplyJumpTable.java` does the rest.

## Names That Survive

There's one more gift. Rust programmers often ask the compiler for code that prints a type, by writing `#[derive(Debug)]` above it. The names of the type's variants and fields then end up in the binary as text. That's how a stripped program can print:

```
rejected: TooShort { need: 4, got: 1 }
```

If you find such a print function, you've found the author's own names for every variant, in the order of their tags.

## Struct Fields Move

One last surprise. Rust sorts the fields of a struct as it likes, usually to avoid padding. The source of this module has:

```rust
struct Stats { urgent: bool, parsed: u16, bytes: u64, last_kind: u8, checksum: u32 }
```

In the binary, `bytes` comes first, although it's the third in the source. When you have the source of a library and look for its structs in a binary, compare the *sizes* of the fields, not their order. Structs marked `#[repr(C)]` keep their order. Authors use that for data that goes to the system or over the network.

## Exercise: The Telegram

### What to Build

```bash
cd modules/R3-enums-and-errors/exercises/
make
```

You get `telegram` (stripped) and `telegram_named`. The program reads messages in hexadecimal. The first byte says what kind it is:

```bash
./telegram 01 07efbe000001 zz
# ping
# ALARM 0xbeef
# rejected: BadDigit(122)
# 2 parsed, 7 bytes, last: alarm, urgent: true, checksum 40af0001
```

### What to Do in Ghidra

Import `telegram`, analyze it twice, and find the real `main`. Its loop calls one function with the text of each argument. Name it `handle`, and start there.

**Task 1 — Follow the Question Marks**:
1. `handle` calls four functions that matter. Name them once you know what they do. The first two can fail
2. Where does `handle` store "no error"? What does `main` compare it with?

**Task 2 — Read the Message Parser**:
1. Go to the second function that can fail. It switches over the first byte of the message. Which kinds exist, and how many bytes does each one need?
2. For every kind, write down what the function stores in the result, and at which offset. Which variant has no tag of its own?

**Task 3 — Repair the Jump Table**:
1. Go to the third of the four functions. The decompiler warns about a jump table
2. How many entries should the table have?
3. Run `ApplyJumpTable.java`. It asks for the address of the `JMP` (it's in the warning), the address of the table, and the number of entries
4. What does the program do for each variant?

**Task 4 — Recover the Error Names**:
1. `main` stores a function pointer next to an error before it prints it. Go to that function
2. List the names of all the errors with their tags. Which ones carry data?

**Task 5 — Rebuild a Struct**:
1. The last function that `handle` calls updates a struct through its first parameter. Find all of its fields: offset, size, and meaning
2. Create the struct, and apply it. Does the output read well now?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results for Tasks 1 and 2</summary>

The real `main` is at `00115645`, and `handle` is at `00115bd2`. It calls:

| Address | Name | Returns |
|---------|------|---------|
| `00115a46` | `unhex` | `Result<Vec<u8>, ParseError>` |
| `00115838` | `parse` | `Result<Message, ParseError>` |
| `00115d5f` | `describe` | Nothing |
| `00115d00` | `update` | Nothing |

It calls `00115519` as well. That frees memory.

For "no error", `handle` writes `0xff` to the first byte of its result. `main` compares it with -1, which is the same byte. All other values are the tag of an error.

In `parse`, the first 8 bytes of the result are 0 for `Ok` and 1 for `Err`. The message starts at offset 8:

| Kind | Needs | Offset 8 | Then |
|------|-------|----------|------|
| `01` | Nothing | `0x8000000000000000` | |
| `02` | 4 bytes | `0x8000000000000001` | 4 bytes at 0x10 (`x` and `y`) |
| `03` | Any text | The capacity | Pointer at 0x10, length at 0x18 |
| `07` | 5 bytes | `0x8000000000000003` | 4 bytes at 0x10, 1 byte at 0x14 |

The text has no tag of its own. The other three hide in its capacity.

</details>

<details>
<summary>Show the results for Task 3</summary>

The table has four entries, one per variant. The `JMP` is at `00115d88`, and the table is at `001085cc`:

```
entry 0 -> 00115d8a
entry 1 -> 00115df5
entry 2 -> 00115da0
entry 3 -> 00115dc7
```

- **0** prints `ping`. This case jumps straight to the library's print function, so the decompiler shows that function's code here
- **1** prints two numbers, from offsets 8 and 0xa
- **2** prints the text
- **3** looks at the byte at offset 0xc, and prints `ALARM` or `alarm`

The offsets are 8 lower than in Task 2, because `describe` gets the message without the `Result` around it.

</details>

<details>
<summary>Show the results for Tasks 4 and 5</summary>

The function at `00115f17` prints an error:

| Tag | Name | Data |
|-----|------|------|
| 0 | `Empty` | |
| 1 | `OddLength` | 8 bytes at offset 8 |
| 2 | `BadDigit` | 1 byte at offset 1 |
| 3 | `TooShort` | `need` at offset 8, `got` at offset 0x10 |
| 4 | `UnknownKind` | 1 byte at offset 1 |
| 5 | `NotText` | |

The struct has 16 bytes:

```c
struct Stats {
    ulong bytes;       // 0x0
    uint checksum;     // 0x8
    ushort parsed;     // 0xc
    uchar last_kind;   // 0xe
    uchar urgent;      // 0xf
};
```

With `void update(Stats *stats, uchar *data, ulong len, long *message)` as the signature, most lines read like source code:

```c
stats->parsed = stats->parsed + 1;
stats->bytes = stats->bytes + len;
```

The loop at the end rotates the checksum left by 5 bits, and XORs the next byte.

</details>

### Check Your Understanding

- A function returns a pointer in RAX and a number in RDX. The caller tests RAX for zero before it uses either of them. What's the return type, probably?

  <details>
  <summary>Answer</summary>

  `Option<&str>`, or an `Option` of another slice. A reference is never null, so null is free to mean `None`. The function at `00115e85` is an example: it translates the kind of a message into its name, and returns null for kinds it doesn't know. `main` then uses the word `nothing` instead.

  </details>

- `hex_digit` at `00115e5e` returns its result in two registers, AL and DL. Why doesn't it return -1 for "not a digit", as a C programmer would?

  <details>
  <summary>Answer</summary>

  Its type is `Option<u8>`. All 256 values of a `u8` are valid, so no value is left over to mean `None`. The compiler needs a separate tag: AL is 1 for `Some` and 0 for `None`, and DL is the digit. The compiler doesn't know that a digit never gets above 15. It only looks at the type.

  </details>

- You analyze a Rust backdoor, and its error printer lists `NoSuchTask`, `BadSignature`, `Expired`, and `SandboxDetected`. What do you know now?

  <details>
  <summary>Answer</summary>

  A lot, before reading any of the real code. It receives tasks, checks a signature on them, has some kind of time limit, and looks for analysis environments. Next, find the functions that create each error: search for code that writes its tag. The one that produces `SandboxDetected` is right next to the anti-analysis checks. Keep in mind that names are the author's choice, so confirm them in the code.

  </details>

- In `parse`, the kinds are 1, 2, 3, and 7. In the enum, the variants are 0, 1, 2, and 3. Which numbers belong in your report?

  <details>
  <summary>Answer</summary>

  The first ones: 1, 2, 3, and 7. They're part of the message format, so they show up in network traffic or files, and other people can search for them. The variant numbers exist only in memory, and the compiler picks them. They may change with the next build.

  </details>

## Further Reading

- The Ghidra Book, Chapter 8 (Data types — structs, unions, and enums)
- The Ghidra Book, Chapter 19 (Decompiler — correcting its output)
- The Ghidra Book, Chapter 20 (Compiler variations — switch statements)
