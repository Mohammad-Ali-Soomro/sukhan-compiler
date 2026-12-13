// ============================================================================
//  semantic.cpp  -  Implementation of the semantic analyzer.
//
//  The analysis runs in three passes over the AST:
//    1. collectClasses   : record every class, its fields and method signatures
//    2. collectFunctions : record every global function signature
//    3. checkFunction    : walk each function body, resolve names, check types
//  Passes 1 and 2 let code call a function or use a class that is defined
//  later in the file.
//
//  Errors do not stop the analysis: each one is recorded and checking goes on
//  so the programmer sees as many problems as possible in one run. An
//  expression that already failed gets the type <error>, and later checks stay
//  silent about it to avoid a cascade of follow-up messages.
// ============================================================================
#include "semantic.h"

#include <iomanip>

namespace {
const int kMaxRegisterArgs = 6;  // x86-64 System V passes 6 integer args in registers
const int kMaxArraySize = 1000000;
}  // namespace

void SemanticAnalyzer::error(int line, const std::string& msg) {
    std::string where = line > 0 ? " at line " + std::to_string(line) : "";
    errors.push_back("semantic error" + where + ": " + msg);
}

// ============================================================ top level

bool SemanticAnalyzer::analyze(Program* prog) {
    collectClasses(prog);
    collectFunctions(prog);

    for (auto* c : prog->classes) {
        ClassInfo* info = classes[c->name];
        for (auto* m : c->methods)
            if (m->info) checkFunction(m, info);
    }
    for (auto* f : prog->funcs)
        if (f->info) checkFunction(f, nullptr);

    return errors.empty();
}

// Checks that a type can be used for a variable / parameter / field.
bool SemanticAnalyzer::validVarType(const Type& t, int line, const std::string& what) {
    if (t.kind == Type::Void) {
        error(line, what + " cannot have type void");
        return false;
    }
    if (t.kind == Type::Class) {
        if (!classes.count(t.cls)) {
            error(line, "unknown type '" + t.cls + "'");
            return false;
        }
        if (t.isArray) {
            error(line, "arrays of objects are not supported");
            return false;
        }
    }
    if (t.isArray && t.size < 0) {
        error(line, "array size must be positive");
        return false;
    }
    return true;
}

// Builds the FuncInfo for a function or method and checks its signature.
static FuncInfo* makeSignature(SemanticAnalyzer* sa, FuncDecl* f, ClassInfo* owner,
                               std::vector<std::string>& errs) {
    auto err = [&](int line, const std::string& m) {
        errs.push_back("semantic error at line " + std::to_string(line) + ": " + m);
    };

    auto* info = new FuncInfo();
    info->name = f->name;
    info->ret = f->ret;
    info->owner = owner;
    info->access = f->access;
    info->line = f->line;
    if (owner)
        info->irName = "sk_" + owner->name + "_" + f->name;
    else
        info->irName = (f->name == "main") ? "main" : "sk_" + f->name;

    if (f->ret.kind == Type::Class || f->ret.isArray)
        err(f->line, "function '" + f->name + "' may only return int, bool or void");

    for (auto& p : f->params) {
        if (p.type.kind == Type::Class)
            err(p.line, "parameter '" + p.name + "': objects cannot be passed as parameters");
        else if (p.type.kind == Type::Void)
            err(p.line, "parameter '" + p.name + "' cannot have type void");
        info->paramTypes.push_back(p.type);
        info->paramNames.push_back(p.name);
    }

    int regs = (int)f->params.size() + (owner ? 1 : 0);  // methods also receive 'this'
    if (regs > kMaxRegisterArgs)
        err(f->line, "'" + f->name + "' has too many parameters (limit is " +
                         std::to_string(owner ? kMaxRegisterArgs - 1 : kMaxRegisterArgs) + ")");
    (void)sa;
    return info;
}

