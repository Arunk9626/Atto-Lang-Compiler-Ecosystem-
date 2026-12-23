#include "cpp_emitter.hpp"
#include <sstream>

namespace atto {

static std::string escape_cpp_str(const std::string& s) {
    std::ostringstream o;
    for (char c : s) {
        if (c == '\\') o << "\\\\";
        else if (c == '"') o << "\\\"";
        else if (c == '\n') o << "\\n";
        else if (c == '\t') o << "\\t";
        else o << c;
    }
    return o.str();
}

std::string CppEmitter::map_type(const TypeSpec& t) {
    if (t.is_array) return "std::vector<" + map_type(TypeSpec{t.elem_type, false, ""}) + ">";
    if (t.name == "int") return "int64_t";
    if (t.name == "float") return "double";
    if (t.name == "bool") return "bool";
    if (t.name == "string") return "std::string";
    if (t.name == "void") return "void";
    return t.name;
}

std::string CppEmitter::emit_expr(const Expr& e) {
    switch (e.kind) {
        case Expr::Kind::IntLit:    return std::to_string(e.int_val) + "LL";
        case Expr::Kind::FloatLit:  return e.str_val;
        case Expr::Kind::BoolLit:   return e.bool_val ? "true" : "false";
        case Expr::Kind::StringLit: return "std::string(\"" + escape_cpp_str(e.str_val) + "\")";
        case Expr::Kind::Ident:     return e.str_val;
        case Expr::Kind::Unary:     return "(" + e.str_val + emit_expr(*e.lhs) + ")";
        case Expr::Kind::Binary:
            return "(" + emit_expr(*e.lhs) + " " + e.str_val + " " + emit_expr(*e.rhs) + ")";
        case Expr::Kind::Member:
            return emit_expr(*e.lhs) + "." + e.str_val;
        case Expr::Kind::Index:
            return emit_expr(*e.lhs) + "[" + emit_expr(*e.rhs) + "]";
        case Expr::Kind::ArrayLit: {
            std::ostringstream o;
            o << "{";
            for (size_t i = 0; i < e.args.size(); ++i) {
                if (i) o << ", ";
                o << emit_expr(*e.args[i]);
            }
            o << "}";
            return o.str();
        }
        case Expr::Kind::StructLit: {
            std::ostringstream o;
            o << e.str_val << "{";
            for (size_t i = 0; i < e.fields.size(); ++i) {
                if (i) o << ", ";
                o << "." << e.fields[i].first << " = " << emit_expr(*e.fields[i].second);
            }
            o << "}";
            return o.str();
        }
        case Expr::Kind::Call: {
            std::string fn = e.lhs ? e.lhs->str_val : "";
            if (fn == "println" || fn == "print") {
                std::ostringstream o;
                o << "([&](){ ";
                for (size_t i = 0; i < e.args.size(); ++i) {
                    if (i) o << "std::cout << ' '; ";
                    o << "std::cout << (" << emit_expr(*e.args[i]) << "); ";
                }
                if (fn == "println") o << "std::cout << '\\n'; ";
                o << "})()";
                return o.str();
            }
            if (fn == "len" && e.args.size() == 1) {
                return "static_cast<int64_t>(" + emit_expr(*e.args[0]) + ".size())";
            }
            if (fn == "to_string" && e.args.size() == 1) {
                return "atto_to_string(" + emit_expr(*e.args[0]) + ")";
            }
            std::ostringstream o;
            o << fn << "(";
            for (size_t i = 0; i < e.args.size(); ++i) {
                if (i) o << ", ";
                o << emit_expr(*e.args[i]);
            }
            o << ")";
            return o.str();
        }
    }
    return "0";
}

std::string CppEmitter::emit_stmt(const Stmt& s, int indent) {
    std::string pad(static_cast<size_t>(indent * 2), ' ');
    std::ostringstream o;
    switch (s.kind) {
        case Stmt::Kind::Block:
            o << "{\n";
            for (const auto& c : s.body) o << emit_stmt(*c, indent + 1);
            o << pad << "}\n";
            break;
        case Stmt::Kind::VarDecl:
            o << pad << (s.is_const ? "const " : "") << map_type(s.type_annot) << " " << s.name;
            if (s.expr) o << " = " << emit_expr(*s.expr);
            o << ";\n";
            break;
        case Stmt::Kind::Assign:
            o << pad << emit_expr(*s.target) << " = " << emit_expr(*s.expr) << ";\n";
            break;
        case Stmt::Kind::ExprStmt:
            o << pad << emit_expr(*s.expr) << ";\n";
            break;
        case Stmt::Kind::If:
            o << pad << "if (" << emit_expr(*s.expr) << ") " << emit_stmt(*s.then_branch, indent);
            if (s.else_branch) o << pad << "else " << emit_stmt(*s.else_branch, indent);
            break;
        case Stmt::Kind::While:
            o << pad << "while (" << emit_expr(*s.expr) << ") " << emit_stmt(*s.then_branch, indent);
            break;
        case Stmt::Kind::For: {
            o << pad << "for (";
            if (s.init_stmt) {
                std::string init = emit_stmt(*s.init_stmt, 0);
                while (!init.empty() && (init.back() == '\n' || init.back() == ';')) init.pop_back();
                o << init;
            }
            o << "; " << (s.expr ? emit_expr(*s.expr) : "") << "; ";
            if (s.step_stmt) {
                std::string st = emit_stmt(*s.step_stmt, 0);
                while (!st.empty() && (st.back() == '\n' || st.back() == ';')) st.pop_back();
                o << st;
            }
            o << ") " << emit_stmt(*s.then_branch, indent);
            break;
        }
        case Stmt::Kind::Return:
            o << pad << "return" << (s.expr ? " " + emit_expr(*s.expr) : "") << ";\n";
            break;
        case Stmt::Kind::Break:
            o << pad << "break;\n";
            break;
        case Stmt::Kind::Continue:
            o << pad << "continue;\n";
            break;
    }
    return o.str();
}

std::string CppEmitter::emit(const Program& prog) {
    std::ostringstream o;
    o << "// Generated by AttoLang Compiler (attoc) native C++20 lowering backend\n";
    o << "#include <iostream>\n#include <string>\n#include <vector>\n#include <cmath>\n#include <cstdint>\n#include <algorithm>\n\n";
    o << "template <typename T> inline std::string atto_to_string(const T& v) { return std::to_string(v); }\n";
    o << "inline std::string atto_to_string(const std::string& v) { return v; }\n";
    o << "inline std::string atto_to_string(bool v) { return v ? \"true\" : \"false\"; }\n\n";

    for (const auto& s : prog.structs) {
        o << "struct " << s.name << " {\n";
        for (const auto& f : s.fields) {
            o << "  " << map_type(f.type) << " " << f.name << "{};\n";
        }
        o << "};\n\n";
    }
    for (const auto& fn : prog.functions) {
        if (fn.name == "main") continue;
        o << map_type(fn.return_type) << " " << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i) o << ", ";
            o << map_type(fn.params[i].type) << " " << fn.params[i].name;
        }
        o << ");\n";
    }
    o << "\n";
    for (const auto& g : prog.globals) o << emit_stmt(*g, 0);
    o << "\n";
    for (const auto& fn : prog.functions) {
        o << (fn.name == "main" ? "int" : map_type(fn.return_type)) << " " << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i) o << ", ";
            o << map_type(fn.params[i].type) << " " << fn.params[i].name;
        }
        o << ") " << emit_stmt(*fn.body, 0) << "\n";
    }
    return o.str();
}

} // namespace atto
