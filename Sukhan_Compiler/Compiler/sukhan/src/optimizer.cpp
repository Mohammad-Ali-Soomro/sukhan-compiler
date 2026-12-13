// ============================================================================
//  optimizer.cpp  -  Implementation of the TAC optimizer (see optimizer.h).
// ============================================================================
#include "optimizer.h"

#include <climits>
#include <map>
#include <set>

namespace {

// ------------------------------------------------------------ arithmetic

// Computes "x op y" at compile time. Returns false when the result must be
// left to run time (division by zero, or the one overflowing division).
bool foldBinary(const std::string& op, long long x, long long y, long long& r) {
    if (op == "+") r = (long long)((unsigned long long)x + (unsigned long long)y);
    else if (op == "-") r = (long long)((unsigned long long)x - (unsigned long long)y);
    else if (op == "*") r = (long long)((unsigned long long)x * (unsigned long long)y);
    else if (op == "/" || op == "%") {
        if (y == 0 || (x == LLONG_MIN && y == -1)) return false;
        r = op == "/" ? x / y : x % y;
    }
    else if (op == "<") r = x < y;
    else if (op == "<=") r = x <= y;
    else if (op == ">") r = x > y;
    else if (op == ">=") r = x >= y;
    else if (op == "==") r = x == y;
    else if (op == "!=") r = x != y;
    else return false;
    return true;
}

bool isJump(Op op) { return op == Op::Goto || op == Op::IfFalse || op == Op::IfTrue || op == Op::Ret; }

// Instructions whose only effect is writing dst; safe to delete if dst is unused.
bool isPure(Op op) {
    return op == Op::Assign || op == Op::Bin || op == Op::Un || op == Op::Load || op == Op::Addr;
}

void makeAssign(Instr& ins, Operand value) {
    Operand dst = ins.dst;
    ins = Instr();
    ins.op = Op::Assign;
    ins.dst = dst;
    ins.a = value;
}

// ------------------------------------------------------------ passes 1-5

// Constant folding/propagation, algebraic simplification, copy propagation
// and constant branches, all inside basic blocks.
bool localPropagation(TacFunction& fn, OptStats& st) {
    bool changed = false;
    std::map<std::string, long long> consts;   // variable key -> known constant
    std::map<std::string, Operand> copies;     // variable key -> variable it equals

    auto forgetAll = [&] { consts.clear(); copies.clear(); };

    // The variable `key` gets a new value: forget what we knew about it, and
    // forget copies that pointed at its old value.
    auto kill = [&](const std::string& key) {
        consts.erase(key);
        copies.erase(key);
        for (auto it = copies.begin(); it != copies.end();) {
            if (it->second.key() == key) it = copies.erase(it);
            else ++it;
        }
    };

    // Replace a use by a known copy source or a known constant.
    auto substitute = [&](Operand& o) {
        if (!o.isName()) return;
        auto c = copies.find(o.key());
        if (c != copies.end()) {
            o = c->second;
            st.copiesPropagated++;
            changed = true;
        }
        auto k = consts.find(o.key());
        if (k != consts.end()) {
            o = Operand::constant(k->second);
            st.constantsPropagated++;
            changed = true;
        }
    };

    for (auto& ins : fn.code) {
        if (ins.op == Op::Label) {  // a new basic block starts here
            forgetAll();
            continue;
        }

        substitute(ins.a);
        substitute(ins.b);

        if (ins.op == Op::Bin) {
            long long r;
            if (ins.a.isConst() && ins.b.isConst() &&
                foldBinary(ins.opr, ins.a.value, ins.b.value, r)) {
                makeAssign(ins, Operand::constant(r));
                st.constantsFolded++;
                changed = true;
            } else {
                // algebraic identities with one constant operand
                const Operand &a = ins.a, &b = ins.b;
                auto is = [](const Operand& o, long long v) { return o.isConst() && o.value == v; };
                bool simplified = true;
                if (ins.opr == "+" && is(a, 0)) makeAssign(ins, Operand(b));
                else if (ins.opr == "+" && is(b, 0)) makeAssign(ins, Operand(a));
                else if (ins.opr == "-" && is(b, 0)) makeAssign(ins, Operand(a));
                else if (ins.opr == "*" && (is(a, 0) || is(b, 0))) makeAssign(ins, Operand::constant(0));
                else if (ins.opr == "*" && is(a, 1)) makeAssign(ins, Operand(b));
                else if (ins.opr == "*" && is(b, 1)) makeAssign(ins, Operand(a));
                else if (ins.opr == "/" && is(b, 1)) makeAssign(ins, Operand(a));
                else simplified = false;
                if (simplified) {
                    st.algebraicSimplified++;
                    changed = true;
                }
            }
        } else if (ins.op == Op::Un && ins.a.isConst()) {
            long long v = ins.a.value;
            makeAssign(ins, Operand::constant(ins.opr == "-" ? -v : (v == 0 ? 1 : 0)));
            st.constantsFolded++;
            changed = true;
        } else if ((ins.op == Op::IfFalse || ins.op == Op::IfTrue) && ins.a.isConst()) {
            bool taken = (ins.op == Op::IfFalse) == (ins.a.value == 0);
            if (taken) {
                std::string target = ins.label;
                ins = Instr();
                ins.op = Op::Goto;
                ins.label = target;
            } else {
                ins.op = Op::Nop;
            }
            st.branchesResolved++;
            changed = true;
        }

        // Record what this instruction defines.
        if (!ins.dst.isNone()) {
            std::string k = ins.dst.key();
            kill(k);
            if (ins.op == Op::Assign) {
                if (ins.a.isConst()) consts[k] = ins.a.value;
                else if (ins.a.isName() && ins.a.key() != k) copies[k] = ins.a;
            }
        }

        if (isJump(ins.op)) forgetAll();  // the basic block ends here
    }
    return changed;
}

// ------------------------------------------------------------ pass 6

void countUses(const TacFunction& fn, std::map<std::string, int>& reads,
               std::map<std::string, int>& defs) {
    for (auto& ins : fn.code) {
        if (ins.op == Op::Nop) continue;
        if (ins.a.isName()) reads[ins.a.key()]++;
        if (ins.b.isName()) reads[ins.b.key()]++;
        if (ins.dst.isName()) defs[ins.dst.key()]++;
    }
}

bool deadCode(TacFunction& fn, OptStats& st) {
    std::map<std::string, int> reads, defs;
    countUses(fn, reads, defs);
    bool changed = false;
    for (auto& ins : fn.code) {
        if (!ins.dst.isName() || reads[ins.dst.key()] > 0) continue;
        if (isPure(ins.op)) {
            ins.op = Op::Nop;
            st.deadRemoved++;
            changed = true;
        } else if (ins.op == Op::Call) {
            ins.dst = Operand::none();  // keep the call, drop the unused result
            st.deadRemoved++;
            changed = true;
        }
    }
    return changed;
}

// ------------------------------------------------------------ pass 7

bool coalesceTemps(TacFunction& fn, OptStats& st) {
    std::map<std::string, int> reads, defs;
    countUses(fn, reads, defs);
    bool changed = false;

    for (size_t i = 0; i + 1 < fn.code.size(); i++) {
        Instr& x = fn.code[i];
        Instr& y = fn.code[i + 1];
        if (x.dst.kind != Operand::Temp) continue;
        if (!(isPure(x.op) || x.op == Op::Call)) continue;
        std::string k = x.dst.key();
        if (defs[k] != 1 || reads[k] != 1) continue;
        if (y.op != Op::Assign || !(y.a == x.dst)) continue;
        x.dst = y.dst;  // t = a + b ; v = t   ->   v = a + b
        y.op = Op::Nop;
        st.tempsCoalesced++;
        changed = true;
    }
    return changed;
}

// ------------------------------------------------------------ passes 8-9

bool unreachableCode(TacFunction& fn, OptStats& st) {
    bool changed = false, reachable = true;
    for (auto& ins : fn.code) {
        if (ins.op == Op::Nop) continue;
        if (ins.op == Op::Label) { reachable = true; continue; }
        if (!reachable) {
            ins.op = Op::Nop;
            st.unreachableRemoved++;
            changed = true;
            continue;
        }
        if (ins.op == Op::Goto || ins.op == Op::Ret) reachable = false;
    }
    return changed;
}

bool cleanJumps(TacFunction& fn, OptStats& st) {
    bool changed = false;
    auto& code = fn.code;

    auto isBranch = [](Op op) { return op == Op::Goto || op == Op::IfFalse || op == Op::IfTrue; };

    // Jump threading: a jump to a label whose first instruction is "goto M"
    // can jump straight to M.   ifFalse t goto L5 ... L5: goto L2
    //                       ->  ifFalse t goto L2
    std::map<std::string, size_t> where;
    for (size_t i = 0; i < code.size(); i++)
        if (code[i].op == Op::Label) where[code[i].label] = i;
    for (auto& ins : code) {
        if (!isBranch(ins.op)) continue;
        size_t j = where[ins.label] + 1;
        while (j < code.size() && (code[j].op == Op::Label || code[j].op == Op::Nop)) j++;
        if (j < code.size() && code[j].op == Op::Goto && code[j].label != ins.label) {
            ins.label = code[j].label;
            st.jumpsRemoved++;
            changed = true;
        }
    }

    // "goto L" when L is among the labels that directly follow it
    for (size_t i = 0; i < code.size(); i++) {
        if (code[i].op != Op::Goto) continue;
        for (size_t j = i + 1; j < code.size(); j++) {
            if (code[j].op == Op::Nop) continue;
            if (code[j].op != Op::Label) break;
            if (code[j].label == code[i].label) {
                code[i].op = Op::Nop;
                st.jumpsRemoved++;
                changed = true;
                break;
            }
        }
    }

    // labels nobody jumps to
    std::set<std::string> used;
    for (auto& ins : code)
        if (isBranch(ins.op)) used.insert(ins.label);
    for (auto& ins : code) {
        if (ins.op == Op::Label && !used.count(ins.label)) {
            ins.op = Op::Nop;
            st.jumpsRemoved++;
            changed = true;
        }
    }
    return changed;
}

void removeNops(TacFunction& fn) {
    std::vector<Instr> kept;
    for (auto& ins : fn.code)
        if (ins.op != Op::Nop) kept.push_back(ins);
    fn.code.swap(kept);
}

}  // namespace

