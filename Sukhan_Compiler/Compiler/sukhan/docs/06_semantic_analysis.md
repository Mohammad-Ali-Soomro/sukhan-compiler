# 6. Phase 3: Semantic analysis

**Files:** `src/semantic.h`, `src/semantic.cpp`, `src/symbols.h`, `src/types.h`.
**See it:** `./sukhanc prog.skn --sem -S`

## 6.1 Job

A program can be grammatically correct and still meaningless: `x = y + 1;` parses even
when `y` was never declared, and `int n = true;` parses although it mixes types. This
phase finds such problems and, for correct programs, attaches to the AST everything
later phases need: which declaration each name refers to, and the type of every
expression.

## 6.2 Three passes

1. **collectClasses:** record every class name first (so classes can be used in any
   order), then each class's fields and method signatures.
2. **collectFunctions:** record every global function signature, and check that
   `int main()` exists. Because signatures are known before any body is checked,
   functions can call each other in any order without prototypes.
3. **checkFunction:** walk every function and method body, resolving names and
   checking types.

## 6.3 Scopes and the symbol table

Scopes are a **stack of hash maps** from name to `Symbol`:

```
scopes[0]  fields of the class         (only inside a method)
scopes[1]  parameters + function body   (one scope, as in C++)
scopes[2]  first nested block { ... }
...
```

- Entering a block (`{`, or a `for` statement) pushes a map; leaving pops it.
- Declaring a name looks only at the innermost map: a duplicate there is an error,
  while the same name in an outer map is legal **shadowing**.
- Looking a name up searches from the innermost map outwards, so the nearest
  declaration wins. Inside a method, a bare `balance` finds the field in `scopes[0]`
  unless a local or parameter hides it.

Shadowed variables get unique names for the IR (`x`, `x.1`, `x.2`) so the later phases
can treat every variable as distinct.

Example `--sem` output for `examples/02_functions.skn` (excerpt):

```
== Functions ==
  int factorial(int n)   -> sk_factorial
  int fib(int n)   -> sk_fib
  ...
== Variables ==
  Scope                     Name      Kind   Type      IR name   Line
  fib                       n         param  int       n         12
  fib                       a         local  int       a         13
  fib                       b         local  int       b         14
  fib (block 1)             i         local  int       i         15
  fib (block 2)             next      local  int       next      16
```

The right-hand column of the function list is the assembly name. User functions are
prefixed with `sk_` so they can never clash with C library functions such as `abs`;
methods become `sk_Class_method`.

## 6.4 Type rules

| Construct | Rule |
|---|---|
| `+ - * / %` | both operands `int`; result `int` |
| `< <= > >=` | both `int`; result `bool` |
| `== !=` | both `int` or both `bool`; result `bool` |
| `&& \|\| !` | operands `int` or `bool`; result `bool` |
| unary `-` | `int` |
| `a[i]` | `a` is an array, `i` is `int`; result is the element type |
| `p.f` | `p` is an object whose class has field `f`; result is the field type |
| `x = e` | `x` is `int`/`bool` and `e` has exactly the same type |
| `x += e` etc. | both `int` |
| `if/while/for` condition | `int` or `bool` |
| call | callee exists, argument count matches, each argument has the parameter's type |
| `return e` | `e` has the function's return type; `void` functions return no value |
| `cout << e` | `e` is `int`, `bool` or a string literal |
| `cin >> x` | `x` is an `int` variable, element or field |

## 6.5 All semantic errors detected

- undeclared variable, function, field or method
- redeclaration in the same scope; duplicate class, function, field, method
- type mismatch in operators, assignments, initializers, comparisons, conditions
- wrong number or types of arguments
- `return` with a value in a `void` function, or without one in a non-void function
- `break` / `continue` outside a loop
- use of a `private` field or method from outside its class
- indexing something that is not an array; `.` on something that is not an object
- unknown type name; `void` variables; arrays of objects; objects as parameters
- assigning a whole array or object; initializer on an array or object
- string literal outside `cout`; `cin` into a non-int
- too many parameters (more than 6, or 5 for methods)
- missing `main`, or `main` with the wrong signature

## 6.6 Error reporting without cascades

The analyzer collects errors in a list and keeps going, so one run shows every problem.
An expression that already failed gets the type `<error>`, and every check stays silent
when an operand has that type. This is why

```cpp
bool ok = x + true;
```

gives one error (`operator '+' needs int operands, got int and bool`) and not a second
one about initializing a `bool` with an invalid value.

Real output for `tests/errors/sem_functions.skn`:

```
semantic error at line 7: void function 'hello' cannot return a value
semantic error at line 11: function 'check' must return a bool
semantic error at line 15: 'add' expects 2 argument(s) but got 1
semantic error at line 16: argument 2 of 'add' should be int, got bool
compilation failed: 4 semantic error(s)
```
