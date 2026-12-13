# 11. Design decisions and limitations

This file records why the compiler is built the way it is. These are also the
questions most likely to come up when defending the project.

## 11.1 Decisions

**C++ syntax.** A familiar syntax means the language needs no tutorial, and most
Sukhan programs also compile with `g++`. That gave a free correctness check: during
development, every example's output was compared with the `g++` build.

**Flex and Bison.** The project brief asks for compiler construction tools. Flex turns
regular expressions into a DFA; Bison turns the grammar into an LALR(1) table. Both are
the standard tools taught in compiler courses, and the grammar file reads almost like
the EBNF in `02_grammar.md`.

**Precedence declarations instead of a layered expression grammar.** Seven precedence
levels would otherwise need seven non-terminals (`expr`, `or_expr`, `and_expr`, ...).
`%left` / `%precedence` say the same thing in eight lines.

**`x++` only as a statement.** Allowing it inside expressions brings evaluation-order
questions (`a[i++] = i`) that add nothing to the project. As a statement it is just
`x += 1`.

**Strict int/bool typing.** C++ converts silently between `int` and `bool`. Sukhan
rejects `int x = true;` and `flag + 1`, which catches real mistakes and gives the
semantic analyzer meaningful work. Conditions still accept both, as in C++.

**Everything is 8 bytes.** `int` is 64-bit, and `bool`, fields and array elements all
use 8-byte slots. One size means one load/store pattern, simple address arithmetic
(`base + 8*i`) and no alignment questions.

**Zero-initialised frames.** C++ leaves uninitialised variables undefined, which makes
output unpredictable. Zeroing the frame on entry costs a short loop and makes every
program deterministic, which also makes testing reliable.

**Three-address code as the IR.** TAC is close enough to assembly that code generation
is a direct translation, and simple enough that each optimization is a short loop over
an instruction list. Using the same `dst`, `a`, `b` slots for every instruction kind
means "which values does this read / write" has one answer everywhere.

**Local (per-basic-block) optimization.** Global data-flow analysis is beyond what the
project needs. Local passes repeated to a fixed point already remove most redundant
code, and they are easy to argue correct: knowledge is discarded wherever control can
merge.

**Stack slots instead of register allocation.** Every value lives in memory between
instructions. The machine code is longer but each pattern is small and verifiable.
Optimization happens on TAC, where it is machine-independent.

**System V calling convention and libc.** Following the standard convention lets
Sukhan code call `printf` and `scanf` directly, so no runtime library had to be
written, and lets `gcc` do the assembling and linking.

**`sk_` prefix on function names.** A Sukhan function called `abs` or `printf` would
otherwise collide with the C library at link time.

**Methods as functions with a hidden `this`.** `p.move(1, 2)` becomes
`sk_Point_move(&p, 1, 2)`. This is how C++ compilers implement non-virtual methods and
needs nothing new in the back end.

## 11.2 Limitations (by choice, to keep the scope right)

- Types: only `int` and `bool`; no `char`, `float` or string variables (strings only as
  `cout` literals).
- No global variables; all variables are local to a function.
- Classes: no constructors, inheritance or virtual methods; fields are scalars; objects
  cannot be passed, returned, assigned as a whole, or put in arrays.
- At most 6 parameters (5 for methods): arguments travel only in registers.
- No array bounds checking (as in C++).
- `x++` / `x--` are statements, not expressions.
- Syntax errors: the parser stops at the first one.
- Target: x86-64 Linux / WSL only.

## 11.3 Possible extensions

- A register allocator (linear scan) in the back end.
- Global optimizations: reaching definitions, loop-invariant code motion.
- Constructors and objects as parameters (pass by address, like arrays).
- `char` and string variables.
- Syntax error recovery with Bison's `error` token to report more than one error.
