#pragma once
#include <string>
#include "../ast/ast.hpp"

namespace atto {

// Lowers a typed AttoLang AST to standalone C++20 code so `attoc build` can
// compile real native executables using GCC/Clang when LLVM llc is unavailable.
class CppEmitter {
public:
    std::string emit(const Program& prog);

private:
    std::string map_type(const TypeSpec& t);
    std::string emit_expr(const Expr& e);
    std::string emit_stmt(const Stmt& s, int indent);
};

} // namespace atto
