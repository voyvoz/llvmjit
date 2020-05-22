#ifndef LLVMTEST_TESTFCTPASS_HPP
#define LLVMTEST_TESTFCTPASS_HPP

#include "llvm/IR/Function.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Transforms/InstCombine/InstCombineWorklist.h"
#include <iostream>

using namespace llvm;

class TestFctPass: public FunctionPass {
    char ID = 0;
public:
    TestFctPass() : FunctionPass(ID) {

    }
    void getAnalysisUsage(AnalysisUsage &AU) const override {
        std::cout << "Run FctPass1" << std::endl;
    }

    bool runOnFunction(Function &F) override {
        std::cout << "Run FctPass2" << std::endl;
        for(auto & bb : F.getBasicBlockList()) {
            for(auto & inst : bb.getInstList()) {
                std::cout << "i: " << inst.getOpcodeName() << std::endl;
            }
        }
        return false;
    }
};

FunctionPass *createTestPass() {
    return new TestFctPass();
}

#endif //LLVMTEST_TESTFCTPASS_HPP
