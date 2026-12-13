# 1. Sukhan language reference

Sukhan is a small subset of C++. Almost every Sukhan program is also a valid C++
program, which made it easy to check the compiler: the examples produce the same output
when compiled with `g++`. The one difference is that Sukhan zero-initialises variables
(see below).

Source files use the extension `.skn`.

## 1.1 Lexical elements

| Element | Form | Example |
|---|---|---|
| Identifier | letter or `_`, then letters, digits, `_` | `total`, `_tmp2` |
| Integer literal | decimal digits | `0`, `42`, `1000000` |
| Boolean literal | `true`, `false` | |
| String literal | text in double quotes, C escapes allowed | `"sum = "`, `"a\tb\n"` |
| Line comment | `//` to end of line | |
| Block comment | `/* ... */` | |

Keywords: `int bool void class struct public private if else while for return break
continue true false cout cin endl`.

For C++ compatibility the lexer silently ignores `#include ...` lines, the statement
`using namespace std;`, and the prefix `std::` (so `std::cout` works).

## 1.2 Types

| Type | Meaning | Size |
|---|---|---|
| `int` | 64-bit signed integer | 8 bytes |
| `bool` | `true` / `false`, stored as 1 / 0 | 8 bytes |
| `void` | function returns nothing | |
| `int a[N]`, `bool a[N]` | fixed-size local array, `N` a positive integer literal | 8N bytes |
| `int a[]`, `bool a[]` | array parameter, passed by reference | 8 bytes (an address) |
| `ClassName` | an object of a class or struct | 8 bytes per field |

Typing is strict: `int` and `bool` do not mix in arithmetic, assignment or comparison
(`int x = true;` is an error). As in C++, an `if`/`while`/`for` condition and the operands
of `!`, `&&`, `||` may be either `int` or `bool` (non-zero means true).

**Initial values.** A variable declared without an initializer starts at 0, and arrays
and objects start with every element and field at 0. (C++ leaves these undefined.)

## 1.3 Expressions

Operators by decreasing precedence:

| Precedence | Operators | Operand types | Result |
|---|---|---|---|
| 1 (highest) | unary `-`, `!` | `-`: int; `!`: int or bool | int / bool |
| 2 | `*` `/` `%` | int, int | int |
| 3 | `+` `-` | int, int | int |
| 4 | `<` `<=` `>` `>=` | int, int | bool |
| 5 | `==` `!=` | both int or both bool | bool |
| 6 | `&&` | int or bool | bool |
| 7 (lowest) | `\|\|` | int or bool | bool |

All binary operators are left-associative. `&&` and `||` short-circuit: the right side
is evaluated only when needed. Integer division truncates toward zero, and `%` takes the
sign of the left operand, as in C++. Division by zero crashes the program at run time
(SIGFPE).

Other expression forms: `name`, `a[i]`, `obj.field`, `f(args)`, `obj.method(args)`,
`( expr )`.

## 1.4 Statements

```cpp
int x;                      // declaration (starts at 0)
int y = x + 1;              // declaration with initializer
int arr[10];                // array declaration
Point p;                    // object declaration
x = 5;  x += 2;  x -= 1;  x *= 3;  x /= 2;
x++;  x--;  ++x;  --x;      // statements only, not expressions
if (cond) stmt  [else stmt]
while (cond) stmt
for (init; cond; step) stmt // each part optional; init may declare a variable
break;  continue;
return;  return expr;
{ stmt ... }                // block: opens a new scope
f(a, b);  obj.m();          // a call used as a statement
cout << expr << "text" << endl;
cin >> x >> arr[i] >> p.field;
```

`x++` and friends are statements in Sukhan, not expressions, so `y = x++;` is a syntax
error. This avoids hidden side effects inside expressions.

## 1.5 Functions

```cpp
int gcd(int a, int b) { ... }
void printArray(int a[], int n) { ... }
```

- Return type: `int`, `bool` or `void`.
- Parameters: `int`, `bool`, or arrays `int a[]` / `bool a[]` (passed by reference;
  changes made by the callee are visible to the caller, as in C++).
- At most 6 parameters (5 for methods, since `this` takes one register).
- Recursion is allowed. A function may be called before its definition in the file;
  no prototypes are needed.
- A non-void function that reaches its end without `return` returns 0.
- Every program needs `int main()` with no parameters. Its return value becomes the
  process exit code.

## 1.6 Classes and structs

```cpp
class Account {
private:                 // class members are private by default
    int balance;
public:
    void deposit(int amount) { balance += amount; }
    int get() { return balance; }
};

struct Point {           // struct members are public by default
    int x;
    int y;
    int sum() { return x + y; }
};
```

- Fields are `int` or `bool`. Every class needs at least one field.
- Methods can use fields and call other methods of the same class by their bare name
  (`balance`, `record()`), which means `this->balance` and `this->record()`.
- `private` fields and methods can only be used inside the class's own methods.
- Objects are declared as local variables: `Account a;`. Fields start at 0.
- Not supported (kept out to match the project scope): constructors, inheritance,
  objects as parameters or return values, arrays of objects, fields that are arrays.

## 1.7 Input and output

```cpp
cout << "x = " << x << ", ok = " << ok << endl;   // bool prints as 1 or 0, as in C++
cin >> n >> values[i];                             // reads integers
```

`endl` and `"\n"` both print a newline.

## 1.8 Errors the compiler reports

- **Lexical:** a character that is not part of the language, an unterminated comment.
- **Syntax:** anything that does not match the grammar; reported with the line and the
  unexpected token, for example `unexpected cout, expecting ';'`.
- **Semantic:** see the list in `06_semantic_analysis.md`.