void SemanticAnalyzer::collectClasses(Program* prog) {
    // First record all names, so a field or local can refer to any class.
    for (auto* c : prog->classes) {
        if (classes.count(c->name)) {
            error(c->line, "class '" + c->name + "' is already defined");
            continue;
        }
        auto* info = new ClassInfo();
        info->name = c->name;
        info->isStruct = c->isStruct;
        info->line = c->line;
        classes[c->name] = info;
    }

    for (auto* c : prog->classes) {
        ClassInfo* info = classes[c->name];
        if (info->line != c->line) continue;  // duplicate class, already reported

        for (auto& f : c->fields) {
            if (!f.type.isScalar()) {
                error(f.line, "field '" + f.name + "' must be int or bool");
                continue;
            }
            if (info->findField(f.name)) {
                error(f.line, "field '" + f.name + "' is already declared in " + c->name);
                continue;
            }
            info->fields.push_back({f.name, f.type, f.access, (int)info->fields.size()});
        }
        if (info->fields.empty())
            error(c->line, "class '" + c->name + "' must have at least one field");

        for (auto* m : c->methods) {
            if (info->methods.count(m->name)) {
                error(m->line, "method '" + m->name + "' is already declared in " + c->name);
                continue;
            }
            if (info->findField(m->name)) {
                error(m->line, "'" + m->name + "' is both a field and a method of " + c->name);
                continue;
            }
            m->info = makeSignature(this, m, info, errors);
            info->methods[m->name] = m->info;
        }
    }
}

void SemanticAnalyzer::collectFunctions(Program* prog) {
    for (auto* f : prog->funcs) {
        if (funcs.count(f->name)) {
            error(f->line, "function '" + f->name + "' is already defined");
            continue;
        }
        f->info = makeSignature(this, f, nullptr, errors);
        funcs[f->name] = f->info;
    }

    auto it = funcs.find("main");
    if (it == funcs.end()) {
        error(0, "program has no main() function");
    } else {
        if (it->second->ret.kind != Type::Int || it->second->ret.isArray)
            error(it->second->line, "main() must return int");
        if (!it->second->paramTypes.empty())
            error(it->second->line, "main() must not take parameters");
    }
}

// ============================================================ scopes

std::string SemanticAnalyzer::scopeName() const {
    std::string fn = curFunc ? curFunc->name : "?";
    if (curClass) fn = curClass->name + "::" + fn;
    // depth 1 = parameters/function body; deeper numbers are nested blocks
    int depth = (int)scopes.size() - (curClass ? 1 : 0);
    return fn + (depth > 1 ? " (block " + std::to_string(depth - 1) + ")" : "");
}

Symbol* SemanticAnalyzer::declare(const std::string& name, const Type& t, Symbol::Kind kind,
                                  int line) {
    auto& top = scopes.back();
    auto found = top.find(name);
    if (found != top.end() && found->second->kind != Symbol::Field) {
        error(line, "'" + name + "' is already declared in this scope (line " +
                        std::to_string(found->second->line) + ")");
        return found->second;
    }

    auto* s = new Symbol();
    s->kind = kind;
    s->name = name;
    s->type = t;
    s->line = line;
    // Give shadowed names a unique IR name: x, x.1, x.2 ...
    int n = nameUses[name]++;
    s->irName = n == 0 ? name : name + "." + std::to_string(n);
    top[name] = s;

    rows.push_back({scopeName(), name, kind == Symbol::Param ? "param" : "local", t.str(),
                    s->irName, line});
    return s;
}

Symbol* SemanticAnalyzer::lookup(const std::string& name) {
    for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
        auto f = it->find(name);
        if (f != it->end()) return f->second;
    }
    return nullptr;
}

// ============================================================ functions

void SemanticAnalyzer::checkFunction(FuncDecl* f, ClassInfo* owner) {
    curFunc = f->info;
    curClass = owner;
    loopDepth = 0;
    nameUses.clear();
    scopes.clear();

    if (owner) {
        // Outermost scope of a method: the fields of its class.
        pushScope();
        for (auto& fld : owner->fields) {
            auto* s = new Symbol();
            s->kind = Symbol::Field;
            s->name = fld.name;
            s->irName = fld.name;
            s->type = fld.type;
            s->fieldIndex = fld.index;
            s->line = owner->line;
            scopes.back()[fld.name] = s;
        }
        nameUses["this"] = 1;  // "this" is the hidden first parameter
    }

    // Parameters and the function body share one scope, as in C++.
    pushScope();
    for (auto& p : f->params) {
        if (p.type.kind == Type::Void || p.type.kind == Type::Class) continue;  // reported
        f->paramSyms.push_back(declare(p.name, p.type, Symbol::Param, p.line));
    }
    for (auto* s : f->body->stmts) checkStmt(s);
    popScope();
    if (owner) popScope();

    curFunc = nullptr;
    curClass = nullptr;
}

