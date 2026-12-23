#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_set>
#include <chrono>
#include <cstdlib>

#include "../common/json_util.hpp"
#include "../diagnostics/diagnostics.hpp"
#include "../lexer/lexer.hpp"
#include "../parser/parser.hpp"
#include "../semantic/semantic.hpp"
#include "../ir/ir.hpp"
#include "../optimizer/optimizer.hpp"
#include "../codegen/llvm_emitter.hpp"
#include "../codegen/cpp_emitter.hpp"
#include "../runtime/vm.hpp"

namespace atto {
bool llvm_api_available();
}

static constexpr const char* ATTOC_VERSION = "0.1.0";

static std::string read_file(const std::string& path, bool& ok) {
    std::ifstream in(path);
    if (!in) { ok = false; return ""; }
    std::ostringstream ss;
    ss << in.rdbuf();
    ok = true;
    return ss.str();
}

static bool write_file(const std::string& path, const std::string& content) {
    std::ofstream out(path);
    if (!out) return false;
    out << content;
    return true;
}

static void print_help() {
    std::cout <<
"AttoLang Compiler (attoc) v" << ATTOC_VERSION << "\n"
"Created & Developed Alex D Mills | An Original AI-Powered Application\n"
"© 2026 All Rights Reserved. No Unauthorized Copying or Redistribution.\n\n"
"Usage:\n"
"  attoc <command> <source.atto> [options]\n\n"
"Commands:\n"
"  check <file>       Lex, parse, and run semantic/type checks\n"
"  compile <file>     Full pipeline and emit LLVM IR (.ll)\n"
"  build <file>       Emit LLVM IR (.ll) and build native executable via g++\n"
"  emit-ir <file>     Emit LLVM IR (use --atto-ir for AttoIR three-address form)\n"
"  optimize <file>    Run IR optimization passes and report instruction deltas\n"
"  run <file>         Compile, verify, and execute on the AttoLang runtime VM\n"
"  debug <file>       Execute with source-level trace frames and breakpoints\n\n"
"Options:\n"
"  --version          Print compiler version and backend configuration\n"
"  --help             Show this help message\n"
"  -O0, -O1, -O2      Select optimization level (default: -O1)\n"
"  -o <path>          Output file path for compile/build\n"
"  --target <triple>  Target triple for LLVM IR output (default: x86_64-pc-linux-gnu)\n"
"  --atto-ir          Emit AttoIR instead of LLVM IR for emit-ir\n"
"  --breakpoint <n>   Add breakpoint line number for debug command (repeatable)\n"
"  --tokens           Include token stream in JSON output\n"
"  --ast              Include typed AST in JSON output\n"
"  --json             Emit structured JSON output\n";
}

