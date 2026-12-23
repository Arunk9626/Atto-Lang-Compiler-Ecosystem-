# LLVM Integration & Build Guide

AttoLang separates IR generation into two complementary paths so the compiler works reliably both with and without system LLVM development packages:

1. **Built-in LLVM IR (`.ll`) Emitter** (`compiler/codegen/llvm_emitter.cpp`) — always available; produces LLVM IR modules with `%struct.*` types, SSA instructions, basic block labels, string constant globals, and runtime declarations (`@printf`, `@puts`, `@malloc`, `@sqrt`, `@pow`).
2. **Native LLVM C++20 API Backend** (`compiler/codegen/llvm_api_backend.cpp`) — enabled when LLVM 16+ dev libraries are installed via:

```bash
# Ubuntu / Debian
sudo apt install cmake llvm-dev clang

cmake -B build -DCMAKE_BUILD_TYPE=Release -DATTOLANG_ENABLE_LLVM=ON
cmake --build build
```

## Note on Current Hosted Environment

The current sandbox provides `g++ 12.2.0`, `python3`, `git`, and `node`. `cmake` and `llvm-config` are not installed in this container, so the live `attoc` binary here runs with `ATTOLANG_WITH_LLVM=OFF` (using the built-in LLVM IR text emitter and the C++20 native lowering backend via `g++`).