// ============================================================ statements

static bool isCondition(const Type& t) {
    return t.isError() || t.isScalar();  // int or bool, like C++
}

void SemanticAnalyzer::checkStmt(Stmt* s) {
    if (!s) return;

    if (auto* b = dynamic_cast<BlockStmt*>(s)) {
        pushScope();
        for (auto* st : b->stmts) checkStmt(st);
        popScope();

    } else if (auto* d = dynamic_cast<VarDeclStmt*>(s)) {
        if (!validVarType(d->type, d->line, "variable '" + d->name + "'")) return;
        if (d->type.isArray && d->type.size > kMaxArraySize)
            error(d->line, "array '" + d->name + "' is too large");
        if (d->init) {
            Type t = checkExpr(d->init);  // checked before declaring: "int x = x;" is an error
            if (!d->type.isScalar())
                error(d->line, "only int and bool variables can have an initializer");
            else if (!t.isError() && !t.sameAs(d->type))
                error(d->line, "cannot initialize '" + d->name + "' of type " + d->type.str() +
                                   " with a value of type " + t.str());
        }
        d->sym = declare(d->name, d->type, Symbol::Local, d->line);

    } else if (auto* a = dynamic_cast<AssignStmt*>(s)) {
        Type tt = checkExpr(a->target);
        Type vt = checkExpr(a->value);
        if (tt.isError() || vt.isError()) return;
        if (!tt.isScalar()) {
            error(a->line, "cannot assign to a whole array or object");
        } else if (a->op == "=") {
            if (!tt.sameAs(vt))
                error(a->line, "cannot assign a value of type " + vt.str() + " to " + tt.str());
        } else if (tt.kind != Type::Int || !vt.sameAs(Type(Type::Int))) {
            error(a->line, "operator " + a->op + " needs int operands");
        }

    } else if (auto* e = dynamic_cast<ExprStmt*>(s)) {
        checkExpr(e->expr);

    } else if (auto* i = dynamic_cast<IfStmt*>(s)) {
        if (!isCondition(checkExpr(i->cond)))
            error(i->line, "if condition must be bool or int");
        checkStmt(i->thenS);
        checkStmt(i->elseS);

    } else if (auto* w = dynamic_cast<WhileStmt*>(s)) {
        if (!isCondition(checkExpr(w->cond)))
            error(w->line, "while condition must be bool or int");
        loopDepth++;
        checkStmt(w->body);
        loopDepth--;

    } else if (auto* f = dynamic_cast<ForStmt*>(s)) {
        pushScope();  // a variable declared in the init part belongs to the loop
        checkStmt(f->init);
        if (f->cond && !isCondition(checkExpr(f->cond)))
            error(f->line, "for condition must be bool or int");
        checkStmt(f->step);
        loopDepth++;
        checkStmt(f->body);
        loopDepth--;
        popScope();

    } else if (auto* r = dynamic_cast<ReturnStmt*>(s)) {
        const Type& want = curFunc->ret;
        if (want.kind == Type::Void) {
            if (r->value) {
                checkExpr(r->value);
                error(r->line, "void function '" + curFunc->name + "' cannot return a value");
            }
        } else if (!r->value) {
            error(r->line, "function '" + curFunc->name + "' must return a " + want.str());
        } else {
            Type got = checkExpr(r->value);
            if (!got.isError() && !got.sameAs(want))
                error(r->line, "returning " + got.str() + " from a function that returns " +
                                   want.str());
        }

    } else if (dynamic_cast<BreakStmt*>(s)) {
        if (loopDepth == 0) error(s->line, "'break' outside of a loop");

    } else if (dynamic_cast<ContinueStmt*>(s)) {
        if (loopDepth == 0) error(s->line, "'continue' outside of a loop");

    } else if (auto* c = dynamic_cast<CoutStmt*>(s)) {
        for (auto* item : c->items) {
            if (dynamic_cast<StrLit*>(item)) continue;
            Type t = checkExpr(item);
            if (!t.isError() && !t.isScalar())
                error(c->line, "cout can only print int, bool and string literals");
        }

    } else if (auto* c = dynamic_cast<CinStmt*>(s)) {
        for (auto* t : c->targets) {
            Type ty = checkExpr(t);
            if (!ty.isError() && !(ty.isScalar() && ty.kind == Type::Int))
                error(c->line, "cin can only read into int variables");
        }
    }
}

