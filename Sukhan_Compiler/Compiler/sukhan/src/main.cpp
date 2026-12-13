// ============================================================================
//  main.cpp  -  The sukhanc driver: runs the compiler phases in order.
//
//      source.skn
//         |  1. Lexical analysis      (lexer.l, Flex)      -> tokens
//         |  2. Syntax analysis       (parser.y, Bison)    -> AST
//         |  3. Semantic analysis     (semantic.cpp)       -> checked AST + symbols
//         |  4. Intermediate code     (irgen.cpp)          -> three-address code
//         |  5. Optimization          (optimizer.cpp)      -> smaller TAC
//         |  6. Code generation       (codegen.cpp)        -> x86-64 assembly (.s)
//         v  7. Assemble and link     (gcc)                -> native executable
//
//  Command-line flags print the output of any phase (see usage()).
// ============================================================================
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/wait.h>

#include "ast.h"
#include "codegen.h"
#include "irgen.h"
#include "optimizer.h"
#include "parser.hpp"
#include "semantic.h"

// Provided by the Flex / Bison generated code.
extern FILE* yyin;
extern int yylineno;
extern char* yytext;
extern int lexErrors;
extern int syntaxErrors;
extern Program* parsedProgram;
int yylex();
void yyrestart(FILE*);
const char* tokenName(int tok);

namespace {

struct Options {
    std::string input;
    std::string output;  // executable name
    bool tokens = false, ast = false, sem = false, tac = false, opt = false, asmOut = false;
    bool optimize = true;
    bool stopAtAsm = false;
    bool run = false;
};

void usage() {
    std::cout <<
        "sukhanc - compiler for the Sukhan language (x86-64 Linux)\n\n"
        "Usage: sukhanc <source.skn> [options]\n\n"
        "Phase output:\n"
        "  --tokens     print the token stream          (lexical analysis)\n"
        "  --ast        print the abstract syntax tree  (syntax analysis)\n"
        "  --sem        print the symbol table          (semantic analysis)\n"
        "  --tac        print three-address code        (intermediate code)\n"
        "  --opt        print optimized TAC + summary   (code optimization)\n"
        "  --asm        print x86-64 assembly           (code generation)\n"
        "  --all        print all of the above\n\n"
        "Build:\n"
        "  -o <file>    name of the executable (default: source name without .skn)\n"
        "  -O0          turn optimization off\n"
        "  -S           stop after writing the assembly file <output>.s\n"
        "  --run        run the program after building it\n"
        "  -h, --help   show this message\n";
}

void banner(const std::string& title) {
    std::cout << "\n==================== " << title << " ====================\n";
}

bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--tokens") o.tokens = true;
        else if (a == "--ast") o.ast = true;
        else if (a == "--sem") o.sem = true;
        else if (a == "--tac") o.tac = true;
        else if (a == "--opt") o.opt = true;
        else if (a == "--asm") o.asmOut = true;
        else if (a == "--all") o.tokens = o.ast = o.sem = o.tac = o.opt = o.asmOut = true;
        else if (a == "-O0") o.optimize = false;
        else if (a == "-S") o.stopAtAsm = true;
        else if (a == "--run") o.run = true;
        else if (a == "-o" && i + 1 < argc) o.output = argv[++i];
        else if (a == "-h" || a == "--help") { usage(); std::exit(0); }
        else if (!a.empty() && a[0] == '-') { std::cerr << "unknown option " << a << "\n"; return false; }
        else o.input = a;
    }
    if (o.input.empty()) { usage(); return false; }
    if (o.output.empty()) {
        o.output = o.input;
        size_t dot = o.output.rfind(".skn");
        if (dot != std::string::npos && dot == o.output.size() - 4) o.output.resize(dot);
        else o.output += ".out";
    }
    return true;
}

// Phase 1 on its own: list every token (only used for --tokens; the parser
// pulls tokens from the lexer itself in phase 2).
void dumpTokens(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "r");
    yyin = f;
    yyrestart(f);
    yylineno = 1;
    std::printf("%-6s %-16s %s\n", "LINE", "TOKEN", "LEXEME");
    int tok;
    while ((tok = yylex()) != 0)
        std::printf("%-6d %-16s %s\n", yylineno, tokenName(tok), yytext);
    std::fclose(f);
}

