// ============================================================================
//  ast.cpp  -  Pretty-printer for the AST (the --ast flag).
//
//  Output is an indented tree, one node per line, for example:
//      FuncDecl main -> int
//        Block
//          VarDecl int x
//            IntLit 5
// ============================================================================
#include "ast.h"

namespace {

// Writes one line at the given depth (two spaces per level).
void line(std::ostream& out, int depth, const std::string& text) {
    out << std::string(depth * 2, ' ') << text << "\n";
}

void printExpr(const Expr* e, std::ostream& out, int d);
void printStmt(const Stmt* s, std::ostream& out, int d);

void printExpr(const Expr* e, std::ostream& out, int d) {
    if (!e) { line(out, d, "<none>"); return; }

    if (auto* n = dynamic_cast<const IntLit*>(e)) {
        line(out, d, "IntLit " + std::to_string(n->value));
    } else if (auto* n = dynamic_cast<const BoolLit*>(e)) {
        line(out, d, std::string("BoolLit ") + (n->value ? "true" : "false"));
    } else if (auto* n = dynamic_cast<const StrLit*>(e)) {
        line(out, d, "StrLit \"" + n->value + "\"");
    } else if (auto* n = dynamic_cast<const VarRef*>(e)) {
        line(out, d, "Var " + n->name);
    } else if (auto* n = dynamic_cast<const IndexExpr*>(e)) {
        line(out, d, "Index " + n->name);
        printExpr(n->index, out, d + 1);
    } else if (auto* n = dynamic_cast<const MemberExpr*>(e)) {
        line(out, d, "Member " + n->object + "." + n->field);
    } else if (auto* n = dynamic_cast<const CallExpr*>(e)) {
        std::string who = n->object.empty() ? n->name : n->object + "." + n->name;
        line(out, d, "Call " + who + " (" + std::to_string(n->args.size()) + " args)");
        for (auto* a : n->args) printExpr(a, out, d + 1);
    } else if (auto* n = dynamic_cast<const UnaryExpr*>(e)) {
        line(out, d, "Unary " + n->op);
        printExpr(n->operand, out, d + 1);
    } else if (auto* n = dynamic_cast<const BinaryExpr*>(e)) {
        line(out, d, "Binary " + n->op);
        printExpr(n->left, out, d + 1);
        printExpr(n->right, out, d + 1);
    }
}

void printStmt(const Stmt* s, std::ostream& out, int d) {
    if (!s) { line(out, d, "<empty>"); return; }

    if (auto* n = dynamic_cast<const BlockStmt*>(s)) {
        line(out, d, "Block");
        for (auto* st : n->stmts) printStmt(st, out, d + 1);
    } else if (auto* n = dynamic_cast<const VarDeclStmt*>(s)) {
        line(out, d, "VarDecl " + n->type.str() + " " + n->name);
        if (n->init) printExpr(n->init, out, d + 1);
    } else if (auto* n = dynamic_cast<const AssignStmt*>(s)) {
        line(out, d, "Assign " + n->op);
        printExpr(n->target, out, d + 1);
        printExpr(n->value, out, d + 1);
    } else if (auto* n = dynamic_cast<const ExprStmt*>(s)) {
        line(out, d, "ExprStmt");
        printExpr(n->expr, out, d + 1);
    } else if (auto* n = dynamic_cast<const IfStmt*>(s)) {
        line(out, d, "If");
        line(out, d + 1, "Cond:");
        printExpr(n->cond, out, d + 2);
        line(out, d + 1, "Then:");
        printStmt(n->thenS, out, d + 2);
        if (n->elseS) {
            line(out, d + 1, "Else:");
            printStmt(n->elseS, out, d + 2);
        }
    } else if (auto* n = dynamic_cast<const WhileStmt*>(s)) {
        line(out, d, "While");
        line(out, d + 1, "Cond:");
        printExpr(n->cond, out, d + 2);
        line(out, d + 1, "Body:");
        printStmt(n->body, out, d + 2);
    } else if (auto* n = dynamic_cast<const ForStmt*>(s)) {
        line(out, d, "For");
        line(out, d + 1, "Init:");
        printStmt(n->init, out, d + 2);
        line(out, d + 1, "Cond:");
        printExpr(n->cond, out, d + 2);
        line(out, d + 1, "Step:");
        printStmt(n->step, out, d + 2);
        line(out, d + 1, "Body:");
        printStmt(n->body, out, d + 2);
    } else if (auto* n = dynamic_cast<const ReturnStmt*>(s)) {
        line(out, d, "Return");
        if (n->value) printExpr(n->value, out, d + 1);
    } else if (dynamic_cast<const BreakStmt*>(s)) {
        line(out, d, "Break");
    } else if (dynamic_cast<const ContinueStmt*>(s)) {
        line(out, d, "Continue");
    } else if (auto* n = dynamic_cast<const CoutStmt*>(s)) {
        line(out, d, "Cout");
        for (auto* it : n->items) printExpr(it, out, d + 1);
    } else if (auto* n = dynamic_cast<const CinStmt*>(s)) {
        line(out, d, "Cin");
        for (auto* t : n->targets) printExpr(t, out, d + 1);
    }
}

void printFunc(const FuncDecl* f, std::ostream& out, int d, const std::string& label) {
    std::string params;
    for (size_t i = 0; i < f->params.size(); i++) {
        if (i) params += ", ";
        params += f->params[i].type.str() + " " + f->params[i].name;
    }
    line(out, d, label + " " + f->name + "(" + params + ") -> " + f->ret.str());
    printStmt(f->body, out, d + 1);
}

}  // namespace

void printAST(const Program* prog, std::ostream& out) {
    line(out, 0, "Program");
    for (auto* c : prog->classes) {
        line(out, 1, std::string(c->isStruct ? "Struct " : "Class ") + c->name);
        for (auto& f : c->fields)
            line(out, 2, "Field " + f.access + " " + f.type.str() + " " + f.name);
        for (auto* m : c->methods) printFunc(m, out, 2, "Method " + m->access);
    }
    for (auto* f : prog->funcs) printFunc(f, out, 1, "FuncDecl");
}
