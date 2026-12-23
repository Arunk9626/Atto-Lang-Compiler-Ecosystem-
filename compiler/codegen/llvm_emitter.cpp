#include "llvm_emitter.hpp"
#include <sstream>
#include <unordered_map>

namespace atto {

static std::string to_llvm_type(const std::string& t) {
    if (t == "int") return "i64";
    if (t == "float") return "double";
    if (t == "bool") return "i1";
    if (t == "string") return "ptr";
    if (t == "void") return "void";
    if (!t.empty() && t[0] == '[') return "ptr";
    return "%struct." + t;
}

static std::string llvm_escape_str(const std::string& s) {
    std::string raw = s;
    if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"') {
        raw = raw.substr(1, raw.size() - 2);
    }
    std::ostringstream o;
    for (unsigned char c : raw) {
        if (c == '\\') o << "\\5C";
        else if (c == '"') o << "\\22";
        else if (c == '\n') o << "\\0A";
        else if (c == '\t') o << "\\09";
        else if (c >= 32 && c < 127) o << static_cast<char>(c);
        else {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\%02X", c);
            o << buf;
        }
    }
    o << "\\00";
    return o.str();
}

static size_t llvm_str_len(const std::string& s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        return s.size() - 1; // unquoted + null terminator
    }
    return s.size() + 1;
}

