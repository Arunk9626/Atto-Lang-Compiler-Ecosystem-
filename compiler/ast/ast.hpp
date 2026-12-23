#pragma once
#include <string>
#include <vector>
#include <memory>
#include <sstream>
#include "../common/json_util.hpp"

namespace atto {

struct TypeSpec {
    std::string name;      // "int", "float", "bool", "string", "void", struct name, or "unknown"
    bool is_array = false;
    std::string elem_type; // populated if is_array

    std::string to_string() const {
        if (is_array) return "[" + elem_type + "]";
        return name.empty() ? "unknown" : name;
    }

    bool operator==(const TypeSpec& o) const {
        return name == o.name && is_array == o.is_array && elem_type == o.elem_type;
    }
    bool operator!=(const TypeSpec& o) const { return !(*this == o); }
};

struct Expr;
struct Stmt;
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

struct Expr {
    enum class Kind {
        IntLit,
        FloatLit,
        BoolLit,
        StringLit,
        Ident,
        Unary,
        Binary,
        Call,
        Member,
        Index,
        StructLit,
        ArrayLit
    };

    Kind kind;
    int line = 1;
    int col = 1;
    TypeSpec resolved_type{"unknown", false, ""};

    // Literal values
    int64_t int_val = 0;
    double float_val = 0.0;
    bool bool_val = false;
    std::string str_val; // also used for ident, op, member name, struct name

    // Children
    ExprPtr lhs;
    ExprPtr rhs;
    std::vector<ExprPtr> args; // Call args or ArrayLit elements
    std::vector<std::pair<std::string, ExprPtr>> fields; // StructLit fields

    explicit Expr(Kind k, int l = 1, int c = 1) : kind(k), line(l), col(c) {}

    std::string to_json() const {
        std::ostringstream o;
        o << "{";
        switch (kind) {
            case Kind::IntLit:
                o << "\"node\":\"IntLit\",\"value\":" << int_val;
                break;
            case Kind::FloatLit:
                o << "\"node\":\"FloatLit\",\"value\":" << float_val;
                break;
            case Kind::BoolLit:
                o << "\"node\":\"BoolLit\",\"value\":" << json_bool(bool_val);
                break;
            case Kind::StringLit:
                o << "\"node\":\"StringLit\",\"value\":" << json_str(str_val);
                break;
            case Kind::Ident:
                o << "\"node\":\"Ident\",\"name\":" << json_str(str_val);
                break;
            case Kind::Unary:
                o << "\"node\":\"Unary\",\"op\":" << json_str(str_val)
                  << ",\"operand\":" << (lhs ? lhs->to_json() : "null");
                break;
            case Kind::Binary:
                o << "\"node\":\"Binary\",\"op\":" << json_str(str_val)
                  << ",\"left\":" << (lhs ? lhs->to_json() : "null")
                  << ",\"right\":" << (rhs ? rhs->to_json() : "null");
                break;
            case Kind::Call:
                o << "\"node\":\"Call\",\"callee\":" << (lhs ? lhs->to_json() : "null")
                  << ",\"args\":[";
                for (size_t i = 0; i < args.size(); ++i) {
                    if (i) o << ",";
                    o << args[i]->to_json();
                }
                o << "]";
                break;
            case Kind::Member:
                o << "\"node\":\"Member\",\"object\":" << (lhs ? lhs->to_json() : "null")
                  << ",\"field\":" << json_str(str_val);
                break;
            case Kind::Index:
                o << "\"node\":\"Index\",\"target\":" << (lhs ? lhs->to_json() : "null")
                  << ",\"index\":" << (rhs ? rhs->to_json() : "null");
                break;
            case Kind::StructLit:
                o << "\"node\":\"StructLit\",\"structName\":" << json_str(str_val)
                  << ",\"fields\":[";
                for (size_t i = 0; i < fields.size(); ++i) {
                    if (i) o << ",";
                    o << "{\"name\":" << json_str(fields[i].first)
                      << ",\"value\":" << fields[i].second->to_json() << "}";
                }
                o << "]";
                break;
            case Kind::ArrayLit:
                o << "\"node\":\"ArrayLit\",\"elements\":[";
                for (size_t i = 0; i < args.size(); ++i) {
                    if (i) o << ",";
                    o << args[i]->to_json();
                }
                o << "]";
                break;
        }
        o << ",\"type\":" << json_str(resolved_type.to_string())
          << ",\"line\":" << line
          << ",\"column\":" << col << "}";
        return o.str();
    }
};

struct Stmt {
    enum class Kind {
        VarDecl,
        Assign,
        ExprStmt,
        Block,
        If,
        While,
        For,
        Return,
        Break,
        Continue
    };

    Kind kind;
    int line = 1;
    int col = 1;

    // VarDecl
    bool is_const = false;
    std::string name;
    TypeSpec type_annot{"", false, ""};
    bool has_type_annot = false;

    // Expressions
    ExprPtr target; // Assign target
    ExprPtr expr;   // init, cond, return expr, or expr stmt
    ExprPtr step_expr;

    // Sub-statements
    std::vector<StmtPtr> body; // Block
    StmtPtr then_branch;
    StmtPtr else_branch;
    StmtPtr init_stmt; // For init
    StmtPtr step_stmt; // For step

