# 2. Grammar

This is the grammar that `src/parser.y` implements, written in EBNF
(`{ x }` = zero or more, `[ x ]` = optional, `|` = alternative).
Terminals are in quotes or CAPITALS.

## 2.1 Programs and declarations

```ebnf
program      = { class_decl | func_def } ;

class_decl   = ( "class" | "struct" ) ID "{" { member } "}" ";" ;
member       = "public" ":"
             | "private" ":"
             | type ID ";"                       (* field *)
             | func_def ;                        (* method *)

func_def     = type ID "(" [ param_list ] ")" block ;
param_list   = param { "," param } ;
param        = type ID [ "[" "]" ] ;

type         = "int" | "bool" | "void" | ID ;    (* ID = class or struct name *)
```

## 2.2 Statements

```ebnf
block        = "{" { stmt } "}" ;

stmt         = var_decl ";"
             | simple_stmt ";"
             | "if" "(" expr ")" stmt [ "else" stmt ]
             | "while" "(" expr ")" stmt
             | "for" "(" [ var_decl | simple_stmt ] ";" [ expr ] ";" [ simple_stmt ] ")" stmt
             | "return" [ expr ] ";"
             | "break" ";"
             | "continue" ";"
             | block
             | cout_stmt ";"
             | cin_stmt ";" ;

var_decl     = type ID [ "=" expr ]
             | type ID "[" INT_LIT "]" ;

simple_stmt  = lvalue ( "=" | "+=" | "-=" | "*=" | "/=" ) expr
             | lvalue ( "++" | "--" )
             | ( "++" | "--" ) lvalue
             | call ;

cout_stmt    = "cout" "<<" cout_item { "<<" cout_item } ;
cout_item    = expr | STRING_LIT | "endl" ;
cin_stmt     = "cin" ">>" lvalue { ">>" lvalue } ;
```

## 2.3 Expressions

```ebnf
expr         = expr "||" expr
             | expr "&&" expr
             | expr ( "==" | "!=" ) expr
             | expr ( "<" | "<=" | ">" | ">=" ) expr
             | expr ( "+" | "-" ) expr
             | expr ( "*" | "/" | "%" ) expr
             | ( "-" | "!" ) expr
             | "(" expr ")"
             | INT_LIT | "true" | "false"
             | lvalue
             | call ;

lvalue       = ID | ID "[" expr "]" | ID "." ID ;
call         = ID "(" [ args ] ")" | ID "." ID "(" [ args ] ")" ;
args         = expr { "," expr } ;
```

The expression grammar above is ambiguous on its own. The parser makes it
unambiguous with precedence and associativity declarations, which is shorter and
easier to read than a grammar with one non-terminal per precedence level:

```bison
%left OR                  /* lowest  */
%left AND
%left EQ NE
%left '<' '>' LE GE
%left '+' '-'
%left '*' '/' '%'
%precedence '!' UMINUS    /* highest */
```

When Bison meets a choice such as "reduce `a + b` now, or shift the `*` in
`a + b * c`?", it compares the precedence of the rule (`+`) with the precedence of the
incoming token (`*`). `*` is higher, so it shifts, and `b * c` is grouped first.
For equal precedence, `%left` makes it reduce, which gives left associativity:
`a - b - c` is `(a - b) - c`.

## 2.4 How the other ambiguities are resolved

**Dangling else.** In `if (a) if (b) s1; else s2;` the `else` could belong to either
`if`. The rule `IF ( expr ) stmt %prec LOWER_THAN_ELSE` gives the short form a lower
precedence than the token `ELSE`, so the parser shifts the `else` and attaches it to the
nearest `if`, as C++ does.

**Declaration or assignment?** Both `Point p;` and `p = 3;` start with an identifier.
After reading the first `ID`, the parser looks at the next token:

- another `ID` means the first one was a type name: reduce it to `type`;
- `=`, `[`, `.`, `(`, `++`, ... means it was a variable: continue with `lvalue`/`call`.

One token of lookahead is always enough, so the grammar is LALR(1) and Bison reports
**zero conflicts** (`bison -Wall` prints no warnings).

**`x++` inside expressions** is not in the grammar (only as a statement), which avoids
ambiguity and hidden side effects.

## 2.5 Example derivation

For `x = a + b * 2;` the parser produces this tree (shown as the AST, `--ast`):

```
Assign =
  Var x
  Binary +
    Var a
    Binary *
      Var b
      IntLit 2
```
