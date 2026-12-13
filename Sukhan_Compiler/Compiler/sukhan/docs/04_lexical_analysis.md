# 4. Phase 1: Lexical analysis

**File:** `src/lexer.l` (Flex specification). **See it:** `./sukhanc prog.skn --tokens -S`

## 4.1 Job

The lexer reads characters and groups them into **tokens**, the "words" of the
language: keywords, identifiers, numbers, strings, operators and punctuation. It also
throws away whitespace and comments, so the parser never sees them.

## 4.2 How Flex works

Each rule in `lexer.l` is a regular expression plus a C++ action:

```lex
"while"         { return WHILE; }
{DIGIT}+        { yylval.ival = std::stoll(yytext); return INT_LIT; }
{ID}            { yylval.sval = new std::string(yytext); return ID; }
```

Flex combines all the regular expressions into one deterministic finite automaton
(DFA) and generates `yylex()`, which runs that DFA over the input. Two rules decide
which pattern wins:

1. **Longest match.** For `<=` the rule for `"<="` (2 characters) beats `'<'` (1).
   For `whileCount` the identifier rule (10 characters) beats `"while"` (5).
2. **First rule wins a tie.** For `while` both the keyword and the identifier rule match
   5 characters, and the keyword rule is listed first.

`%option yylineno` makes Flex count lines, which every later error message uses.

Block comments use an *exclusive start condition*: on `/*` the lexer enters state
`COMMENT`, where only the comment rules are active, until `*/` takes it back to
`INITIAL`.

## 4.3 Token classes

| Class | Tokens |
|---|---|
| Keywords | `int bool void class struct public private if else while for return break continue true false cout cin endl` |
| Identifiers | `[A-Za-z_][A-Za-z0-9_]*` |
| Literals | integers `[0-9]+`; strings `"..."` with `\` escapes |
| Two-char operators | `<< >> <= >= == != && \|\| ++ -- += -= *= /=` |
| One-char operators | `+ - * / % < > = !` |
| Punctuation | `( ) { } [ ] ; , . :` |

## 4.4 Example

Input:

```cpp
total += square(i);
```

`--tokens` output:

```
LINE   TOKEN            LEXEME
8      IDENTIFIER       total
8      OP_ADD_ASSIGN    +=
8      IDENTIFIER       square
8      LPAREN           (
8      IDENTIFIER       i
8      RPAREN           )
8      SEMICOLON        ;
```

## 4.5 Lexical errors

A character that matches no rule (for example `@` or `$`) is reported with its line
number, skipped, and counted. Lexing continues so all bad characters are reported in
one run; compilation then stops before semantic analysis.

```
lexical error at line 3: unexpected character '@'
lexical error at line 4: unexpected character '$'
compilation failed: 2 lexical, 0 syntax error(s)
```

An unterminated `/* ...` comment is also reported.
