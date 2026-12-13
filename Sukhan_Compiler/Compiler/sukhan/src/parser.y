/* ===========================================================================
 *  parser.y  -  Syntax analyzer for Sukhan (Bison specification).
 *
 *  Bison turns this grammar into an LALR(1) parser (parser.cpp/parser.hpp).
 *  The parser calls yylex() for tokens and, every time it recognises a rule,
 *  runs the C++ action in braces. The actions build the AST defined in ast.h.
 *
 *  The full grammar in EBNF form is documented in docs/02_grammar.md.
 *
 *  Conflicts worth knowing about (all resolved, Bison reports none):
 *   - Dangling else: "if (a) if (b) x=1; else x=2;" binds the else to the
 *     nearest if, using the LOWER_THAN_ELSE precedence trick.
 *   - "Point p;" vs "p = 3;": both statements start with an identifier.
 *     After reading the first ID, the parser looks at the next token: another
 *     ID means the first one was a type name, anything else means it was a
 *     variable. One token of lookahead is enough, so LALR(1) handles it.
 *   - Operator precedence and associativity come from the %left / %right
 *     declarations below instead of extra grammar levels.
 * ===========================================================================*/

%{
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>
#include "ast.h"

int yylex();
void yyerror(const char* msg);
extern int yylineno;
extern char* yytext;

Program* parsedProgram = nullptr;   /* result of a successful parse */
int syntaxErrors = 0;

/* State used while parsing a class body. */
static ClassDecl* curClass = nullptr;
static std::string curAccess;

/* Small helper so every node gets the current line number. */
template <typename T> static T* at(T* node) { node->line = yylineno; return node; }
%}

/* Make AST types visible inside parser.hpp, which the lexer includes. */
%code requires {
#include "ast.h"
}

%define parse.error verbose

/* The value carried by each token / grammar symbol. */
%union {
    long long               ival;
    std::string*            sval;
    Type*                   type;
    Expr*                   expr;
    Stmt*                   stmt;
    BlockStmt*              block;
    FuncDecl*               func;
    ClassDecl*              cls;
    std::vector<Expr*>*     exprs;
    std::vector<Param>*     params;
}

/* ----------------------------------------------------------------- tokens */
/* The quoted aliases are what Bison prints in syntax error messages. */
%token INT "int" BOOL "bool" VOID "void" CLASS "class" STRUCT "struct"
%token PUBLIC "public" PRIVATE "private"
%token IF "if" ELSE "else" WHILE "while" FOR "for" RETURN "return"
%token BREAK "break" CONTINUE "continue"
%token TRUE_LIT "true" FALSE_LIT "false" COUT "cout" CIN "cin" ENDL "endl"
%token SHL "<<" SHR ">>" LE "<=" GE ">=" EQ "==" NE "!=" AND "&&" OR "||"
%token INC "++" DEC "--"
%token ADD_ASSIGN "+=" SUB_ASSIGN "-=" MUL_ASSIGN "*=" DIV_ASSIGN "/="
%token <ival> INT_LIT "integer literal"
%token <sval> STRING_LIT "string literal"
%token <sval> ID "identifier"

/* ------------------------------------------------ types of non-terminals */
%type <type>   type
%type <func>   func_def
%type <cls>    class_decl
%type <params> param_list params_opt
%type <block>  block stmt_list
%type <stmt>   stmt var_decl simple_stmt for_init for_step if_stmt
%type <stmt>   cout_stmt cin_stmt
%type <expr>   expr lvalue call cout_item expr_opt
%type <exprs>  args args_opt

/* ------------------------------------- precedence, lowest to highest */
%precedence LOWER_THAN_ELSE
%precedence ELSE
%left OR
%left AND
%left EQ NE
%left '<' '>' LE GE
%left '+' '-'
%left '*' '/' '%'
%precedence '!' UMINUS

%start program

%%

/* ====================================================== top level */

program
    : %empty                    { parsedProgram = new Program(); }
    | program class_decl        { parsedProgram->classes.push_back($2); }
    | program func_def          { parsedProgram->funcs.push_back($2); }
    ;

/* ====================================================== classes */

/* class members are private by default, struct members public, as in C++ */
class_decl
    : class_head '{' member_list '}' ';'   { $$ = curClass; curClass = nullptr; }
    ;

class_head
    : CLASS ID   { curClass = at(new ClassDecl()); curClass->name = *$2;
                   curClass->isStruct = false; curAccess = "private"; }
    | STRUCT ID  { curClass = at(new ClassDecl()); curClass->name = *$2;
                   curClass->isStruct = true;  curAccess = "public"; }
    ;

