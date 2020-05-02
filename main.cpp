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
using namespace llvm;

#define DEBUG_TYPE "jitfromscratch"

extern "C" double getTwenty() {
    return 20.0;
}

Expected<std::string> generatedLoop(Module &module, unsigned int times) {
    LLVMContext &ctx = module.getContext();
    IRBuilder<> B(ctx);
    auto name = "generatedLoop";
    auto intTy = Type::getInt32Ty(ctx);
    auto signature = FunctionType::get(intTy, {intTy, intTy}, false);
    auto linkage = Function::ExternalLinkage;

    auto fn = Function::Create(signature, linkage, name, module);
    auto fnArgs = fn->arg_begin();

    Value* x = fnArgs;
    Value* y = fnArgs + 1;
    Value* step = ConstantInt::get(intTy, 50);
    auto entry = BasicBlock::Create(ctx, "entry", fn);
    auto ret = BasicBlock::Create(ctx, "return", fn);
    auto condFalse = BasicBlock::Create(ctx, "condFalse", fn);
    auto check = BasicBlock::Create(ctx, "check", fn);

    B.SetInsertPoint(entry);
    AllocaInst *Alloca = B.CreateAlloca(intTy, 0, "i");
    B.CreateStore(x, Alloca);
    auto xEquy = B.CreateICmpEQ(x, y, "tmp");
    B.CreateCondBr(xEquy, ret, condFalse);

    B.SetInsertPoint(check);
    printf("loop\n");
    Value *currX = B.CreateLoad(Alloca);
    auto xEquy3 = B.CreateICmpEQ(currX, y, "tmp");
    B.CreateCondBr(xEquy3, ret, condFalse);

    B.SetInsertPoint(ret);
    Value *allc = B.CreateLoad(Alloca);
    B.CreateRet(allc);

    B.SetInsertPoint(condFalse);
    Value *curX = B.CreateLoad(Alloca);
    Value *nextX = B.CreateAdd(curX, step, "nextX");
    B.CreateStore(nextX, Alloca);
    auto xEquy2 = B.CreateICmpEQ(nextX, y, "tmp");
    B.CreateCondBr(xEquy2, ret, check);

    return name;
}

Expected<std::string> codegenIR(Module &module, unsigned items) {
    LLVMContext &ctx = module.getContext();
    IRBuilder<> B(ctx);

    auto name = "integerDistances";
    auto intTy = Type::getInt32Ty(ctx);
    auto intPtrTy = intTy->getPointerTo();
    auto signature = FunctionType::get(intPtrTy, {intPtrTy, intPtrTy}, false);
    auto linkage = Function::ExternalLinkage;

    auto fn = Function::Create(signature, linkage, name, module);

    B.SetInsertPoint(BasicBlock::Create(ctx, "entry", fn));
    {
        Argument *argX = fn->arg_begin();
        Argument *argY = fn->arg_begin() + 1;
        argX->setName("xs_ptr");
        argY->setName("ys_ptr");

        auto absSig = FunctionType::get(intTy, {intTy}, false);
        FunctionCallee absFunction = module.getOrInsertFunction("abs", absSig);

        auto allocSig = FunctionType::get(intPtrTy, {intTy}, false);
        FunctionCallee allocFunction = module.getOrInsertFunction("customIntAllocator", allocSig);

        Value *rs_count = ConstantInt::get(intTy, items);
        Value *rs_ptr = B.CreateCall(allocFunction, {rs_count}, "rs_ptr");

        for (unsigned int i = 0; i < items; i++) {
            Value *xi_ptr = B.CreateConstInBoundsGEP1_32(intTy, argX, i, "x_ptr");
            Value *yi_ptr = B.CreateConstInBoundsGEP1_32(intTy, argY, i, "y_ptr");

            Value *xi = B.CreateLoad(xi_ptr, "x");
            Value *yi = B.CreateLoad(yi_ptr, "y");
            Value *difference = B.CreateSub(xi, yi, "diff");
            Value *absDifference = B.CreateCall(absFunction, {difference}, "dist");

            Value *ri_ptr = B.CreateConstInBoundsGEP1_32(intTy, rs_ptr, i, "ri_ptr");
            B.CreateStore(absDifference, ri_ptr);
        }

        B.CreateRet(rs_ptr);
    }

    std::string buffer;
    raw_string_ostream es(buffer);

    return name;
}



// Determine the size of a C array at compile-time.

template<typename T, size_t arrSize>
constexpr unsigned arrayElements(T (&)[arrSize]) {
    return arrSize;
}

extern "C" int abs(int);


int main(int argc, char **argv) {
    InitLLVM X(argc, argv);
    ExitOnError exitOnError;
    exitOnError.setBanner("JIT");
    InitializeNativeTarget();
    InitializeNativeTargetAsmPrinter();
    InitializeNativeTargetAsmParser();

    cl::ParseCommandLineOptions(argc, argv, "JitFromScratch example project\n");

    int x[]{0,1,2};
    int y[]{3,1,-1};

    JitFromScratch Jit(exitOnError);

    //auto C = std::make_unique<LLVMContext>();
    auto M = std::make_unique<Module>("JitFromScratch", Jit.getContext());

    M->setDataLayout(Jit.getDataLayout());

    auto bin = std::make_unique<BinaryExpr>('+',
                                            std::make_unique<NumberExpr>(NumberExpr(11.0)),
                                            std::make_unique<NumberExpr>(NumberExpr(5.0)));
    auto protoExpr = ProtoExpr("Mult", {"z"});
    auto funcExpr = FunctionExpr(std::make_unique<ProtoExpr>(protoExpr),
                                 std::make_unique<BinaryExpr>('+',
                                                              std::make_unique<NumberExpr>(NumberExpr(11.0)),
                                                              std::make_unique<VariableExpr>(VariableExpr("z"))));
    IRBuilder<> Builder(Jit.getContext());
    funcExpr.codegen(Builder, *M);
    //std::string JitedFnName = exitOnError(codegenIR(*M, arrayElements(x)));
    //std::string loopName = exitOnError(generatedLoop(*M, 100));

    M->print(errs(), nullptr);

    Jit.addModule(std::move(M));

    //auto integerDistances = exitOnError(Jit.getFunction<int*(int*, int*)>(JitedFnName));

    //auto start = std::chrono::system_clock::now();
    //int *z = integerDistances(x,y);
    //auto end = std::chrono::system_clock::now();
    //auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    //printf("Integer Distances: %d, %d, %d\n\n", z[0], z[1], z[2]);
    //printf("Total calc time: %d", duration.count());

    //auto genLoop = exitOnError(Jit.getFunction<int(int, int)>(loopName));
    //auto loopRet = genLoop(50, 1000);
    auto fct = exitOnError(Jit.getFunction<double(double)>("Mult"));
    printf("RetValue: %f", fct(5.5));
    return 0;
}
//https://github.com/weliveindetail/JitFromScratch