// ============================================================ driver

OptStats optimize(TacProgram& prog) {
    OptStats st;
    for (auto& fn : prog.functions) {
        st.instrBefore += (int)fn.code.size();
        // Run all passes until a full round changes nothing. One pass often
        // creates work for another (folding makes a branch constant, which
        // makes code unreachable, which makes a variable dead, ...).
        for (int round = 0; round < 50; round++) {
            bool changed = false;
            changed |= localPropagation(fn, st);
            changed |= deadCode(fn, st);
            changed |= coalesceTemps(fn, st);
            changed |= unreachableCode(fn, st);
            changed |= cleanJumps(fn, st);
            removeNops(fn);
            if (!changed) break;
        }
        st.instrAfter += (int)fn.code.size();
    }
    return st;
}

void OptStats::print(std::ostream& out) const {
    out << "Optimization summary\n"
        << "  constant folding        : " << constantsFolded << "\n"
        << "  constant propagation    : " << constantsPropagated << "\n"
        << "  algebraic simplification: " << algebraicSimplified << "\n"
        << "  copy propagation        : " << copiesPropagated << "\n"
        << "  constant branches       : " << branchesResolved << "\n"
        << "  dead code removed       : " << deadRemoved << "\n"
        << "  temporaries coalesced   : " << tempsCoalesced << "\n"
        << "  unreachable removed     : " << unreachableRemoved << "\n"
        << "  jumps/labels removed    : " << jumpsRemoved << "\n"
        << "  instructions            : " << instrBefore << " -> " << instrAfter << "\n";
}
