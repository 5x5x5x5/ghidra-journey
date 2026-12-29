# Module 5: Data Types, Structs, and Memory Layout

## Why This Matters

When Ghidra first shows you a function, the decompiler output is full of expressions like `*(undefined1 *)(param_1 + 0x10)` and `*(undefined2 *)(local_48 + 8)`. This is Ghidra telling you: "something accesses memory at these offsets, but I don't know the structure." It's correct but unreadable.

The single most impactful thing you can do as an analyst is **tell Ghidra about data types**. Apply a struct definition, and `*(undefined1 *)(param_1 + 0x10)` becomes `pkt->protocol`. The code transforms from a puzzle of pointer arithmetic into something close to the original source.

Malware frequently uses custom structures — network protocol buffers, configuration blocks, C2 command structures. Recognizing struct access patterns and reconstructing the types is a core analysis skill.

## How Data Lives in a Binary

C programs use three kinds of memory, and each looks different in the disassembly.

### Global Variables

Global and static variables live in the `.data` section (initialized) or `.bss` section (zero-initialized). Their addresses are fixed at link time — the assembly accesses them via absolute or RIP-relative addresses.

```
MOV  dword ptr [g_packet], 0xc0a80001    ; write to the first field
MOV  word ptr [g_packet[4]], 0x3039      ; write 4 bytes further in
```

In Ghidra, global variables appear in the Symbol Tree under **Labels**. You can navigate to their address and see the raw bytes.

### Stack Variables

Local variables live on the stack, at negative offsets from RBP. A struct on the stack looks like a series of writes to adjacent negative offsets:

```
MOV  dword ptr [RBP + local_68], 0xa000002   ; first field
MOV  word ptr  [RBP + local_64], 0xd431      ; second field (4 bytes later)
```

Without a struct definition, Ghidra treats `local_68`, `local_64`, and so on as separate variables. With the struct applied, they become fields of the same variable.

### Heap Variables

Heap-allocated data comes from `malloc` (or `calloc`, `realloc`). The pointer is stored in a register or stack variable, and fields are accessed via offsets from that pointer:

```
CALL malloc                         ; RAX = pointer to new memory
MOV  dword ptr [RAX], 0xC0A80005    ; pkt->src.ip (offset 0)
MOV  word ptr  [RAX + 4], 0x1F90    ; pkt->src.port (offset 4)
```

This `base + offset` pattern is the telltale sign of struct access through a pointer. When you see a sequence of memory writes at different offsets from the same base register — especially after a `malloc` — you're looking at struct initialization.

## Recognizing Struct Access Patterns

The key insight: **when the same base register is used with multiple different constant offsets, you're probably looking at a struct**.

Without type information, the decompiler shows:
```c
*param_1 = 0xc0a80005;
*(undefined2 *)(param_1 + 1) = 0x1f90;
param_1[2] = 0x8080808;
*(undefined2 *)(param_1 + 3) = 0x35;
*(undefined1 *)(param_1 + 4) = 0x11;
```

Watch the arithmetic there. Ghidra guessed that `param_1` points to 4-byte values, so `param_1 + 3` means 12 bytes in, not 3. Offsets in the decompiler are scaled by the pointer's type. Offsets in the Listing never are.

With the struct applied:
```c
param_1->src.ip = 0xc0a80005;
param_1->src.port = 0x1f90;
param_1->dst.ip = 0x8080808;
param_1->dst.port = 0x35;
param_1->protocol = 0x11;
```

The transformation is dramatic. This is why struct recovery is so valuable.

## Alignment and Padding

C structs often have invisible padding bytes inserted by the compiler to satisfy alignment requirements. For example:

```c
struct Example {
    uint8_t  a;      /* offset 0, size 1 */
    /* 1 byte padding */
    uint16_t b;      /* offset 2, size 2 */
    uint32_t c;      /* offset 4, size 4 */
};
```

`b` needs to be aligned to a 2-byte boundary, so the compiler inserts 1 byte of padding after `a`. The total struct size is 8 bytes, not 7.

When you're reconstructing a struct in Ghidra and an offset doesn't match what you'd expect from sequential fields, padding is usually the explanation. Watch for "gaps" in the offset sequence.

## Arrays of Structs

