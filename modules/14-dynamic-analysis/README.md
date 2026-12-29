# Module 14: Dynamic Analysis — Letting the Program Do the Work

## Why This Matters

So far you've worked almost entirely by reading. Reading shows you everything a program *could* do, including paths that hardly ever run. But some questions are painful to answer that way. What does this 5000-round loop produce? Which of these functions does the pointer refer to? What's the file name behind these encoded bytes?

The program knows. Run it, stop it at the right moment, and look. In practice, analysts switch between the two all day: Ghidra tells you *where* to look, the debugger tells you *what's there*, and you write the answer back into Ghidra.

## Before You Run Anything

Dynamic analysis means executing the code. The exercise programs in this guide are harmless, and you can run them anywhere. For anything you didn't build yourself:

- **Use a virtual machine that you can throw away.** Take a snapshot first, and go back to it afterward
- **Cut the network**, or use a host-only network with nothing important on it
- **No shared folders, no shared clipboard, no saved passwords** in the VM
- **Don't rely on the tools for protection.** `strace` and GDB watch a program, they don't contain it. A container is weaker than a VM, because it shares your kernel

If you're not sure whether a file is safe, it isn't. Keep reading it in Ghidra, where it can't run.

## What Each Approach Tells You

| | Reading (static) | Running (dynamic) |
|---|---|---|
| Covers | Every path | Only the path that ran |
| Computed values | You work them out | You read them |
| Encoded strings | You decode them | The program decodes them |
| Risk | None | The code runs |
| Can be fooled by | Obfuscation, packing | Checks for debuggers, VMs, dates |

They fail in different ways, and that's why you want both.

## strace: What Does It Ask the System For?

A program can't open a file, send a packet, or start another program by itself. It has to ask the kernel, with a **system call**. `strace` prints every one:

```bash
strace ./program                        # everything
strace -e trace=openat,connect ./program  # only opening files and connecting
strace -f -o log.txt ./program          # follow child processes, write to a file
```

It's the quickest way to get an overview, and encoded strings don't matter. By the time a file name reaches the kernel, it has to be readable.

## GDB: Stop and Look

You need about ten commands:

| Command | What it does |
|---------|--------------|
| `starti` | Start the program and stop at the very first instruction |
| `break *0x1234` | Stop when execution reaches this address |
| `break fopen` | Stop when this library function is called |
| `continue` (`c`) | Run until the next stop |
| `stepi` (`si`), `nexti` (`ni`) | One instruction. `nexti` steps over calls |
| `info registers rdi rsi` | Show registers |
| `x/s $rdi` | Show the string that RDI points to |
| `x/16xb $rsi` | Show 16 bytes in hex |
| `x/5i $pc` | Show the next 5 instructions |
| `p/x $eax` | Print a value in hex |
| `set $eax = 1` | Change a register |

GDB may ask whether to enable `debuginfod` when you start it. Answer `n`. You don't need it here.

### Matching Addresses

This trips up everybody the first time. Ghidra says a function is at `001013bb`. You type `break *0x001013bb` in GDB, and it fails with "Cannot access memory."

A position-independent binary has no fixed address. Ghidra has to show it *somewhere*, so it uses `0x00100000`. The operating system puts it somewhere else when it runs. Only the distance from the start is the same in both:

```
address in GDB = address in Ghidra - 0x100000 + start of the program in memory
```

To find the start, run `starti` and then `info proc mappings`. It's the first address listed for your program. GDB turns address randomization off, so it's usually `0x555555554000`, and it stays the same every time.

Save it in a variable, and you can type Ghidra's addresses almost as they are. Leave out the `001`:

```
(gdb) set $base = 0x555555554000
(gdb) break *($base + 0x13bb)
```

It works in the other direction as well. You can also make the two agree. In Ghidra, open Window > Memory Map, click the **Set Image Base** button (the house), and enter the address from GDB. Every address in the Listing then matches the debugger. Set it back to `100000` when you're done, or your notes won't match the ones in this guide.

### Where to Put a Breakpoint

- **At a library call.** The arguments are in RDI, RSI, RDX, and RCX, in that order. Whatever was encoded is readable by now. `break fopen` and `x/s $rdi` show you a file name with no analysis at all
- **Right after a function returns.** The result is in RAX. This is how you skip the 5000-round loop
- **At an indirect call.** The register holds the real target. Convert it to a Ghidra address and go there

## What Running Doesn't Tell You

If a program checks for a file, a date, or a command from a server, and the condition isn't met, you'll see the boring path. Your log will be clean, and your conclusion will be wrong. "I ran it and nothing happened" is one of the most common mistakes in malware analysis.

Programs can also notice that they're being watched. Module 12 showed one check, and there are many others. Some don't exit. They quietly do something else, and that's worse, because you don't notice.

So let Ghidra tell you which paths *exist*. Then make the program take them, by creating the file it wants or by changing a register at the right moment.

## Ghidra's Own Debugger

Ghidra has a front end for GDB: the **Debugger** tool, next to the CodeBrowser in the Tool Chest. It shows registers and memory next to the Listing, and converts the addresses for you. It takes some setup, and it's easier once you've done the same things by hand. When you're ready, open your program in it and choose Debugger > Configure and Launch. There's a complete course in Ghidra's installation directory, under `docs/GhidraClass/Debugger/`.

## Exercise: Runtime Only

### What to Build

```bash
cd modules/14-dynamic-analysis/exercises/
make
sudo apt install gdb strace    # if you don't have them
```

This compiles and strips `runtime_target`. It's harmless: it tries to open one file, and prints a line of text. Run it:
```bash
./runtime_target
# mode: default
```

