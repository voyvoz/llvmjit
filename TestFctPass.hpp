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
    }

    bool runOnFunction(Function &F) override {
        auto nameCounter = 0u;
        auto instCounter = 0u;
        std::map<std::string, int> opStart;
        std::map<std::string, int> opEnd;
        for(auto & a : F.args()) {
            opStart[std::string(a.getName())] = -1;
        }
        for(auto & bb : F.getBasicBlockList()) {
            std::cout << std::string(bb.getName()) << std::endl;
            for(auto & inst : bb.getInstList()) {
                std::cout << " " << instCounter << " ";
                std::string opName = "";
                if (auto loadInst = dyn_cast<LoadInst>(&inst)) {
                    opName = std::string(loadInst->getName());
                    std::cout << opName << " =";
                }
                if (auto allocaInst = dyn_cast<AllocaInst>(&inst)) {
                    if(std::string(allocaInst->getName()).empty()) {
                        opName = std::to_string(nameCounter);
                        std::cout << "%" << opName << " =";
                        nameCounter++;
                    } else {
                        opName = std::string(allocaInst->getName());
                        std::cout << opName << " =";
                    }
                }
                if (auto binInst = dyn_cast<BinaryOperator>(&inst)) {
                    opName = std::string(binInst->getName());
                    std::cout << opName << " =";
                }
                if(!opName.empty() && !opStart[opName]) {
                    opStart[opName] = instCounter;
                }
                std::cout << " " << inst.getOpcodeName();
                for(auto & op : inst.operands()) {
                    if(isa<ConstantFP>(op)){
                        auto cfp = dyn_cast<ConstantFP>(op.get());
                        auto regVal = cfp->getValueAPF().convertToDouble();
                        std::cout << " " << regVal;
                    } else {
                        std::cout << " " << std::string(op->getName());
                        if(opStart[op->getName()]) {
                            opEnd[op->getName()] = instCounter;
                        }
                    }
                }
                std::cout << std::endl;
                instCounter++;
            }
        }
        for(auto & ops : opStart) {
            std::cout << "Operand: " << ops.first << " started at " << ops.second << " ended at " << opEnd[ops.first] << std::endl;
        }
        return false;
    }
};

FunctionPass *createTestPass() {
    return new TestFctPass();
}

#endif //LLVMTEST_TESTFCTPASS_HPP
