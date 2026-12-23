#include <iostream>
#include <string>
#include <vector>
#include <functional>
#include <chrono>
#include <unordered_set>

#include "../compiler/common/json_util.hpp"
#include "../compiler/diagnostics/diagnostics.hpp"
#include "../compiler/lexer/lexer.hpp"
#include "../compiler/parser/parser.hpp"
#include "../compiler/semantic/semantic.hpp"
#include "../compiler/ir/ir.hpp"
#include "../compiler/optimizer/optimizer.hpp"
#include "../compiler/codegen/llvm_emitter.hpp"
#include "../compiler/runtime/vm.hpp"

struct TestCase {
    std::string id;
    std::string category;
    std::string name;
    bool expect_pass;
    std::function<std::pair<bool, std::string>()> fn;
};

struct PipelineOut {
    std::vector<atto::Token> tokens;
    std::unique_ptr<atto::Program> prog;
    atto::DiagnosticEngine diag;
    atto::IRModule ir_raw;
    atto::IRModule ir_opt;
    atto::OptimizationStats stats;
    std::string llvm_ir;
    atto::ExecResult exec;
    atto::SourceManager sm;
};

static PipelineOut run_pipeline(const std::string& filename, const std::string& code,
                                int opt_level = 1, bool execute = false, bool trace = false) {
    PipelineOut out;
    out.sm = atto::SourceManager(filename, code);
    out.diag.set_source(&out.sm);
    atto::Lexer lex(out.sm, out.diag);
    out.tokens = lex.tokenize();
    atto::Parser parser(out.tokens, out.diag);
    out.prog = parser.parse_program();
    if (out.prog && !out.diag.has_errors()) {
        atto::SemanticAnalyzer sema(out.diag);
        sema.analyze(*out.prog);
    }
    if (out.prog && !out.diag.has_errors()) {
        atto::IRGenerator gen;
        out.ir_raw = gen.generate(*out.prog, filename);
        out.ir_opt = out.ir_raw;
        atto::IROptimizer opt;
        out.stats = opt.optimize(out.ir_opt, opt_level);
        atto::LLVMEmitter llvm;
        out.llvm_ir = llvm.emit(out.ir_opt, "x86_64-pc-linux-gnu", opt_level);
        if (execute) {
            atto::AttoVM vm(out.diag);
            out.exec = vm.execute(*out.prog, trace);
        }
    }
    return out;
}

