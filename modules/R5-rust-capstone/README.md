# Module R5: Rust Capstone — Name the Library, Read the Rest

## Why This Matters

In the last four modules you knew where to look. A real sample gives you 440 functions and no hints. If you spend five minutes on each, you need a week, and 90 percent of that time goes into code that ships with every Rust program in the world.

So the most useful skill comes last: getting rid of the library. Ghidra can do that for you, if you give it something to compare with. After that you have a program of about 30 functions left, and you know how to read those.

This module shows you the method. Then you get a practice sample with the kind of parts you'd find in a small backdoor, and a full answer key.

## Let Function ID Do the Work

You know Function ID from Modules 8 and 10. It calculates a hash over the instructions of a function, and looks it up in a database. Ghidra comes with databases for Windows programs only, so nothing in your Rust binaries got a name so far.

You can build your own database, and Rust makes that easy. The standard library isn't compiled again for every program. It comes ready-made with the compiler, so **every program built with the same compiler version contains the same library code**. The four `_named` programs that you built in Modules R1 to R4 are full of it, with names.

### Building the Database

1. In the Project window, create a folder named `rust`. Import `ledger_named`, `phrasebook_named`, `telegram_named`, and `workshop_named` into it
2. Open each one, and analyze it **once** with the defaults. Save them
3. In the CodeBrowser, select Tools > Function ID > Create new empty FidDb. Save it as `rust-1.100.1.fidb`
4. Select Tools > Function ID > Populate FidDb from programs, and fill in the dialog:

| Field | Value |
|-------|-------|
| Fid Database | `rust-1.100.1.fidb` |
| Library Family Name | `rust-std` |
| Library Version | `1.100.1` |
| Library Variant | `x86_64-gnu` |
| Root Folder | The folder `rust` |
| Language | `x86:LE:64:default` |

Leave the other fields empty. This adds about 2,100 functions.

From now on, Ghidra uses the database whenever it analyzes a program. That's why the order matters: **build the database first, then import the sample.** Function ID compares whole functions, and it needs both sides to draw the same boundaries. After a second analysis, some of them have moved. If you apply the database to `courier` after two analyses, you get about 240 names instead of 380.

### With a Real Sample

Find out the compiler version first. `.comment` has it, if nobody removed it. Otherwise take the commit from a `/rustc/<commit>/` path, and look it up in the Rust repository on GitHub. Then install that version and build any small program with it:

```bash
rustup toolchain install 1.75.0
rustc +1.75.0 --edition 2021 -C opt-level=3 -C strip=debuginfo -o donor donor.rs
```

The more of the standard library your program uses, the more functions you can name. The author's other packages work the same way. You know their names and versions from the panic locations, so you can write a program that uses them. Expect fewer matches there, because those packages are compiled together with the program, with the author's settings.

### What a Missing Name Means

Function ID leaves some library functions unnamed. Very short ones are skipped, because too many functions look alike. Others differ in a detail. If two functions have the same instructions, you get a name that starts with `FID_conflict:`, and it may be the wrong one of the two.

So a missing name doesn't prove that a function is the author's. Put the evidence together:

| Clue | Points to the author |
|------|---------------------|
| Function ID | No name |
| Position | At the front of `.text`, next to other unnamed functions |
| Calls | Direct ones to its neighbors, and through pointers to the library |
| Panic location | A path that isn't the standard library's |

One clue can mislead you. Three that agree rarely do. And if one of them disagrees with the others, find out why.

## When a Panic Is the End

Programs handle a panic in one of two ways, and the author chooses with a compiler option. By default, the program cleans up first: it walks back through the calling functions, and drops all their objects. That's where the `try` and `catch` comments in the decompiler come from. The process ends with exit code 101.

With `panic=abort`, it stops right away. The cleanup code isn't needed, so the file gets smaller, and that's why malware authors like it. You recognize it by the missing `try` comments, and by exit code 134.

## Exercise: The Courier

