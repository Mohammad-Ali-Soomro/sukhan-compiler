// ============================================================================
//  irgen.cpp  -  Implementation of intermediate code generation.
// ============================================================================
#include "irgen.h"

// ============================================================ helpers

Operand IRGenerator::newTemp() { return Operand::temp("t" + std::to_string(++tempCount)); }

std::string IRGenerator::newLabel() { return "L" + std::to_string(++labelCount); }

int IRGenerator::internString(const std::string& s) {
    auto it = stringIndex.find(s);
    if (it != stringIndex.end()) return it->second;
    int idx = (int)program.strings.size();
    program.strings.push_back(s);
    stringIndex[s] = idx;
    return idx;
}

void IRGenerator::emitAssign(Operand dst, Operand a) {
    Instr i; i.op = Op::Assign; i.dst = dst; i.a = a; emit(i);
}
void IRGenerator::emitBin(Operand dst, const std::string& op, Operand a, Operand b) {
    Instr i; i.op = Op::Bin; i.opr = op; i.dst = dst; i.a = a; i.b = b; emit(i);
}
void IRGenerator::emitLabel(const std::string& l) {
    Instr i; i.op = Op::Label; i.label = l; emit(i);
}
void IRGenerator::emitGoto(const std::string& l) {
    Instr i; i.op = Op::Goto; i.label = l; emit(i);
}
void IRGenerator::emitIfFalse(Operand c, const std::string& l) {
    Instr i; i.op = Op::IfFalse; i.a = c; i.label = l; emit(i);
}
void IRGenerator::emitIfTrue(Operand c, const std::string& l) {
    Instr i; i.op = Op::IfTrue; i.a = c; i.label = l; emit(i);
}

// Records how a local variable or parameter is laid out in the frame.
void IRGenerator::addVar(Symbol* s) {
    VarSlot v;
    v.name = s->irName;
    if (s->kind == Symbol::Param && s->type.isArray) {
        v.kind = VarSlot::Pointer;  // array parameters are passed by address
    } else if (s->type.isArray) {
        v.kind = VarSlot::Aggregate;
        v.slots = s->type.size;
    } else if (s->type.kind == Type::Class) {
        v.kind = VarSlot::Aggregate;
        v.slots = (int)sema.classes.at(s->type.cls)->fields.size();
    }
    fn->vars.push_back(v);
}

// ============================================================ program

TacProgram IRGenerator::generate(Program* prog) {
    for (auto* c : prog->classes) {
        ClassInfo* owner = sema.classes.at(c->name);
        for (auto* m : c->methods) genFunction(m, owner);
    }
    for (auto* f : prog->funcs) genFunction(f, nullptr);
    return program;
}

void IRGenerator::genFunction(FuncDecl* f, ClassInfo* owner) {
    program.functions.emplace_back();
    fn = &program.functions.back();
    fn->name = f->info->irName;
    fn->sourceName = owner ? owner->name + "::" + f->name : f->name;
    fn->returnsValue = f->ret.kind != Type::Void;
    tempCount = 0;

    if (owner) {
        // hidden first parameter: the address of the object
        fn->params.push_back("this");
        fn->vars.push_back({"this", VarSlot::Pointer, 1});
    }

    for (Symbol* p : f->paramSyms) {
        fn->params.push_back(p->irName);
        addVar(p);
    }

    for (auto* s : f->body->stmts) genStmt(s);

    // Make sure every path ends with a return (falling off the end of main
    // returns 0, as in C++). Unreachable copies are removed by the optimizer.
    if (fn->code.empty() || fn->code.back().op != Op::Ret) {
        Instr r;
        r.op = Op::Ret;
        if (fn->returnsValue) r.a = Operand::constant(0);
        emit(r);
    }
    fn = nullptr;
}

// ============================================================ lvalues

IRGenerator::LValue IRGenerator::genLValue(Expr* e) {
    LValue lv;
    if (auto* v = dynamic_cast<VarRef*>(e)) {
        if (v->sym->kind == Symbol::Field) {
            // a field used inside a method: this[fieldIndex]
            lv.isElement = true;
            lv.base = "this";
            lv.index = Operand::constant(v->sym->fieldIndex);
        } else {
            lv.var = Operand::var(v->sym->irName);
        }
    } else if (auto* ix = dynamic_cast<IndexExpr*>(e)) {
        lv.isElement = true;
        lv.base = ix->sym->irName;
        lv.index = genExpr(ix->index);
    } else if (auto* m = dynamic_cast<MemberExpr*>(e)) {
        lv.isElement = true;
        lv.base = m->objSym->irName;
        lv.index = Operand::constant(m->fieldIndex);
    }
    return lv;
}

