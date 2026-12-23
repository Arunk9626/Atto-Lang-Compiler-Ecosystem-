#pragma once
#include <string>
#include "../ir/ir.hpp"

namespace atto {

class LLVMEmitter {
public:
    std::string emit(const IRModule& mod, const std::string& target_triple = "x86_64-pc-linux-gnu", int opt_level = 0);
};

} // namespace atto