// ============================================================ expressions

Type SemanticAnalyzer::checkExpr(Expr* e) {
    Type result(Type::Error);

    if (dynamic_cast<IntLit*>(e)) {
        result = Type(Type::Int);

    } else if (dynamic_cast<BoolLit*>(e)) {
        result = Type(Type::Bool);

    } else if (dynamic_cast<StrLit*>(e)) {
        error(e->line, "string literals can only be used with cout");

    } else if (auto* v = dynamic_cast<VarRef*>(e)) {
        v->sym = lookup(v->name);
        if (!v->sym) error(v->line, "undeclared identifier '" + v->name + "'");
        else result = v->sym->type;

    } else if (auto* ix = dynamic_cast<IndexExpr*>(e)) {
        ix->sym = lookup(ix->name);
        Type it = checkExpr(ix->index);
        if (!ix->sym) {
            error(ix->line, "undeclared identifier '" + ix->name + "'");
        } else if (!ix->sym->type.isArray) {
            error(ix->line, "'" + ix->name + "' is not an array");
        } else {
            if (!it.isError() && !it.sameAs(Type(Type::Int)))
                error(ix->line, "array index must be an int");
            result = ix->sym->type.element();
        }

    } else if (auto* m = dynamic_cast<MemberExpr*>(e)) {
        m->objSym = lookup(m->object);
        if (!m->objSym) {
            error(m->line, "undeclared identifier '" + m->object + "'");
        } else if (m->objSym->type.kind != Type::Class || m->objSym->type.isArray) {
            error(m->line, "'" + m->object + "' is not an object");
        } else {
            ClassInfo* ci = classes[m->objSym->type.cls];
            const ClassInfo::Field* f = ci->findField(m->field);
            if (!f) {
                error(m->line, ci->name + " has no field named '" + m->field + "'");
            } else {
                if (f->access == "private" && curClass != ci)
                    error(m->line, "'" + m->field + "' is a private member of " + ci->name);
                m->fieldIndex = f->index;
                result = f->type;
            }
        }

    } else if (auto* c = dynamic_cast<CallExpr*>(e)) {
        result = checkCall(c);

    } else if (auto* u = dynamic_cast<UnaryExpr*>(e)) {
        Type t = checkExpr(u->operand);
        if (!t.isError()) {
            if (u->op == "-") {
                if (t.sameAs(Type(Type::Int))) result = Type(Type::Int);
                else error(u->line, "unary '-' needs an int operand");
            } else {  // "!"
                if (t.isScalar()) result = Type(Type::Bool);
                else error(u->line, "'!' needs a bool or int operand");
            }
        }

    } else if (auto* b = dynamic_cast<BinaryExpr*>(e)) {
        Type l = checkExpr(b->left);
        Type r = checkExpr(b->right);
        if (!l.isError() && !r.isError()) {
            const std::string& op = b->op;
            Type I(Type::Int);
            if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") {
                if (l.sameAs(I) && r.sameAs(I)) result = I;
                else error(b->line, "operator '" + op + "' needs int operands, got " +
                                        l.str() + " and " + r.str());
            } else if (op == "<" || op == "<=" || op == ">" || op == ">=") {
                if (l.sameAs(I) && r.sameAs(I)) result = Type(Type::Bool);
                else error(b->line, "operator '" + op + "' needs int operands, got " +
                                        l.str() + " and " + r.str());
            } else if (op == "==" || op == "!=") {
                if (l.isScalar() && l.sameAs(r)) result = Type(Type::Bool);
                else error(b->line, "cannot compare " + l.str() + " with " + r.str());
            } else {  // && ||
                if (l.isScalar() && r.isScalar()) result = Type(Type::Bool);
                else error(b->line, "operator '" + op + "' needs bool or int operands");
            }
        }
    }

    e->type = result;
    return result;
}