This sample is harmless by design. It never uses the network, never starts another program, and never writes a file. You don't need a VM.

### What to Build

Build Modules R1 to R4 first if you haven't, because you need their `_named` programs. Then:

```bash
cd modules/R5-rust-capstone/exercises/
make
```

You get one stripped program, `courier`. Leave both `courier.rs` and the `Makefile` closed until the end. They give away the answers.

```bash
./courier
# nothing to deliver
```

### What to Do in Ghidra

Give yourself three to four hours, and take notes for the report. Build the database as described above before you import `courier`.

**Task 1 — Recon**: What do `file`, `strings`, and `.comment` tell you? What would you expect from a program like this, and don't find?

**Task 2 — Name the Library**: Import `courier`, and analyze it twice. How many functions have names now, and how many don't? Where are the unnamed ones?

**Task 3 — The Program**: Find the real `main`. Run `FindRustText.java` and `FindVtables.java` to get an overview, and list the author's functions. What does the program need in order to do anything?

**Task 4 — The Trick**: Run `FindRustSource.java`. How many locations does it find in the author's own code? Does that fit with what you know about the program? Get to the bottom of it. (The script labels every location it finds. Filter the Symbol Table for `src_`.)

**Task 5 — Configuration**: `main` calls a function that decodes 35 bytes of data. Find the data and the algorithm, and decode it in Python. Which fields does it have?

**Task 6 — The Parcel**: The program reads a file. Work out the format: header, records, and checksum. Which algorithm is the checksum?

**Task 7 — The Orders**: Each record becomes an object with a vtable. Which types are there, which number does each one have in the file, and what does it do?

**Task 8 — The Function That Does Nothing**: One order calls a function that seems to count to the length of its input and return nothing. Is that true? What does it really do, and what is the result used for?

**Task 9 — The Bug**: The program trusts one value from the file too much. Which one? What would happen in C, and what happens here?

**Task 10 — Prove It**: Write a script that creates valid parcels. Try every order, get the flag, and trigger the bug.

**Task 11 — Report**: Write one page, for somebody who has to protect a network and has never opened Ghidra.

### Checkpoints

Open these one at a time. Each one gives away only its own tasks.

<details>
<summary>Tasks 1 and 2: recon and the library</summary>

- It's a stripped Rust program, built with 1.100.1. The strings contain no host name, although a program that delivers things should have a place to deliver them to. The names of its orders are there, but they run together with other text: `everywrong wordunlocksayinternal error`. If you noticed that line, Module R2 paid off
- After the second analysis, about 380 functions have names, and 45 don't. 13 of those stand together at the front of `.text`, before `00116a10`. The other 32 are spread over the rest, and most are very short
- `.text` starts at `001153b0`, so the author's code is less than 6 KB long. The library takes up 240 KB

</details>

<details>
<summary>Task 3: the program</summary>

The stub is at `00116a10`, and the real `main` is at `00116191`. The library calls in it now have names, such as `_print`. It needs one argument, the name of a file, and a configuration that decodes correctly.

| Address | Name | What it does |
|---------|------|--------------|
| `00116191` | `main` | Reads the file, and runs the orders |
| `001157d5` | `load_config` | Decodes and splits the configuration |
| `00115f49` | `open_parcel` | Checks the file, and splits it into records |
| `001155a4` | `make_order` | Creates an object for each record |
| `0011654f` | `reveal` | Decodes data |
| `0011652e` | `fnv1a` | See Task 8 |
| `00116617` | `adler32` | Checksum |
| `00116668` | `explain` | Prints an error |

The methods of the orders are between `001167ac` and `001169e7`. Only the vtables refer to them, so Ghidra doesn't create most of these functions until you run `FindVtables.java`. The remaining small functions free memory or print numbers.

</details>

<details>
<summary>Task 4: the trick</summary>

The script reports no locations at all in the author's code. That can't be right: `open_parcel` calls `panic_bounds_check`, and a panic needs a location.

