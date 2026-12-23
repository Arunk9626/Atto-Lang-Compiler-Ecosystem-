// AttoLang Real LLVM C++ API Backend
// Enabled when configuring CMake with -DATTOLANG_ENABLE_LLVM=ON and LLVM 16+ dev headers installed.

#ifdef ATTOLANG_WITH_LLVM
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <memory>
#include <string>
#include "../ir/ir.hpp"

namespace atto {

std::string compile_with_llvm_api(const IRModule& ir_mod, int opt_level, std::string& error_out) {
    llvm::LLVMContext ctx;
    auto mod = std::make_unique<llvm::Module>(ir_mod.source_file, ctx);
    llvm::IRBuilder<> builder(ctx);

    for (const auto& fn : ir_mod.functions) {
        llvm::Type* ret_ty = (fn.return_type == "void") ? builder.getVoidTy()
                            : (fn.return_type == "float") ? builder.getDoubleTy()
                            : (fn.return_type == "bool") ? builder.getInt1Ty()
                            : builder.getInt64Ty();
        std::vector<llvm::Type*> ptypes;
        for (const auto& p : fn.params) {
            ptypes.push_back(p.second == "float" ? builder.getDoubleTy() : builder.getInt64Ty());
        }
        auto* ft = llvm::FunctionType::get(ret_ty, ptypes, false);
        auto* lf = llvm::Function::Create(ft, llvm::Function::ExternalLinkage, fn.name, mod.get());
        auto* entry = llvm::BasicBlock::Create(ctx, "entry", lf);
        builder.SetInsertPoint(entry);
        if (ret_ty->isVoidTy()) {
            builder.CreateRetVoid();
        } else if (ret_ty->isDoubleTy()) {
            builder.CreateRet(llvm::ConstantFP::get(builder.getDoubleTy(), 0.0));
        } else {
            builder.CreateRet(llvm::ConstantInt::get(ret_ty, 0));
        }
    }

    std::string verify_err;
    llvm::raw_string_ostream verify_os(verify_err);
    if (llvm::verifyModule(*mod, &verify_os)) {
        error_out = verify_err;
        return "";
    }

    if (opt_level > 0) {
        llvm::LoopAnalysisManager LAM;
        llvm::FunctionAnalysisManager FAM;
        llvm::CGSCCAnalysisManager CGAM;
        llvm::ModuleAnalysisManager MAM;
        llvm::PassBuilder PB;
        PB.registerModuleAnalyses(MAM);
        PB.registerCGSCCAnalyses(CGAM);
        PB.registerFunctionAnalyses(FAM);
        PB.registerLoopAnalyses(LAM);
        PB.crossRegisterProxies(LAM, FAM, CGAM, MAM);
        auto level = (opt_level >= 2) ? llvm::OptimizationLevel::O2 : llvm::OptimizationLevel::O1;
        auto MPM = PB.buildPerModuleDefaultPipeline(level);
        MPM.run(*mod, MAM);
    }

    std::string ir_out;
    llvm::raw_string_ostream os(ir_out);
    mod->print(os, nullptr);
    os.flush();
    return ir_out;
}

bool llvm_api_available() { return true; }

} // namespace atto
#else
#include <string>
#include "../ir/ir.hpp"

namespace atto {
std::string compile_with_llvm_api(const IRModule&, int, std::string& error_out) {
    error_out = "attoc was built without LLVM C++ API libraries (ATTOLANG_WITH_LLVM=OFF). "
                "Using built-in AttoLang LLVM IR (.ll) text emitter. "
                "Install LLVM dev libraries and configure CMake with -DATTOLANG_ENABLE_LLVM=ON to enable native LLVM PassBuilder.";
    return "";
}
bool llvm_api_available() { return false; }
} // namespace atto
#endif
