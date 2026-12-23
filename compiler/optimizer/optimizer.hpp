#pragma once
#include "../ir/ir.hpp"
#include <string>

namespace atto {

struct OptimizationStats {
    int level = 0;
    int instructions_before = 0;
    int instructions_after = 0;
    int constants_folded = 0;
    int algebraic_simplifications = 0;
    int dead_code_removed = 0;
    int copies_propagated = 0;
};

class IROptimizer {
public:
    OptimizationStats optimize(IRModule& mod, int level);
};

} // namespace atto
