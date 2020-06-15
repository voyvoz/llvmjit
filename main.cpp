#include "KaleidoscopeJIT.hpp"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Type.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Transforms/InstCombine/InstCombine.h"
#include "llvm/Transforms/Scalar.h"
#include "llvm/Transforms/Scalar/GVN.h"
#include "llvm/Transforms/Utils.h"
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace llvm;
using namespace llvm::orc;

#include <llvm/ExecutionEngine/ExecutionEngine.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/Transforms/InstCombine/InstCombine.h>
#include <llvm/Transforms/Scalar.h>
#include <llvm/Transforms/Scalar/GVN.h>
#include <llvm/Transforms/Utils.h>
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
#include <chrono>
#include "JitFromScratch.hpp"
#include "KaleidoscopeJIT.hpp"
#include "Expr.hpp"
#include <iostream>
#include "VMI.hpp"
#include "PoseidonJIT.hpp"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/Triple.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/CodeGen/CommandFlags.inc"
#include "llvm/CodeGen/LinkAllAsmWriterComponents.h"
#include "llvm/CodeGen/LinkAllCodegenComponents.h"
#include "llvm/CodeGen/MIRParser/MIRParser.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineModuleInfo.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/IR/AutoUpgrade.h"
#include "llvm/IR/DataLayout.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/DiagnosticPrinter.h"
#include "llvm/IR/IRPrintingPasses.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/RemarkStreamer.h"
#include "llvm/IR/Verifier.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/InitializePasses.h"
#include "llvm/MC/SubtargetFeature.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FormattedStream.h"
#include "llvm/Support/Host.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/ManagedStatic.h"
#include "llvm/Support/PluginLoader.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/TargetRegistry.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/ToolOutputFile.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include "llvm/Target/TargetOptions.h"
#include <map>
#include "operator.hpp"
#include "visitor.hpp"
using namespace llvm;

std::map<std::string, uint16_t> m = {{"fadd", 0x1000}};

#define DEBUG_TYPE "jitfromscratch"

using namespace qalgebra;

int main(int argc, char **argv) {
    codegen_visitor visitor;
    auto op = Project(Filter(NodeScan()));
    op->accept(visitor);



    InitLLVM X(argc, argv);
    ExitOnError exitOnError;
    exitOnError.setBanner("JIT");
    InitializeNativeTarget();
    InitializeNativeTargetAsmPrinter();
    InitializeNativeTargetAsmParser();

    cl::ParseCommandLineOptions(argc, argv, "JitFromScratch example project\n");

    int x[]{0,1,2};
    int y[]{3,1,-1};

    PoseidonJIT Jit(exitOnError);

    auto C = std::make_unique<LLVMContext>();
    auto M = std::make_unique<Module>("JitFromScratch", *C);

    M->setDataLayout(Jit.getDataLayout());

    auto protoExpr = ProtoExpr("Mult", {"z"});
    auto funcExpr = FunctionExpr(std::make_unique<ProtoExpr>(protoExpr),
                                 std::make_unique<BinaryExpr>('+',
                                                              std::make_unique<BinaryExpr>('+',
                                                                                           std::make_unique<BinaryExpr>('+',
                                                                                                                        std::make_unique<NumberExpr>(NumberExpr(1239.0)),
                                                                                                                        std::make_unique<NumberExpr>(NumberExpr(24839.0))),
                                                                                           std::make_unique<NumberExpr>(NumberExpr(24839.0))),
                                                              std::make_unique<NumberExpr>(NumberExpr(1239.0))));
    IRBuilder<> Builder(*C);
    auto start = std::chrono::system_clock::now();
    funcExpr.codegen(Builder, *M);
    auto end = std::chrono::system_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    printf("Total code generation time: %d\n", duration.count());

    uint16_t dr = 0;
    uint16_t sr1 = 0x40;
    uint16_t sr2 = 0;
    uint16_t regVal = 0;
    std::vector<uint16_t> ops;

    start = std::chrono::system_clock::now();
    /*for (auto & curFref : M->getFunctionList()) {
        //errs() << "\nfound function: " << curFref.getName() << " with arguments: " << curFref.arg_size() << "\n";
        for (auto & bRef : curFref.getBasicBlockList()) {
            errs() << ".found block: " << bRef.getInstList().size() << "\n";
            for (auto & iRef : *bRef.getIterator()) {
                errs() << "..found instr: " << iRef.getNumOperands() << "\n";
                //errs() << "..VM opcode: " << m[iRef.getOpcodeName()] << "\n";
                for (auto & oRef : iRef.operands()) {
                    //std::string type_str;
                    //raw_string_ostream rso(type_str);
                    //oRef->get()->print(rso);
                    if(std::string(oRef.get()->getName()).find("z") != std::string::npos) {
                        sr2 = 0x4;
                    } else if(isa<ConstantFP>(oRef)){
                        auto cfp = dyn_cast<ConstantFP>(oRef.get());
                        regVal = cfp->getValueAPF().convertToDouble();
                    }
                    //errs() << "...found op: " << oRef->getOperandNo() << "\n";
                    uint16_t op = m[iRef.getOpcodeName()] | dr | sr1 | sr2;
                    ops.push_back(op);
                }
                //vm(op);
            }
        }
    }*/
    end = std::chrono::system_clock::now();
    duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    printf("Total code execution time in vm : %d\n", duration.count());

    M->print(errs(), nullptr);
    start = std::chrono::system_clock::now();
    //compileModule(arg, Jit.getContext(), std::move(M));
    exitOnError(Jit.submitModule(std::move(M), std::move(C), 0, true));
    end = std::chrono::system_clock::now();
    duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    printf("Total code compilation time JIT: %d\n", duration.count());

    st next = {999990.0, 5234.0, "value from next is: %f\n", nullptr};
    st s = {90100.0, 200.0, "value is: %f\n", &next};
    start = std::chrono::system_clock::now();
    auto fct = exitOnError(Jit.getFunction<double(st*)>("Mult"));
    auto z = fct(&s);
    end = std::chrono::system_clock::now();
    duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    printf("Total code execution time: %d\n", duration.count());
    printf("RetValue: %f", z);

    return 0;
}
//https://github.com/weliveindetail/JitFromScratch