// ============================================================================
//  tac.cpp  -  Text form of three-address code (used by --tac and --opt).
// ============================================================================
#include "tac.h"

std::string Instr::str(const std::vector<std::string>& strings) const {
    switch (op) {
        case Op::Assign:   return dst.str() + " = " + a.str();
        case Op::Bin:      return dst.str() + " = " + a.str() + " " + opr + " " + b.str();
        case Op::Un:       return dst.str() + " = " + opr + " " + a.str();
        case Op::Load:     return dst.str() + " = " + base + "[" + a.str() + "]";
        case Op::Store:    return base + "[" + a.str() + "] = " + b.str();
        case Op::Addr:     return dst.str() + " = &" + base;
        case Op::Param:    return "param " + a.str();
        case Op::Call: {
            std::string c = "call " + label + ", " + std::to_string(nargs);
            return dst.isNone() ? c : dst.str() + " = " + c;
        }
        case Op::Ret:      return a.isNone() ? "return" : "return " + a.str();
        case Op::Label:    return label + ":";
        case Op::Goto:     return "goto " + label;
        case Op::IfFalse:  return "ifFalse " + a.str() + " goto " + label;
        case Op::IfTrue:   return "if " + a.str() + " goto " + label;
        case Op::Print:    return "print " + a.str();
        case Op::PrintStr: return "print_str \"" + strings[strIndex] + "\"";
        case Op::Read:     return "read " + dst.str();
        case Op::Nop:      return "nop";
    }
    return "?";
}

void TacProgram::print(std::ostream& out) const {
    for (size_t f = 0; f < functions.size(); f++) {
        const TacFunction& fn = functions[f];
        if (f) out << "\n";
        out << "function " << fn.sourceName << " (" << fn.name << ")";
        if (!fn.params.empty()) {
            out << "  params:";
            for (auto& p : fn.params) out << " " << p;
        }
        out << "\n";
        for (auto& ins : fn.code) {
            // Labels are flush left, other instructions indented.
            if (ins.op == Op::Label) out << ins.str(strings) << "\n";
            else out << "    " << ins.str(strings) << "\n";
        }
        out << "end " << fn.sourceName << "\n";
    }
}
