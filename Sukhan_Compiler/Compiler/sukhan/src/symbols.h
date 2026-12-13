// ============================================================================
//  symbols.h  -  Symbol table entries filled in by the semantic analyzer.
//
//  The parser builds the AST with names only. The semantic analyzer then
//  resolves every name to one of the records below and stores a pointer to
//  it inside the AST node, so later phases (IR generation) never have to
//  look names up again.
// ============================================================================
#ifndef SUKHAN_SYMBOLS_H
#define SUKHAN_SYMBOLS_H

#include <map>
#include <string>
#include <vector>
#include "types.h"

struct ClassInfo;

// A variable-like name: a local variable, a function parameter, or a field
// of the class whose method is currently being checked.
struct Symbol {
    enum Kind { Local, Param, Field };

    Kind kind = Local;
    std::string name;    // name as written in the source
    std::string irName;  // unique name used in the IR (shadowed names get .1, .2 ...)
    Type type;
    int fieldIndex = -1; // slot index inside the object (fields only)
    int line = 0;
};

// A function or a method signature.
struct FuncInfo {
    std::string name;    // source name ("sum")
    std::string irName;  // assembly-level name ("sk_sum", "sk_Point_sum", "main")
    Type ret;
    std::vector<Type> paramTypes;
    std::vector<std::string> paramNames;
    ClassInfo* owner = nullptr;   // non-null for methods
    std::string access = "public";
    int line = 0;
};

// A class or struct. Every field occupies one 8-byte slot.
struct ClassInfo {
    struct Field {
        std::string name;
        Type type;
        std::string access;
        int index;
    };

    std::string name;
    bool isStruct = false;
    std::vector<Field> fields;
    std::map<std::string, FuncInfo*> methods;
    int line = 0;

    const Field* findField(const std::string& n) const {
        for (const auto& f : fields)
            if (f.name == n) return &f;
        return nullptr;
    }
    FuncInfo* findMethod(const std::string& n) const {
        auto it = methods.find(n);
        return it == methods.end() ? nullptr : it->second;
    }
};

#endif
