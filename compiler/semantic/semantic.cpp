#include "semantic.hpp"
#include <sstream>

namespace atto {

SemanticAnalyzer::SemanticAnalyzer(DiagnosticEngine& diag) : diag_(diag) {
    register_builtins();
}

void SemanticAnalyzer::register_builtins() {
    auto add = [&](const std::string& name, std::vector<TypeSpec> params, TypeSpec ret, bool variadic = false) {
        functions_[name] = FnSignature{name, std::move(params), std::move(ret), true, variadic, 0};
    };
    add("print", {}, TypeSpec{"void", false, ""}, true);
    add("println", {}, TypeSpec{"void", false, ""}, true);
    add("abs", {TypeSpec{"float", false, ""}}, TypeSpec{"float", false, ""});
    add("min", {TypeSpec{"float", false, ""}, TypeSpec{"float", false, ""}}, TypeSpec{"float", false, ""});
    add("max", {TypeSpec{"float", false, ""}, TypeSpec{"float", false, ""}}, TypeSpec{"float", false, ""});
    add("pow", {TypeSpec{"float", false, ""}, TypeSpec{"float", false, ""}}, TypeSpec{"float", false, ""});
    add("sqrt", {TypeSpec{"float", false, ""}}, TypeSpec{"float", false, ""});
    add("floor", {TypeSpec{"float", false, ""}}, TypeSpec{"int", false, ""});
    add("ceil", {TypeSpec{"float", false, ""}}, TypeSpec{"int", false, ""});
    add("len", {TypeSpec{"any", false, ""}}, TypeSpec{"int", false, ""});
    add("substr", {TypeSpec{"string", false, ""}, TypeSpec{"int", false, ""}, TypeSpec{"int", false, ""}}, TypeSpec{"string", false, ""});
    add("upper", {TypeSpec{"string", false, ""}}, TypeSpec{"string", false, ""});
    add("lower", {TypeSpec{"string", false, ""}}, TypeSpec{"string", false, ""});
    add("contains", {TypeSpec{"string", false, ""}, TypeSpec{"string", false, ""}}, TypeSpec{"bool", false, ""});
    add("to_string", {TypeSpec{"any", false, ""}}, TypeSpec{"string", false, ""});
    add("to_int", {TypeSpec{"any", false, ""}}, TypeSpec{"int", false, ""});
    add("to_float", {TypeSpec{"any", false, ""}}, TypeSpec{"float", false, ""});
    add("push", {TypeSpec{"any", false, ""}, TypeSpec{"any", false, ""}}, TypeSpec{"void", false, ""});
    add("assert", {TypeSpec{"bool", false, ""}, TypeSpec{"string", false, ""}}, TypeSpec{"void", false, ""});
}

bool SemanticAnalyzer::is_valid_type(const TypeSpec& t) const {
    if (t.is_array) {
        return is_valid_type(TypeSpec{t.elem_type, false, ""});
    }
    if (t.name == "int" || t.name == "float" || t.name == "bool" ||
        t.name == "string" || t.name == "void" || t.name == "any" || t.name == "unknown") {
        return true;
    }
    return structs_.count(t.name) > 0;
}

bool SemanticAnalyzer::types_compatible(const TypeSpec& expected, const TypeSpec& actual) const {
    if (expected.name == "any" || actual.name == "any" ||
        expected.name == "unknown" || actual.name == "unknown") {
        return true;
    }
    if (expected == actual) return true;
    // Allow implicit int -> float widening
    if (!expected.is_array && !actual.is_array && expected.name == "float" && actual.name == "int") {
        return true;
    }
    // Empty array literal matches any array type
    if (expected.is_array && actual.is_array && actual.elem_type == "any") {
        return true;
    }
    return false;
}

void SemanticAnalyzer::analyze(Program& program) {
    structs_.clear();
    recorded_symbols_.clear();

    // 1. Register structs
    for (const auto& s : program.structs) {
        if (structs_.count(s.name)) {
            diag_.error("E3001", "semantic", s.line, s.col,
                        "Duplicate struct declaration '" + s.name + "'.",
                        "Rename or remove the duplicate struct definition.");
        } else {
            structs_[s.name] = s;
        }
    }

    // Validate struct fields
    for (const auto& s : program.structs) {
        std::unordered_map<std::string, bool> seen;
        for (const auto& f : s.fields) {
            if (seen.count(f.name)) {
                diag_.error("E3002", "semantic", f.line, f.col,
                            "Duplicate field '" + f.name + "' in struct '" + s.name + "'.",
                            "Give every struct field a unique name.");
            }
            seen[f.name] = true;
            if (!is_valid_type(f.type)) {
                diag_.error("E3003", "semantic", f.line, f.col,
                            "Unknown type '" + f.type.to_string() + "' for field '" + f.name + "'.",
                            "Define the struct type before referencing it.");
            }
        }
    }

    // 2. Register function signatures (enables recursion & forward calls)
    for (const auto& fn : program.functions) {
        if (functions_.count(fn.name)) {
            diag_.error("E3004", "semantic", fn.line, fn.col,
                        "Duplicate function declaration '" + fn.name + "'.",
                        "Rename the function or remove the duplicate definition.");
            continue;
        }
        std::vector<TypeSpec> ptypes;
        for (const auto& p : fn.params) {
            if (!is_valid_type(p.type)) {
                diag_.error("E3005", "semantic", p.line, p.col,
                            "Unknown parameter type '" + p.type.to_string() + "' in function '" + fn.name + "'.",
                            "Use int, float, bool, string, [T], or a declared struct type.");
            }
            ptypes.push_back(p.type);
        }
        if (!is_valid_type(fn.return_type)) {
            diag_.error("E3006", "semantic", fn.line, fn.col,
                        "Unknown return type '" + fn.return_type.to_string() + "' in function '" + fn.name + "'.",
                        "Use int, float, bool, string, void, [T], or a declared struct type.");
        }
        functions_[fn.name] = FnSignature{fn.name, std::move(ptypes), fn.return_type, false, false, fn.line};
    }

    // 3. Global variables
    Scope global_scope(nullptr);
    current_fn_ = "<global>";
    for (auto& g : program.globals) {
        bool dummy = false;
        check_stmt(*g, global_scope, dummy, false);
    }

    // 4. Function bodies
    for (auto& fn : program.functions) {
        current_fn_ = fn.name;
        current_return_type_ = fn.return_type;
        Scope fn_scope(&global_scope);
        for (const auto& p : fn.params) {
            if (!fn_scope.declare(Symbol{p.name, p.type, false, false, p.line, p.col})) {
                diag_.error("E3007", "semantic", p.line, p.col,
                            "Duplicate parameter name '" + p.name + "' in function '" + fn.name + "'.",
                            "Give each parameter a distinct name.");
            } else {
                recorded_symbols_.push_back({fn.name, p.name, p.type.to_string(), false, p.line});
            }
        }
        bool returns = false;
        if (fn.body) {
            check_block(*fn.body, fn_scope, returns, false);
        }
        if (fn.return_type.name != "void" && !fn.return_type.is_array && !returns) {
            diag_.warning("W3001", "semantic", fn.line, fn.col,
                          "Function '" + fn.name + "' with return type '" + fn.return_type.to_string() +
                          "' may exit without returning a value.",
                          "Add a 'return' statement covering all control-flow paths.");
        }
    }
}

void SemanticAnalyzer::check_block(Stmt& blk, Scope& parent, bool& guarantees_return, bool in_loop) {
    Scope local(&parent);
    bool terminated = false;
    for (auto& s : blk.body) {
        if (terminated) {
            diag_.warning("W3002", "semantic", s->line, s->col,
                          "Unreachable code detected after return/break/continue statement.",
                          "Remove unreachable statements or restructure the control flow.");
            break;
        }
        bool stmt_ret = false;
        check_stmt(*s, local, stmt_ret, in_loop);
        if (stmt_ret) {
            guarantees_return = true;
            terminated = true;
        } else if (s->kind == Stmt::Kind::Break || s->kind == Stmt::Kind::Continue) {
            terminated = true;
        }
    }
}

void SemanticAnalyzer::check_stmt(Stmt& stmt, Scope& scope, bool& guarantees_return, bool in_loop) {
    switch (stmt.kind) {
        case Stmt::Kind::VarDecl: {
            if (scope.lookup_local(stmt.name)) {
                diag_.error("E3008", "semantic", stmt.line, stmt.col,
                            "Duplicate variable declaration '" + stmt.name + "' in the same scope.",
                            "Rename the variable or assign to the existing variable without 'let'/'const'.");
            }
            TypeSpec final_type = stmt.has_type_annot ? stmt.type_annot : TypeSpec{"unknown", false, ""};
            if (stmt.has_type_annot && !is_valid_type(stmt.type_annot)) {
                diag_.error("E3009", "semantic", stmt.line, stmt.col,
                            "Unknown type '" + stmt.type_annot.to_string() + "' for variable '" + stmt.name + "'.",
                            "Use a built-in type (int, float, bool, string) or a declared struct.");
            }
            if (stmt.expr) {
                TypeSpec init_type = check_expr(*stmt.expr, scope);
                if (!stmt.has_type_annot) {
                    final_type = init_type;
                    stmt.type_annot = init_type;
                } else if (!types_compatible(stmt.type_annot, init_type)) {
                    diag_.error("E3010", "semantic", stmt.line, stmt.col,
                                "Type mismatch in declaration of '" + stmt.name + "': expected '" +
                                stmt.type_annot.to_string() + "', got '" + init_type.to_string() + "'.",
                                "Change the initializer expression or update the declared type annotation.");
                }
            }
            scope.declare(Symbol{stmt.name, final_type, stmt.is_const, false, stmt.line, stmt.col});
            recorded_symbols_.push_back({current_fn_, stmt.name, final_type.to_string(), stmt.is_const, stmt.line});
            break;
        }
        case Stmt::Kind::Assign: {
            if (!stmt.target || !stmt.expr) break;
            TypeSpec rhs_t = check_expr(*stmt.expr, scope);
            if (stmt.target->kind == Expr::Kind::Ident) {
                Symbol* sym = scope.lookup(stmt.target->str_val);
                if (!sym) {
                    diag_.error("E3011", "semantic", stmt.target->line, stmt.target->col,
                                "Undefined variable '" + stmt.target->str_val + "'.",
                                "Declare '" + stmt.target->str_val + "' with 'let' before assigning to it.");
                } else if (sym->is_const) {
                    diag_.error("E3012", "semantic", stmt.target->line, stmt.target->col,
                                "Cannot reassign constant '" + sym->name + "'.",
                                "Declare '" + sym->name + "' with 'let' instead of 'const' if it needs to change.");
                } else if (!types_compatible(sym->type, rhs_t)) {
                    diag_.error("E3013", "semantic", stmt.line, stmt.col,
                                "Type mismatch assigning to '" + sym->name + "': expected '" +
                                sym->type.to_string() + "', got '" + rhs_t.to_string() + "'.",
                                "Convert the value or match the variable's declared type.");
                }
                if (sym) stmt.target->resolved_type = sym->type;
            } else if (stmt.target->kind == Expr::Kind::Member || stmt.target->kind == Expr::Kind::Index) {
                TypeSpec lhs_t = check_expr(*stmt.target, scope);
                if (!types_compatible(lhs_t, rhs_t)) {
                    diag_.error("E3014", "semantic", stmt.line, stmt.col,
                                "Type mismatch in assignment: expected '" + lhs_t.to_string() +
                                "', got '" + rhs_t.to_string() + "'.",
                                "Ensure the assigned value matches the target type.");
                }
            } else {
                diag_.error("E3015", "semantic", stmt.target->line, stmt.target->col,
                            "Invalid assignment target.",
                            "Assign to a variable, struct field, or array element.");
            }
            break;
        }
        case Stmt::Kind::ExprStmt:
            if (stmt.expr) check_expr(*stmt.expr, scope);
            break;
        case Stmt::Kind::Block:
            check_block(stmt, scope, guarantees_return, in_loop);
            break;
        case Stmt::Kind::If: {
            if (stmt.expr) {
                TypeSpec cond_t = check_expr(*stmt.expr, scope);
                if (cond_t.name != "bool" && cond_t.name != "unknown" && cond_t.name != "any") {
                    diag_.error("E3016", "semantic", stmt.expr->line, stmt.expr->col,
                                "Condition in 'if' must be 'bool', got '" + cond_t.to_string() + "'.",
                                "Use a comparison or boolean expression (e.g., x > 0).");
                }
            }
            bool then_ret = false;
            bool else_ret = false;
            if (stmt.then_branch) check_stmt(*stmt.then_branch, scope, then_ret, in_loop);
            if (stmt.else_branch) check_stmt(*stmt.else_branch, scope, else_ret, in_loop);
            if (then_ret && else_ret) guarantees_return = true;
            break;
        }
        case Stmt::Kind::While: {
            if (stmt.expr) {
                TypeSpec cond_t = check_expr(*stmt.expr, scope);
                if (cond_t.name != "bool" && cond_t.name != "unknown" && cond_t.name != "any") {
                    diag_.error("E3017", "semantic", stmt.expr->line, stmt.expr->col,
                                "Condition in 'while' must be 'bool', got '" + cond_t.to_string() + "'.",
                                "Use a comparison or boolean expression.");
                }
            }
            bool dummy = false;
            if (stmt.then_branch) check_stmt(*stmt.then_branch, scope, dummy, true);
            break;
        }
        case Stmt::Kind::For: {
            Scope loop_scope(&scope);
            bool dummy = false;
            if (stmt.init_stmt) check_stmt(*stmt.init_stmt, loop_scope, dummy, true);
            if (stmt.expr) {
                TypeSpec cond_t = check_expr(*stmt.expr, loop_scope);
                if (cond_t.name != "bool" && cond_t.name != "unknown" && cond_t.name != "any") {
                    diag_.error("E3018", "semantic", stmt.expr->line, stmt.expr->col,
                                "Condition in 'for' must be 'bool', got '" + cond_t.to_string() + "'.",
                                "Use a comparison or boolean expression.");
                }
            }
            if (stmt.step_stmt) check_stmt(*stmt.step_stmt, loop_scope, dummy, true);
            if (stmt.then_branch) check_stmt(*stmt.then_branch, loop_scope, dummy, true);
            break;
        }
        case Stmt::Kind::Return: {
            guarantees_return = true;
            if (!stmt.expr) {
                if (current_return_type_.name != "void") {
                    diag_.error("E3019", "semantic", stmt.line, stmt.col,
                                "Function '" + current_fn_ + "' must return a value of type '" +
                                current_return_type_.to_string() + "'.",
                                "Add an expression after 'return'.");
                }
            } else {
                TypeSpec ret_t = check_expr(*stmt.expr, scope);
                if (current_return_type_.name == "void") {
                    diag_.error("E3020", "semantic", stmt.line, stmt.col,
                                "Void function '" + current_fn_ + "' cannot return a value.",
                                "Remove the return value or change the function's return type.");
                } else if (!types_compatible(current_return_type_, ret_t)) {
                    diag_.error("E3021", "semantic", stmt.line, stmt.col,
                                "Invalid return type in '" + current_fn_ + "': expected '" +
                                current_return_type_.to_string() + "', got '" + ret_t.to_string() + "'.",
                                "Return a value matching '" + current_return_type_.to_string() + "'.");
                }
            }
            break;
        }
        case Stmt::Kind::Break:
            if (!in_loop) {
                diag_.error("E3022", "semantic", stmt.line, stmt.col,
                            "'break' statement outside of a loop.",
                            "Use 'break' only inside 'while' or 'for' loops.");
            }
            break;
        case Stmt::Kind::Continue:
            if (!in_loop) {
                diag_.error("E3023", "semantic", stmt.line, stmt.col,
                            "'continue' statement outside of a loop.",
                            "Use 'continue' only inside 'while' or 'for' loops.");
            }
            break;
    }
}

TypeSpec SemanticAnalyzer::check_expr(Expr& expr, Scope& scope) {
    switch (expr.kind) {
        case Expr::Kind::IntLit:
            expr.resolved_type = TypeSpec{"int", false, ""};
            return expr.resolved_type;
        case Expr::Kind::FloatLit:
            expr.resolved_type = TypeSpec{"float", false, ""};
            return expr.resolved_type;
        case Expr::Kind::BoolLit:
            expr.resolved_type = TypeSpec{"bool", false, ""};
            return expr.resolved_type;
        case Expr::Kind::StringLit:
            expr.resolved_type = TypeSpec{"string", false, ""};
            return expr.resolved_type;
        case Expr::Kind::Ident: {
            Symbol* sym = scope.lookup(expr.str_val);
            if (!sym) {
                diag_.error("E3024", "semantic", expr.line, expr.col,
                            "Undefined variable '" + expr.str_val + "'.",
                            "Declare the variable before using it or check the variable name.");
                expr.resolved_type = TypeSpec{"unknown", false, ""};
            } else {
                sym->is_used = true;
                expr.resolved_type = sym->type;
            }
            return expr.resolved_type;
        }
        case Expr::Kind::Unary: {
            TypeSpec operand = check_expr(*expr.lhs, scope);
            if (expr.str_val == "-") {
                if (operand.name != "int" && operand.name != "float" && operand.name != "unknown") {
                    diag_.error("E3025", "semantic", expr.line, expr.col,
                                "Unary '-' requires numeric operand, got '" + operand.to_string() + "'.",
                                "Apply '-' only to int or float values.");
                }
                expr.resolved_type = operand;
            } else if (expr.str_val == "!") {
                if (operand.name != "bool" && operand.name != "unknown") {
                    diag_.error("E3026", "semantic", expr.line, expr.col,
                                "Logical '!' requires 'bool' operand, got '" + operand.to_string() + "'.",
                                "Apply '!' only to boolean expressions.");
                }
                expr.resolved_type = TypeSpec{"bool", false, ""};
            }
            return expr.resolved_type;
        }
        case Expr::Kind::Binary: {
            TypeSpec lt = check_expr(*expr.lhs, scope);
            TypeSpec rt = check_expr(*expr.rhs, scope);
            const std::string& op = expr.str_val;
            if (op == "+" && (lt.name == "string" || rt.name == "string")) {
                expr.resolved_type = TypeSpec{"string", false, ""};
            } else if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") {
                bool lnum = (lt.name == "int" || lt.name == "float" || lt.name == "unknown");
                bool rnum = (rt.name == "int" || rt.name == "float" || rt.name == "unknown");
                if (!lnum || !rnum) {
                    diag_.error("E3027", "semantic", expr.line, expr.col,
                                "Operator '" + op + "' cannot be applied to '" + lt.to_string() +
                                "' and '" + rt.to_string() + "'.",
                                "Use numeric operands (int or float) for arithmetic.");
                    expr.resolved_type = TypeSpec{"unknown", false, ""};
                } else if (lt.name == "float" || rt.name == "float") {
                    expr.resolved_type = TypeSpec{"float", false, ""};
                } else {
                    expr.resolved_type = TypeSpec{"int", false, ""};
                }
            } else if (op == "<" || op == "<=" || op == ">" || op == ">=") {
                expr.resolved_type = TypeSpec{"bool", false, ""};
            } else if (op == "==" || op == "!=") {
                expr.resolved_type = TypeSpec{"bool", false, ""};
            } else if (op == "&&" || op == "||") {
                if ((lt.name != "bool" && lt.name != "unknown") ||
                    (rt.name != "bool" && rt.name != "unknown")) {
                    diag_.error("E3028", "semantic", expr.line, expr.col,
                                "Logical operator '" + op + "' requires 'bool' operands.",
                                "Ensure both sides of '" + op + "' evaluate to bool.");
                }
                expr.resolved_type = TypeSpec{"bool", false, ""};
            }
            return expr.resolved_type;
        }
        case Expr::Kind::Call: {
            if (!expr.lhs || expr.lhs->kind != Expr::Kind::Ident) {
                diag_.error("E3029", "semantic", expr.line, expr.col,
                            "Invalid function call target.",
                            "Call a declared function by name.");
                return TypeSpec{"unknown", false, ""};
            }
            const std::string& fname = expr.lhs->str_val;
            auto it = functions_.find(fname);
            if (it == functions_.end()) {
                diag_.error("E3030", "semantic", expr.line, expr.col,
                            "Undefined function '" + fname + "'.",
                            "Declare '" + fname + "' with 'fn' before calling it or check the spelling.");
                for (auto& a : expr.args) check_expr(*a, scope);
                expr.resolved_type = TypeSpec{"unknown", false, ""};
                return expr.resolved_type;
            }
            const FnSignature& sig = it->second;
            if (!sig.variadic && expr.args.size() != sig.params.size()) {
                diag_.error("E3031", "semantic", expr.line, expr.col,
                            "Function '" + fname + "' expects " + std::to_string(sig.params.size()) +
                            " argument(s), got " + std::to_string(expr.args.size()) + ".",
                            "Pass the exact number of arguments declared by '" + fname + "'.");
            }
            for (size_t i = 0; i < expr.args.size(); ++i) {
                TypeSpec at = check_expr(*expr.args[i], scope);
                if (!sig.variadic && i < sig.params.size()) {
                    if (!types_compatible(sig.params[i], at)) {
                        diag_.error("E3032", "semantic", expr.args[i]->line, expr.args[i]->col,
                                    "Argument " + std::to_string(i + 1) + " of '" + fname +
                                    "' has type '" + at.to_string() + "', expected '" +
                                    sig.params[i].to_string() + "'.",
                                    "Pass a value matching parameter type '" + sig.params[i].to_string() + "'.");
                    }
                }
            }
            // Refine return type for abs/min/max on ints
            if ((fname == "abs" || fname == "min" || fname == "max") && !expr.args.empty()) {
                bool any_float = false;
                for (auto& a : expr.args) if (a->resolved_type.name == "float") any_float = true;
                expr.resolved_type = TypeSpec{any_float ? "float" : "int", false, ""};
            } else {
                expr.resolved_type = sig.return_type;
            }
            return expr.resolved_type;
        }
        case Expr::Kind::StructLit: {
            auto it = structs_.find(expr.str_val);
            if (it == structs_.end()) {
                diag_.error("E3033", "semantic", expr.line, expr.col,
                            "Undefined struct type '" + expr.str_val + "'.",
                            "Declare 'struct " + expr.str_val + " { ... }' before constructing it.");
                for (auto& f : expr.fields) check_expr(*f.second, scope);
                expr.resolved_type = TypeSpec{"unknown", false, ""};
                return expr.resolved_type;
            }
            const StructDecl& sd = it->second;
            for (auto& f : expr.fields) {
                TypeSpec ft = check_expr(*f.second, scope);
                bool found = false;
                for (const auto& df : sd.fields) {
                    if (df.name == f.first) {
                        found = true;
                        if (!types_compatible(df.type, ft)) {
                            diag_.error("E3034", "semantic", f.second->line, f.second->col,
                                        "Field '" + f.first + "' of struct '" + sd.name +
                                        "' expects '" + df.type.to_string() + "', got '" + ft.to_string() + "'.",
                                        "Provide a value matching the struct field type.");
                        }
                        break;
                    }
                }
                if (!found) {
                    diag_.error("E3035", "semantic", f.second->line, f.second->col,
                                "Struct '" + sd.name + "' has no field named '" + f.first + "'.",
                                "Check the field name in struct definition '" + sd.name + "'.");
                }
            }
            expr.resolved_type = TypeSpec{expr.str_val, false, ""};
            return expr.resolved_type;
        }
        case Expr::Kind::Member: {
            TypeSpec ot = check_expr(*expr.lhs, scope);
            auto it = structs_.find(ot.name);
            if (it == structs_.end()) {
                if (ot.name != "unknown") {
                    diag_.error("E3036", "semantic", expr.line, expr.col,
                                "Cannot access field '" + expr.str_val + "' on non-struct type '" +
                                ot.to_string() + "'.",
                                "Ensure the object is a struct instance.");
                }
                expr.resolved_type = TypeSpec{"unknown", false, ""};
                return expr.resolved_type;
            }
            for (const auto& f : it->second.fields) {
                if (f.name == expr.str_val) {
                    expr.resolved_type = f.type;
                    return f.type;
                }
            }
            diag_.error("E3037", "semantic", expr.line, expr.col,
                        "Struct '" + ot.name + "' has no field named '" + expr.str_val + "'.",
                        "Verify the field name declared in 'struct " + ot.name + "'.");
            expr.resolved_type = TypeSpec{"unknown", false, ""};
            return expr.resolved_type;
        }
        case Expr::Kind::ArrayLit: {
            TypeSpec elem{"any", false, ""};
            for (size_t i = 0; i < expr.args.size(); ++i) {
                TypeSpec et = check_expr(*expr.args[i], scope);
                if (i == 0) elem = et;
            }
            expr.resolved_type = TypeSpec{"array", true, elem.name};
            return expr.resolved_type;
        }
        case Expr::Kind::Index: {
            TypeSpec tt = check_expr(*expr.lhs, scope);
            TypeSpec it = check_expr(*expr.rhs, scope);
            if (it.name != "int" && it.name != "unknown") {
                diag_.error("E3038", "semantic", expr.rhs->line, expr.rhs->col,
                            "Array/string index must be 'int', got '" + it.to_string() + "'.",
                            "Use an integer expression for indexing.");
            }
            if (tt.is_array) {
                expr.resolved_type = TypeSpec{tt.elem_type, false, ""};
            } else if (tt.name == "string") {
                expr.resolved_type = TypeSpec{"string", false, ""};
            } else if (tt.name != "unknown") {
                diag_.error("E3039", "semantic", expr.line, expr.col,
                            "Type '" + tt.to_string() + "' is not indexable.",
                            "Only arrays and strings support '[index]' access.");
                expr.resolved_type = TypeSpec{"unknown", false, ""};
            }
            return expr.resolved_type;
        }
    }
    return TypeSpec{"unknown", false, ""};
}

std::string SemanticAnalyzer::symbol_table_json() const {
    std::ostringstream o;
    o << "[";
    for (size_t i = 0; i < recorded_symbols_.size(); ++i) {
        if (i) o << ",";
        const auto& s = recorded_symbols_[i];
        o << "{\"scope\":" << json_str(s.scope_name)
          << ",\"name\":" << json_str(s.name)
          << ",\"type\":" << json_str(s.type)
          << ",\"const\":" << json_bool(s.is_const)
          << ",\"line\":" << s.line << "}";
    }
    o << "]";
    return o.str();
}

} // namespace atto
