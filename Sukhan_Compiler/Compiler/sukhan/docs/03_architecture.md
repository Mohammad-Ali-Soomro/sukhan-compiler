# 3. Architecture

## 3.1 The pipeline

```
               ┌─────────────┐  tokens   ┌─────────────┐   AST    ┌──────────────┐
 source.skn ──►│ Lexer       │─────────► │ Parser      │────────► │ Semantic     │
               │ lexer.l     │ (yylex)   │ parser.y    │          │ semantic.cpp │
               │ Flex        │           │ Bison       │          │              │
               └─────────────┘           └─────────────┘          └──────┬───────┘
                                                                         │ checked AST
                                                                         ▼ + symbols
 ┌─────────────┐   .s    ┌──────────────┐  better TAC ┌───────────────┐  TAC  ┌────────────┐
 │ gcc         │◄─────── │ Code gen     │◄─────────── │ Optimizer     │◄───── │ IR gen     │
 │ (as + ld)   │         │ codegen.cpp  │             │ optimizer.cpp │       │ irgen.cpp  │
 └──────┬──────┘         └──────────────┘             └───────────────┘       └────────────┘
        ▼
   executable
```

`main.cpp` runs these steps in order. Each phase stops the compiler if it finds
errors, so later phases can assume their input is valid.

| # | Phase | File(s) | Input | Output | Flag to see it |
|---|---|---|---|---|---|
| 1 | Lexical analysis | `lexer.l` | characters | tokens | `--tokens` |
| 2 | Syntax analysis | `parser.y`, `ast.h` | tokens | AST | `--ast` |
| 3 | Semantic analysis | `semantic.cpp` | AST | AST with resolved names and types, symbol table | `--sem` |
| 4 | Intermediate code | `irgen.cpp`, `tac.h` | checked AST | three-address code | `--tac` |
| 5 | Optimization | `optimizer.cpp` | TAC | smaller TAC | `--opt` |
| 6 | Code generation | `codegen.cpp` | TAC | x86-64 assembly | `--asm` |
| 7 | Assemble and link | `gcc` | `.s` file | executable | |

## 3.2 Why the phases are split this way

- **Front end** (phases 1 to 3) knows about Sukhan's syntax and rules, but nothing
  about x86.
- **Middle** (phases 4 and 5) works on TAC, which knows neither Sukhan syntax nor x86.
  The optimizer is therefore machine-independent: the same passes would work for an
  ARM or RISC-V back end.
- **Back end** (phase 6) only knows TAC and x86-64. Porting Sukhan to another CPU would
  mean writing a new `codegen.cpp` and nothing else.

## 3.3 Data structures passed between phases

**Tokens** (lexer to parser): an integer token code plus a value in `yylval`
(`ival` for numbers, `sval` for names and strings). The parser pulls tokens one at a
time by calling `yylex()`; there is no token list in memory.

**AST** (`ast.h`): a tree of C++ structs. `Program` holds `ClassDecl`s and
`FuncDecl`s; function bodies are `Stmt` nodes (`IfStmt`, `ForStmt`, ...) containing
`Expr` nodes (`BinaryExpr`, `CallExpr`, ...). Each node records its source line.

**Symbols** (`symbols.h`): `Symbol` (a variable, parameter or field), `FuncInfo` (a
function or method signature), `ClassInfo` (fields and methods of a class). The
semantic analyzer stores pointers to these inside the AST, for example
`VarRef::sym`, so later phases never look names up again.

**TAC** (`tac.h`): a `TacProgram` is a list of `TacFunction`s and a table of string
literals. Each function has a flat `vector<Instr>` and a list of `VarSlot`s that says
how each variable is stored (scalar, inline array/object, or pointer).

**Assembly**: plain text, written to `<output>.s` and handed to gcc.

## 3.4 Source files

| File | Lines of responsibility |
|---|---|
| `types.h` | `Type`: int, bool, void, class, plus array information |
| `symbols.h` | `Symbol`, `FuncInfo`, `ClassInfo` |
| `ast.h` / `ast.cpp` | AST node structs and the `--ast` printer |
| `lexer.l` | token rules (Flex input) and token names for `--tokens` |
| `parser.y` | grammar rules, precedence, AST-building actions (Bison input) |
| `semantic.h` / `.cpp` | three passes: classes, functions, bodies |
| `tac.h` / `tac.cpp` | IR data structures and their text form |
| `irgen.h` / `.cpp` | translation of each AST construct to TAC |
| `optimizer.h` / `.cpp` | optimization passes and the fixed-point driver |
| `codegen.h` / `.cpp` | frame layout and instruction selection for x86-64 |
| `main.cpp` | command-line options, runs the phases, calls gcc |

Generated during the build (in `build/`, not edited by hand): `parser.cpp`,
`parser.hpp` (from Bison) and `lexer.cpp` (from Flex).

## 3.5 Compiler construction tools used

- **Flex** generates the lexer (a table-driven DFA) from regular expressions.
- **Bison** generates an LALR(1) parser from the grammar.
- **GNU as / ld** (through `gcc`) turn our assembly into an executable and link the C
  library, which provides `printf` and `scanf` for `cout` and `cin`.
