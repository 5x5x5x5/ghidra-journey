# Module R4: Traits and Generics — One Function, Many Copies

## Why This Matters

Two features make Rust binaries harder to follow than C.

The first is the **trait object**. A backdoor with twenty commands often has twenty types that share one interface. The code that runs a command says "call the third method of whatever this is." In Ghidra you see a call to an address from memory, and no cross-reference leads to the target. You met the same problem in C as a table of function pointers. In Rust, the compiler writes the table, and its layout is always the same. So you can find all of them with a script.

The second is the **generic function**. The author writes it once, and the compiler makes a copy for every type it's used with. You'll see the same algorithm again and again, slightly different each time. If you notice that, you only have to read it once.

## Trait Objects

A trait is a list of methods that a type promises to have:

```rust
trait Tool {
    fn name(&self) -> &str;
    fn apply(&self, value: i64) -> i64;
    fn cost(&self) -> u32 { 1 }
}
```

A `Box<dyn Tool>` holds some tool, and the program finds out which one only when it runs. Like a string slice, it's two values: a pointer to the object, and a pointer to a **vtable**, the table of methods for its type.

```
Box<dyn Tool>          vtable for Saw
+---------+            +0x00  drop function, or 0
| data    | -> object  +0x08  size of the type
+---------+            +0x10  alignment
| vtable  | ---------> +0x18  name
+---------+            +0x20  apply
                       +0x28  cost
```

The first three fields are the same for every trait. They tell the program how to get rid of an object without knowing what it is. After that come the methods, in this version of the compiler in the order of the source code.

A call looks like this:

```c
param_3 = (**(code **)(lVar2 + 0x20))(uVar1,param_3);
```

Take the vtable, read the pointer at offset 0x20, and call it with the object as the first argument. An offset of 0x18 is the first method, 0x20 the second, and so on.

C++ does this differently: there, the pointer to the vtable is the first field of the object itself. In Rust it sits next to the pointer. If you see code that carries around two pointers, and calls through the second one with the first one as an argument, you're looking at a trait object.

### Finding the Types

To find out which functions such a call can reach, look for the place where an object and its vtable come together. It stores two pointers next to each other, and one of them points into `.data.rel.ro`. Follow the vtable from there.

There's an easier way. Every vtable starts with zero or a code address, then a small size, then a power of two, and then come only code addresses. This module's `FindVtables.java` searches for that pattern. It also creates the functions that Ghidra missed. That's most of the methods, since nothing calls them directly.

## Generics

This function returns the largest entry of any list:

```rust
fn largest<T: PartialOrd + Copy>(items: &[T]) -> Option<T>
```

The program uses it for `i32`, `f64`, and `u8`. There's no such thing as "any type" in machine code, so the binary has three functions. They're the same algorithm with a different element size and a different comparison. This is called **monomorphization**.

How do you spot the copies? They're often neighbors, they have the same structure in the Function Graph, and they differ in the obvious places: `* 4` or `* 8`, `CMP` or `UCOMISD`, 32-bit or 64-bit registers.

This is also the reason why library code turns up between the author's functions, as you saw in Module R1. A `Vec<T>` is generic, so its functions are created when a program uses them.

## Closures

A closure is a small function that remembers values from the place where it was created:

```rust
move |x| x * scale + offset
```

In the binary it's a struct with the remembered values, and an ordinary function that gets a pointer to it:

```c
long FUN_00116d55(long *param_1,long param_2)
{
  return param_2 * *param_1 + param_1[1];
}
```

When a program passes a closure around as a `Box<dyn Fn(i64) -> i64>`, it's a trait object with a vtable, like the tools above. Its methods are three ways to call the same code, so the same address often shows up twice.

## Iterators

Rust programmers write loops as chains:

```rust
values.iter().filter(|&&v| v % 2 == 0).map(|&v| v.wrapping_mul(v)).fold(0, i32::wrapping_add)
```

