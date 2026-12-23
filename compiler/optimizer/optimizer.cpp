#include "optimizer.hpp"
#include <unordered_map>
#include <unordered_set>
#include <cstdlib>

namespace atto {

static bool parse_int(const std::string& s, int64_t& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    long long v = std::strtoll(s.c_str(), &end, 10);
    if (end && *end == '\0') {
        out = static_cast<int64_t>(v);
        return true;
    }
    return false;
}

OptimizationStats IROptimizer::optimize(IRModule& mod, int level) {
    OptimizationStats stats;
    stats.level = level;
    stats.instructions_before = mod.total_instructions();
    if (level <= 0) {
        stats.instructions_after = stats.instructions_before;
        return stats;
    }

    int passes = (level >= 2) ? 3 : 1;
    for (int pass = 0; pass < passes; ++pass) {
        for (auto& fn : mod.functions) {
            std::unordered_map<std::string, int64_t> const_ints;
            std::unordered_map<std::string, std::string> copies;

            // Pass 1: constant propagation + constant folding + algebraic simplification
            for (auto& ins : fn.instructions) {
                if (ins.op == IROp::Label || ins.op == IROp::Jmp || ins.op == IROp::JmpIfFalse) {
                    const_ints.clear();
                    copies.clear();
                    continue;
                }

                // Propagate single-assignment temps
                if (ins.dst.rfind("%t", 0) != 0 && !ins.dst.empty()) {
                    const_ints.erase(ins.dst);
                    copies.erase(ins.dst);
                }

                if (ins.op == IROp::ConstInt) {
                    int64_t v = 0;
                    if (parse_int(ins.a, v) && ins.dst.rfind("%t", 0) == 0) {
                        const_ints[ins.dst] = v;
                    }
                    continue;
                }

                if (ins.op == IROp::Copy) {
                    if (level >= 2 && const_ints.count(ins.a) && ins.dst.rfind("%t", 0) == 0) {
                        int64_t v = const_ints[ins.a];
                        ins.op = IROp::ConstInt;
                        ins.a = std::to_string(v);
                        const_ints[ins.dst] = v;
                        stats.copies_propagated++;
                    }
                    continue;
                }

                bool has_la = const_ints.count(ins.a) > 0;
                bool has_rb = const_ints.count(ins.b) > 0;

                if (has_la && has_rb && (ins.op == IROp::Add || ins.op == IROp::Sub ||
                    ins.op == IROp::Mul || ins.op == IROp::Div || ins.op == IROp::Mod)) {
                    int64_t l = const_ints[ins.a];
                    int64_t r = const_ints[ins.b];
                    if ((ins.op == IROp::Div || ins.op == IROp::Mod) && r == 0) continue;
                    int64_t res = 0;
                    switch (ins.op) {
                        case IROp::Add: res = l + r; break;
                        case IROp::Sub: res = l - r; break;
                        case IROp::Mul: res = l * r; break;
                        case IROp::Div: res = l / r; break;
                        case IROp::Mod: res = l % r; break;
                        default: break;
                    }
                    ins.op = IROp::ConstInt;
                    ins.a = std::to_string(res);
                    ins.b.clear();
                    const_ints[ins.dst] = res;
                    stats.constants_folded++;
                    continue;
                }

                // Algebraic simplifications
                if (ins.op == IROp::Add && has_rb && const_ints[ins.b] == 0) {
                    ins.op = IROp::Copy; ins.b.clear();
                    stats.algebraic_simplifications++;
                } else if (ins.op == IROp::Add && has_la && const_ints[ins.a] == 0) {
                    ins.op = IROp::Copy; ins.a = ins.b; ins.b.clear();
                    stats.algebraic_simplifications++;
                } else if (ins.op == IROp::Sub && has_rb && const_ints[ins.b] == 0) {
                    ins.op = IROp::Copy; ins.b.clear();
                    stats.algebraic_simplifications++;
                } else if (ins.op == IROp::Mul && has_rb && const_ints[ins.b] == 1) {
                    ins.op = IROp::Copy; ins.b.clear();
                    stats.algebraic_simplifications++;
                } else if (ins.op == IROp::Mul && has_la && const_ints[ins.a] == 1) {
                    ins.op = IROp::Copy; ins.a = ins.b; ins.b.clear();
                    stats.algebraic_simplifications++;
                } else if (ins.op == IROp::Mul && ((has_rb && const_ints[ins.b] == 0) || (has_la && const_ints[ins.a] == 0))) {
                    ins.op = IROp::ConstInt; ins.a = "0"; ins.b.clear();
                    const_ints[ins.dst] = 0;
                    stats.algebraic_simplifications++;
                }
            }

            // Pass 2: Dead code elimination after unconditional ret/jmp until next label
            bool dead = false;
            std::vector<IRInstr> cleaned;
            cleaned.reserve(fn.instructions.size());
            for (auto& ins : fn.instructions) {
                if (ins.op == IROp::Label) {
                    dead = false;
                    cleaned.push_back(std::move(ins));
                    continue;
                }
                if (dead) {
                    stats.dead_code_removed++;
                    continue;
                }
                if (ins.op == IROp::Ret || ins.op == IROp::Jmp) {
                    cleaned.push_back(std::move(ins));
                    dead = true;
                    continue;
                }
                cleaned.push_back(std::move(ins));
            }
            fn.instructions = std::move(cleaned);

            // Pass 3 (-O2): Eliminate unused temporary definitions (%tN)
            if (level >= 2) {
                std::unordered_set<std::string> used;
                for (const auto& ins : fn.instructions) {
                    if (!ins.a.empty()) used.insert(ins.a);
                    if (!ins.b.empty()) used.insert(ins.b);
                    // Handle composite operands like %t1.x or %t1[0]
                    auto check_prefix = [&](const std::string& s) {
                        if (s.size() > 2 && s[0] == '%' && s[1] == 't') {
                            size_t end = 2;
                            while (end < s.size() && std::isdigit(static_cast<unsigned char>(s[end]))) ++end;
                            used.insert(s.substr(0, end));
                        }
                    };
                    check_prefix(ins.a);
                    check_prefix(ins.b);
                }
                std::vector<IRInstr> live;
                live.reserve(fn.instructions.size());
                for (auto& ins : fn.instructions) {
                    bool is_pure = (ins.op == IROp::ConstInt || ins.op == IROp::ConstFloat ||
                                    ins.op == IROp::ConstBool || ins.op == IROp::ConstStr ||
                                    ins.op == IROp::Copy || ins.op == IROp::Add ||
                                    ins.op == IROp::Sub || ins.op == IROp::Mul ||
                                    ins.op == IROp::Div || ins.op == IROp::Mod ||
                                    ins.op == IROp::Neg || ins.op == IROp::Not);
                    if (is_pure && ins.dst.rfind("%t", 0) == 0 && !used.count(ins.dst)) {
                        stats.dead_code_removed++;
                        continue;
                    }
                    live.push_back(std::move(ins));
                }
                fn.instructions = std::move(live);
            }
        }
    }

    stats.instructions_after = mod.total_instructions();
    return stats;
}

} // namespace atto
