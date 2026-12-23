# Testing & Verification Log

All results below were **actually executed** in the current development container using GCC 12.2.0 (`g++ -std=c++20`).

| Field | Value |
|---|---|
| Compiler | `attoc 0.1.0 (C++20, llvm-api: text-emitter, target: x86_64-pc-linux-gnu)` |
| Host Compiler | `g++ (Debian 12.2.0-14+deb12u1) 12.2.0` |
| Date | 2026-12-23 |
| Unit Test Suite | `22/22 passed` (1.26 ms via `python3 tools/verify.py`) |
| `examples/hello.atto` | Passed (`exit=0`, native build via `attoc build` also verified) |
| `examples/fibonacci.atto` | Passed (`exit=0`, 12 lines stdout) |
| `examples/structs.atto` | Passed (`exit=0`, 3 lines stdout) |
| `examples/control_flow.atto` | Passed (`exit=0`, 9 lines stdout, `assert(sum == 26)` passed) |
| `examples/optimizer_demo.atto` | `-O2` reduced 35 -> 23 IR instructions (3 folded, 3 algebraic, 12 dead removed, `W3002`) |
| `examples/diagnostics_demo.atto` | Correctly failed (`exit=1`) reporting `E3012`, `E3032`, `E3024` |

## Re-run Verification

```bash
./build/attoc --version
./build/atto_tests
python3 tools/verify.py
```