That's four library functions and three closures. In a release build, they all melt into one loop. You won't find `filter` or `map` in the binary, and you don't need to. Read the loop as if it came from C.

The optimization level matters, though. At `opt-level=3`, the default for release builds, the compiler likes to process several elements at once with SSE instructions. That turns one line of source code into 60 instructions.

Don't read them one by one. A vectorized loop nearly always has the same four parts:

1. A check whether there are enough elements for it
2. The fast loop, which handles 8 or 16 elements per pass
3. A few instructions that combine the partial results
4. A simple loop for the leftovers

**Read the last part.** It does exactly the same thing, one element at a time.

## Exercise: The Workshop

### What to Build

```bash
cd modules/R4-traits-and-generics/exercises/
make
```

You get three programs: `workshop` (stripped), `workshop_named`, and `workshop_fast`. The last one is optimized for speed and has its function names. You'll need it in Task 6.

```bash
./workshop 10
#   hammer: 30
#      saw: 26
#  sticker: 29
# result 29, cost 5
# largest: Some(10) Some(5.0) Some(49)
# scaled: 295
# even squares: 220
```

### What to Do in Ghidra

Import `workshop`, analyze it twice, and find the real `main`. It's long, because the compiler merged a lot of library code into it. Don't read it from top to bottom. Go through its direct calls, and skip everything that only frees memory. Seven short functions remain, and they're what this exercise is about.

**Task 1 — Find the Vtables**:
1. Run `FindVtables.java`. It finds about 40 vtables, and most of them belong to the standard library. Which three are used by the same function near `main`?
2. Go to that function. It allocates memory for three objects, with 8, 0x10, and 0x18 bytes. Compare the sizes with the vtables. What does it store in each object?
3. Only one of the three vtables has a drop function. Why does that type need one?

**Task 2 — Name the Methods**:
1. Go through the methods of the three vtables, and rename them, for example to `Hammer_apply`. The first method of each type tells you what the type is called, except for one. Where does that one get its name from?
2. Two of the vtables share a method. Which one, and why?

**Task 3 — Resolve the Calls**:
1. Find the function that calls through the offsets 0x18, 0x20, and 0x28. In which order does it use the methods?
2. Load `workshop_types.h` with File > Parse C Source
3. Set the signature to `RunResult run_all(BoxDynTool *tools, ulong count, long start)`. How do the calls look now?

**Task 4 — Spot the Copies**:
1. Near the start of the program's code, there are three functions with the same structure. What do they do?
2. Which element type does each one work on? How can you tell?

**Task 5 — Take the Closure Apart**:
1. One function allocates 0x10 bytes, and stores its two arguments there. Which vtable does its caller use with the result?
2. Go to the method in that vtable, and write down the formula

**Task 6 — Slow and Fast**:
1. In `workshop`, find the function that multiplies each number by itself. What does it do with odd numbers?
2. Import `workshop_fast`, and go to `sum_of_even_squares` there. Find the four parts of the vectorized loop
3. How many numbers does one pass of the fast loop handle?

### Checkpoints

Done, or stuck? Compare your results.

<details>
<summary>Show the results for Tasks 1 and 2</summary>

The seven functions, in the order of the calls: `0011781e`, `00117762`, `00116a56`, `001169d9`, `00116a24`, `00116d7a`, and `00116dbe`.

The first one creates the objects. It uses three vtables:

| Vtable | Size | `name` | `apply` | `cost` |
|--------|------|--------|---------|--------|
| `00158b78` | 8 | `00117a32`: `hammer` | `00117a3f`: multiply | `00117ce2`: 1 |
| `00158ba8` | 0x10 | `00117cc6`: `saw` | `00117cd3`: subtract, with a minimum | `00117cc0`: 3 |
| `00158bd8` | 0x18 | `00117a47`: from the object | `00117a50`: XOR with the length | `00117ce2`: 1 |