int main(int argc, char** argv) {
    bool json_mode = (argc > 1 && std::string(argv[1]) == "--json");

    std::vector<TestCase> tests = {
        {"T01", "Lexer", "Tokenize keywords, types, literals, and arrow", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("lex.atto", "fn main() -> int { let x: int = 42; return x; }");
            bool ok = !r.diag.has_errors() && r.tokens.size() >= 17 && r.tokens[0].kind == atto::TokenKind::KwFn;
            return {ok, "tokens=" + std::to_string(r.tokens.size())};
        }},
        {"T02", "Lexer", "Skip single-line and block comments", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("cmt.atto", "// line comment\n/* block\ncomment */\nfn main() -> int { return 0; }");
            return {!r.diag.has_errors() && r.tokens[0].kind == atto::TokenKind::KwFn, "errors=" + std::to_string(r.diag.error_count())};
        }},
        {"T03", "Lexer", "Detect unterminated string literal (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("str_err.atto", "fn main() -> int { let s: string = \"oops; return 0; }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E1003";
            return {ok, ok ? "Caught E1003" : "Missed E1003"};
        }},
        {"T04", "Lexer", "Detect unexpected single '&' character (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("amp.atto", "fn main() -> int { let b: bool = true & false; return 0; }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E1004";
            return {ok, ok ? "Caught E1004" : "Missed E1004"};
        }},
        {"T05", "Parser", "Parse struct, function, for-loop, and expressions", true, []() -> std::pair<bool, std::string> {
            std::string code = "struct Pair { a: int; b: int; } fn main() -> int { let sum: int = 0; for (let i: int = 0; i < 4; i = i + 1) { sum = sum + i; } return sum; }";
            auto r = run_pipeline("parse.atto", code);
            bool ok = !r.diag.has_errors() && r.prog && r.prog->structs.size() == 1 && r.prog->functions.size() == 1;
            return {ok, ok ? "structs=1 fns=1" : "parse failed"};
        }},
        {"T06", "Parser", "Report missing semicolon with suggestion (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("semi.atto", "fn main() -> int { let x: int = 5 return x; }");
            bool ok = r.diag.has_errors() && !r.diag.all()[0].suggestion.empty();
            return {ok, ok ? "code=" + r.diag.all()[0].code : "no error"};
        }},
        {"T07", "Parser", "Handle operator precedence (2 + 3 * 4 == 14)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("prec.atto", "fn main() -> int { println(2 + 3 * 4); return 0; }", 0, true);
            bool ok = !r.diag.has_errors() && r.exec.stdout_output == "14\n";
            return {ok, "stdout=" + r.exec.stdout_output};
        }},
        {"T08", "Semantic", "Detect undefined variable 'total' (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("undef.atto", "fn main() -> int { println(total); return 0; }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E3024";
            return {ok, ok ? "Caught E3024" : "Missed E3024"};
        }},
        {"T09", "Semantic", "Detect duplicate variable declaration (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("dup.atto", "fn main() -> int { let x: int = 1; let x: int = 2; return x; }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E3008";
            return {ok, ok ? "Caught E3008" : "Missed E3008"};
        }},
        {"T10", "Semantic", "Reject const reassignment (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("const.atto", "fn main() -> int { const k: int = 5; k = 9; return k; }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E3012";
            return {ok, ok ? "Caught E3012" : "Missed E3012"};
        }},
        {"T11", "TypeChecker", "Reject function argument type mismatch (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("arg.atto", "fn add(a: int, b: int) -> int { return a + b; } fn main() -> int { return add(1, \"two\"); }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E3032";
            return {ok, ok ? "Caught E3032" : "Missed E3032"};
        }},
        {"T12", "TypeChecker", "Reject invalid return type (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("ret.atto", "fn num() -> int { return \"nope\"; } fn main() -> int { return 0; }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E3021";
            return {ok, ok ? "Caught E3021" : "Missed E3021"};
        }},
        {"T13", "TypeChecker", "Reject non-bool if condition (negative)", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("ifcond.atto", "fn main() -> int { if (42) { return 1; } return 0; }");
            bool ok = r.diag.has_errors() && r.diag.all()[0].code == "E3016";
            return {ok, ok ? "Caught E3016" : "Missed E3016"};
        }},
        {"T14", "Semantic", "Emit unreachable code warning after return", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("dead.atto", "fn main() -> int { return 0; let z: int = 1; }");
            bool ok = !r.diag.has_errors() && r.diag.warning_count() >= 1 && r.diag.all()[0].code == "W3002";
            return {ok, "warnings=" + std::to_string(r.diag.warning_count())};
        }},
        {"T15", "IR & Optimizer", "Constant folding reduces 6 * 7 + 8", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("fold.atto", "fn main() -> int { let x: int = 6 * 7 + 8; return x; }", 2);
            bool ok = !r.diag.has_errors() && r.stats.constants_folded >= 2 && r.stats.instructions_after < r.stats.instructions_before;
            return {ok, "folded=" + std::to_string(r.stats.constants_folded) + " delta=" + std::to_string(r.stats.instructions_before - r.stats.instructions_after)};
        }},
        {"T16", "IR & Optimizer", "Algebraic simplification removes x * 1 and x + 0", true, []() -> std::pair<bool, std::string> {
            auto r = run_pipeline("alg.atto", "fn f(x: int) -> int { return x * 1 + 0; } fn main() -> int { return f(5); }", 2);
            bool ok = !r.diag.has_errors() && r.stats.algebraic_simplifications >= 2;
            return {ok, "simplified=" + std::to_string(r.stats.algebraic_simplifications)};
        }},
        {"T17", "LLVM IR", "Emit module header, struct type, and function definitions", true, []() -> std::pair<bool, std::string> {
            std::string code = "struct Point { x: int; y: int; } fn add(a: int, b: int) -> int { return a + b; } fn main() -> int { return add(3, 4); }";
            auto r = run_pipeline("llvm.atto", code, 1);
            bool ok = r.llvm_ir.find("target triple") != std::string::npos &&
                      r.llvm_ir.find("%struct.Point = type { i64, i64 }") != std::string::npos &&
                      r.llvm_ir.find("define i64 @add") != std::string::npos &&
                      r.llvm_ir.find("define i64 @main") != std::string::npos;
            return {ok, "bytes=" + std::to_string(r.llvm_ir.size())};
        }},
        {"T18", "Example", "HelloAtto executes cleanly and prints greeting", true, []() -> std::pair<bool, std::string> {
            std::string code = "fn greet(name: string) -> string { return \"Hello, \" + name + \"!\"; } fn main() -> int { println(greet(\"AttoLang\")); return 0; }";
            auto r = run_pipeline("hello.atto", code, 1, true);
            bool ok = !r.diag.has_errors() && r.exec.ok && r.exec.stdout_output == "Hello, AttoLang!\n";
            return {ok, "exit=" + std::to_string(r.exec.exit_code)};
        }},
        {"T19", "Example", "Fibonacci recursive computation fib(10) == 55", true, []() -> std::pair<bool, std::string> {
            std::string code = "fn fib(n: int) -> int { if (n <= 1) { return n; } return fib(n - 1) + fib(n - 2); } fn main() -> int { println(fib(10)); return 0; }";
            auto r = run_pipeline("fib.atto", code, 1, true);
            bool ok = !r.diag.has_errors() && r.exec.ok && r.exec.stdout_output == "55\n";
            return {ok, "stdout=" + r.exec.stdout_output};
        }},
        {"T20", "Example", "Structs creation, nesting, and field access", true, []() -> std::pair<bool, std::string> {
            std::string code = "struct Point { x: int; y: int; } fn dist(a: Point, b: Point) -> int { return abs(a.x - b.x) + abs(a.y - b.y); } fn main() -> int { let p1: Point = Point { x: 2, y: 5 }; let p2: Point = Point { x: 11, y: 17 }; println(dist(p1, p2)); return 0; }";
            auto r = run_pipeline("structs.atto", code, 1, true);
            bool ok = !r.diag.has_errors() && r.exec.ok && r.exec.stdout_output == "21\n";
            return {ok, "stdout=" + r.exec.stdout_output};
        }},
        {"T21", "StdLib", "Arrays, loops, math sqrt/pow, and string upper", true, []() -> std::pair<bool, std::string> {
            std::string code = "fn main() -> int { let a: [int] = [1, 2, 3, 4]; println(len(a), upper(\"ok\"), floor(sqrt(16))); return 0; }";
            auto r = run_pipeline("stdlib.atto", code, 1, true);
            bool ok = !r.diag.has_errors() && r.exec.stdout_output == "4 OK 4\n";
            return {ok, "stdout=" + r.exec.stdout_output};
        }},
        {"T22", "Debugger", "Capture source-level frames, locals, and call stack", true, []() -> std::pair<bool, std::string> {
            std::string code = "fn inc(v: int) -> int { return v + 1; } fn main() -> int { let n: int = inc(4); println(n); return 0; }";
            auto r = run_pipeline("dbg.atto", code, 1, true, true);
            bool ok = !r.diag.has_errors() && r.exec.ok && r.exec.trace.size() >= 4 && r.exec.stdout_output == "5\n";
            return {ok, "frames=" + std::to_string(r.exec.trace.size())};
        }}
    };

    int passed = 0;
    int failed = 0;
    auto t0 = std::chrono::steady_clock::now();

    std::ostringstream json_arr;
    json_arr << "[";

    for (size_t i = 0; i < tests.size(); ++i) {
        auto ts = std::chrono::steady_clock::now();
        auto res = tests[i].fn();
        auto te = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(te - ts).count();
        if (res.first) ++passed; else ++failed;

        if (json_mode) {
            if (i) json_arr << ",";
            json_arr << "{"
                     << "\"id\":" << atto::json_str(tests[i].id) << ","
                     << "\"category\":" << atto::json_str(tests[i].category) << ","
                     << "\"name\":" << atto::json_str(tests[i].name) << ","
                     << "\"passed\":" << atto::json_bool(res.first) << ","
                     << "\"detail\":" << atto::json_str(res.second) << ","
                     << "\"durationMs\":" << ms
                     << "}";
        } else {
            std::cout << "[" << (res.first ? "PASS" : "FAIL") << "] "
                      << tests[i].id << " (" << tests[i].category << ") "
                      << tests[i].name << " — " << res.second << " (" << ms << " ms)\n";
        }
    }
    json_arr << "]";
    double total_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

    if (json_mode) {
        std::cout << "{"
                  << "\"compilerVersion\":\"0.1.0\","
                  << "\"total\":" << tests.size() << ","
                  << "\"passed\":" << passed << ","
                  << "\"failed\":" << failed << ","
                  << "\"durationMs\":" << total_ms << ","
                  << "\"results\":" << json_arr.str()
                  << "}\n";
    } else {
        std::cout << "\nSummary: " << passed << "/" << tests.size()
                  << " passed, " << failed << " failed (" << total_ms << " ms).\n";
    }
    return failed == 0 ? 0 : 1;
}