The locations are there, but they claim to be in the standard library. Three labels look like this:

```
src_relay_rs_200_54   00153658   used by open_parcel
src_relay_rs_200_63   00153670   used by open_parcel
src_relay_rs_204_28   00153688   used by open_parcel
```

The path is `/rustc/20ddd01716a87c0fcf06ae4752d85a4abc15bcdf/library/std/src/sys/relay.rs`. Everything about it looks genuine, even the commit. But the standard library has no such file. You can check that in the Rust repository on GitHub, or on your own computer with `rustup component add rust-src`.

The other clues disagree with the path, too: `open_parcel` has no name from Function ID, it's at the front of `.text`, and it calls the library through pointers.

The author used the compiler option `--remap-path-prefix`. It has honest uses. The Rust project itself replaces its own build paths with `/rustc/<commit>/`, for example, so that builds don't depend on somebody's computer. Here it's meant to make you skip the author's code. A script that sorts functions by their path, like ours, falls for it.

</details>

<details>
<summary>Task 5: configuration</summary>

The data is at `00104fa7`. Each byte is XORed with a key that starts at `0x5D` and grows by `0x1F` with every byte. You see both numbers in the code: the start value is an argument of `reveal`, and the step is in its loop.

```python
data = bytes.fromhex(
    "2f19f7dba0d6724e3419e3deb4de6c412010b29efddb7b48"
    "2c03ebd6ec8f887241684e")
print(bytes(b ^ (0x5D + i * 0x1F) & 0xFF for i, b in enumerate(data)))
```

It prints `relay.example.com|9443|night-owl|45`. `load_config` splits this at every `|` (`0x7c`). The template `{}:{} every {}s [{}]` tells you what the fields are: host, port, tag, and interval in seconds. It shows them in a different order, though: host, port, interval, tag.

In memory, the state looks like this. The compiler moved the port to the end:

| Offset | Field |
|--------|-------|
| 0x00 | Host (`String`) |
| 0x18 | Tag (`String`) |
| 0x30 | Interval (4 bytes) |
| 0x34 | Port (2 bytes) |

</details>

<details>
<summary>Tasks 6 and 7: parcel and orders</summary>

| Offset | Size | Meaning |
|--------|------|---------|
| 0 | 4 | Magic number, `PRCL` |
| 4 | 1 | Version, must be 3 |
| 5 | 1 | Number of records |
| 6 | | The records |
| last 4 | 4 | Adler-32 of everything before |

Each record has one byte for the kind, two bytes for the length (little-endian), and then the payload.

Adler-32 is the checksum from zlib. Its constant is `0xfff1` (65521), the largest prime number below 65536. It keeps two sums, and puts one of them in the upper 16 bits.

| Kind | Vtable | Object | Method `run` | What it does |
|------|--------|--------|--------------|--------------|
| `0x51` | `001535b8` | 0 bytes | `001167ac` | `status`: prints the configuration |
| `0x52` | `001535e0` | 0x18 (`String`) | `001169a5` | `say`: prints the payload |
| `0x53` | `00153608` | 2 bytes | `0011681d` | `every`: sets a new interval, at least 5 |
| `0x54` | `00153630` | 0x18 (`Vec<u8>`) | `00116883` | `unlock`: compares the payload with the tag |

Each vtable has two methods, and the first one returns the name of the order. `status` has no data, so nothing gets allocated for it. The address of the object is simply 1.

</details>

<details>
<summary>Task 8: the function that does nothing</summary>

It isn't true. The Listing of `0011652e` shows a constant and a multiplication that the decompiler left out:

```
MOV  EAX,0x811c9dc5
...
XOR  EDX,EAX
IMUL EAX,EDX,0x1000193
```

Ghidra took the return type for `void`. Then the calculation had no effect, so the decompiler removed it. Edit the signature (F), and set the return type to `uint`. Now you see all of it:

