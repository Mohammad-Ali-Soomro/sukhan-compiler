// ============================================================================
//  ast.h  -  Abstract Syntax Tree node definitions.
//
//  The Bison parser (parser.y) creates these nodes. Each node remembers the
//  source line it came from so later phases can report errors precisely.
//
//  Nodes are plain structs. Phases inspect them with dynamic_cast, which keeps
//  the code short and easy to follow (no visitor boilerplate). Fields marked
//  "filled by semantic analysis" are empty right after parsing.
//
//  Memory: nodes are allocated with new and never freed. The compiler is a
//  short-lived process, so the operating system reclaims everything at exit.
// ============================================================================
#ifndef SUKHAN_AST_H
#define SUKHAN_AST_H

#include <ostream>
#include <string>
#include <vector>
#include "symbols.h"
#include "types.h"

struct Node {
    int line = 0;
    virtual ~Node() = default;
};

// ---------------------------------------------------------------- Expressions

struct Expr : Node {
    Type type;  // filled by semantic analysis
};

struct IntLit : Expr {
    long long value;
    explicit IntLit(long long v) : value(v) {}
};

struct BoolLit : Expr {
    bool value;
    explicit BoolLit(bool v) : value(v) {}
};

// String literals are only allowed as cout items. "endl" is stored as "\n".
// The text is kept exactly as written (escapes like \n are not decoded); the
// assembler decodes them later in the .string directive.
struct StrLit : Expr {
    std::string value;
    explicit StrLit(const std::string& v) : value(v) {}
};

// A bare name: a local, a parameter, or (inside a method) a field.
struct VarRef : Expr {
    std::string name;
    Symbol* sym = nullptr;  // filled by semantic analysis
    explicit VarRef(const std::string& n) : name(n) {}
};

// name[index]
struct IndexExpr : Expr {
    std::string name;
    Expr* index;
    Symbol* sym = nullptr;  // filled by semantic analysis
    IndexExpr(const std::string& n, Expr* i) : name(n), index(i) {}
};

// object.field
struct MemberExpr : Expr {
    std::string object, field;
    Symbol* objSym = nullptr;  // filled by semantic analysis
    int fieldIndex = -1;       // filled by semantic analysis
    MemberExpr(const std::string& o, const std::string& f) : object(o), field(f) {}
};

// f(args)  or  object.method(args)
struct CallExpr : Expr {
    std::string object;  // empty for a plain call
    std::string name;
    std::vector<Expr*> args;
    FuncInfo* fn = nullptr;       // filled by semantic analysis
    Symbol* objSym = nullptr;     // the object for object.method()
    bool implicitThis = false;    // method() called from inside another method
    CallExpr(const std::string& o, const std::string& n, std::vector<Expr*> a)
        : object(o), name(n), args(std::move(a)) {}
};

struct UnaryExpr : Expr {
    std::string op;  // "-" or "!"
    Expr* operand;
    UnaryExpr(const std::string& o, Expr* e) : op(o), operand(e) {}
};

struct BinaryExpr : Expr {
    std::string op;  // + - * / % < <= > >= == != && ||
    Expr *left, *right;
    BinaryExpr(const std::string& o, Expr* l, Expr* r) : op(o), left(l), right(r) {}
};

// ----------------------------------------------------------------- Statements

struct Stmt : Node {};

struct VarDeclStmt : Stmt {
    Type type;
    std::string name;
    Expr* init = nullptr;
    Symbol* sym = nullptr;  // filled by semantic analysis
    VarDeclStmt(const Type& t, const std::string& n, Expr* i) : type(t), name(n), init(i) {}
};

// target op value, where op is = += -= *= /=.  x++ and x-- become x += 1 / x -= 1.
struct AssignStmt : Stmt {
    Expr* target;
    std::string op;
    Expr* value;
    AssignStmt(Expr* t, const std::string& o, Expr* v) : target(t), op(o), value(v) {}
};

// A call used as a statement: foo(1, 2);
struct ExprStmt : Stmt {
    Expr* expr;
    explicit ExprStmt(Expr* e) : expr(e) {}
};

struct IfStmt : Stmt {
    Expr* cond;
    Stmt* thenS;
    Stmt* elseS;  // may be null
    IfStmt(Expr* c, Stmt* t, Stmt* e) : cond(c), thenS(t), elseS(e) {}
};

struct WhileStmt : Stmt {
    Expr* cond;
    Stmt* body;
    WhileStmt(Expr* c, Stmt* b) : cond(c), body(b) {}
};

struct ForStmt : Stmt {
    Stmt* init;  // may be null
    Expr* cond;  // may be null (means "true")
    Stmt* step;  // may be null
    Stmt* body;
    ForStmt(Stmt* i, Expr* c, Stmt* s, Stmt* b) : init(i), cond(c), step(s), body(b) {}
};

struct ReturnStmt : Stmt {
    Expr* value;  // may be null
    explicit ReturnStmt(Expr* v) : value(v) {}
};

struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};

struct BlockStmt : Stmt {
    std::vector<Stmt*> stmts;
};

struct CoutStmt : Stmt {
    std::vector<Expr*> items;
};

struct CinStmt : Stmt {
    std::vector<Expr*> targets;
};

// ------------------------------------------------------------- Declarations

struct Param {
    Type type;
    std::string name;
    int line;
};

struct FuncDecl : Node {
    Type ret;
    std::string name;
    std::vector<Param> params;
    BlockStmt* body = nullptr;
    std::string access = "public";  // only meaningful for methods
    FuncInfo* info = nullptr;       // filled by semantic analysis
    std::vector<Symbol*> paramSyms; // filled by semantic analysis
};

struct FieldDecl {
    Type type;
    std::string name;
    std::string access;
    int line;
};

struct ClassDecl : Node {
    bool isStruct = false;
    std::string name;
    std::vector<FieldDecl> fields;
    std::vector<FuncDecl*> methods;
};

struct Program {
    std::vector<ClassDecl*> classes;
    std::vector<FuncDecl*> funcs;
};

// Pretty-prints the tree (used by the --ast flag).
void printAST(const Program* prog, std::ostream& out);

#endif
