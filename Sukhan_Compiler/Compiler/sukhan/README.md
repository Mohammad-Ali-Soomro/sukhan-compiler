# Sukhan: a mini compiler for a C++-style language

**Sukhan** (سخن, "speech" or "discourse" in Urdu and Persian) is a small
language with C++ syntax. **sukhanc** compiles it through every classical compiler phase
down to native **x86-64** machine code that runs on an ordinary Linux or WSL laptop.

CS424 Compiler Construction term project, GIK Institute.

| Member | Reg. No. | Faculty |
|---|---|---|
| Mumtaz Ali | 2023559 | Computer Science |
| Mohammad Ali | 2023326 | Computer Science |

## What it does

```
source.skn ──► Lexer ──► Parser ──► Semantic ──► TAC ──► Optimizer ──► x86-64 ──► gcc ──► executable
              (Flex)    (Bison)    analysis     (IR)                  assembly   (as+ld)
```

Language features: `int` and `bool`, arithmetic, relational and logical operators
(with short-circuit `&&` / `||`), `if/else`, `while`, `for`, `break`, `continue`,
functions with recursion, fixed-size arrays and array parameters, `struct`/`class` with
fields, methods and `public`/`private`, and `cout` / `cin` for I/O.

```cpp
#include <iostream>
using namespace std;

class Counter {
private:
    int count;
public:
    void tick() { count++; }
    int value() { return count; }
};

int main() {
    Counter c;
    for (int i = 0; i < 5; i++) { c.tick(); }
    cout << "count = " << c.value() << endl;
    return 0;
}
```

## Quick start (Ubuntu / WSL)

```bash
sudo apt install build-essential flex bison   # g++, gcc, make, flex, bison
make                                           # builds ./sukhanc
./sukhanc examples/04_classes.skn --run        # compile and run
./sukhanc examples/06_optimization.skn --all -S   # print every phase
make test                                      # 27 regression tests
python3 gui/server.py                          # web interface on http://localhost:8080
```

## Project layout

```
sukhan/
├── Makefile              build rules (flex + bison + g++)
├── src/
│   ├── lexer.l           Phase 1  lexical analyzer (Flex)
│   ├── parser.y          Phase 2  grammar and AST construction (Bison)
│   ├── ast.h, ast.cpp    AST nodes and AST printer
│   ├── types.h           the type representation
│   ├── symbols.h         symbol table records
│   ├── semantic.*        Phase 3  scopes, name resolution, type checking
│   ├── tac.h, tac.cpp    three-address code data structures
│   ├── irgen.*           Phase 4  AST to three-address code
│   ├── optimizer.*       Phase 5  machine-independent optimizations
│   ├── codegen.*         Phase 6  TAC to x86-64 assembly
│   └── main.cpp          the driver (command-line interface)
├── examples/             9 sample programs
├── tests/                regression tests, programs with errors, expected outputs
├── gui/                  web interface (Python standard library + one HTML page)
├── docs/                 documentation, one file per topic (start with docs/README.md)
└── report/               project report (PDF and LaTeX source)
```

## Documentation

See [`docs/README.md`](docs/README.md) for the index. The short version:
the language is in `01_language_reference.md`, the grammar in `02_grammar.md`, how
the pieces fit together in `03_architecture.md`, one file per phase after that, and
build and usage instructions in `10_build_and_usage.md`.