```c
uVar1 = 0x811c9dc5;
/* ... */
uVar1 = (*(byte *)(in_RDI + lVar2) ^ uVar1) * 0x1000193;
```

It's FNV-1a, from Module 13. `unlock` calculates the hash of the correct word, and uses its lowest byte as the start value for decoding a second block of data, at `00104f88`. The word is the tag, so you can do it without running the program:

```python
def fnv1a(data):
    h = 0x811C9DC5
    for byte in data:
        h = ((h ^ byte) * 0x01000193) & 0xFFFFFFFF
    return h

prize = bytes.fromhex(
    "1c35d9f0ad817c560d07e4ceac8169742107e7d0b5ba704b"
    "273ef4e6ceb881")
seed = fnv1a(b"night-owl") & 0xFF
print(bytes(b ^ (seed + i * 0x1F) & 0xFF for i, b in enumerate(prize)))
```

It prints `FLAG{the_vtable_knows_the_type}`.

Remember this one. An empty loop, or a function that computes something and throws it away, usually means that Ghidra has the wrong signature.

</details>

<details>
<summary>Task 9: the bug</summary>

`open_parcel` takes the length of a record from the file, and doesn't compare it with the number of bytes that are left. In C, the program would read past the end of its buffer. It might print memory contents that it shouldn't, or crash later in a place that has nothing to do with the cause.

Rust checks every slice. If the length is too big, the call to `slice_index_fail` ends the program. An attacker can stop this program with a bad file, but can't make it leak memory or run their code. In a report that's a denial of service, not a memory corruption.

Look at the message when you try it. It names `relay.rs`, line 204. Even the crash repeats the lie from Task 4.

</details>

<details>
<summary>Task 10: a script that creates parcels</summary>

```python
import struct
import zlib

def finish(body):
    return body + struct.pack("<I", zlib.adler32(body))

def parcel(*orders):
    body = b"PRCL" + bytes([3, len(orders)])
    for kind, payload in orders:
        body += struct.pack("<BH", kind, len(payload)) + payload
    return finish(body)

def write(name, data):
    with open(name, "wb") as f:
        f.write(data)

write("all.parcel", parcel(
    (0x52, b"hello"),
    (0x53, struct.pack("<H", 60)),
    (0x51, b""),
    (0x54, b"night-owl")))

# One record that claims to have 65535 bytes, but has only 5
write("crash.parcel", finish(b"PRCL\x03\x01" + b"\x52\xff\xff" + b"short"))
```

```
$ ./courier all.parcel
> say
hello
> every
interval is now 60s
> status
relay.example.com:9443 every 60s [night-owl]
> unlock
FLAG{the_vtable_knows_the_type}
4 order(s) done

$ ./courier crash.parcel
thread 'main' (747) panicked at /rustc/20ddd01716a87c0fcf06ae4752d85a4abc15bcdf/library/std/src/sys/relay.rs:204:28:
range end index 65538 out of range for slice of length 8
note: run with `RUST_BACKTRACE=1` environment variable to display a backtrace
Aborted
```

</details>

<details>
<summary>Task 11: an example report</summary>

> **Summary.** `courier` is a small Linux program (x86-64, stripped), written in Rust and built with version 1.100.1. It carries out orders from a file. It contains an encoded configuration with a server address, but this version has no code that contacts it. We found no persistence, no way to run other programs, and no code that writes files.
>
> **Configuration.** Server `relay.example.com`, port 9443, interval 45 seconds, tag `night-owl`. XOR with a key that starts at `0x5D` and grows by `0x1F` per byte.
>
> **Orders.** Show the configuration (0x51), print a text (0x52), change the interval (0x53), and print a hidden text if given the tag (0x54).
>
> **Deception.** The program's own source file poses as part of the Rust standard library (`library/std/src/sys/relay.rs`). No such file exists. Tools that filter out library code by its path will miss the entire program.
>
> **Weakness.** A record with a wrong length crashes the program. It doesn't lead to memory corruption.
>
> **Indicators.** The host name above. Files that start with `50 52 43 4C 03` (`PRCL`, version 3). The text `library/std/src/sys/relay.rs` in a binary. The encoded configuration, which starts with `2F 19 F7 DB`.
>
> **Confidence.** High. We confirmed every order by running the program with files we created. We didn't look for other versions.