When code loops over an array of structs, the loop index gets multiplied by the struct's **stride** (total size including padding). Sometimes that's an `IMUL` with the size as a constant. More often the compiler finds something cheaper. For a 32-byte struct, it shifts left by 5:

```
MOV  EAX, dword ptr [RBP + local_14]   ; load i
CDQE
SHL  RAX, 0x5                          ; i * 32 = i * sizeof(struct)
```

Other sizes come out as a chain of shifts and additions. You don't have to work those out by hand, because the decompiler already has: it prints this one as `i * 0x20`. That number is the struct's total size, and it's a strong clue for reconstruction.

## Using Ghidra's Structure Editor

The Structure Editor is where you define struct types that transform the decompiler output.

### Creating a Struct Manually

1. Open the Data Type Manager (lower-left panel)
2. Right-click your program's data type archive → New > Structure
3. Name it (e.g., `NetworkPacket`)
4. Tick the **pack** checkbox. Ghidra will then insert padding by the same rules as a C compiler. With packing off, a structure is exactly the bytes you put in it, so a 4-byte and a 2-byte field make a 6-byte struct instead of 8
5. Add fields one by one: type and name
6. Watch the offset column and the total size, and compare them with what you see in the code

Already have a header, or happy to type C? File > Parse C Source turns definitions into Ghidra types, with padding worked out for you.

### The Auto Create Structure Shortcut

The Decompiler can create a struct automatically from usage patterns:

1. Right-click a variable in the Decompiler window
2. Select **Auto Create Structure**
3. Ghidra analyzes all the offsets used with that variable and generates a struct with fields at those offsets

This is fast but imperfect — the field types are guesses based on access sizes, and field names will be generic (`field_0x0`, `field_0x4`). You'll want to rename and retype the fields afterward.

### Applying a Struct

Once defined, apply the struct to a variable:

1. In the Decompiler, right-click the variable → Retype Variable (Ctrl-L)
2. Type the struct name (or select it from the list)
3. For pointer variables, use `NetworkPacket *`
4. The decompiler output immediately updates — offset arithmetic becomes field names

### Nested Structs

If a struct contains another struct (like `NetworkPacket` containing `Endpoint` for src and dst), you can either:
- Define the inner struct first, then use it as a field type in the outer struct
- Define a flat struct initially and refine it later when you understand the nesting

Start flat, refine as you learn more. You can always edit a struct definition later.

## Enums

C enums compile down to plain integers — there's no runtime distinction between `PROTO_TCP` and the number `6`. But Ghidra lets you define enum types and apply them, which replaces magic numbers with meaningful names in the decompiler.

Create an enum in the Data Type Manager (New > Enum), define the values, then apply it to the relevant variable or field.

## Exercise: Reconstructing Network Structures

### What to Build

```bash
cd modules/05-data-types/exercises/
make
```

This compiles `network_structs.c`, a program that simulates network packet handling and route table lookups using several structs: `Endpoint`, `NetworkPacket`, `RouteEntry`.

### What to Do in Ghidra

Import `network_structs` and analyze with defaults. The exercise has three phases: observe the problem, fix it, then go deeper.

**Phase 1 — See the Problem**:
1. Navigate to `fill_global_packet`
2. Read the decompiler output. This binary still has its symbols, so Ghidra knows `g_packet` is 84 bytes long, but not what's inside. You'll see things like `g_packet._4_2_ = 0x3039`, which reads as "the 2 bytes at offset 4." Write down every offset and size: 0, 4, 8, 0xc, 0x10, 0x11, 0x12, 0x14
3. Navigate to `create_heap_packet`. Same pattern but through a pointer from `malloc`
4. Navigate to `lookup_route`. Find the stride in the decompiler output, then find the shift that produces it in the Listing

**Phase 2 — Apply Structure Types**:
1. Open the Data Type Manager
2. Create a new struct called `Endpoint`:
   - `ip` (uint32, offset 0)
   - `port` (uint16, offset 4)
   - Tick **pack**, and check that the total size is 8. The 2 bytes after `port` are padding, so that the next `Endpoint` starts on a 4-byte boundary
3. Create `NetworkPacket` (also packed; the total should come to 84, or 0x54):
   - `src` (Endpoint, offset 0)
   - `dst` (Endpoint, offset 8)
   - `protocol` (uint8, offset 16)
   - `flags` (uint8, offset 17)
   - `payload_len` (uint16, offset 18)
   - `payload` (char[64], offset 20)
