#ifndef LLVMTEST_GLOBALSTATE_HPP
#define LLVMTEST_GLOBALSTATE_HPP

#include <llvm/ExecutionEngine/ExecutionEngine.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Debug.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/Format.h>
#include <llvm/Support/InitLLVM.h>
#include <llvm/Support/TargetSelect.h>
#include <cstdio>
#include <functional>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Verifier.h>

#include <map>

using namespace llvm;

class GlobalState {
public:
    static GlobalState &getInstance() {
        static GlobalState instance;
        return instance;
    }

    GlobalState(GlobalState const&) = delete;
    void operator=(GlobalState const&) = delete;
private:
    GlobalState() {}

};

#endif //LLVMTEST_GLOBALSTATE_HPP