member_list
    : %empty
    | member_list member
    ;

member
    : PUBLIC ':'        { curAccess = "public"; }
    | PRIVATE ':'       { curAccess = "private"; }
    | type ID ';'       { curClass->fields.push_back({*$1, *$2, curAccess, yylineno}); }
    | func_def          { $1->access = curAccess; curClass->methods.push_back($1); }
    ;

/* ====================================================== functions */

func_def
    : type ID '(' params_opt ')' block
        { $$ = at(new FuncDecl()); $$->ret = *$1; $$->name = *$2;
          $$->params = *$4; $$->body = $6; }
    ;

params_opt
    : %empty            { $$ = new std::vector<Param>(); }
    | param_list        { $$ = $1; }
    ;

param_list
    : type ID                   { $$ = new std::vector<Param>();
                                  $$->push_back({*$1, *$2, yylineno}); }
    | type ID '[' ']'           { $$ = new std::vector<Param>();
                                  Type t = *$1; t.isArray = true;
                                  $$->push_back({t, *$2, yylineno}); }
    | param_list ',' type ID    { $$ = $1; $$->push_back({*$3, *$4, yylineno}); }
    | param_list ',' type ID '[' ']'
                                { $$ = $1; Type t = *$3; t.isArray = true;
                                  $$->push_back({t, *$4, yylineno}); }
    ;

type
    : INT       { $$ = new Type(Type::Int); }
    | BOOL      { $$ = new Type(Type::Bool); }
    | VOID      { $$ = new Type(Type::Void); }
    | ID        { $$ = new Type(Type::classType(*$1)); }   /* class / struct name */
    ;

/* ====================================================== statements */

block
    : '{' stmt_list '}'     { $$ = $2; }
    ;

stmt_list
    : %empty                { $$ = at(new BlockStmt()); }
    | stmt_list stmt        { $$ = $1; $$->stmts.push_back($2); }
    ;

stmt
    : var_decl ';'                  { $$ = $1; }
    | simple_stmt ';'               { $$ = $1; }
    | if_stmt                       { $$ = $1; }
    | WHILE '(' expr ')' stmt       { $$ = at(new WhileStmt($3, $5)); }
    | FOR '(' for_init ';' expr_opt ';' for_step ')' stmt
                                    { $$ = at(new ForStmt($3, $5, $7, $9)); }
    | RETURN ';'                    { $$ = at(new ReturnStmt(nullptr)); }
    | RETURN expr ';'               { $$ = at(new ReturnStmt($2)); }
    | BREAK ';'                     { $$ = at(new BreakStmt()); }
    | CONTINUE ';'                  { $$ = at(new ContinueStmt()); }
    | block                         { $$ = $1; }
    | cout_stmt ';'                 { $$ = $1; }
    | cin_stmt ';'                  { $$ = $1; }
    ;

var_decl
    : type ID                       { $$ = at(new VarDeclStmt(*$1, *$2, nullptr)); }
    | type ID '=' expr              { $$ = at(new VarDeclStmt(*$1, *$2, $4)); }
    | type ID '[' INT_LIT ']'       { Type t = *$1; t.isArray = true; t.size = (int)$4;
                                      $$ = at(new VarDeclStmt(t, *$2, nullptr)); }
    ;

/* Assignments, increments and calls. ++/-- are rewritten to += 1 / -= 1. */
simple_stmt
    : lvalue '=' expr               { $$ = at(new AssignStmt($1, "=",  $3)); }
    | lvalue ADD_ASSIGN expr        { $$ = at(new AssignStmt($1, "+=", $3)); }
    | lvalue SUB_ASSIGN expr        { $$ = at(new AssignStmt($1, "-=", $3)); }
    | lvalue MUL_ASSIGN expr        { $$ = at(new AssignStmt($1, "*=", $3)); }
    | lvalue DIV_ASSIGN expr        { $$ = at(new AssignStmt($1, "/=", $3)); }
    | lvalue INC                    { $$ = at(new AssignStmt($1, "+=", at(new IntLit(1)))); }
    | lvalue DEC                    { $$ = at(new AssignStmt($1, "-=", at(new IntLit(1)))); }
    | INC lvalue                    { $$ = at(new AssignStmt($2, "+=", at(new IntLit(1)))); }
    | DEC lvalue                    { $$ = at(new AssignStmt($2, "-=", at(new IntLit(1)))); }
    | call                          { $$ = at(new ExprStmt($1)); }
    ;

