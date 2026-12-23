# Changelog

## 0.1.0 — 2026-12-23

- Implemented original C++20 AttoLang compiler (`attoc`):
  - Source Manager and Structured Diagnostic Engine (`E1001`–`E4007`, `W1001`–`W3002`).
  - Lexer supporting keywords, primitive types, structs, arrays, comments, and string escapes.
  - Recursive-descent Parser with operator precedence climbing and recovery.
  - Typed AST with JSON serialization.
  - Scoped Symbol Table, Semantic Analyzer, and Type Checker.
  - AttoIR Three-Address Intermediate Representation generator.
  - IR Optimizer (`-O0`, `-O1`, `-O2`): constant folding, propagation, algebraic simplification, DCE.
  - LLVM IR (`.ll`) text emitter + flag-gated real LLVM C++ API backend (`ATTOLANG_WITH_LLVM`).
  - Native C++20 lowering backend (`attoc build` via `g++ -std=c++20`).
  - `AttoVM` runtime interpreter, standard library built-ins, and source-level step debugger.
- Added 22-test C++20 unit test suite (`22/22 passed`).
- Added 6 example `.atto` programs and documentation suite.
- Added full-stack Compiler Workbench web interface with optional server-side Gemini AI Assistant.