std::string LLVMEmitter::emit(const IRModule& mod, const std::string& target_triple, int opt_level) {
    std::ostringstream body;
    std::vector<std::string> str_constants;
    std::unordered_map<std::string, int> str_map;

    auto intern_str = [&](const std::string& s) -> std::string {
        auto it = str_map.find(s);
        if (it != str_map.end()) return "@.str." + std::to_string(it->second);
        int id = static_cast<int>(str_constants.size());
        str_map[s] = id;
        str_constants.push_back(s);
        return "@.str." + std::to_string(id);
    };

    // Header & declarations
    std::ostringstream header;
    header << "; ModuleID = '" << mod.source_file << "'\n";
    header << "source_filename = \"" << mod.source_file << "\"\n";
    header << "target triple = \"" << target_triple << "\"\n";
    header << "; AttoLang LLVM IR Backend (opt-level: -O" << opt_level << ")\n\n";

    // Struct type declarations
    for (const auto& s : mod.structs) {
        header << "%struct." << s.name << " = type { ";
        for (size_t i = 0; i < s.fields.size(); ++i) {
            if (i) header << ", ";
            header << to_llvm_type(s.fields[i].type.to_string());
        }
        header << " }\n";
    }
    if (!mod.structs.empty()) header << "\n";

    // Runtime externals
    header << "declare i32 @printf(ptr noundef, ...)\n";
    header << "declare i32 @puts(ptr noundef)\n";
    header << "declare ptr @malloc(i64 noundef)\n";
    header << "declare double @sqrt(double noundef)\n";
    header << "declare double @pow(double noundef, double noundef)\n";
    header << "@.fmt.i64 = private unnamed_addr constant [5 x i8] c\"%ld\\0A\\00\", align 1\n";
    header << "@.fmt.f64 = private unnamed_addr constant [4 x i8] c\"%g\\0A\\00\", align 1\n";
    header << "@.fmt.str = private unnamed_addr constant [4 x i8] c\"%s\\0A\\00\", align 1\n\n";

    // Functions
    for (const auto& fn : mod.functions) {
        std::string ret_ty = to_llvm_type(fn.return_type);
        body << "define " << ret_ty << " @" << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i) body << ", ";
            body << to_llvm_type(fn.params[i].second) << " %" << fn.params[i].first;
        }
        body << ") {\n";

        std::vector<std::string> pending_params;
        int reg = 0;
        auto next_reg = [&]() { return "%r" + std::to_string(++reg); };
        std::unordered_map<std::string, std::string> val_map;
        auto resolve = [&](const std::string& v) -> std::string {
            auto it = val_map.find(v);
            return it != val_map.end() ? it->second : v;
        };

        for (const auto& ins : fn.instructions) {
            switch (ins.op) {
                case IROp::Label:
                    body << ins.a << ":\n";
                    break;
                case IROp::ConstInt:
                    val_map[ins.dst] = ins.a;
                    break;
                case IROp::ConstFloat:
                    val_map[ins.dst] = ins.a;
                    break;
                case IROp::ConstBool:
                    val_map[ins.dst] = (ins.a == "true" ? "1" : "0");
                    break;
                case IROp::ConstStr: {
                    std::string g = intern_str(ins.a);
                    val_map[ins.dst] = g;
                    break;
                }
                case IROp::Copy: {
                    std::string r = next_reg();
                    std::string ty = to_llvm_type(ins.type_hint.empty() ? "int" : ins.type_hint);
                    if (ty == "i64" || ty == "i1") {
                        body << "  " << r << " = add " << ty << " " << resolve(ins.a) << ", 0\n";
                    } else if (ty == "double") {
                        body << "  " << r << " = fadd double " << resolve(ins.a) << ", 0.0\n";
                    } else {
                        body << "  ; copy " << ins.dst << " = " << resolve(ins.a) << "\n";
                        r = resolve(ins.a);
                    }
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::Add:
                case IROp::Sub:
                case IROp::Mul:
                case IROp::Div:
                case IROp::Mod: {
                    std::string r = next_reg();
                    bool is_f = (ins.type_hint == "float");
                    std::string ty = is_f ? "double" : "i64";
                    std::string op;
                    if (ins.op == IROp::Add) op = is_f ? "fadd" : "add";
                    else if (ins.op == IROp::Sub) op = is_f ? "fsub" : "sub";
                    else if (ins.op == IROp::Mul) op = is_f ? "fmul" : "mul";
                    else if (ins.op == IROp::Div) op = is_f ? "fdiv" : "sdiv";
                    else op = is_f ? "frem" : "srem";
                    body << "  " << r << " = " << op << " " << ty << " "
                         << resolve(ins.a) << ", " << resolve(ins.b) << "\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::Eq:
                case IROp::Ne:
                case IROp::Lt:
                case IROp::Le:
                case IROp::Gt:
                case IROp::Ge: {
                    std::string r = next_reg();
                    std::string pred;
                    if (ins.op == IROp::Eq) pred = "eq";
                    else if (ins.op == IROp::Ne) pred = "ne";
                    else if (ins.op == IROp::Lt) pred = "slt";
                    else if (ins.op == IROp::Le) pred = "sle";
                    else if (ins.op == IROp::Gt) pred = "sgt";
                    else pred = "sge";
                    body << "  " << r << " = icmp " << pred << " i64 "
                         << resolve(ins.a) << ", " << resolve(ins.b) << "\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::And:
                case IROp::Or: {
                    std::string r = next_reg();
                    body << "  " << r << " = " << (ins.op == IROp::And ? "and" : "or")
                         << " i1 " << resolve(ins.a) << ", " << resolve(ins.b) << "\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::Neg: {
                    std::string r = next_reg();
                    body << "  " << r << " = sub i64 0, " << resolve(ins.a) << "\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::Not: {
                    std::string r = next_reg();
                    body << "  " << r << " = xor i1 " << resolve(ins.a) << ", true\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::Jmp:
                    body << "  br label %" << ins.a << "\n";
                    break;
                case IROp::JmpIfFalse: {
                    std::string cont = "cont_" + std::to_string(++reg);
                    body << "  br i1 " << resolve(ins.a) << ", label %" << cont << ", label %" << ins.b << "\n";
                    body << cont << ":\n";
                    break;
                }
                case IROp::Param:
                    pending_params.push_back(resolve(ins.a));
                    break;
                case IROp::Call: {
                    if (ins.a == "@println" || ins.a == "@print") {
                        for (const auto& p : pending_params) {
                            if (p.rfind("@.str.", 0) == 0) {
                                body << "  call i32 @puts(ptr " << p << ")\n";
                            } else {
                                body << "  call i32 (ptr, ...) @printf(ptr @.fmt.i64, i64 " << p << ")\n";
                            }
                        }
                    } else {
                        std::string cty = to_llvm_type(ins.type_hint.empty() ? "void" : ins.type_hint);
                        std::string r = (cty == "void") ? "" : next_reg();
                        body << "  ";
                        if (!r.empty()) body << r << " = ";
                        body << "call " << cty << " " << ins.a << "(";
                        for (size_t i = 0; i < pending_params.size(); ++i) {
                            if (i) body << ", ";
                            body << "i64 " << pending_params[i];
                        }
                        body << ")\n";
                        if (!r.empty()) val_map[ins.dst] = r;
                    }
                    pending_params.clear();
                    break;
                }
                case IROp::AllocStruct: {
                    std::string r = next_reg();
                    body << "  " << r << " = alloca " << to_llvm_type(ins.type_hint) << "\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::GetField: {
                    std::string r = next_reg();
                    body << "  ; getfield " << resolve(ins.a) << "." << ins.b << "\n";
                    body << "  " << r << " = load " << to_llvm_type(ins.type_hint) << ", ptr " << resolve(ins.a) << "\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::SetField:
                    body << "  ; setfield " << ins.a << " = " << resolve(ins.b) << "\n";
                    break;
                case IROp::AllocArray: {
                    std::string r = next_reg();
                    body << "  " << r << " = call ptr @malloc(i64 " << (std::atoi(ins.a.c_str()) * 8) << ")\n";
                    val_map[ins.dst] = r;
                    break;
                }
                case IROp::Ret:
                    if (ret_ty == "void" || ins.a.empty()) {
                        body << "  ret void\n";
                    } else {
                        body << "  ret " << ret_ty << " " << resolve(ins.a) << "\n";
                    }
                    break;
                default:
                    body << "  ; " << ins.to_text() << "\n";
                    break;
            }
        }
        body << "}\n\n";
    }

    // String constant globals
    std::ostringstream globals;
    for (size_t i = 0; i < str_constants.size(); ++i) {
        size_t len = llvm_str_len(str_constants[i]);
        globals << "@.str." << i << " = private unnamed_addr constant [" << len << " x i8] c\""
                << llvm_escape_str(str_constants[i]) << "\", align 1\n";
    }
    if (!str_constants.empty()) globals << "\n";

    return header.str() + globals.str() + body.str();
}

} // namespace atto