if_stmt
    : IF '(' expr ')' stmt %prec LOWER_THAN_ELSE   { $$ = at(new IfStmt($3, $5, nullptr)); }
    | IF '(' expr ')' stmt ELSE stmt               { $$ = at(new IfStmt($3, $5, $7)); }
    ;

for_init
    : %empty            { $$ = nullptr; }
    | var_decl          { $$ = $1; }
    | simple_stmt       { $$ = $1; }
    ;

for_step
    : %empty            { $$ = nullptr; }
    | simple_stmt       { $$ = $1; }
    ;

expr_opt
    : %empty            { $$ = nullptr; }
    | expr              { $$ = $1; }
    ;

/* cout << a << " text" << endl; */
cout_stmt
    : COUT SHL cout_item            { auto* s = at(new CoutStmt()); s->items.push_back($3); $$ = s; }
    | cout_stmt SHL cout_item       { static_cast<CoutStmt*>($1)->items.push_back($3); $$ = $1; }
    ;

cout_item
    : expr              { $$ = $1; }
    | STRING_LIT        { $$ = at(new StrLit(*$1)); }
    | ENDL              { $$ = at(new StrLit("\\n")); }
    ;

/* cin >> a >> b[i]; */
cin_stmt
    : CIN SHR lvalue                { auto* s = at(new CinStmt()); s->targets.push_back($3); $$ = s; }
    | cin_stmt SHR lvalue           { static_cast<CinStmt*>($1)->targets.push_back($3); $$ = $1; }
    ;

/* ====================================================== expressions */

lvalue
    : ID                    { $$ = at(new VarRef(*$1)); }
    | ID '[' expr ']'       { $$ = at(new IndexExpr(*$1, $3)); }
    | ID '.' ID             { $$ = at(new MemberExpr(*$1, *$3)); }
    ;

call
    : ID '(' args_opt ')'           { $$ = at(new CallExpr("", *$1, *$3)); }
    | ID '.' ID '(' args_opt ')'    { $$ = at(new CallExpr(*$1, *$3, *$5)); }
    ;

args_opt
    : %empty            { $$ = new std::vector<Expr*>(); }
    | args              { $$ = $1; }
    ;

args
    : expr              { $$ = new std::vector<Expr*>(); $$->push_back($1); }
    | args ',' expr     { $$ = $1; $$->push_back($3); }
    ;

expr
    : INT_LIT               { $$ = at(new IntLit($1)); }
    | TRUE_LIT              { $$ = at(new BoolLit(true)); }
    | FALSE_LIT             { $$ = at(new BoolLit(false)); }
    | lvalue                { $$ = $1; }
    | call                  { $$ = $1; }
    | '(' expr ')'          { $$ = $2; }
    | '-' expr %prec UMINUS { $$ = at(new UnaryExpr("-", $2)); }
    | '!' expr              { $$ = at(new UnaryExpr("!", $2)); }
    | expr '+' expr         { $$ = at(new BinaryExpr("+",  $1, $3)); }
    | expr '-' expr         { $$ = at(new BinaryExpr("-",  $1, $3)); }
    | expr '*' expr         { $$ = at(new BinaryExpr("*",  $1, $3)); }
    | expr '/' expr         { $$ = at(new BinaryExpr("/",  $1, $3)); }
    | expr '%' expr         { $$ = at(new BinaryExpr("%",  $1, $3)); }
    | expr '<' expr         { $$ = at(new BinaryExpr("<",  $1, $3)); }
    | expr '>' expr         { $$ = at(new BinaryExpr(">",  $1, $3)); }
    | expr LE expr          { $$ = at(new BinaryExpr("<=", $1, $3)); }
    | expr GE expr          { $$ = at(new BinaryExpr(">=", $1, $3)); }
    | expr EQ expr          { $$ = at(new BinaryExpr("==", $1, $3)); }
    | expr NE expr          { $$ = at(new BinaryExpr("!=", $1, $3)); }
    | expr AND expr         { $$ = at(new BinaryExpr("&&", $1, $3)); }
    | expr OR expr          { $$ = at(new BinaryExpr("||", $1, $3)); }
    ;

%%

void yyerror(const char* msg) {
    std::cerr << "syntax error at line " << yylineno << " near '" << yytext
              << "': " << msg << "\n";
    syntaxErrors++;
}
