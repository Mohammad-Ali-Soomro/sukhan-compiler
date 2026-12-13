// ============================================================================
//  tac.h  -  Three-Address Code (TAC), the intermediate representation.
//
//  TAC is a machine-independent, assembly-like list of simple instructions.
//  Each instruction has at most one operator and at most three addresses
//  (one result and two operands), which is where the name comes from:
//
//      x = 5                  Assign
//      t1 = a + b             Bin          (+ - * / % < <= > >= == !=)
//      t2 = - a               Un           (- !)
//      t3 = arr[i]            Load         (element i of arr; 8 bytes each)
//      arr[i] = t3            Store
//      t4 = &arr              Addr         (address of a local array/object)
//      param t4               Param        (push one call argument)
//      t5 = call sk_f, 2      Call         (call with the last 2 params)
//      return t5              Ret
//      L1:                    Label
//      goto L1                Goto
//      ifFalse t1 goto L2     IfFalse      (jump when t1 == 0)
//      if t1 goto L2          IfTrue       (jump when t1 != 0)
//      print t1               Print        (print an integer)
//      print_str "hi"         PrintStr     (print a string literal)
//      read x                 Read         (read an integer)
//
//  Operands are named variables (user variables, by their unique IR name),
//  compiler temporaries (t1, t2, ...) or integer constants. Arrays and objects
//  never appear as plain operands; they are only reached through Load, Store
//  and Addr, using their name as the "base".
//
//  Every instruction uses the same three operand slots:
//      dst  - the value it defines (if any)
//      a, b - the values it reads (if any)
//  so the optimizer can find "uses" and "definitions" without special cases.
// ============================================================================
#ifndef SUKHAN_TAC_H
#define SUKHAN_TAC_H

#include <map>
#include <ostream>
#include <string>
#include <vector>

struct Operand {
    enum Kind { None, Var, Temp, Const };

    Kind kind = None;
    std::string name;    // Var / Temp
    long long value = 0; // Const

    static Operand none() { return Operand(); }
    static Operand var(const std::string& n) { Operand o; o.kind = Var; o.name = n; return o; }
    static Operand temp(const std::string& n) { Operand o; o.kind = Temp; o.name = n; return o; }
    static Operand constant(long long v) { Operand o; o.kind = Const; o.value = v; return o; }

    bool isNone() const { return kind == None; }
    bool isConst() const { return kind == Const; }
    bool isName() const { return kind == Var || kind == Temp; }

    // Unique key used in maps. Temps and variables live in separate
    // namespaces, so a user variable called "t1" never clashes with temp t1.
    std::string key() const { return (kind == Temp ? "t:" : "v:") + name; }

    bool operator==(const Operand& o) const {
        if (kind != o.kind) return false;
        return kind == Const ? value == o.value : name == o.name;
    }

    std::string str() const {
        switch (kind) {
            case Const: return std::to_string(value);
            case Var:
            case Temp: return name;
            default: return "_";
        }
    }
};

enum class Op {
    Assign, Bin, Un, Load, Store, Addr,
    Param, Call, Ret,
    Label, Goto, IfFalse, IfTrue,
    Print, PrintStr, Read,
    Nop  // placeholder for deleted instructions; removed by the optimizer
};

struct Instr {
    Op op = Op::Nop;
    std::string opr;    // operator for Bin / Un, e.g. "+", "<", "!"
    Operand dst, a, b;
    std::string base;   // array/object variable for Load, Store, Addr
    std::string label;  // Label/Goto/IfFalse/IfTrue target, or callee name for Call
    int nargs = 0;      // Call: number of arguments
    int strIndex = -1;  // PrintStr: index into TacProgram::strings

    std::string str(const std::vector<std::string>& strings) const;
};

// How a named variable is stored in the stack frame.
struct VarSlot {
    enum Kind {
        Scalar,     // one 8-byte value
        Aggregate,  // an array or object stored inline: `slots` x 8 bytes
        Pointer     // an array parameter or 'this': holds an address
    };
    std::string name;
    Kind kind = Scalar;
    int slots = 1;
};

struct TacFunction {
    std::string name;                 // assembly name: main, sk_add, sk_Point_sum
    std::string sourceName;           // for printing: add, Point::sum
    std::vector<std::string> params;  // IR names in order ('this' first for methods)
    std::vector<VarSlot> vars;        // every named variable, params included
    std::vector<Instr> code;
    bool returnsValue = false;

    const VarSlot* findVar(const std::string& n) const {
        for (auto& v : vars)
            if (v.name == n) return &v;
        return nullptr;
    }
};

struct TacProgram {
    std::vector<TacFunction> functions;
    std::vector<std::string> strings;  // string literals used by print_str

    void print(std::ostream& out) const;
};

#endif
