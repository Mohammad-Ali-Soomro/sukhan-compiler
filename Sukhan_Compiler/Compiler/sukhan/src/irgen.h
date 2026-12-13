// ============================================================================
//  irgen.h  -  Intermediate code generation: AST -> three-address code.
//
//  Runs only on a program that passed semantic analysis, so every name in the
//  AST is already resolved to a Symbol / FuncInfo and every expression has a
//  type. The generator walks the tree and emits TAC instructions:
//
//    - Expressions are flattened: "a + b * c" becomes
//          t1 = b * c
//          t2 = a + t1
//    - Control flow becomes labels and jumps.
//    - && and || use short-circuit evaluation (the right side is skipped
//      when the left side already decides the result).
//    - Field access "p.x" becomes an indexed access "p[0]" (fields are 8-byte
//      slots); inside a method a bare field "x" becomes "this[0]".
//    - A method call "p.sum()" passes the address of p as a hidden first
//      argument, exactly like C++'s 'this' pointer.
// ============================================================================
#ifndef SUKHAN_IRGEN_H
#define SUKHAN_IRGEN_H

#include <map>
#include <string>
#include <vector>
#include "ast.h"
#include "semantic.h"
#include "tac.h"

class IRGenerator {
public:
    explicit IRGenerator(const SemanticAnalyzer& sema) : sema(sema) {}
    TacProgram generate(Program* prog);

private:
    // Where a value lives: a plain variable, or element `index` of `base`.
    struct LValue {
        bool isElement = false;
        Operand var;         // when !isElement
        std::string base;    // when isElement
        Operand index;       // when isElement
    };

    const SemanticAnalyzer& sema;
    TacProgram program;
    TacFunction* fn = nullptr;
    int tempCount = 0;
    int labelCount = 0;  // global so labels are unique in the whole program
    std::map<std::string, int> stringIndex;
    // Jump targets for break / continue of the enclosing loops.
    std::vector<std::pair<std::string, std::string>> loops;

    void genFunction(FuncDecl* f, ClassInfo* owner);
    void genStmt(Stmt* s);
    Operand genExpr(Expr* e);
    Operand genCall(CallExpr* c, bool wantResult);
    Operand genAddress(VarRef* v);  // address of an array, for passing to a function

    LValue genLValue(Expr* e);
    Operand load(const LValue& lv);
    void store(const LValue& lv, Operand value);

    Operand newTemp();
    std::string newLabel();
    int internString(const std::string& s);
    void addVar(Symbol* s);

    // Small emit helpers, one per instruction kind.
    void emit(const Instr& i) { fn->code.push_back(i); }
    void emitAssign(Operand dst, Operand a);
    void emitBin(Operand dst, const std::string& op, Operand a, Operand b);
    void emitLabel(const std::string& l);
    void emitGoto(const std::string& l);
    void emitIfFalse(Operand c, const std::string& l);
    void emitIfTrue(Operand c, const std::string& l);
};

#endif