Operand IRGenerator::load(const LValue& lv) {
    if (!lv.isElement) return lv.var;
    Operand t = newTemp();
    Instr i; i.op = Op::Load; i.dst = t; i.base = lv.base; i.a = lv.index; emit(i);
    return t;
}

void IRGenerator::store(const LValue& lv, Operand value) {
    if (!lv.isElement) {
        emitAssign(lv.var, value);
        return;
    }
    Instr i; i.op = Op::Store; i.base = lv.base; i.a = lv.index; i.b = value; emit(i);
}

// ============================================================ statements

void IRGenerator::genStmt(Stmt* s) {
    if (!s) return;

    if (auto* b = dynamic_cast<BlockStmt*>(s)) {
        for (auto* st : b->stmts) genStmt(st);

    } else if (auto* d = dynamic_cast<VarDeclStmt*>(s)) {
        addVar(d->sym);
        // Variables without an initializer start at 0: the whole stack frame
        // is zeroed on function entry (see codegen.cpp).
        if (d->init) emitAssign(Operand::var(d->sym->irName), genExpr(d->init));

    } else if (auto* a = dynamic_cast<AssignStmt*>(s)) {
        LValue lv = genLValue(a->target);
        if (a->op == "=") {
            store(lv, genExpr(a->value));
        } else {
            // x op= e   ->   t = x op e ; x = t
            // For a[i] op= e the index is computed only once (it is stored
            // in lv.index), so side effects in i would not run twice.
            Operand cur = load(lv);
            Operand rhs = genExpr(a->value);
            Operand t = newTemp();
            emitBin(t, a->op.substr(0, 1), cur, rhs);
            store(lv, t);
        }

    } else if (auto* e = dynamic_cast<ExprStmt*>(s)) {
        genCall(static_cast<CallExpr*>(e->expr), false);

    } else if (auto* i = dynamic_cast<IfStmt*>(s)) {
        //     ifFalse cond goto Lelse
        //     <then>
        //     goto Lend
        // Lelse:
        //     <else>
        // Lend:
        Operand c = genExpr(i->cond);
        std::string lElse = newLabel();
        if (i->elseS) {
            std::string lEnd = newLabel();
            emitIfFalse(c, lElse);
            genStmt(i->thenS);
            emitGoto(lEnd);
            emitLabel(lElse);
            genStmt(i->elseS);
            emitLabel(lEnd);
        } else {
            emitIfFalse(c, lElse);
            genStmt(i->thenS);
            emitLabel(lElse);
        }

    } else if (auto* w = dynamic_cast<WhileStmt*>(s)) {
        // Lstart:
        //     ifFalse cond goto Lend
        //     <body>
        //     goto Lstart
        // Lend:
        std::string lStart = newLabel(), lEnd = newLabel();
        emitLabel(lStart);
        emitIfFalse(genExpr(w->cond), lEnd);
        loops.push_back({lEnd, lStart});
        genStmt(w->body);
        loops.pop_back();
        emitGoto(lStart);
        emitLabel(lEnd);

    } else if (auto* f = dynamic_cast<ForStmt*>(s)) {
        //     <init>
        // Lstart:
        //     ifFalse cond goto Lend
        //     <body>
        // Lstep:                       (continue jumps here)
        //     <step>
        //     goto Lstart
        // Lend:
        genStmt(f->init);
        std::string lStart = newLabel(), lStep = newLabel(), lEnd = newLabel();
        emitLabel(lStart);
        if (f->cond) emitIfFalse(genExpr(f->cond), lEnd);
        loops.push_back({lEnd, lStep});
        genStmt(f->body);
        loops.pop_back();
        emitLabel(lStep);
        genStmt(f->step);
        emitGoto(lStart);
        emitLabel(lEnd);

    } else if (auto* r = dynamic_cast<ReturnStmt*>(s)) {
        Instr i;
        i.op = Op::Ret;
        if (r->value) i.a = genExpr(r->value);
        emit(i);

    } else if (dynamic_cast<BreakStmt*>(s)) {
        emitGoto(loops.back().first);

    } else if (dynamic_cast<ContinueStmt*>(s)) {
        emitGoto(loops.back().second);

    } else if (auto* c = dynamic_cast<CoutStmt*>(s)) {
        for (auto* item : c->items) {
            Instr i;
            if (auto* str = dynamic_cast<StrLit*>(item)) {
                i.op = Op::PrintStr;
                i.strIndex = internString(str->value);
            } else {
                i.op = Op::Print;
                i.a = genExpr(item);
            }
            emit(i);
        }

    } else if (auto* c = dynamic_cast<CinStmt*>(s)) {
        for (auto* t : c->targets) {
            LValue lv = genLValue(t);
            Instr i;
            i.op = Op::Read;
            if (!lv.isElement) {
                i.dst = lv.var;
                emit(i);
            } else {
                // read into a temporary, then store into the element
                i.dst = newTemp();
                emit(i);
                store(lv, i.dst);
            }
        }
    }
}