The first object contains the number 3, the second one 4 and 1, and the third a `String`. That's why the third needs a drop function: the string's memory has to be freed. Its name is stored in the object, as `0x63697473` and `0x72656b63`. The two overlap by one byte, and together they say `sticker`.

The hammer and the sticker share `cost`. The trait has a default version of that method, and only the saw replaces it.

</details>

<details>
<summary>Show the results for Task 3</summary>

It's the function at `00117762`. It calls `apply`, then `cost`, then `name`. With the types in place:

```c
do {
  self = tools->data;
  pTVar1 = tools->vtable;
  start = (*pTVar1->apply)(self,start);
  local_68 = start;
  uVar2 = (*pTVar1->cost)(self);
  iVar3 = iVar3 + uVar2;
  RVar5 = (*pTVar1->name)(self);
  /* ... prints a line ... */
  tools = tools + 1;
} while (tools != pBVar4);
```

It returns two values: the result in RAX, and the total cost in EDX. That's what `RunResult` is for. If you set the return type to a plain `long`, the decompiler drops the whole calculation of the cost, because nothing seems to use it.

</details>

<details>
<summary>Show the results for Tasks 4 to 6</summary>

- **Task 4**: they find the largest element. `001169d9` works on `f64` (8 bytes, XMM registers), `00116a24` on `u8` (single bytes, unsigned comparison), and `00116a56` on `i32` (4 bytes, signed comparison)
- **Task 5**: the function is at `00116d7a`, and `main` uses its result with the vtable at `00158b48`. The method is at `00116d55`: `x * scale + offset`. The address appears twice in the vtable
- **Task 6**: `00116dbe` adds up the squares of the even numbers. Odd numbers are replaced by 0. In `workshop_fast`, one pass handles 8 numbers: two registers with four 4-byte numbers each. The simple loop at the end has the same instructions as the one in `workshop`

</details>

### Check Your Understanding

- You find a vtable with a drop function, size 0x30, alignment 8, and six methods. What do you know about the type?

  <details>
  <summary>Answer</summary>

  An object takes 48 bytes, and it owns something that has to be cleaned up, such as a string, a list, or an open file. The trait has six methods, unless the next thing in memory happens to look like a method too. The drop function is worth reading: it shows which fields are freed, and so where the strings and lists are inside the object.

  </details>

- Ghidra shows no references to `Saw`'s `apply` function apart from one in `.data.rel.ro`. Is it dead code?

  <details>
  <summary>Answer</summary>

  No. The one reference is the vtable, and the function gets called through it. To find out whether that happens, check who uses the vtable itself. If nothing does, *then* the type is never created. The same reasoning applies to the function pointer tables from Module 6.

  </details>

- You see four functions with the same structure. One works on 4-byte elements, the others on 8, 16, and 24 bytes. How do you handle them?

  <details>
  <summary>Answer</summary>

  Treat them as copies of one generic function. Read the simplest one, and name all four after it, with the element size at the end, such as `sort_24`. Then check the differences instead of the whole code. A 16-byte element is often a `&str` or a trait object, and 24 bytes suggest a `String` or a `Vec`, which already tells you something about the data.

  </details>

- Why does `run_all` exist only once, while `largest` exists three times?

  <details>
  <summary>Answer</summary>

  They solve the same problem in opposite ways. `run_all` takes trait objects, so one copy of the code looks up the right method while it runs. `largest` is generic, so the compiler prepares one copy per type. The first gives you small code with calls you have to resolve, and the second gives you direct calls and duplicates. The author chooses by writing `dyn Tool` or `<T: Tool>`.

  </details>

## Further Reading

- The Ghidra Book, Chapter 8 (Data types — the section on C++ covers its vtables, so you can compare)
- The Ghidra Book, Chapter 20 (Compiler variations — optimization and inlining)
- The Ghidra Book, Chapter 14 (Scripting, for extending `FindVtables.java`)