// Quotes a path for use in a shell command.
std::string shellQuote(const std::string& s) {
    std::string r = "'";
    for (char c : s) r += (c == '\'') ? std::string("'\\''") : std::string(1, c);
    return r + "'";
}

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, opt)) return 2;

    FILE* f = std::fopen(opt.input.c_str(), "r");
    if (!f) {
        std::cerr << "sukhanc: cannot open '" << opt.input << "'\n";
        return 2;
    }
    std::fclose(f);

    // ---- Phase 1: lexical analysis (token listing)
    if (opt.tokens) {
        banner("Phase 1: Lexical Analysis (tokens)");
        dumpTokens(opt.input);
        lexErrors = 0;  // errors are counted again during parsing
    }

    // ---- Phase 2: syntax analysis
    f = std::fopen(opt.input.c_str(), "r");
    yyin = f;
    yyrestart(f);
    yylineno = 1;
    int parseResult = yyparse();
    std::fclose(f);
    if (parseResult != 0 || syntaxErrors > 0 || lexErrors > 0) {
        std::cerr << "compilation failed: " << lexErrors << " lexical, " << syntaxErrors
                  << " syntax error(s)\n";
        return 1;
    }
    Program* prog = parsedProgram;
    if (opt.ast) {
        banner("Phase 2: Syntax Analysis (abstract syntax tree)");
        printAST(prog, std::cout);
    }

    // ---- Phase 3: semantic analysis
    SemanticAnalyzer sema;
    bool ok = sema.analyze(prog);
    if (opt.sem) {
        banner("Phase 3: Semantic Analysis (symbol table)");
        sema.printSymbolTable(std::cout);
    }
    if (!ok) {
        for (auto& e : sema.errors) std::cerr << e << "\n";
        std::cerr << "compilation failed: " << sema.errors.size() << " semantic error(s)\n";
        return 1;
    }

    // ---- Phase 4: intermediate code generation
    IRGenerator irgen(sema);
    TacProgram tac = irgen.generate(prog);
    if (opt.tac) {
        banner("Phase 4: Intermediate Code (three-address code)");
        tac.print(std::cout);
    }

    // ---- Phase 5: optimization
    if (opt.optimize) {
        OptStats stats = optimize(tac);
        if (opt.opt) {
            banner("Phase 5: Code Optimization (optimized TAC)");
            tac.print(std::cout);
            std::cout << "\n";
            stats.print(std::cout);
        }
    } else if (opt.opt) {
        banner("Phase 5: Code Optimization");
        std::cout << "(optimization disabled with -O0)\n";
    }

    // ---- Phase 6: x86-64 code generation
    std::ostringstream asmText;
    CodeGenerator cg;
    cg.generate(tac, asmText);
    if (opt.asmOut) {
        banner("Phase 6: Machine Code Generation (x86-64 assembly)");
        std::cout << asmText.str();
    }

    std::string asmPath = opt.output + ".s";
    std::ofstream(asmPath) << asmText.str();
    if (opt.stopAtAsm) {
        std::cerr << "wrote " << asmPath << "\n";
        return 0;
    }

    // ---- Phase 7: assemble and link with gcc (also links printf/scanf from libc)
    std::string cmd = "gcc -o " + shellQuote(opt.output) + " " + shellQuote(asmPath);
    if (std::system(cmd.c_str()) != 0) {
        std::cerr << "sukhanc: assembling/linking failed (is gcc installed?)\n";
        return 1;
    }
    std::cerr << "built " << opt.output << "\n";

    if (opt.run) {
        std::string exe = opt.output.find('/') == std::string::npos ? "./" + opt.output : opt.output;
        std::cout << std::flush;
        int status = std::system(shellQuote(exe).c_str());
        return WEXITSTATUS(status);
    }
    return 0;
}
