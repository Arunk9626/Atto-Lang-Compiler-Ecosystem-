#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <variant>
#include "../ast/ast.hpp"
#include "../diagnostics/diagnostics.hpp"

namespace atto {

struct Value;
using StructInstance = std::unordered_map<std::string, Value>;
using ArrayInstance = std::vector<Value>;

struct Value {
    enum class Kind { Void, Int, Float, Bool, String, Struct, Array };
    Kind kind = Kind::Void;
    int64_t i = 0;
    double f = 0.0;
    bool b = false;
    std::string s;
    std::string type_name;
    std::shared_ptr<StructInstance> fields;
    std::shared_ptr<ArrayInstance> elems;

    static Value make_void() { return Value{}; }
    static Value make_int(int64_t v) { Value x; x.kind = Kind::Int; x.i = v; return x; }
    static Value make_float(double v) { Value x; x.kind = Kind::Float; x.f = v; return x; }
    static Value make_bool(bool v) { Value x; x.kind = Kind::Bool; x.b = v; return x; }
    static Value make_string(std::string v) { Value x; x.kind = Kind::String; x.s = std::move(v); return x; }
    static Value make_struct(std::string name, StructInstance data) {
        Value x; x.kind = Kind::Struct; x.type_name = std::move(name);
        x.fields = std::make_shared<StructInstance>(std::move(data));
        return x;
    }
    static Value make_array(ArrayInstance data) {
        Value x; x.kind = Kind::Array;
        x.elems = std::make_shared<ArrayInstance>(std::move(data));
        return x;
    }

    double as_double() const { return kind == Kind::Float ? f : static_cast<double>(i); }
    std::string to_string() const;
    std::string to_debug_string() const;
};

struct DebugFrame {
    int step = 0;
    int line = 1;
    int column = 1;
    std::string function;
    std::string event; // "line", "call", "return", "print", "breakpoint"
    std::string note;
    std::vector<std::string> call_stack;
    std::vector<std::pair<std::string, std::string>> locals;
    std::string stdout_snapshot;
};

struct ExecResult {
    bool ok = true;
    int64_t exit_code = 0;
    std::string stdout_output;
    std::string runtime_error;
    int steps_executed = 0;
    std::vector<DebugFrame> trace;
};

class AttoVM {
public:
    explicit AttoVM(DiagnosticEngine& diag);
    ExecResult execute(const Program& prog, bool capture_trace = false,
                       const std::unordered_set<int>& breakpoints = {},
                       int max_steps = 25000);

private:
    struct Env {
        std::unordered_map<std::string, Value> vars;
        std::shared_ptr<Env> parent;
        explicit Env(std::shared_ptr<Env> p = nullptr) : parent(std::move(p)) {}
        Value* find(const std::string& name) {
            auto it = vars.find(name);
            if (it != vars.end()) return &it->second;
            return parent ? parent->find(name) : nullptr;
        }
    };

    enum class Signal { None, Return, Break, Continue };

    void record_frame(int line, int col, const std::string& event,
                      const std::shared_ptr<Env>& env, const std::string& note = "");
    Value eval_expr(const Expr& e, std::shared_ptr<Env> env);
    Value call_builtin(const std::string& name, std::vector<Value>& args, int line, int col, const std::shared_ptr<Env>& env);
    Value call_function(const std::string& name, std::vector<Value>& args, int line, int col);
    Signal exec_stmt(const Stmt& s, std::shared_ptr<Env> env, Value& return_val);

    DiagnosticEngine& diag_;
    std::unordered_map<std::string, const FnDecl*> fns_;
    std::unordered_map<std::string, const StructDecl*> structs_;
    std::shared_ptr<Env> global_env_;
    std::string stdout_;
    std::string runtime_error_;
    bool failed_ = false;
    bool capture_trace_ = false;
    std::unordered_set<int> breakpoints_;
    std::vector<std::string> call_stack_;
    std::vector<DebugFrame> trace_;
    int steps_ = 0;
    int max_steps_ = 25000;
};

} // namespace atto
