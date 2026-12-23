#include "ir.hpp"
#include <sstream>

namespace atto {

const char* ir_op_name(IROp op) {
    switch (op) {
        case IROp::Nop:         return "nop";
        case IROp::ConstInt:    return "const.i64";
        case IROp::ConstFloat:  return "const.f64";
        case IROp::ConstBool:   return "const.bool";
        case IROp::ConstStr:    return "const.str";
        case IROp::Copy:        return "copy";
        case IROp::Add:         return "add";
        case IROp::Sub:         return "sub";
        case IROp::Mul:         return "mul";
        case IROp::Div:         return "div";
        case IROp::Mod:         return "mod";
        case IROp::Eq:          return "cmp.eq";
        case IROp::Ne:          return "cmp.ne";
        case IROp::Lt:          return "cmp.lt";
        case IROp::Le:          return "cmp.le";
        case IROp::Gt:          return "cmp.gt";
        case IROp::Ge:          return "cmp.ge";
        case IROp::And:         return "log.and";
        case IROp::Or:          return "log.or";
        case IROp::Neg:         return "neg";
        case IROp::Not:         return "not";
        case IROp::Label:       return "label";
        case IROp::Jmp:         return "jmp";
        case IROp::JmpIfFalse:  return "br.false";
        case IROp::Param:       return "param";
        case IROp::Call:        return "call";
        case IROp::Ret:         return "ret";
        case IROp::AllocStruct: return "alloc.struct";
        case IROp::GetField:    return "get.field";
        case IROp::SetField:    return "set.field";
        case IROp::AllocArray:  return "alloc.array";
        case IROp::IndexGet:    return "idx.get";
        case IROp::IndexSet:    return "idx.set";
    }
    return "nop";
}

std::string IRInstr::to_text() const {
    std::ostringstream o;
    if (op == IROp::Label) {
        o << a << ":";
        return o.str();
    }
    o << "  ";
    if (!dst.empty()) o << dst << " = ";
    o << ir_op_name(op);
    if (!a.empty()) o << " " << a;
    if (!b.empty()) o << ", " << b;
    if (!type_hint.empty() && op != IROp::Ret) o << "  ; :" << type_hint;
    return o.str();
}

std::string IRModule::to_text() const {
    std::ostringstream o;
    o << "; AttoLang Intermediate Representation (AttoIR v0.1)\n";
    o << "; Module: " << source_file << "\n\n";
    for (const auto& s : structs) {
        o << "struct %" << s.name << " { ";
        for (size_t i = 0; i < s.fields.size(); ++i) {
            if (i) o << ", ";
            o << s.fields[i].name << ": " << s.fields[i].type.to_string();
        }
        o << " }\n";
    }
    if (!structs.empty()) o << "\n";
    for (const auto& fn : functions) {
        o << "fn @" << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i) o << ", ";
            o << "%" << fn.params[i].first << ": " << fn.params[i].second;
        }
        o << ") -> " << fn.return_type << " {\n";
        for (const auto& ins : fn.instructions) {
            o << ins.to_text() << "\n";
        }
        o << "}\n\n";
    }
    return o.str();
}

int IRModule::total_instructions() const {
    int count = 0;
    for (const auto& fn : functions) {
        for (const auto& ins : fn.instructions) {
            if (ins.op != IROp::Nop) ++count;
        }
    }
    return count;
}

std::string IRGenerator::new_temp() {
    return "%t" + std::to_string(++temp_counter_);
}

std::string IRGenerator::new_label(const std::string& prefix) {
    return prefix + "_" + std::to_string(++label_counter_);
}

void IRGenerator::emit(IRInstr ins) {
    if (cur_fn_) cur_fn_->instructions.push_back(std::move(ins));
}

IRModule IRGenerator::generate(const Program& prog, const std::string& filename) {
    IRModule mod;
    mod.source_file = filename;
    mod.structs = prog.structs;

    if (!prog.globals.empty()) {
        IRFunction init_fn;
        init_fn.name = "__atto_init_globals";
        init_fn.return_type = "void";
        mod.functions.push_back(std::move(init_fn));
        cur_fn_ = &mod.functions.back();
        temp_counter_ = 0;
        for (const auto& g : prog.globals) {
            gen_stmt(*g, "", "");
        }
        emit({IROp::Ret, "", "", "", "void", 0});
    }

    for (const auto& fn : prog.functions) {
        IRFunction irfn;
        irfn.name = fn.name;
        irfn.return_type = fn.return_type.to_string();
        for (const auto& p : fn.params) {
            irfn.params.emplace_back(p.name, p.type.to_string());
        }
        mod.functions.push_back(std::move(irfn));
        cur_fn_ = &mod.functions.back();
        temp_counter_ = 0;
        emit({IROp::Label, "", "entry", "", "", fn.line});
        if (fn.body) gen_stmt(*fn.body, "", "");
        if (cur_fn_->instructions.empty() || cur_fn_->instructions.back().op != IROp::Ret) {
            emit({IROp::Ret, "", fn.return_type.name == "void" ? "" : "0", "", fn.return_type.to_string(), fn.line});
        }
    }
    return mod;
}

