// ============================================================================
//  semantic.h  -  Semantic analyzer (name resolution and type checking).
//
//  Parsing only proves that a program is shaped correctly. This phase checks
//  that it also makes sense:
//    - every name is declared before use, and not declared twice in a scope
//    - operators get operands of the right type (no "true + 1")
//    - calls pass the right number and types of arguments
//    - return statements match the function's return type
//    - break / continue appear only inside loops
//    - private class members are used only inside their class
//    - a main() function exists and returns int
//
//  Scopes are a stack of maps (name -> Symbol). Entering a block pushes a
//  map, leaving pops it. Lookup searches from the innermost map outwards.
//  Inside a method, the outermost map holds the class's fields, so a bare
//  name like "x" resolves to this->x unless a local or parameter shadows it.
// ============================================================================
#ifndef SUKHAN_SEMANTIC_H
#define SUKHAN_SEMANTIC_H

#include <map>
#include <ostream>
#include <string>
#include <vector>
#include "ast.h"

class SemanticAnalyzer {
public:
    // Returns true if the program has no semantic errors.
    bool analyze(Program* prog);

    // Prints classes, functions and every declared variable (--sem flag).
    void printSymbolTable(std::ostream& out) const;

    std::vector<std::string> errors;
    std::map<std::string, ClassInfo*> classes;
    std::map<std::string, FuncInfo*> funcs;

private:
    // One row of the symbol-table listing.
    struct Row {
        std::string scope, name, kind, type, irName;
        int line;
    };

    std::vector<std::map<std::string, Symbol*>> scopes;
    std::vector<Row> rows;

    FuncInfo* curFunc = nullptr;
    ClassInfo* curClass = nullptr;
    int loopDepth = 0;
    std::map<std::string, int> nameUses;  // per function, for unique IR names

    void error(int line, const std::string& msg);

    // Passes
    void collectClasses(Program* prog);
    void collectFunctions(Program* prog);
    void checkFunction(FuncDecl* f, ClassInfo* owner);

    // Helpers
    bool validVarType(const Type& t, int line, const std::string& what);
    Symbol* declare(const std::string& name, const Type& t, Symbol::Kind kind, int line);
    Symbol* lookup(const std::string& name);
    void pushScope() { scopes.emplace_back(); }
    void popScope() { scopes.pop_back(); }
    std::string scopeName() const;

    void checkStmt(Stmt* s);
    Type checkExpr(Expr* e);
    Type checkCall(CallExpr* c);
};

#endif
