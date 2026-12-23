# AttoLang Compiler Architecture

```mermaid
flowchart LR
    Src[AttoLang Source .atto] --> SM[Source Manager]
    SM --> Lex[Lexer]
    Lex --> Tok[Token Stream]
    Tok --> Parse[Recursive-Descent Parser]
    Parse --> AST[Typed AST]
    AST --> Sema[Semantic Analyzer & Type Checker]
    Sema --> Sym[Symbol Table]
    AST --> IRGen[AttoIR Generator]
    IRGen --> Opt[Optimizer -O0 / -O1 / -O2]
    Opt --> LLVM[LLVM IR Emitter .ll]
    LLVM --> LLVMAPI[Optional LLVM C++ API Backend]
    AST --> Cpp[C++20 Lowering Backend]
    Cpp --> Bin[Native Executable]
    AST --> VM[AttoVM Runtime & Step Debugger]
    Lex -.-> Diag[Diagnostic Engine]
    Parse -.-> Diag
    Sema -.-> Diag
    VM -.-> Diag
```

## Module Breakdown

1. **Source Manager (`compiler/diagnostics/diagnostics.hpp`)**: Stores raw source lines and resolves 1-based line/column snippets for diagnostics.
2. **Lexer (`compiler/lexer/`)**: Converts `.atto` source text into typed `Token` records with accurate spans.
3. **Parser & AST (`compiler/parser/`, `compiler/ast/`)**: Builds a hierarchical AST supporting structs, functions, control flow, arrays, and expressions with panic-mode recovery.
4. **Semantic Analyzer (`compiler/semantic/`)**: Maintains lexical `Scope` chains, validates types, enforces `const` immutability, checks call arity/arguments, and reports unreachable code warnings.
5. **AttoIR Generator (`compiler/ir/`)**: Lowers typed AST nodes into linear three-address instructions with explicit labels and temporaries (`%tN`).
6. **Optimizer (`compiler/optimizer/`)**: Runs constant folding, constant propagation (`-O2`), algebraic simplification (`x*1`, `x+0`, `x*0`), and dead code elimination.
7. **LLVM IR Emitter (`compiler/codegen/llvm_emitter.cpp`)**: Produces readable, structured LLVM IR (`.ll`) with struct types, SSA arithmetic, comparisons, branches, and runtime declarations.
8. **LLVM C++ API Backend (`compiler/codegen/llvm_api_backend.cpp`)**: Real `llvm::LLVMContext`, `llvm::IRBuilder`, `llvm::verifyModule`, and `llvm::PassBuilder` integration compiled when `-DATTOLANG_ENABLE_LLVM=ON`.
9. **C++20 Lowering Backend (`compiler/codegen/cpp_emitter.cpp`)**: Enables native executable compilation with `g++ -std=c++20` in environments without LLVM libraries.
10. **AttoVM & Debugger (`compiler/runtime/vm.cpp`)**: Executes AttoLang programs accurately, implements standard library calls, and captures step-level debugging frames.