Type SemanticAnalyzer::checkCall(CallExpr* c) {
    FuncInfo* fn = nullptr;

    if (!c->object.empty()) {
        // object.method(...)
        c->objSym = lookup(c->object);
        if (!c->objSym) {
            error(c->line, "undeclared identifier '" + c->object + "'");
        } else if (c->objSym->type.kind != Type::Class || c->objSym->type.isArray) {
            error(c->line, "'" + c->object + "' is not an object");
        } else {
            ClassInfo* ci = classes[c->objSym->type.cls];
            fn = ci->findMethod(c->name);
            if (!fn) error(c->line, ci->name + " has no method named '" + c->name + "'");
            else if (fn->access == "private" && curClass != ci)
                error(c->line, "'" + c->name + "' is a private method of " + ci->name);
        }
    } else if (curClass && curClass->findMethod(c->name)) {
        // method(...) called from inside another method of the same class
        fn = curClass->findMethod(c->name);
        c->implicitThis = true;
    } else {
        auto it = funcs.find(c->name);
        if (it == funcs.end()) error(c->line, "undeclared function '" + c->name + "'");
        else fn = it->second;
    }

    // Check the arguments even when the callee is unknown, to resolve their names.
    std::vector<Type> argTypes;
    for (auto* a : c->args) argTypes.push_back(checkExpr(a));
    if (!fn) return Type(Type::Error);
    c->fn = fn;

    if (argTypes.size() != fn->paramTypes.size()) {
        error(c->line, "'" + c->name + "' expects " + std::to_string(fn->paramTypes.size()) +
                           " argument(s) but got " + std::to_string(argTypes.size()));
    } else {
        for (size_t i = 0; i < argTypes.size(); i++) {
            if (argTypes[i].isError()) continue;
            if (!argTypes[i].sameAs(fn->paramTypes[i]))
                error(c->line, "argument " + std::to_string(i + 1) + " of '" + c->name +
                                   "' should be " + fn->paramTypes[i].str() + ", got " +
                                   argTypes[i].str());
        }
    }
    return fn->ret;
}

// ============================================================ listing

void SemanticAnalyzer::printSymbolTable(std::ostream& out) const {
    out << "== Classes ==\n";
    if (classes.empty()) out << "  (none)\n";
    for (auto& [name, ci] : classes) {
        out << "  " << (ci->isStruct ? "struct " : "class ") << name << "  (size "
            << ci->fields.size() * 8 << " bytes)\n";
        for (auto& f : ci->fields)
            out << "    field   " << std::left << std::setw(8) << f.access << std::setw(6)
                << f.type.str() << " " << f.name << "   [offset " << f.index * 8 << "]\n";
        for (auto& [mname, m] : ci->methods) {
            out << "    method  " << std::left << std::setw(8) << m->access << m->ret.str()
                << " " << mname << "(";
            for (size_t i = 0; i < m->paramTypes.size(); i++)
                out << (i ? ", " : "") << m->paramTypes[i].str();
            out << ")   -> " << m->irName << "\n";
        }
    }

    out << "\n== Functions ==\n";
    for (auto& [name, f] : funcs) {
        out << "  " << f->ret.str() << " " << name << "(";
        for (size_t i = 0; i < f->paramTypes.size(); i++)
            out << (i ? ", " : "") << f->paramTypes[i].str() << " " << f->paramNames[i];
        out << ")   -> " << f->irName << "\n";
    }

    out << "\n== Variables ==\n";
    out << "  " << std::left << std::setw(26) << "Scope" << std::setw(10) << "Name"
        << std::setw(7) << "Kind" << std::setw(10) << "Type" << std::setw(10) << "IR name"
        << "Line\n";
    for (auto& r : rows)
        out << "  " << std::left << std::setw(26) << r.scope << std::setw(10) << r.name
            << std::setw(7) << r.kind << std::setw(10) << r.type << std::setw(10) << r.irName
            << r.line << "\n";
}
