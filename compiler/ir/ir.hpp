#pragma once
#include <string>
#include <vector>
#include "../ast/ast.hpp"

namespace atto {

enum class IROp {
    Nop,
    ConstInt,
    ConstFloat,
    ConstBool,
    ConstStr,
    Copy,
    Add, Sub, Mul, Div, Mod,
    Eq, Ne, Lt, Le, Gt, Ge,
    And, Or,
    Neg, Not,
    Label,
    Jmp,
    JmpIfFalse,
    Param,
    Call,
    Ret,
    AllocStruct,
    GetField,
    SetField,
    AllocArray,
    IndexGet,
    IndexSet
};

const char* ir_op_name(IROp op);

struct IRInstr {
    IROp op = IROp::Nop;
    std::string dst;
    std::string a;
    std::string b;
    std::string type_hint;
    int line = 0;

    std::string to_text() const;
};

struct IRFunction {
    std::string name;
    std::vector<std::pair<std::string, std::string>> params; // name, type
    std::string return_type;
    std::vector<IRInstr> instructions;
};

struct IRModule {
    std::string source_file;
    std::vector<StructDecl> structs;
    std::vector<IRFunction> functions;

    std::string to_text() const;
    int total_instructions() const;
};

class IRGenerator {
public:
    IRModule generate(const Program& prog, const std::string& filename);

private:
    std::string new_temp();
    std::string new_label(const std::string& prefix);
    void emit(IRInstr ins);
    std::string gen_expr(const Expr& e);
    void gen_stmt(const Stmt& s, const std::string& break_lbl, const std::string& cont_lbl);

    IRFunction* cur_fn_ = nullptr;
    int temp_counter_ = 0;
    int label_counter_ = 0;
};

} // namespace atto
