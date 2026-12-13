# 8. Phase 5: Code optimization

**Files:** `src/optimizer.h`, `src/optimizer.cpp`.
**See it:** `./sukhanc prog.skn --tac --opt -S` (before and after).
**Turn off:** `-O0`.

## 8.1 Basic blocks

A **basic block** is a run of instructions that is always executed from the top to
the bottom: no label inside it (nobody jumps into the middle) and no jump except
possibly the last instruction. Passes 1 to 5 below are **local**: they track what is
known about variables within one block and forget everything at a label or after a
jump, because control may arrive there from several places with different values.
This keeps them simple and always correct, without a full data-flow analysis.

## 8.2 The passes

| # | Pass | Before | After |
|---|---|---|---|
| 1 | Constant folding | `t1 = 4 * 8` | `t1 = 32` |
| 2 | Constant propagation | `w = 32; t2 = w / 2` | `t2 = 32 / 2` (then folded to `16`) |
| 3 | Algebraic simplification | `t5 = n * 1`, `t6 = t5 + 0` | `t5 = n`, `t6 = t5` |
| 4 | Copy propagation | `t3 = y; t4 = t3 + 1` | `t4 = y + 1` |
| 5 | Constant conditions | `ifFalse 0 goto L` / `ifFalse 1 goto L` | `goto L` / removed |
| 6 | Dead code elimination | `unused = n * 1000` (never read) | removed |
| 7 | Temporary coalescing | `t8 = s + t7; s = t8` | `s = s + t7` |
| 8 | Unreachable code | code after `goto`/`return` before the next label | removed |
| 9 | Jump cleanup | jump threading, `goto L` directly before `L:`, unused labels | simplified / removed |

Details worth knowing:

- **Folding is safe:** `x / 0` and `x % 0` are not folded (the program must still fail
  at run time); overflow wraps around like the machine does.
- **Algebraic rules:** `x+0`, `0+x`, `x-0`, `x*1`, `1*x`, `x/1` become `x`; `x*0` and
  `0*x` become `0`.
- **Dead code** only removes instructions without side effects (copies, arithmetic,
  loads, address-of). A call whose result is unused keeps the call and drops the
  result, because the function may print something.
- **Coalescing** only applies when the temporary is defined once and read once, by the
  very next instruction.
- **Jump threading:** a jump to a label whose first instruction is `goto M` is
  redirected to `M`.

## 8.3 Running to a fixed point

One pass often creates work for another: folding makes a branch constant, which makes
code unreachable, which makes a variable dead. The driver therefore runs all passes
in a loop until a whole round changes nothing (with a safety limit of 50 rounds).

## 8.4 Example 1: `examples/06_optimization.skn`

```cpp
int compute(int n) {
    int width = 4 * 8;
    int height = width / 2;
    int area = width * height;
    int unused = n * 1000;
    int scale = n * 1 + 0;
    if (width > 100) {
        cout << "never printed" << endl;
    }
    return area + scale;
}
```

Before (18 instructions, counting the label):

```
    t1 = 4 * 8
    width = t1
    t2 = width / 2
    height = t2
    t3 = width * height
    area = t3
    t4 = n * 1000
    unused = t4
    t5 = n * 1
    t6 = t5 + 0
    scale = t6
    t7 = width > 100
    ifFalse t7 goto L1
    print_str "never printed"
    print_str "\n"
L1:
    t8 = area + scale
    return t8
```

After (2 instructions):

```
    t8 = 512 + n
    return t8
```

```
Optimization summary
  constant folding        : 4
  constant propagation    : 9
  algebraic simplification: 2
  copy propagation        : 4
  constant branches       : 1
  dead code removed       : 13
  temporaries coalesced   : 0
  unreachable removed     : 2
  jumps/labels removed    : 2
  instructions            : 25 -> 8
```

(The instruction counts cover the whole program, `main` included.)

## 8.5 Example 2: the loop from `07_intermediate_code.md`

After optimization the `continue` branch is threaded straight to the loop step, the
empty `else` and its labels disappear, and `s = s + t7` / `i = i + 1` lose their
temporaries:

```
L4:
    ifFalse t2 goto L2
    t7 = a[i]
    s = s + t7
L2:
    i = i + 1
    goto L1
```

## 8.6 Correctness check

`make test` builds every example twice, with and without optimization, and requires
both to print exactly the expected output. The optimizer therefore never changes what
a test program does.
