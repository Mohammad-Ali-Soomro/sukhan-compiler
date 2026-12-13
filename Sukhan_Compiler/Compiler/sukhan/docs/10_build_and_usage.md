# 10. Building and using sukhanc

## 10.1 Requirements

An x86-64 machine running Linux, or Windows with WSL (Ubuntu). macOS is not supported
because it uses a different object format and calling details.

```bash
sudo apt update
sudo apt install build-essential flex bison python3
```

This installs `g++`, `gcc`, `make`, `flex` (2.6+) and `bison` (3.x). Tested with
g++ 13.3, flex 2.6.4 and bison 3.8.2 on Ubuntu 24.04.

## 10.2 Build

```bash
make            # produces ./sukhanc
make clean      # removes build/, sukhanc and test outputs
```

What `make` does:

1. `bison -d src/parser.y` generates `build/parser.cpp` and `build/parser.hpp`.
2. `flex src/lexer.l` generates `build/lexer.cpp` (it needs the token numbers from
   `parser.hpp`).
3. `g++ -std=c++17` compiles everything and links `sukhanc`.

## 10.3 Command-line interface

```
Usage: sukhanc <source.skn> [options]

Phase output:
  --tokens     print the token stream          (lexical analysis)
  --ast        print the abstract syntax tree  (syntax analysis)
  --sem        print the symbol table          (semantic analysis)
  --tac        print three-address code        (intermediate code)
  --opt        print optimized TAC + summary   (code optimization)
  --asm        print x86-64 assembly           (code generation)
  --all        print all of the above

Build:
  -o <file>    name of the executable (default: source name without .skn)
  -O0          turn optimization off
  -S           stop after writing the assembly file <output>.s
  --run        run the program after building it
  -h, --help   show this message
```

Common uses:

```bash
./sukhanc examples/02_functions.skn              # builds examples/02_functions
./examples/02_functions                          # run it

./sukhanc examples/02_functions.skn --run        # build and run in one step
./sukhanc prog.skn -o prog --run

./sukhanc prog.skn --all -S                      # see every phase, do not link
./sukhanc prog.skn --tac --opt -S                # compare TAC before / after optimization
./sukhanc prog.skn -O0 --asm -S                  # assembly without optimization
```

Every successful build also leaves `<output>.s`, the assembly file, next to the
executable. Exit status: 0 on success, 1 on compile errors, 2 on usage errors.
Diagnostics go to standard error; phase listings go to standard output, so
`./sukhanc p.skn --tac -S > tac.txt` saves just the TAC.

## 10.4 Graphical interface

```bash
python3 gui/server.py            # then open http://localhost:8080
PORT=9000 python3 gui/server.py  # another port
```

The page has an editor (with all examples in a drop-down), an optimization
switch, a box for program input, and one tab per phase: Output, Tokens, AST, Symbols,
TAC, Optimized, x86-64. Errors appear in red under the tabs. The server only uses the
Python standard library and calls the same `sukhanc` binary, so the GUI shows exactly
what the command line produces. It listens on `127.0.0.1` only.

## 10.5 Tests

```bash
make test
```

- Each of the 9 programs in `examples/` is compiled with and without optimization,
  run (with input from `tests/input/` where needed), and its output compared with
  `tests/expected/`. That is 18 checks.
- Each of the 9 programs in `tests/errors/` must be rejected with exactly the messages
  in `tests/expected/errors/`. That is 9 checks.

Expected result: `passed: 27   failed: 0`.

## 10.6 Example programs

| File | Shows |
|---|---|
| `01_hello.skn` | output, arithmetic |
| `02_functions.skn` | functions, recursion, loops, bool results |
| `03_arrays.skn` | arrays, array parameters, bubble sort, binary search |
| `04_classes.skn` | struct and class, methods, public/private |
| `05_control_flow.skn` | if/else chains, while, for, break, continue, short-circuit |
| `06_optimization.skn` | code written to exercise the optimizer |
| `07_primes.skn` | sieve of Eratosthenes with a bool array |
| `08_matrix.skn` | 3x3 matrix multiplication, a struct that collects statistics |
| `09_input.skn` | reading numbers with cin |