std::string IRGenerator::gen_expr(const Expr& e) {
    switch (e.kind) {
        case Expr::Kind::IntLit: {
            std::string t = new_temp();
            emit({IROp::ConstInt, t, std::to_string(e.int_val), "", "int", e.line});
            return t;
        }
        case Expr::Kind::FloatLit: {
            std::string t = new_temp();
            emit({IROp::ConstFloat, t, e.str_val, "", "float", e.line});
            return t;
        }
        case Expr::Kind::BoolLit: {
            std::string t = new_temp();
            emit({IROp::ConstBool, t, e.bool_val ? "true" : "false", "", "bool", e.line});
            return t;
        }
        case Expr::Kind::StringLit: {
            std::string t = new_temp();
            emit({IROp::ConstStr, t, "\"" + e.str_val + "\"", "", "string", e.line});
            return t;
        }
        case Expr::Kind::Ident:
            return "%" + e.str_val;
        case Expr::Kind::Unary: {
            std::string val = gen_expr(*e.lhs);
            std::string t = new_temp();
            emit({e.str_val == "-" ? IROp::Neg : IROp::Not, t, val, "", e.resolved_type.to_string(), e.line});
            return t;
        }
        case Expr::Kind::Binary: {
            std::string l = gen_expr(*e.lhs);
            std::string r = gen_expr(*e.rhs);
            std::string t = new_temp();
            IROp op = IROp::Add;
            if (e.str_val == "+") op = IROp::Add;
            else if (e.str_val == "-") op = IROp::Sub;
            else if (e.str_val == "*") op = IROp::Mul;
            else if (e.str_val == "/") op = IROp::Div;
            else if (e.str_val == "%") op = IROp::Mod;
            else if (e.str_val == "==") op = IROp::Eq;
            else if (e.str_val == "!=") op = IROp::Ne;
            else if (e.str_val == "<") op = IROp::Lt;
            else if (e.str_val == "<=") op = IROp::Le;
            else if (e.str_val == ">") op = IROp::Gt;
            else if (e.str_val == ">=") op = IROp::Ge;
            else if (e.str_val == "&&") op = IROp::And;
            else if (e.str_val == "||") op = IROp::Or;
            emit({op, t, l, r, e.resolved_type.to_string(), e.line});
            return t;
        }
        case Expr::Kind::Call: {
            std::vector<std::string> args;
            for (const auto& a : e.args) args.push_back(gen_expr(*a));
            for (const auto& a : args) emit({IROp::Param, "", a, "", "", e.line});
            std::string callee = e.lhs ? e.lhs->str_val : "unknown";
            std::string t = (e.resolved_type.name == "void") ? "" : new_temp();
            emit({IROp::Call, t, "@" + callee, std::to_string(args.size()), e.resolved_type.to_string(), e.line});
            return t;
        }
        case Expr::Kind::StructLit: {
            std::string t = new_temp();
            emit({IROp::AllocStruct, t, "%" + e.str_val, "", e.str_val, e.line});
            for (const auto& f : e.fields) {
                std::string fv = gen_expr(*f.second);
                emit({IROp::SetField, "", t + "." + f.first, fv, f.second->resolved_type.to_string(), e.line});
            }
            return t;
        }
        case Expr::Kind::Member: {
            std::string obj = gen_expr(*e.lhs);
            std::string t = new_temp();
            emit({IROp::GetField, t, obj, e.str_val, e.resolved_type.to_string(), e.line});
            return t;
        }
        case Expr::Kind::ArrayLit: {
            std::string t = new_temp();
            emit({IROp::AllocArray, t, std::to_string(e.args.size()), "", e.resolved_type.to_string(), e.line});
            for (size_t i = 0; i < e.args.size(); ++i) {
                std::string ev = gen_expr(*e.args[i]);
                emit({IROp::IndexSet, "", t + "[" + std::to_string(i) + "]", ev, "", e.line});
            }
            return t;
        }
        case Expr::Kind::Index: {
            std::string arr = gen_expr(*e.lhs);
            std::string idx = gen_expr(*e.rhs);
            std::string t = new_temp();
            emit({IROp::IndexGet, t, arr, idx, e.resolved_type.to_string(), e.line});
            return t;
        }
    }
    return "";
}

