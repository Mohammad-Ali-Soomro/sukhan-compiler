// ============================================================================
//  codegen.h  -  Machine code generation: TAC -> x86-64 assembly.
//
//  Target: x86-64 Linux, GNU assembler (AT&T syntax), System V ABI.
//  The output (.s file) is assembled and linked by gcc, which also links the
//  C library so we can use printf and scanf for cout and cin.
//
//  Strategy: simple and predictable, as befits a teaching compiler.
//   - Every variable and temporary gets its own 8-byte slot in the stack
//     frame, addressed relative to %rbp. Arrays and objects get consecutive
//     slots.
//   - Each TAC instruction is translated on its own: load operands into
//     scratch registers (%rax, %rcx, %rdx), compute, store the result back.
//   - Function arguments travel in %rdi, %rsi, %rdx, %rcx, %r8, %r9 and the
//     return value in %rax, following the System V calling convention, so
//     Sukhan functions could even be called from C.
//
//  Frame layout of one function (addresses grow upward):
//
//        | return address   |  8(%rbp)
//        | saved %rbp       |  0(%rbp)   <- %rbp
//        | first variable   | -8(%rbp)
//        | ...              |
//        | last slot        |            <- %rsp (16-byte aligned)
// ============================================================================
#ifndef SUKHAN_CODEGEN_H
#define SUKHAN_CODEGEN_H

#include <map>
#include <ostream>
#include <string>
#include "tac.h"

class CodeGenerator {
public:
    void generate(const TacProgram& prog, std::ostream& out);

private:
    struct Slot {
        int offset;          // offset from %rbp of the slot (lowest address for aggregates)
        VarSlot::Kind kind;
    };

    std::ostream* out = nullptr;
    const TacProgram* prog = nullptr;
    std::map<std::string, Slot> slots;  // operand key -> stack slot
    int frameSize = 0;

    void genFunction(const TacFunction& fn);
    void layoutFrame(const TacFunction& fn);
    void genInstr(const Instr& ins, std::vector<Operand>& pendingParams,
                  const TacFunction& fn);

    void loadOperand(const Operand& o, const std::string& reg);
    void storeOperand(const std::string& reg, const Operand& o);
    void loadBaseAddress(const std::string& base, const std::string& reg);
    std::string elementAddress(const Operand& index);
    std::string mem(int offset) const { return std::to_string(offset) + "(%rbp)"; }

    void emit(const std::string& text) { *out << "    " << text << "\n"; }
    void emitLabel(const std::string& l) { *out << l << ":\n"; }
    void comment(const std::string& text) { *out << "    # " << text << "\n"; }
};

#endif
