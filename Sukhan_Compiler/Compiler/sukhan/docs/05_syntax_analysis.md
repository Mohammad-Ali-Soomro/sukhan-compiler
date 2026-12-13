# 5. Phase 2: Syntax analysis

**Files:** `src/parser.y` (Bison), `src/ast.h`, `src/ast.cpp`.
**See it:** `./sukhanc prog.skn --ast -S`

## 5.1 Job

The parser checks that the token sequence follows the grammar (see
`02_grammar.md`) and builds an **abstract syntax tree** (AST). "Abstract" means the
tree keeps the meaning and drops the punctuation: there are no nodes for `;` or `(`.

## 5.2 LALR(1) parsing with Bison

Bison builds an **LALR(1)** parser: a bottom-up, shift-reduce parser driven by a table.
It keeps a stack of grammar symbols and, for each incoming token, either

- **shifts** the token onto the stack, or
- **reduces**: recognises that the top of the stack matches the right side of a rule,
  pops it, and pushes the rule's left side. At that moment it runs the rule's action.

"(1)" means one token of lookahead decides between these. The actions build the tree
from the leaves up:

```bison
expr : expr '+' expr   { $$ = at(new BinaryExpr("+", $1, $3)); }
```

`$1` and `$3` are the already-built subtrees for the two operands; `$$` is the new node.
`at()` stamps the node with the current line number.

The grammar has **no conflicts**; `02_grammar.md` explains how precedence declarations
and one-token lookahead resolve operator precedence, the dangling else, and
"declaration or assignment".

## 5.3 Desugaring in the parser

Some convenience forms are rewritten while parsing, so later phases have fewer cases:

| Written | Becomes |
|---|---|
| `x++`, `++x` | `x += 1` |
| `x--`, `--x` | `x -= 1` |
| `endl` | the string `"\n"` |

## 5.4 AST node types

- Expressions: `IntLit`, `BoolLit`, `StrLit`, `VarRef`, `IndexExpr` (`a[i]`),
  `MemberExpr` (`p.x`), `CallExpr` (`f()` and `p.m()`), `UnaryExpr`, `BinaryExpr`.
- Statements: `VarDeclStmt`, `AssignStmt`, `ExprStmt` (a call), `IfStmt`, `WhileStmt`,
  `ForStmt`, `ReturnStmt`, `BreakStmt`, `ContinueStmt`, `BlockStmt`, `CoutStmt`,
  `CinStmt`.
- Declarations: `FuncDecl`, `ClassDecl` (with `FieldDecl`s and method `FuncDecl`s),
  `Program`.

## 5.5 Example

```cpp
int square(int n) {
    return n * n;
}
```

```
Program
  FuncDecl square(int n) -> int
    Block
      Return
        Binary *
          Var n
          Var n
```

## 5.6 Syntax errors

`yyerror` prints the line, the token where the error was detected, and Bison's
description of what it expected:

```
syntax error at line 4 near 'cout': syntax error, unexpected cout, expecting ';'
```

The line is where the parser *noticed* the problem. For a missing `;` that is the
start of the next statement, one line after the real mistake; GCC and Clang behave the
same way. The parser stops at the first syntax error.
