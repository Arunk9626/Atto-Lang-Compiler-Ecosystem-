#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include "../ast/ast.hpp"
#include "../diagnostics/diagnostics.hpp"

namespace atto {

struct Symbol {
    std::string name;
    TypeSpec type;
    bool is_const = false;
    bool is_used = false;
    int line = 1;
    int col = 1;
};

struct FnSignature {
    std::string name;
    std::vector<TypeSpec> params;
    TypeSpec return_type;
    bool is_builtin = false;
    bool variadic = false;
    int line = 1;
};

class Scope {
public:
    explicit Scope(Scope* parent = nullptr) : parent_(parent) {}

    bool declare(const Symbol& sym) {
        if (symbols_.count(sym.name)) return false;
        symbols_[sym.name] = sym;
        return true;
    }

    Symbol* lookup(const std::string& name) {
        auto it = symbols_.find(name);
        if (it != symbols_.end()) return &it->second;
        return parent_ ? parent_->lookup(name) : nullptr;
    }

    Symbol* lookup_local(const std::string& name) {
        auto it = symbols_.find(name);
        return it != symbols_.end() ? &it->second : nullptr;
    }

    const std::unordered_map<std::string, Symbol>& symbols() const { return symbols_; }
    Scope* parent() const { return parent_; }

private:
    Scope* parent_;
    std::unordered_map<std::string, Symbol> symbols_;
};

class SemanticAnalyzer {
public:
    explicit SemanticAnalyzer(DiagnosticEngine& diag);
    void analyze(Program& program);

    const std::unordered_map<std::string, FnSignature>& functions() const { return functions_; }
    const std::unordered_map<std::string, StructDecl>& structs() const { return structs_; }
    std::string symbol_table_json() const;

private:
    void register_builtins();
    bool is_valid_type(const TypeSpec& t) const;
    bool types_compatible(const TypeSpec& expected, const TypeSpec& actual) const;
    void check_stmt(Stmt& stmt, Scope& scope, bool& guarantees_return, bool in_loop);
    void check_block(Stmt& blk, Scope& parent, bool& guarantees_return, bool in_loop);
    TypeSpec check_expr(Expr& expr, Scope& scope);

    DiagnosticEngine& diag_;
    std::unordered_map<std::string, StructDecl> structs_;
    std::unordered_map<std::string, FnSignature> functions_;
    TypeSpec current_return_type_{"void", false, ""};
    std::string current_fn_;
    struct RecordedSymbol {
        std::string scope_name;
        std::string name;
        std::string type;
        bool is_const;
        int line;
    };
    std::vector<RecordedSymbol> recorded_symbols_;
};

} // namespace atto