4. Apply `NetworkPacket` to the global `g_packet`: go to it in the Listing, press T, and type the name. It's the struct itself, not a pointer, so no `*`
5. Go back to `fill_global_packet` — the decompiler should now show field names
6. In `create_heap_packet`, find the variable that receives the result of `malloc`. Retype it (Ctrl-L) to `NetworkPacket *`. This one is a pointer
7. Watch the function transform from offset soup to readable struct access

**Phase 3 — Route Table and Arrays**:
1. Create a `RouteEntry` struct. Get the total size from the stride. For the fields, combine the offsets in `lookup_route` with what the function that prints the table does with each one
2. Apply it to the global `g_route_table` as an array: `RouteEntry[4]`
3. Navigate to `lookup_route` — does the decompiler show array indexing with field names now?
4. Create an enum `Protocol` with values TCP=6, UDP=17, ICMP=1
5. Apply it to the `protocol` field — magic numbers become names

**Phase 4 — Compare Before and After**:
1. For `create_heap_packet`, mentally compare the "before" output (offset arithmetic) with the "after" (struct fields)
2. How many lines changed? How much more readable is the result?
3. Did applying types to one function improve the decompiler output for *other* functions that use the same types?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results</summary>

- **Phase 1**: the stride is 0x20 (32), made with `SHL RAX, 0x5`
- **Phase 3**: `RouteEntry` is `network` (uint32, 0), `netmask` (uint32, 4), `gateway` (uint32, 8), `metric` (uint16, 0xc), and `iface` (char[16], 0xe). That's 30 bytes, and 2 bytes of padding make it 32
- **Phase 4**: other functions improve only where they use something you typed, such as `g_packet` or `g_route_table`. `print_packet` stays raw until you give it a signature

</details>

### Check Your Understanding

- In `fill_global_packet`, the offsets to the `src.ip` and `dst.ip` fields differ by 8 bytes. But `Endpoint` only has a 4-byte `ip` and a 2-byte `port` — where do the extra 2 bytes come from?

  <details>
  <summary>Answer</summary>

  Padding. `Endpoint` holds a 4-byte `ip`, so each `Endpoint` has to start at a multiple of 4. The fields add up to 6 bytes, and the compiler adds 2 unused ones to reach 8. Ghidra does the same once you tick **pack**.

  </details>

- Why does `create_heap_packet` access fields differently (using `->`) than `fill_stack_packet` (using `.`)? How does this look in the assembly — is there an actual difference?

  <details>
  <summary>Answer</summary>

  In C the difference is whether you have a pointer or the struct itself. In assembly, the field offsets are the same, and only the base differs. The heap version loads the pointer into a register and writes to `[RAX + 0x10]`. The stack version writes to a fixed distance from RBP, because the compiler knows where the struct is.

  </details>

- In `lookup_route`, how is the loop index scaled? What does it tell you about `sizeof(RouteEntry)`?

  <details>
  <summary>Answer</summary>

  It's shifted left by 5, which multiplies by 32. So `sizeof(RouteEntry)` is 32. The fields add up to only 30, which tells you there are 2 bytes of padding.

  </details>

- When you applied the struct in `create_heap_packet`, did Ghidra work out the parameter type of `print_packet` too? Why or why not?

  <details>
  <summary>Answer</summary>

  No. Types flow from variable to variable *inside* a function. From one function to another they go only through the function's signature, and you haven't changed `print_packet`'s. Set its parameter to `NetworkPacket *` with Edit Function Signature, and both `print_packet` and every caller get better.

  </details>

- If you were analyzing a real binary with no source code, how would you determine the size and layout of an unknown struct? What clues would you look for?

  <details>
  <summary>Answer</summary>

  For the size: the argument to `malloc` or `memset`, and the stride when it's in an array. For the layout: collect every offset used with the same pointer, in every function that gets it. The access width gives you the field size. How the value is used gives you the type: passed to `strlen` means a string, called means a function pointer, compared with a few small numbers means an enum. Unexplained gaps are padding, or fields you haven't seen used yet.

  </details>

## Further Reading

- The Ghidra Book, Chapter 8 (Data types, arrays, structs, alignment and padding)
- The Ghidra Book, Chapter 19 (Decompiler — how type information improves output)
