# 7. Phase 4: Intermediate code generation

**Files:** `src/tac.h`, `src/tac.cpp`, `src/irgen.h`, `src/irgen.cpp`.
**See it:** `./sukhanc prog.skn --tac -S`

## 7.1 Why an intermediate representation

Going straight from the tree to x86 would mix two hard problems: understanding the
program's structure and choosing machine instructions. Instead the compiler first
produces **three-address code (TAC)**, a simple, machine-independent instruction list.
Optimizations are written once against TAC, and the back end only has to translate a
handful of very simple instruction kinds.

## 7.2 The TAC instruction set

Each instruction has at most one operator and at most three "addresses" (a result and
two operands). Operands are named variables, temporaries `t1, t2, ...`, or constants.

| Instruction | Meaning |
|---|---|
| `x = a` | copy |
| `x = a op b` | `op` is `+ - * / % < <= > >= == !=` |
| `x = op a` | `op` is `-` or `!` |
| `x = arr[i]` | load element `i` (8 bytes each) |
| `arr[i] = a` | store element |
| `x = &arr` | address of a local array or object |
| `param a` | pass one argument |
| `x = call f, n` / `call f, n` | call `f` with the last `n` params |
| `return` / `return a` | return from the function |
| `L:` | label |
| `goto L` | unconditional jump |
| `ifFalse a goto L` / `if a goto L` | conditional jumps |
| `print a` / `print_str "s"` | output (from `cout`) |
| `read x` | input (from `cin`) |

Arrays and objects never appear as plain operands; they are reached only through
`[ ]` and `&`. A field is an element at a fixed index: `p.y` is `p[1]` when `y` is the
second field.

Internally (`tac.h`) every instruction uses the same three slots: `dst` (what it
defines) and `a`, `b` (what it reads). That uniformity makes the optimizer much simpler.

## 7.3 Translation schemes

**Expressions** are flattened bottom-up, one temporary per operator:

```
a + b * c      ->   t1 = b * c
                    t2 = a + t1
```

**if / else:**

```
    <code for cond into c>
    ifFalse c goto Lelse
    <then part>
    goto Lend
Lelse:
    <else part>
Lend:
```

**while:**

```
Lstart:
    <cond into c>
    ifFalse c goto Lend
    <body>                 (break -> goto Lend, continue -> goto Lstart)
    goto Lstart
Lend:
```

**for (init; cond; step) body:**

```
    <init>
Lstart:
    ifFalse cond goto Lend
    <body>                 (break -> goto Lend, continue -> goto Lstep)
Lstep:
    <step>
    goto Lstart
Lend:
```

**Short-circuit `a && b`** (the right side runs only if the left is true):

```
    t = 0
    ifFalse a goto Lend
    ifFalse b goto Lend
    t = 1
Lend:
```

`a || b` mirrors it with `if ... goto` and `t = 1` / `t = 0`.

**Calls:** all arguments are evaluated first, then the `param`s are emitted together,
so a nested call such as `add(add(1, 2), 3)` cannot interleave its params with the
outer call's.

**Methods:** `p.get()` passes the address of `p` as a hidden first argument, exactly
like C++'s `this`:

```
t3 = &p
param t3
t4 = call sk_P_get, 1
```

Inside the method, field `x` is `this[0]`.

**Array arguments** pass an address: `t1 = &arr` for a local array; an array that is
itself a parameter already holds an address and is passed as it is.

**Compound assignment** `a[i] += e` evaluates the index once:
`t1 = a[i]; t2 = t1 + e; a[i] = t2`.

## 7.4 A complete example

```cpp
int f(int a[], int n) {
    int s = 0;
    for (int i = 0; i < n; i++) {
        if (a[i] > 0 && a[i] < 100) { s += a[i]; } else { continue; }
    }
    return s;
}
```

```
function f (sk_f)  params: a n
    s = 0
    i = 0
L1:
    t1 = i < n
    ifFalse t1 goto L3
    t2 = 0
    t3 = a[i]
    t4 = t3 > 0
    ifFalse t4 goto L4
    t5 = a[i]
    t6 = t5 < 100
    ifFalse t6 goto L4
    t2 = 1
L4:
    ifFalse t2 goto L5
    t7 = a[i]
    t8 = s + t7
    s = t8
    goto L6
L5:
    goto L2
L6:
L2:
    t9 = i + 1
    i = t9
    goto L1
L3:
    return s
end f
```

This is deliberately naive: the generator does not try to be clever, because the
optimizer (next phase) cleans up the extra temporaries and jumps. See
`08_optimization.md` for the optimized version of this same function.
