# 9. Phase 6: Machine code generation

**Files:** `src/codegen.h`, `src/codegen.cpp`.
**See it:** `./sukhanc prog.skn --asm -S`, or open the `.s` file that every build writes.

## 9.1 Target

- **CPU:** x86-64 (any ordinary Intel or AMD laptop or desktop).
- **OS / ABI:** Linux, System V AMD64 calling convention. On Windows, use WSL.
- **Assembly syntax:** GNU assembler, AT&T syntax (`movq source, destination`).
- **Assembling and linking:** `gcc prog.s -o prog`. This also links the C library,
  whose `printf` and `scanf` implement `cout` and `cin`.

## 9.2 Stack frame

Every variable and every temporary gets its own 8-byte slot below `%rbp`. Arrays and
objects get consecutive slots, element 0 at the lowest address.

```
higher addresses
   | return address   |   8(%rbp)
   | caller's %rbp    |   0(%rbp)   <- %rbp
   | variable 1       |  -8(%rbp)
   | variable 2 ...   | -16(%rbp)
   | temporaries      |
   |                  |             <- %rsp  (frame size rounded up to 16)
lower addresses
```

The frame size is rounded up to a multiple of 16 so `%rsp` stays 16-byte aligned at
every call, as the ABI requires.

## 9.3 Function prologue and epilogue

```asm
sk_square:
    pushq %rbp              # save caller's frame pointer
    movq %rsp, %rbp         # our frame starts here
    subq $16, %rsp          # space for n and t1
    # zero-initialise the 16-byte frame
    leaq -16(%rbp), %r10
    movq $2, %r11
1:
    movq $0, (%r10)
    addq $8, %r10
    decq %r11
    jnz 1b
    # parameter n
    movq %rdi, -8(%rbp)     # first argument arrives in %rdi
    # t1 = n * n
    movq -8(%rbp), %rax
    movq -8(%rbp), %rcx
    imulq %rcx, %rax
    movq %rax, -16(%rbp)
    # return t1
    movq -16(%rbp), %rax    # return value goes in %rax
    leave                   # movq %rbp, %rsp ; popq %rbp
    ret
```

The zeroing loop is what makes uninitialised Sukhan variables start at 0. It uses
`%r10` and `%r11` because they do not carry arguments.

## 9.4 Calling convention

| What | Where |
|---|---|
| arguments 1 to 6 | `%rdi %rsi %rdx %rcx %r8 %r9` |
| return value | `%rax` |
| `this` for methods | first argument (`%rdi`) |
| array argument | its address |

Because Sukhan follows the standard convention, its functions are ordinary C-callable
functions. That is also why it can call `printf` and `scanf` directly.

## 9.5 Instruction selection

Each TAC instruction becomes a fixed pattern using `%rax`, `%rcx`, `%rdx` as scratch
registers. Every block in the `.s` file starts with the TAC instruction as a comment.

| TAC | x86-64 |
|---|---|
| `x = a` | `movq a, %rax` ; `movq %rax, x` |
| `x = a + b` (`-`, `*`) | load a into `%rax`, b into `%rcx`; `addq`/`subq`/`imulq %rcx, %rax`; store |
| `x = a / b` (`%`) | `cqto` (sign-extend into `%rdx:%rax`); `idivq %rcx`; quotient in `%rax`, remainder in `%rdx` |
| `x = a < b` (all comparisons) | `cmpq %rcx, %rax` ; `setl %al` ; `movzbq %al, %rax` |
| `x = - a` | `negq %rax` |
| `x = ! a` | `cmpq $0, %rax` ; `sete %al` ; `movzbq %al, %rax` |
| `x = arr[i]` | address of arr into `%rax`; `movq (%rax,%rcx,8), %rdx` |
| `x = p[1]` (constant index) | `movq 8(%rax), %rdx` (displacement, no index register) |
| `x = &arr` | `leaq offset(%rbp), %rax` |
| `goto L` | `jmp .L` |
| `ifFalse a goto L` | `cmpq $0, %rax` ; `je .L` |
| `x = call f, n` | load params into argument registers; `call f`; store `%rax` |
| `print a` | `printf("%lld", a)` |
| `print_str "s"` | `printf("%s", s)` (so a `%` in the text is printed as is) |
| `read x` | `fflush(NULL)` so prompts appear; `scanf(" %lld", &x)` |

The address of an array is `leaq` of its slot for a local array, or the value stored in
the slot for an array parameter or `this` (which hold addresses).

## 9.6 Data section

```asm
    .section .rodata
.Lfmt_int:
    .string "%lld"
.Lfmt_str:
    .string "%s"
.Lfmt_read:
    .string " %lld"
.Lstr0:
    .string "total = "
.Lstr1:
    .string "\n"
```

String literals are stored once each (duplicates share one label).

## 9.7 Design choice: simple over clever

This back end does no register allocation: every value goes back to memory after each
instruction. The code is longer than what `gcc -O2` produces, but each TAC instruction
maps to a short, fixed and easily checked pattern. All the real optimization happens on
TAC in phase 5, where it is machine-independent. A register allocator (for example
linear scan) would be the natural next step.
