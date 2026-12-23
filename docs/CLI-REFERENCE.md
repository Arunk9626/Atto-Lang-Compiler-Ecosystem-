# Debugging Guide & CLI Reference

## Implemented `attoc` Commands (v0.1.0)

- `attoc --version` — Print compiler version, LLVM API linkage status, and default target triple.
- `attoc --help` — Print full usage summary.
- `attoc check <file.atto> [--json]` — Run lexer, parser, semantic analysis, and type checking.
- `attoc compile <file.atto> [-O0|-O1|-O2] [-o out.ll] [--json]` — Compile and emit LLVM IR (`.ll`).
- `attoc build <file.atto> [-O0|-O1|-O2] [-o out_bin] [--json]` — Emit LLVM IR and compile native binary via `g++ -std=c++20`.
- `attoc emit-ir <file.atto> [--atto-ir] [-O0|-O1|-O2] [--json]` — Emit LLVM IR or AttoIR three-address form.
- `attoc optimize <file.atto> [-O1|-O2] [--json]` — Run IR optimization passes and display instruction deltas.
- `attoc run <file.atto> [--json]` — Verify and execute on `AttoVM`.
- `attoc debug <file.atto> [--breakpoint <line>] [--json]` — Record step-by-step source frames, call stack, and local variable snapshots.
- `attoc --tokens <file.atto> [--json]` / `attoc --ast <file.atto> [--json]` — Inspect token stream or typed AST.

## Planned Debugging Milestones

- DWARF debug symbol emission via `llvm::DIBuilder`.
- Native LLDB session wrapper for compiled executables.
