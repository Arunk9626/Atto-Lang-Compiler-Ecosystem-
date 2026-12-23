# Atto-Lang Compiler Ecosystem

### Original Programming Language & Intelligent Compiler

**Created & Developed Alex D Mills**  
*An Original AI-Powered Application*

Official Repository: https://github.com/Arunk9626/Atto-Lang-Intelligence-Compiler

© 2026 All Rights Reserved. No Unauthorized Copying or Redistribution.

## What is AttoLang?

AttoLang is an independent, statically typed programming language (`.atto`) and C++20 compiler ecosystem (`attoc`) engineered to make writing, compiling, optimizing, and debugging programs transparent and approachable.

## Implemented vs. Planned Capabilities

| Module | Status | Notes |
|---|---|---|
| C++20 Compiler Core (`attoc`) | Implemented & Verified | Built with GCC 12.2.0 (`-std=c++20`) |
| Lexer & Source Span Manager | Implemented & Verified | Line/column tracking, comments, escapes |
| Recursive-Descent Parser & AST | Implemented & Verified | Precedence climbing, error recovery |
| Semantic Analyzer & Type Checker | Implemented & Verified | Scoped symbol table, diagnostics, warnings |
| AttoIR Three-Address IR | Implemented & Verified | Typed IR instructions & basic blocks |
| Optimizer (`-O0`, `-O1`, `-O2`) | Implemented & Verified | Constant folding, propagation, algebraic simplification, DCE |
| LLVM IR (`.ll`) Text Emitter | Implemented & Verified | Emits valid LLVM IR modules, structs, SSA ops |
| Real LLVM C++ API Backend | Ready (Flag-Gated) | `ATTOLANG_WITH_LLVM=ON` via CMake when LLVM headers installed |
| Native C++20 Lowering (`attoc build`) | Implemented & Verified | Lowers `.atto` to C++20 and links native Linux executable via `g++` |
| Runtime VM & Standard Library | Implemented & Verified | Math, strings, arrays, I/O, assertions |
| Source-Level Step Debugger | Implemented & Verified | Trace frames, call stack, locals, breakpoints |
| LLDB Native Debug Info (DWARF) | Planned | Requires LLVM C++ API `DIBuilder` linkage |
| Java Interoperability (JNI) | Design / Planned | Documented in `docs/JAVA-INTEROPERABILITY.md` |
| WebAssembly Target (`wasm32`) | Planned | Requires LLVM WebAssembly target backend |
| Optional AI Coding Assistant | Implemented (Optional) | Server-side Gemini integration; compiler never requires AI |

## Quick Start

```bash
# Build with CMake (Linux / Windows)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Or build directly with g++ (C++20)
mkdir -p build
g++ -std=c++20 -O2 compiler/lexer/lexer.cpp compiler/parser/parser.cpp \
  compiler/semantic/semantic.cpp compiler/ir/ir.cpp compiler/optimizer/optimizer.cpp \
  compiler/codegen/llvm_emitter.cpp compiler/codegen/llvm_api_backend.cpp \
  compiler/codegen/cpp_emitter.cpp compiler/runtime/vm.cpp compiler/cli/main.cpp -o build/attoc

# Run commands
./build/attoc --version
./build/attoc check examples/hello.atto
./build/attoc emit-ir examples/fibonacci.atto -O2
./build/attoc optimize examples/optimizer_demo.atto -O2
./build/attoc run examples/structs.atto
```
