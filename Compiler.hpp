#ifndef LLVMTEST_COMPILER_HPP
#define LLVMTEST_COMPILER_HPP

#include <llvm/IR/Verifier.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Transforms/Scalar.h>
#include <llvm/Transforms/Scalar/GVN.h>
#include <llvm/Support/Error.h>

#include "JitFromScratch.hpp"
#include "Expr.hpp"

class Compiler {
    llvm::ExitOnError exitOnError;

    std::unique_ptr<llvm::Module> module_;
    std::unique_ptr<JitFromScratch> jit_;

    std::map<std::string, llvm::Value*> named_values_;
    //std::map<std::string, UPNode> func_protos_;

    void InitialiseModuleAndPassManager() {
        JitFromScratch Jit(exitOnError);
        module_ = std::make_unique<llvm::Module>("PoseidonJIT", jit_->getContext());
        module_->setDataLayout(Jit.getDataLayout());
    }

public:
    Compiler() {
        llvm::InitializeNativeTarget();
        llvm::InitializeNativeTargetAsmPrinter();
        llvm::InitializeNativeTargetAsmParser();
        InitialiseModuleAndPassManager();
    }

    llvm::Function *getFunc(const std::string &fn) {
        if(auto f = module_->getFunction(fn)) {
            return f;
        }

        //auto f_idx = func_protos_.find(fn);
        //if(f_idx != func_protos_.end()) {

        //}

        return nullptr;
    }
};

#endif //LLVMTEST_COMPILER_HPP