// ============================================================ expressions

Operand IRGenerator::genExpr(Expr* e) {
    if (auto* n = dynamic_cast<IntLit*>(e)) return Operand::constant(n->value);
    if (auto* n = dynamic_cast<BoolLit*>(e)) return Operand::constant(n->value ? 1 : 0);

    if (dynamic_cast<VarRef*>(e) || dynamic_cast<IndexExpr*>(e) || dynamic_cast<MemberExpr*>(e))
        return load(genLValue(e));

    if (auto* c = dynamic_cast<CallExpr*>(e)) return genCall(c, true);

    if (auto* u = dynamic_cast<UnaryExpr*>(e)) {
        Operand a = genExpr(u->operand);
        Operand t = newTemp();
        Instr i; i.op = Op::Un; i.opr = u->op; i.dst = t; i.a = a; emit(i);
        return t;
    }

    auto* b = static_cast<BinaryExpr*>(e);

    if (b->op == "&&" || b->op == "||") {
        // Short-circuit evaluation. For "a && b":
        //     t = 0
        //     ifFalse a goto Lend
        //     ifFalse b goto Lend
        //     t = 1
        // Lend:
        // "a || b" is the mirror image with "if ... goto" and t = 1 / t = 0.
        bool isAnd = b->op == "&&";
        Operand t = newTemp();
        std::string lEnd = newLabel();
        emitAssign(t, Operand::constant(isAnd ? 0 : 1));
        Operand l = genExpr(b->left);
        isAnd ? emitIfFalse(l, lEnd) : emitIfTrue(l, lEnd);
        Operand r = genExpr(b->right);
        isAnd ? emitIfFalse(r, lEnd) : emitIfTrue(r, lEnd);
        emitAssign(t, Operand::constant(isAnd ? 1 : 0));
        emitLabel(lEnd);
        return t;
    }

    Operand l = genExpr(b->left);
    Operand r = genExpr(b->right);
    Operand t = newTemp();
    emitBin(t, b->op, l, r);
    return t;
}

// The address of an array variable, used when passing it as an argument.
Operand IRGenerator::genAddress(VarRef* v) {
    const VarSlot* slot = fn->findVar(v->sym->irName);
    if (slot && slot->kind == VarSlot::Pointer)
        return Operand::var(v->sym->irName);  // already holds an address
    Operand t = newTemp();
    Instr i; i.op = Op::Addr; i.dst = t; i.base = v->sym->irName; emit(i);
    return t;
}

Operand IRGenerator::genCall(CallExpr* c, bool wantResult) {
    // Evaluate every argument first, then emit the params together. This way
    // a nested call inside an argument cannot interleave its own params.
    std::vector<Operand> args;

    if (c->fn->owner) {
        if (c->implicitThis) {
            args.push_back(Operand::var("this"));
        } else {
            Operand t = newTemp();
            Instr i; i.op = Op::Addr; i.dst = t; i.base = c->objSym->irName; emit(i);
            args.push_back(t);
        }
    }
    for (auto* a : c->args) {
        if (a->type.isArray) args.push_back(genAddress(static_cast<VarRef*>(a)));
        else args.push_back(genExpr(a));
    }

    for (auto& a : args) {
        Instr p; p.op = Op::Param; p.a = a; emit(p);
    }

    Instr call;
    call.op = Op::Call;
    call.label = c->fn->irName;
    call.nargs = (int)args.size();
    if (wantResult && c->fn->ret.kind != Type::Void) call.dst = newTemp();
    emit(call);
    return call.dst;
}