Your goal: find out what other modes there are, and get the program to use them. The source file is the answer key, so leave it closed for now.

### What to Do

**Task 1 — Read First**:
1. Import `runtime_target` and analyze with defaults. Find `main`, and create the function with F (Module 13)
2. `main` calls a function with the constant `0x1d2c3b4a` and stores the result in a global. Look at that function in the decompiler. It's an *empty* loop with 5000 passes. Now look at the Listing. What's going on?
3. Ghidra assumed that the function returns nothing, so all of its arithmetic looked useless and was left out. Use Edit Function Signature to make it return a `uint` and take a `uint`. What does it do now?
4. Read the rest. Write down the things you can't work out by reading: the key, two encoded strings, and the target of the indirect call at the end of `main`

**Task 2 — strace**:
1. Run `strace ./runtime_target`. Most of the output is the system loading libc. Look at the last few lines
2. Which file does the program try to open? Search for that name with `strings`. Is it there?

**Task 3 — Get the Key**:
1. In Ghidra, find the instruction right after the call to the 5000-round function. Its address ends in `13ca` if you use GCC 13
2. Start GDB, find the start address, and stop there:

```
$ gdb ./runtime_target
(gdb) starti
(gdb) info proc mappings
(gdb) set $base = 0x555555554000
(gdb) break *($base + 0x13ca)
(gdb) continue
(gdb) p/x $eax
```

3. That's the key. Add it as a comment on the global in Ghidra

**Task 4 — Read a Decoded String**:
1. The program compares the first line of the file with a secret word. Create the file with any text you like: `echo test > gj-settings.txt`
2. Start again and stop at the same place as before. Then add `break strcmp`, and continue
3. Look at both arguments with `x/s $rdi` and `x/s $rsi`. One is your text. What's the other one?

**Task 5 — Resolve the Indirect Call**:
1. In Ghidra, find the `CALL RBX` at the end of `main`
2. Stop there in GDB. RBX holds the target. Convert it to a Ghidra address: `p/x $rbx - $base + 0x100000`
3. Go to that address in Ghidra, press F, and give the function a name

**Task 6 — Take the Other Path**:
1. Put the secret word into the file, and run the program normally
2. Now delete the file, and get the same result without it. Find the instruction in `main` right after the call to the function that reads the file. Stop there, and change the return value with `set $eax = 1`
3. Which of the two would you use if you didn't know the secret word?

**Task 7 — Put It Back into Ghidra**:
1. Add comments with both decoded strings, name every function, and note the second target of the indirect call
2. Read `main` again. Could somebody else understand it now without running anything?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

Addresses are from GCC 13.

- **Task 1**: `main` is at `001013bb`, and the function with the loop is at `00101209`. With the right signature, you see three lines of shifts and XORs, repeated 5000 times. That's a xorshift random number generator. The decoder is at `0010122b`. It XORs each byte with one byte of the key and with the byte's position times 7
- **Task 2**: `gj-settings.txt`. `strings` doesn't find it
- **Task 3**: the key is `0x9949ab85`
- **Task 4**: `extended`. Maybe you guessed it from the message `mode: extended` in the strings. Now you know, and you didn't need to guess
- **Task 5**: the call is at `00101410`. Without the file, the target is `001012ca`, which prints "mode: default". The other possible target is `0010126b`
- **Task 6**: the program prints "mode: extended" and a message. The instruction to stop at is `00101403`. Changing the register works even if you never find out the word

</details>

### Check Your Understanding

- You run an unknown program under `strace`. It reads a configuration file and exits. What can you conclude?

  <details>
  <summary>Answer</summary>

  That this is what it does on *this* machine, today, while being traced. Maybe the file was missing something. Maybe it checked the date, the user name, or whether it's in a VM. Maybe it noticed `strace`. Go back to Ghidra and look at every condition between the start and the exit.

  </details>

- Why does `break *0x1013bb` fail in GDB, although Ghidra shows code at that address?

  <details>
  <summary>Answer</summary>

  Ghidra made that address up. The binary is position-independent, and at runtime it's loaded somewhere else. Subtract Ghidra's `0x100000`, and add the real start address. For a binary that isn't position-independent, no conversion is needed: Ghidra uses the address from the file, and so does the system.

  </details>

- You set a breakpoint on the decoder and look at its *input*. What do you see, and where should you have stopped instead?

  <details>
  <summary>Answer</summary>

  The encoded bytes, because nothing has been decoded yet. Stop after the call returns and look at the output buffer. RSI held its address when the call started, so note it down first. Or wait until the decoded string is used in a library call.

  </details>

- When would you emulate a function (Module 12) instead of running the whole program?

  <details>
  <summary>Answer</summary>

  When running isn't safe or possible: real malware without a good VM, a binary for another processor, or a program that exits early. Also when you want to call one function many times with inputs you choose, for example to decode 200 strings. If the function depends on files, the network, or a lot of setup, running the real program is easier.

  </details>

- In Task 6, you changed a register to force a path. What could go wrong with this in a larger program?

  <details>
  <summary>Answer</summary>

  You skipped whatever normally happens before that path. It may expect an open connection, a filled-in structure, or a decoded key. The program can crash, or do something it would never really do. Treat the result as "this code can do X," not as "the program does X in practice."

  </details>

## Further Reading

- `man strace` and `help` inside GDB
- `docs/GhidraClass/Debugger/` in your Ghidra installation, for Ghidra's debugger front end
- The Ghidra Book, Chapter 21 (emulation, as the alternative to running the code)
