#include "vm.hpp"
#include <sstream>
#include <cmath>
#include <algorithm>
#include <cctype>

namespace atto {

std::string Value::to_string() const {
    std::ostringstream o;
    switch (kind) {
        case Kind::Void:   return "void";
        case Kind::Int:    return std::to_string(i);
        case Kind::Float:  o << f; return o.str();
        case Kind::Bool:   return b ? "true" : "false";
        case Kind::String: return s;
        case Kind::Struct: {
            o << type_name << " { ";
            if (fields) {
                bool first = true;
                for (const auto& kv : *fields) {
                    if (!first) o << ", ";
                    first = false;
                    o << kv.first << ": " << kv.second.to_debug_string();
                }
            }
            o << " }";
            return o.str();
        }
        case Kind::Array: {
            o << "[";
            if (elems) {
                for (size_t idx = 0; idx < elems->size(); ++idx) {
                    if (idx) o << ", ";
                    o << (*elems)[idx].to_debug_string();
                }
            }
            o << "]";
            return o.str();
        }
    }
    return "";
}

std::string Value::to_debug_string() const {
    if (kind == Kind::String) return "\"" + s + "\"";
    return to_string();
}

AttoVM::AttoVM(DiagnosticEngine& diag) : diag_(diag) {}

void AttoVM::record_frame(int line, int col, const std::string& event,
                          const std::shared_ptr<Env>& env, const std::string& note) {
    if (!capture_trace_ || trace_.size() >= 300) return;
    DebugFrame df;
    df.step = steps_;
    df.line = line;
    df.column = col;
    df.function = call_stack_.empty() ? "<global>" : call_stack_.back();
    df.event = breakpoints_.count(line) && event == "line" ? "breakpoint" : event;
    df.note = note;
    df.call_stack = call_stack_;
    df.stdout_snapshot = stdout_;
    if (env) {
        std::shared_ptr<Env> cur = env;
        std::unordered_set<std::string> seen;
        while (cur && cur != global_env_) {
            for (const auto& kv : cur->vars) {
                if (!seen.count(kv.first)) {
                    seen.insert(kv.first);
                    df.locals.emplace_back(kv.first, kv.second.to_debug_string());
                }
            }
            cur = cur->parent;
        }
        std::sort(df.locals.begin(), df.locals.end());
    }
    trace_.push_back(std::move(df));
}

ExecResult AttoVM::execute(const Program& prog, bool capture_trace,
                           const std::unordered_set<int>& breakpoints, int max_steps) {
    fns_.clear();
    structs_.clear();
    stdout_.clear();
    runtime_error_.clear();
    trace_.clear();
    call_stack_.clear();
    failed_ = false;
    steps_ = 0;
    capture_trace_ = capture_trace;
    breakpoints_ = breakpoints;
    max_steps_ = max_steps;
    global_env_ = std::make_shared<Env>(nullptr);

    for (const auto& s : prog.structs) structs_[s.name] = &s;
    for (const auto& f : prog.functions) fns_[f.name] = &f;

    // Evaluate globals
    Value dummy;
    call_stack_.push_back("<global>");
    for (const auto& g : prog.globals) {
        if (failed_) break;
        exec_stmt(*g, global_env_, dummy);
    }
    call_stack_.pop_back();

    int64_t exit_code = 0;
    if (!failed_ && fns_.count("main")) {
        std::vector<Value> no_args;
        Value res = call_function("main", no_args, fns_["main"]->line, fns_["main"]->col);
        if (res.kind == Value::Kind::Int) exit_code = res.i;
    } else if (!failed_) {
        runtime_error_ = "Entry point function 'main' was not found.";
        diag_.error("E4001", "runtime", 1, 1, runtime_error_,
                    "Define 'fn main() -> int { return 0; }'.");
        failed_ = true;
    }

    return ExecResult{!failed_, exit_code, stdout_, runtime_error_, steps_, std::move(trace_)};
}

Value AttoVM::call_builtin(const std::string& name, std::vector<Value>& args,
                           int line, int col, const std::shared_ptr<Env>& env) {
    if (name == "print" || name == "println") {
        std::string chunk;
        for (size_t i = 0; i < args.size(); ++i) {
            if (i) chunk += " ";
            chunk += args[i].to_string();
        }
        if (name == "println") chunk += "\n";
        stdout_ += chunk;
        record_frame(line, col, "print", env, chunk);
        return Value::make_void();
    }
    if (name == "abs" && !args.empty()) {
        if (args[0].kind == Value::Kind::Float) return Value::make_float(std::fabs(args[0].f));
        return Value::make_int(args[0].i < 0 ? -args[0].i : args[0].i);
    }
    if (name == "min" && args.size() >= 2) {
        if (args[0].kind == Value::Kind::Float || args[1].kind == Value::Kind::Float)
            return Value::make_float(std::min(args[0].as_double(), args[1].as_double()));
        return Value::make_int(std::min(args[0].i, args[1].i));
    }
    if (name == "max" && args.size() >= 2) {
        if (args[0].kind == Value::Kind::Float || args[1].kind == Value::Kind::Float)
            return Value::make_float(std::max(args[0].as_double(), args[1].as_double()));
        return Value::make_int(std::max(args[0].i, args[1].i));
    }
    if (name == "pow" && args.size() >= 2) {
        return Value::make_float(std::pow(args[0].as_double(), args[1].as_double()));
    }
    if (name == "sqrt" && !args.empty()) {
        return Value::make_float(std::sqrt(args[0].as_double()));
    }
    if (name == "floor" && !args.empty()) {
        return Value::make_int(static_cast<int64_t>(std::floor(args[0].as_double())));
    }
    if (name == "ceil" && !args.empty()) {
        return Value::make_int(static_cast<int64_t>(std::ceil(args[0].as_double())));
    }
    if (name == "len" && !args.empty()) {
        if (args[0].kind == Value::Kind::String) return Value::make_int(static_cast<int64_t>(args[0].s.size()));
        if (args[0].kind == Value::Kind::Array && args[0].elems) return Value::make_int(static_cast<int64_t>(args[0].elems->size()));
        return Value::make_int(0);
    }
    if (name == "substr" && args.size() >= 3 && args[0].kind == Value::Kind::String) {
        size_t start = static_cast<size_t>(std::max<int64_t>(0, args[1].i));
        size_t count = static_cast<size_t>(std::max<int64_t>(0, args[2].i));
        if (start >= args[0].s.size()) return Value::make_string("");
        return Value::make_string(args[0].s.substr(start, count));
    }
    if (name == "upper" && !args.empty()) {
        std::string r = args[0].s;
        for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return Value::make_string(r);
    }
    if (name == "lower" && !args.empty()) {
        std::string r = args[0].s;
        for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return Value::make_string(r);
    }
    if (name == "contains" && args.size() >= 2) {
        return Value::make_bool(args[0].s.find(args[1].s) != std::string::npos);
    }
    if (name == "to_string" && !args.empty()) {
        return Value::make_string(args[0].to_string());
    }
    if (name == "to_int" && !args.empty()) {
        if (args[0].kind == Value::Kind::String) return Value::make_int(std::strtoll(args[0].s.c_str(), nullptr, 10));
        if (args[0].kind == Value::Kind::Float) return Value::make_int(static_cast<int64_t>(args[0].f));
        if (args[0].kind == Value::Kind::Bool) return Value::make_int(args[0].b ? 1 : 0);
        return Value::make_int(args[0].i);
    }
    if (name == "to_float" && !args.empty()) {
        if (args[0].kind == Value::Kind::String) return Value::make_float(std::strtod(args[0].s.c_str(), nullptr));
        return Value::make_float(args[0].as_double());
    }
    if (name == "push" && args.size() >= 2 && args[0].kind == Value::Kind::Array && args[0].elems) {
        args[0].elems->push_back(args[1]);
        return Value::make_void();
    }
    if (name == "assert" && args.size() >= 2) {
        if (!args[0].b) {
            runtime_error_ = "Assertion failed: " + args[1].to_string();
            diag_.error("E4002", "runtime", line, col, runtime_error_,
                        "Verify the condition passed to assert().");
            failed_ = true;
        }
        return Value::make_void();
    }
    return Value::make_void();
}

Value AttoVM::call_function(const std::string& name, std::vector<Value>& args, int line, int col) {
    if (call_stack_.size() > 128) {
        runtime_error_ = "Stack overflow: maximum recursion depth (128) exceeded in '" + name + "'.";
        diag_.error("E4003", "runtime", line, col, runtime_error_,
                    "Ensure recursive functions have a reachable base case.");
        failed_ = true;
        return Value::make_void();
    }
    auto it = fns_.find(name);
    if (it == fns_.end()) {
        return call_builtin(name, args, line, col, global_env_);
    }
    const FnDecl* fn = it->second;
    auto fn_env = std::make_shared<Env>(global_env_);
    for (size_t i = 0; i < fn->params.size() && i < args.size(); ++i) {
        fn_env->vars[fn->params[i].name] = args[i];
    }
    call_stack_.push_back(name);
    record_frame(fn->line, fn->col, "call", fn_env, "enter " + name + "()");
    Value ret_val = Value::make_void();
    if (fn->body) {
        exec_stmt(*fn->body, fn_env, ret_val);
    }
    record_frame(fn->line, fn->col, "return", fn_env, "return " + ret_val.to_debug_string());
    call_stack_.pop_back();
    return ret_val;
}

AttoVM::Signal AttoVM::exec_stmt(const Stmt& s, std::shared_ptr<Env> env, Value& return_val) {
    if (failed_) return Signal::None;
    if (++steps_ > max_steps_) {
        runtime_error_ = "Execution step limit (" + std::to_string(max_steps_) + ") exceeded.";
        diag_.error("E4004", "runtime", s.line, s.col, runtime_error_,
                    "Check for an infinite loop in your program.");
        failed_ = true;
        return Signal::None;
    }

    switch (s.kind) {
        case Stmt::Kind::Block: {
            auto blk_env = std::make_shared<Env>(env);
            for (const auto& child : s.body) {
                Signal sig = exec_stmt(*child, blk_env, return_val);
                if (sig != Signal::None || failed_) return sig;
            }
            return Signal::None;
        }
        case Stmt::Kind::VarDecl: {
            Value val = s.expr ? eval_expr(*s.expr, env) : Value::make_int(0);
            env->vars[s.name] = val;
            record_frame(s.line, s.col, "line", env, s.name + " = " + val.to_debug_string());
            return Signal::None;
        }
        case Stmt::Kind::Assign: {
            Value val = eval_expr(*s.expr, env);
            if (s.target->kind == Expr::Kind::Ident) {
                Value* slot = env->find(s.target->str_val);
                if (slot) *slot = val;
                record_frame(s.line, s.col, "line", env, s.target->str_val + " = " + val.to_debug_string());
            } else if (s.target->kind == Expr::Kind::Member) {
                Value obj = eval_expr(*s.target->lhs, env);
                if (obj.kind == Value::Kind::Struct && obj.fields) {
                    (*obj.fields)[s.target->str_val] = val;
                }
                record_frame(s.line, s.col, "line", env, "." + s.target->str_val + " = " + val.to_debug_string());
            } else if (s.target->kind == Expr::Kind::Index) {
                Value arr = eval_expr(*s.target->lhs, env);
                Value idx = eval_expr(*s.target->rhs, env);
                if (arr.kind == Value::Kind::Array && arr.elems &&
                    idx.i >= 0 && static_cast<size_t>(idx.i) < arr.elems->size()) {
                    (*arr.elems)[static_cast<size_t>(idx.i)] = val;
                }
            }
            return Signal::None;
        }
        case Stmt::Kind::ExprStmt:
            if (s.expr) eval_expr(*s.expr, env);
            return Signal::None;
        case Stmt::Kind::If: {
            record_frame(s.line, s.col, "line", env, "if branch");
            Value cond = eval_expr(*s.expr, env);
            if (cond.b) {
                if (s.then_branch) return exec_stmt(*s.then_branch, env, return_val);
            } else if (s.else_branch) {
                return exec_stmt(*s.else_branch, env, return_val);
            }
            return Signal::None;
        }
        case Stmt::Kind::While: {
            while (!failed_) {
                record_frame(s.line, s.col, "line", env, "while condition");
                Value cond = eval_expr(*s.expr, env);
                if (!cond.b) break;
                Signal sig = exec_stmt(*s.then_branch, env, return_val);
                if (sig == Signal::Return) return Signal::Return;
                if (sig == Signal::Break) break;
            }
            return Signal::None;
        }
        case Stmt::Kind::For: {
            auto loop_env = std::make_shared<Env>(env);
            if (s.init_stmt) exec_stmt(*s.init_stmt, loop_env, return_val);
            while (!failed_) {
                if (s.expr) {
                    Value cond = eval_expr(*s.expr, loop_env);
                    if (!cond.b) break;
                }
                Signal sig = exec_stmt(*s.then_branch, loop_env, return_val);
                if (sig == Signal::Return) return Signal::Return;
                if (sig == Signal::Break) break;
                if (s.step_stmt) exec_stmt(*s.step_stmt, loop_env, return_val);
            }
            return Signal::None;
        }
        case Stmt::Kind::Return:
            return_val = s.expr ? eval_expr(*s.expr, env) : Value::make_void();
            record_frame(s.line, s.col, "line", env, "return " + return_val.to_debug_string());
            return Signal::Return;
        case Stmt::Kind::Break:
            return Signal::Break;
        case Stmt::Kind::Continue:
            return Signal::Continue;
    }
    return Signal::None;
}

Value AttoVM::eval_expr(const Expr& e, std::shared_ptr<Env> env) {
    if (failed_) return Value::make_void();
    switch (e.kind) {
        case Expr::Kind::IntLit:    return Value::make_int(e.int_val);
        case Expr::Kind::FloatLit:  return Value::make_float(e.float_val);
        case Expr::Kind::BoolLit:   return Value::make_bool(e.bool_val);
        case Expr::Kind::StringLit: return Value::make_string(e.str_val);
        case Expr::Kind::Ident: {
            Value* v = env->find(e.str_val);
            return v ? *v : Value::make_void();
        }
        case Expr::Kind::Unary: {
            Value v = eval_expr(*e.lhs, env);
            if (e.str_val == "-") {
                return v.kind == Value::Kind::Float ? Value::make_float(-v.f) : Value::make_int(-v.i);
            }
            if (e.str_val == "!") return Value::make_bool(!v.b);
            return v;
        }
        case Expr::Kind::Binary: {
            if (e.str_val == "&&") {
                Value l = eval_expr(*e.lhs, env);
                if (!l.b) return Value::make_bool(false);
                return Value::make_bool(eval_expr(*e.rhs, env).b);
            }
            if (e.str_val == "||") {
                Value l = eval_expr(*e.lhs, env);
                if (l.b) return Value::make_bool(true);
                return Value::make_bool(eval_expr(*e.rhs, env).b);
            }
            Value l = eval_expr(*e.lhs, env);
            Value r = eval_expr(*e.rhs, env);
            if (e.str_val == "+") {
                if (l.kind == Value::Kind::String || r.kind == Value::Kind::String)
                    return Value::make_string(l.to_string() + r.to_string());
                if (l.kind == Value::Kind::Float || r.kind == Value::Kind::Float)
                    return Value::make_float(l.as_double() + r.as_double());
                return Value::make_int(l.i + r.i);
            }
            if (e.str_val == "-") {
                if (l.kind == Value::Kind::Float || r.kind == Value::Kind::Float)
                    return Value::make_float(l.as_double() - r.as_double());
                return Value::make_int(l.i - r.i);
            }
            if (e.str_val == "*") {
                if (l.kind == Value::Kind::Float || r.kind == Value::Kind::Float)
                    return Value::make_float(l.as_double() * r.as_double());
                return Value::make_int(l.i * r.i);
            }
            if (e.str_val == "/") {
                if ((r.kind == Value::Kind::Int && r.i == 0) || (r.kind == Value::Kind::Float && r.f == 0.0)) {
                    runtime_error_ = "Division by zero at runtime.";
                    diag_.error("E4005", "runtime", e.line, e.col, runtime_error_,
                                "Guard divisions so the denominator is non-zero.");
                    failed_ = true;
                    return Value::make_int(0);
                }
                if (l.kind == Value::Kind::Float || r.kind == Value::Kind::Float)
                    return Value::make_float(l.as_double() / r.as_double());
                return Value::make_int(l.i / r.i);
            }
            if (e.str_val == "%") {
                if (r.i == 0) {
                    runtime_error_ = "Modulo by zero at runtime.";
                    diag_.error("E4006", "runtime", e.line, e.col, runtime_error_,
                                "Ensure the right operand of '%' is non-zero.");
                    failed_ = true;
                    return Value::make_int(0);
                }
                return Value::make_int(l.i % r.i);
            }
            if (e.str_val == "==") {
                if (l.kind == Value::Kind::String) return Value::make_bool(l.s == r.s);
                if (l.kind == Value::Kind::Bool) return Value::make_bool(l.b == r.b);
                return Value::make_bool(l.as_double() == r.as_double());
            }
            if (e.str_val == "!=") {
                if (l.kind == Value::Kind::String) return Value::make_bool(l.s != r.s);
                if (l.kind == Value::Kind::Bool) return Value::make_bool(l.b != r.b);
                return Value::make_bool(l.as_double() != r.as_double());
            }
            if (e.str_val == "<")  return Value::make_bool(l.as_double() < r.as_double());
            if (e.str_val == "<=") return Value::make_bool(l.as_double() <= r.as_double());
            if (e.str_val == ">")  return Value::make_bool(l.as_double() > r.as_double());
            if (e.str_val == ">=") return Value::make_bool(l.as_double() >= r.as_double());
            return Value::make_void();
        }
        case Expr::Kind::Call: {
            std::string fname = e.lhs ? e.lhs->str_val : "";
            std::vector<Value> args;
            args.reserve(e.args.size());
            for (const auto& a : e.args) args.push_back(eval_expr(*a, env));
            if (fns_.count(fname)) {
                return call_function(fname, args, e.line, e.col);
            }
            return call_builtin(fname, args, e.line, e.col, env);
        }
        case Expr::Kind::StructLit: {
            StructInstance data;
            for (const auto& f : e.fields) {
                data[f.first] = eval_expr(*f.second, env);
            }
            return Value::make_struct(e.str_val, std::move(data));
        }
        case Expr::Kind::Member: {
            Value obj = eval_expr(*e.lhs, env);
            if (obj.kind == Value::Kind::Struct && obj.fields) {
                auto it = obj.fields->find(e.str_val);
                if (it != obj.fields->end()) return it->second;
            }
            return Value::make_void();
        }
        case Expr::Kind::ArrayLit: {
            ArrayInstance elems;
            elems.reserve(e.args.size());
            for (const auto& a : e.args) elems.push_back(eval_expr(*a, env));
            return Value::make_array(std::move(elems));
        }
        case Expr::Kind::Index: {
            Value target = eval_expr(*e.lhs, env);
            Value idx = eval_expr(*e.rhs, env);
            if (target.kind == Value::Kind::Array && target.elems) {
                if (idx.i < 0 || static_cast<size_t>(idx.i) >= target.elems->size()) {
                    runtime_error_ = "Array index " + std::to_string(idx.i) + " out of bounds.";
                    diag_.error("E4007", "runtime", e.line, e.col, runtime_error_,
                                "Ensure index is between 0 and len(array) - 1.");
                    failed_ = true;
                    return Value::make_void();
                }
                return (*target.elems)[static_cast<size_t>(idx.i)];
            }
            if (target.kind == Value::Kind::String) {
                if (idx.i >= 0 && static_cast<size_t>(idx.i) < target.s.size()) {
                    return Value::make_string(std::string(1, target.s[static_cast<size_t>(idx.i)]));
                }
                return Value::make_string("");
            }
            return Value::make_void();
        }
    }
    return Value::make_void();
}

} // namespace atto