void IRGenerator::gen_stmt(const Stmt& s, const std::string& break_lbl, const std::string& cont_lbl) {
    switch (s.kind) {
        case Stmt::Kind::Block:
            for (const auto& child : s.body) gen_stmt(*child, break_lbl, cont_lbl);
            break;
        case Stmt::Kind::VarDecl: {
            if (s.expr) {
                std::string v = gen_expr(*s.expr);
                emit({IROp::Copy, "%" + s.name, v, "", s.type_annot.to_string(), s.line});
            }
            break;
        }
        case Stmt::Kind::Assign: {
            if (!s.target || !s.expr) break;
            std::string v = gen_expr(*s.expr);
            if (s.target->kind == Expr::Kind::Ident) {
                emit({IROp::Copy, "%" + s.target->str_val, v, "", s.target->resolved_type.to_string(), s.line});
            } else if (s.target->kind == Expr::Kind::Member) {
                std::string obj = gen_expr(*s.target->lhs);
                emit({IROp::SetField, "", obj + "." + s.target->str_val, v, "", s.line});
            } else if (s.target->kind == Expr::Kind::Index) {
                std::string arr = gen_expr(*s.target->lhs);
                std::string idx = gen_expr(*s.target->rhs);
                emit({IROp::IndexSet, "", arr + "[" + idx + "]", v, "", s.line});
            }
            break;
        }
        case Stmt::Kind::ExprStmt:
            if (s.expr) gen_expr(*s.expr);
            break;
        case Stmt::Kind::If: {
            std::string cond = gen_expr(*s.expr);
            std::string else_lbl = new_label("else");
            std::string end_lbl = new_label("endif");
            emit({IROp::JmpIfFalse, "", cond, s.else_branch ? else_lbl : end_lbl, "", s.line});
            if (s.then_branch) gen_stmt(*s.then_branch, break_lbl, cont_lbl);
            if (s.else_branch) {
                emit({IROp::Jmp, "", end_lbl, "", "", s.line});
                emit({IROp::Label, "", else_lbl, "", "", s.line});
                gen_stmt(*s.else_branch, break_lbl, cont_lbl);
            }
            emit({IROp::Label, "", end_lbl, "", "", s.line});
            break;
        }
        case Stmt::Kind::While: {
            std::string cond_lbl = new_label("while_cond");
            std::string end_lbl = new_label("while_end");
            emit({IROp::Label, "", cond_lbl, "", "", s.line});
            std::string cond = gen_expr(*s.expr);
            emit({IROp::JmpIfFalse, "", cond, end_lbl, "", s.line});
            if (s.then_branch) gen_stmt(*s.then_branch, end_lbl, cond_lbl);
            emit({IROp::Jmp, "", cond_lbl, "", "", s.line});
            emit({IROp::Label, "", end_lbl, "", "", s.line});
            break;
        }
        case Stmt::Kind::For: {
            if (s.init_stmt) gen_stmt(*s.init_stmt, break_lbl, cont_lbl);
            std::string cond_lbl = new_label("for_cond");
            std::string step_lbl = new_label("for_step");
            std::string end_lbl = new_label("for_end");
            emit({IROp::Label, "", cond_lbl, "", "", s.line});
            if (s.expr) {
                std::string cond = gen_expr(*s.expr);
                emit({IROp::JmpIfFalse, "", cond, end_lbl, "", s.line});
            }
            if (s.then_branch) gen_stmt(*s.then_branch, end_lbl, step_lbl);
            emit({IROp::Label, "", step_lbl, "", "", s.line});
            if (s.step_stmt) gen_stmt(*s.step_stmt, break_lbl, cont_lbl);
            emit({IROp::Jmp, "", cond_lbl, "", "", s.line});
            emit({IROp::Label, "", end_lbl, "", "", s.line});
            break;
        }
        case Stmt::Kind::Return: {
            std::string v = s.expr ? gen_expr(*s.expr) : "";
            emit({IROp::Ret, "", v, "", "", s.line});
            break;
        }
        case Stmt::Kind::Break:
            if (!break_lbl.empty()) emit({IROp::Jmp, "", break_lbl, "", "", s.line});
            break;
        case Stmt::Kind::Continue:
            if (!cont_lbl.empty()) emit({IROp::Jmp, "", cont_lbl, "", "", s.line});
            break;
    }
}

} // namespace atto