The path is a better indicator than the host name. An author can change a server in a minute, but may not notice that the disguise itself is unique.

</details>

### Check Your Understanding

- You build a database with Rust 1.99, and use it on a program built with 1.100. What do you expect?

  <details>
  <summary>Answer</summary>

  It works surprisingly well. We tried it with `courier`, and counted the names after the first analysis:

  | Database built with | Names |
  |---------------------|-------|
  | 1.100.1 | 369 |
  | 1.99.0 | 332 |
  | 1.85.1 | 19 |

  Most of the library doesn't change from one version to the next, so a neighbor is good enough to get started. Over many versions the source code changes, and so does the optimizer. Then hardly any function has the same instructions as before. If you get only a few names, check the version before you blame Ghidra.

  </details>

- The sample was built with `strip=symbols`, and the author also removed `.comment` and all `/rustc/` paths. How else could you find the version?

  <details>
  <summary>Answer</summary>

  By trying. Build a small program with every fifth version or so, make a database for each one, and see which gives you the most names. Then compare the neighbors of the best one. The differences between those are small, so be careful with claims about the exact version. You can narrow it down first: panic messages change their wording over time, and so does the format of the templates from Module R2. The author's packages help as well, if their version numbers are left. A program can't be older than the packages inside it.

  </details>

- In a real sample, Function ID names 2,000 functions and leaves 900. Position doesn't help, because everything is mixed. Where do you start?

  <details>
  <summary>Answer</summary>

  The same way as always: from `main`, and from what the program has to do in order to be harmful. Look for calls to named library functions that open files, connect to the network, or start processes, and see who calls them. Then use the panic locations to group the unnamed functions by source file. Mixed code suggests link-time optimization, or many extra packages. Many of the 900 probably belong to those, so build a second database for the biggest ones.

  </details>

- Your colleague says: "It's written in Rust, so it has no vulnerabilities." What do you answer?

  <details>
  <summary>Answer</summary>

  Rust prevents one large class of them: reading and writing outside of buffers, and using memory after it's been freed. It doesn't prevent mistakes in logic. This sample trusts a length from a file and crashes. It could just as well skip a signature check, or accept the wrong password. Rust also has `unsafe` code, which turns the checks off, and calls into C libraries have no protection at all.

  </details>

## What Success Looks Like

After this track, you should be able to:

1. **Recognize a Rust binary** and find out which compiler version built it
2. **Find the real `main`** behind the runtime's stub
3. **Read text without an end**, and cut it in the right place
4. **Decode enums**, and use the author's own names for them when they're left in the binary
5. **Resolve calls through trait objects** with the help of their vtables
6. **Separate the author's code from the library** with several clues that support each other
7. **Notice when a clue lies**

## Where to Go From Here

**Real packages.** Most Rust malware uses packages such as `tokio` for networking. Asynchronous code gets turned into large state machines: one enum with a tag for every point where the function waits. You already know how to read those.

**Go.** The other popular language for modern malware. It has a runtime and strings without a zero byte, like Rust. But Go binaries keep the names of their functions even when they're stripped, and Ghidra can read them.

**C++.** Its vtables, templates, and name mangling follow the same ideas with a different layout.

If you haven't done the C capstone in Module 15 yet, it's a good next step. When you move on to real malware, go back to Module 14 first, and set up your isolated environment.

## Further Reading

- The Ghidra Book, Chapter 13 (Function ID — how the matching works, and how to build databases)
- The Ghidra Book, Chapter 16 (Headless Analysis — for building databases from many programs)
- The Ghidra Book, Chapter 20 (Compiler variations — C++ name mangling and vtables, for comparison)
