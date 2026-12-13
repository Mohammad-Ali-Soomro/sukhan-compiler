# Sukhan documentation

| File | Contents |
|---|---|
| [01_language_reference.md](01_language_reference.md) | The Sukhan language: types, statements, classes, I/O, limits |
| [02_grammar.md](02_grammar.md) | The complete grammar in EBNF and how Bison resolves ambiguities |
| [03_architecture.md](03_architecture.md) | The compiler pipeline, source files, and data passed between phases |
| [04_lexical_analysis.md](04_lexical_analysis.md) | Phase 1: tokens, the Flex specification, lexical errors |
| [05_syntax_analysis.md](05_syntax_analysis.md) | Phase 2: LALR(1) parsing with Bison, building the AST |
| [06_semantic_analysis.md](06_semantic_analysis.md) | Phase 3: scopes, symbol tables, type rules, the error list |
| [07_intermediate_code.md](07_intermediate_code.md) | Phase 4: three-address code and how each construct is translated |
| [08_optimization.md](08_optimization.md) | Phase 5: the nine optimizations, with before/after examples |
| [09_code_generation.md](09_code_generation.md) | Phase 6: x86-64 assembly, stack frames, calling convention |
| [10_build_and_usage.md](10_build_and_usage.md) | Installing tools, building, CLI flags, GUI, tests |
| [11_design_decisions.md](11_design_decisions.md) | Why things are the way they are, and known limitations |

Reading order for someone new to the code: 01, 03, then 04 to 09 alongside the
matching file in `src/`.