    explicit Stmt(Kind k, int l = 1, int c = 1) : kind(k), line(l), col(c) {}

    std::string to_json() const {
        std::ostringstream o;
        o << "{";
        switch (kind) {
            case Kind::VarDecl:
                o << "\"node\":\"VarDecl\",\"name\":" << json_str(name)
                  << ",\"const\":" << json_bool(is_const)
                  << ",\"type\":" << json_str(type_annot.to_string())
                  << ",\"init\":" << (expr ? expr->to_json() : "null");
                break;
            case Kind::Assign:
                o << "\"node\":\"Assign\",\"target\":" << (target ? target->to_json() : "null")
                  << ",\"value\":" << (expr ? expr->to_json() : "null");
                break;
            case Kind::ExprStmt:
                o << "\"node\":\"ExprStmt\",\"expr\":" << (expr ? expr->to_json() : "null");
                break;
            case Kind::Block:
                o << "\"node\":\"Block\",\"statements\":[";
                for (size_t i = 0; i < body.size(); ++i) {
                    if (i) o << ",";
                    o << body[i]->to_json();
                }
                o << "]";
                break;
            case Kind::If:
                o << "\"node\":\"If\",\"condition\":" << (expr ? expr->to_json() : "null")
                  << ",\"then\":" << (then_branch ? then_branch->to_json() : "null")
                  << ",\"else\":" << (else_branch ? else_branch->to_json() : "null");
                break;
            case Kind::While:
                o << "\"node\":\"While\",\"condition\":" << (expr ? expr->to_json() : "null")
                  << ",\"body\":" << (then_branch ? then_branch->to_json() : "null");
                break;
            case Kind::For:
                o << "\"node\":\"For\",\"init\":" << (init_stmt ? init_stmt->to_json() : "null")
                  << ",\"condition\":" << (expr ? expr->to_json() : "null")
                  << ",\"step\":" << (step_stmt ? step_stmt->to_json() : "null")
                  << ",\"body\":" << (then_branch ? then_branch->to_json() : "null");
                break;
            case Kind::Return:
                o << "\"node\":\"Return\",\"value\":" << (expr ? expr->to_json() : "null");
                break;
            case Kind::Break:
                o << "\"node\":\"Break\"";
                break;
            case Kind::Continue:
                o << "\"node\":\"Continue\"";
                break;
        }
        o << ",\"line\":" << line << ",\"column\":" << col << "}";
        return o.str();
    }
};

struct Param {
    std::string name;
    TypeSpec type;
    int line = 1;
    int col = 1;
};

struct StructField {
    std::string name;
    TypeSpec type;
    int line = 1;
    int col = 1;
};

struct StructDecl {
    std::string name;
    std::vector<StructField> fields;
    int line = 1;
    int col = 1;
};

struct FnDecl {
    std::string name;
    std::vector<Param> params;
    TypeSpec return_type{"void", false, ""};
    StmtPtr body; // Block
    int line = 1;
    int col = 1;
};

struct ImportDecl {
    std::string path;
    int line = 1;
    int col = 1;
};

struct Program {
    std::vector<ImportDecl> imports;
    std::vector<StructDecl> structs;
    std::vector<StmtPtr> globals;
    std::vector<FnDecl> functions;

    std::string to_json() const {
        std::ostringstream o;
        o << "{\"node\":\"Program\",\"imports\":[";
        for (size_t i = 0; i < imports.size(); ++i) {
            if (i) o << ",";
            o << "{\"path\":" << json_str(imports[i].path)
              << ",\"line\":" << imports[i].line << "}";
        }
        o << "],\"structs\":[";
        for (size_t i = 0; i < structs.size(); ++i) {
            if (i) o << ",";
            o << "{\"name\":" << json_str(structs[i].name)
              << ",\"line\":" << structs[i].line
              << ",\"fields\":[";
            for (size_t j = 0; j < structs[i].fields.size(); ++j) {
                if (j) o << ",";
                o << "{\"name\":" << json_str(structs[i].fields[j].name)
                  << ",\"type\":" << json_str(structs[i].fields[j].type.to_string()) << "}";
            }
            o << "]}";
        }
        o << "],\"globals\":[";
        for (size_t i = 0; i < globals.size(); ++i) {
            if (i) o << ",";
            o << globals[i]->to_json();
        }
        o << "],\"functions\":[";
        for (size_t i = 0; i < functions.size(); ++i) {
            if (i) o << ",";
            o << "{\"name\":" << json_str(functions[i].name)
              << ",\"returnType\":" << json_str(functions[i].return_type.to_string())
              << ",\"line\":" << functions[i].line
              << ",\"params\":[";
            for (size_t j = 0; j < functions[i].params.size(); ++j) {
                if (j) o << ",";
                o << "{\"name\":" << json_str(functions[i].params[j].name)
                  << ",\"type\":" << json_str(functions[i].params[j].type.to_string()) << "}";
            }
            o << "],\"body\":" << (functions[i].body ? functions[i].body->to_json() : "null") << "}";
        }
        o << "]}";
        return o.str();
    }
};

} // namespace atto