int main(int argc, char** argv) {
    auto t_start = std::chrono::steady_clock::now();

    if (argc < 2) {
        print_help();
        return 1;
    }

    std::string cmd = argv[1];
    if (cmd == "--version" || cmd == "-v") {
        std::cout << "attoc " << ATTOC_VERSION
                  << " (C++20, llvm-api: " << (atto::llvm_api_available() ? "enabled" : "text-emitter")
                  << ", target: x86_64-pc-linux-gnu)\n";
        return 0;
    }
    if (cmd == "--help" || cmd == "-h") {
        print_help();
        return 0;
    }

    bool json_mode = false;
    bool want_tokens = false;
    bool want_ast = false;
    bool want_atto_ir = false;
    int opt_level = 1;
    std::string file_path;
    std::string out_path;
    std::string target_triple = "x86_64-pc-linux-gnu";
    std::unordered_set<int> breakpoints;

    // Support `attoc --tokens file.atto` / `attoc --ast file.atto` as shortcuts
    int start_idx = 2;
    if (cmd == "--tokens") { want_tokens = true; cmd = "check"; }
    if (cmd == "--ast") { want_ast = true; cmd = "check"; }

    for (int i = start_idx; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--json") json_mode = true;
        else if (arg == "--tokens") want_tokens = true;
        else if (arg == "--ast") want_ast = true;
        else if (arg == "--atto-ir") want_atto_ir = true;
        else if (arg == "-O0") opt_level = 0;
        else if (arg == "-O1") opt_level = 1;
        else if (arg == "-O2") opt_level = 2;
        else if (arg == "-o" && i + 1 < argc) out_path = argv[++i];
        else if (arg == "--target" && i + 1 < argc) target_triple = argv[++i];
        else if (arg == "--breakpoint" && i + 1 < argc) breakpoints.insert(std::atoi(argv[++i]));
        else if (!arg.empty() && arg[0] != '-' && file_path.empty()) file_path = arg;
    }

    if (file_path.empty()) {
        if (json_mode) {
            std::cout << "{\"ok\":false,\"error\":\"Missing input .atto source file.\"}\n";
        } else {
            std::cerr << "Error: Missing input .atto source file. Run 'attoc --help' for usage.\n";
        }
        return 1;
    }

    bool file_ok = false;
    std::string source = read_file(file_path, file_ok);
    if (!file_ok) {
        if (json_mode) {
            std::cout << "{\"ok\":false,\"error\":" << atto::json_str("Cannot open file: " + file_path) << "}\n";
        } else {
            std::cerr << "Error: Cannot open source file '" << file_path << "'.\n";
        }
        return 1;
    }

    atto::SourceManager sm(file_path, source);
    atto::DiagnosticEngine diag(&sm);

    // Stage 1: Lexer
    atto::Lexer lexer(sm, diag);
    auto tokens = lexer.tokenize();

    // Stage 2: Parser
    atto::Parser parser(tokens, diag);
    auto program = parser.parse_program();

    // Stage 3: Semantic Analysis & Type Checking
    atto::SemanticAnalyzer sema(diag);
    if (program && !diag.has_errors()) {
        sema.analyze(*program);
    }

    // Stage 4: IR Generation
    atto::IRModule ir_raw;
    atto::IRModule ir_opt;
    atto::OptimizationStats opt_stats;
    std::string llvm_ir;
    std::string cpp_code;
    atto::ExecResult exec_res;
    bool built_native = false;
    std::string build_message;

    bool has_compile_errors = diag.has_errors();

    if (!has_compile_errors && program) {
        atto::IRGenerator irgen;
        ir_raw = irgen.generate(*program, file_path);
        ir_opt = ir_raw;

        atto::IROptimizer optimizer;
        opt_stats = optimizer.optimize(ir_opt, (cmd == "check") ? 0 : opt_level);

        atto::LLVMEmitter llvm_emit;
        llvm_ir = llvm_emit.emit(ir_opt, target_triple, opt_level);

        if (cmd == "compile" && !out_path.empty()) {
            write_file(out_path, llvm_ir);
        }

        if (cmd == "build") {
            atto::CppEmitter cpp_emit;
            cpp_code = cpp_emit.emit(*program);
            std::string bin_path = out_path.empty() ? "/tmp/attoc_out" : out_path;
            std::string ll_path = bin_path + ".ll";
            std::string tmp_cpp = bin_path + ".cpp";
            write_file(ll_path, llvm_ir);
            if (write_file(tmp_cpp, cpp_code)) {
                std::string gcc_cmd = "g++ -std=c++20 -O" + std::to_string(opt_level) + " \"" +
                                      tmp_cpp + "\" -o \"" + bin_path + "\" 2>&1";
                int rc = std::system(gcc_cmd.c_str());
                if (rc == 0) {
                    built_native = true;
                    build_message = "Built native executable: " + bin_path + " (LLVM IR: " + ll_path + ")";
                } else {
                    build_message = "Native C++20 lowering build returned exit code " + std::to_string(rc);
                }
            }
        }

        if (cmd == "run" || cmd == "debug") {
            atto::AttoVM vm(diag);
            exec_res = vm.execute(*program, cmd == "debug", breakpoints);
        }
    }

    auto t_end = std::chrono::steady_clock::now();
    double duration_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    bool overall_ok = !diag.has_errors();

    if (json_mode) {
        std::ostringstream o;
        o << "{"
          << "\"ok\":" << atto::json_bool(overall_ok) << ","
          << "\"command\":" << atto::json_str(cmd) << ","
          << "\"version\":" << atto::json_str(ATTOC_VERSION) << ","
          << "\"file\":" << atto::json_str(file_path) << ","
          << "\"target\":" << atto::json_str(target_triple) << ","
          << "\"optLevel\":" << opt_level << ","
          << "\"llvmApiLinked\":" << atto::json_bool(atto::llvm_api_available()) << ","
          << "\"durationMs\":" << duration_ms << ","
          << "\"tokenCount\":" << tokens.size() << ","
          << "\"errorCount\":" << diag.error_count() << ","
          << "\"warningCount\":" << diag.warning_count() << ","
          << "\"diagnostics\":" << diag.to_json() << ","
          << "\"symbols\":" << sema.symbol_table_json() << ","
          << "\"attoIrRaw\":" << atto::json_str(ir_raw.to_text()) << ","
          << "\"attoIrOpt\":" << atto::json_str(ir_opt.to_text()) << ","
          << "\"llvmIr\":" << atto::json_str(llvm_ir) << ","
          << "\"optStats\":{"
          << "\"level\":" << opt_stats.level << ","
          << "\"instructionsBefore\":" << opt_stats.instructions_before << ","
          << "\"instructionsAfter\":" << opt_stats.instructions_after << ","
          << "\"constantsFolded\":" << opt_stats.constants_folded << ","
          << "\"algebraicSimplifications\":" << opt_stats.algebraic_simplifications << ","
          << "\"deadCodeRemoved\":" << opt_stats.dead_code_removed << ","
          << "\"copiesPropagated\":" << opt_stats.copies_propagated
          << "},"
          << "\"builtNative\":" << atto::json_bool(built_native) << ","
          << "\"buildMessage\":" << atto::json_str(build_message) << ","
          << "\"stdout\":" << atto::json_str(exec_res.stdout_output) << ","
          << "\"exitCode\":" << exec_res.exit_code << ","
          << "\"stepsExecuted\":" << exec_res.steps_executed;

        if (want_tokens) {
            o << ",\"tokens\":[";
            for (size_t i = 0; i < tokens.size(); ++i) {
                if (i) o << ",";
                o << tokens[i].to_json();
            }
            o << "]";
        }
        if (want_ast && program) {
            o << ",\"ast\":" << program->to_json();
        }
        if (cmd == "debug") {
            o << ",\"trace\":[";
            for (size_t i = 0; i < exec_res.trace.size(); ++i) {
                if (i) o << ",";
                const auto& fr = exec_res.trace[i];
                o << "{"
                  << "\"step\":" << fr.step << ","
                  << "\"line\":" << fr.line << ","
                  << "\"column\":" << fr.column << ","
                  << "\"function\":" << atto::json_str(fr.function) << ","
                  << "\"event\":" << atto::json_str(fr.event) << ","
                  << "\"note\":" << atto::json_str(fr.note) << ","
                  << "\"stdout\":" << atto::json_str(fr.stdout_snapshot) << ","
                  << "\"callStack\":[";
                for (size_t j = 0; j < fr.call_stack.size(); ++j) {
                    if (j) o << ",";
                    o << atto::json_str(fr.call_stack[j]);
                }
                o << "],\"locals\":[";
                for (size_t j = 0; j < fr.locals.size(); ++j) {
                    if (j) o << ",";
                    o << "{\"name\":" << atto::json_str(fr.locals[j].first)
                      << ",\"value\":" << atto::json_str(fr.locals[j].second) << "}";
                }
                o << "]}";
            }
            o << "]";
        }
        o << "}\n";
        std::cout << o.str();
        return overall_ok ? 0 : 1;
    }

    // Human-readable CLI output
    for (const auto& d : diag.all()) {
        std::cerr << d.format_text() << "\n";
    }
    if (!overall_ok) {
        std::cerr << "Compilation failed with " << diag.error_count() << " error(s), "
                  << diag.warning_count() << " warning(s) (" << duration_ms << " ms).\n";
        return 1;
    }

    if (cmd == "check") {
        std::cout << "OK: " << file_path << " passed lexing (" << tokens.size()
                  << " tokens), parsing, semantic analysis, and type checking ("
                  << duration_ms << " ms).\n";
    } else if (cmd == "emit-ir") {
        std::cout << (want_atto_ir ? ir_opt.to_text() : llvm_ir);
    } else if (cmd == "optimize") {
        std::cout << "AttoLang Optimizer (-O" << opt_stats.level << ") Summary for " << file_path << "\n"
                  << "  Instructions before : " << opt_stats.instructions_before << "\n"
                  << "  Instructions after  : " << opt_stats.instructions_after << "\n"
                  << "  Constants folded    : " << opt_stats.constants_folded << "\n"
                  << "  Algebraic rewrites  : " << opt_stats.algebraic_simplifications << "\n"
                  << "  Copies propagated   : " << opt_stats.copies_propagated << "\n"
                  << "  Dead code removed   : " << opt_stats.dead_code_removed << "\n"
                  << "  Duration            : " << duration_ms << " ms\n";
    } else if (cmd == "compile") {
        if (!out_path.empty()) {
            std::cout << "Compiled " << file_path << " -> " << out_path
                      << " (-O" << opt_level << ", " << duration_ms << " ms).\n";
        } else {
            std::cout << llvm_ir;
        }
    } else if (cmd == "build") {
        std::cout << build_message << " (" << duration_ms << " ms).\n";
    } else if (cmd == "run") {
        std::cout << exec_res.stdout_output;
        return static_cast<int>(exec_res.exit_code);
    } else if (cmd == "debug") {
        std::cout << "Recorded " << exec_res.trace.size() << " trace frame(s) across "
                  << exec_res.steps_executed << " steps.\n"
                  << exec_res.stdout_output;
    } else {
        std::cerr << "Unknown command '" << cmd << "'. Run 'attoc --help'.\n";
        return 1;
    }
    return 0;
}
