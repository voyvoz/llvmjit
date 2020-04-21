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
#include "JitFromScratch.hpp"
using namespace llvm;

#define DEBUG_TYPE "jitfromscratch"

Expected<std::string> codegenIR(Module &module, unsigned items) {
    LLVMContext &ctx = module.getContext();
    IRBuilder<> B(ctx);

    auto name = "substract";
    auto returnTy = Type::getInt32Ty(ctx);
    auto argTy = Type::getInt32Ty(ctx);
    auto signature = FunctionType::get(returnTy, {argTy, argTy}, false);
    auto linkage = Function::ExternalLinkage;

    auto fn = Function::Create(signature, linkage, name, module);

    B.SetInsertPoint(BasicBlock::Create(ctx, "entry", fn));
    //B.CreateRet(ConstantInt::get(returnTy, 999));
    {
        Argument *argX = fn->arg_begin();
        Argument *argY = fn->arg_begin() + 1;
        Value *diff = B.CreateSub(argX, argY);
        B.CreateRet(diff);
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

int *customIntAllocator(unsigned items) {
    static int memory[100];
    static unsigned allocIdx = 0;

    if(allocIdx + items > arrayElements(memory))
        exit(-1);

    int *block = memory + allocIdx;
    allocIdx += items;

    return block;
}

std::function<int(int, int)> substract;

template<size_t arrSize>
int *integerDistances(const int (&x)[arrSize], int *y) {
    unsigned items = arrayElements(x);
    int *results = customIntAllocator(items);

    for(int i = 0; i < items; i++) {
        results[i] = abs(substract(x[i], y[i]));
    }

    return results;
}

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

    LLVM_DEBUG(dbgs() << "JITing for host target: "<< Jit.getTargetTriple().normalize() << "\n\n");

    auto C = std::make_unique<LLVMContext>();
    auto M = std::make_unique<Module>("JitFromScratch", *C);
    M->setDataLayout(Jit.getDataLayout());

    std::string JitedFnName = exitOnError(codegenIR(*M, arrayElements(x)));
    exitOnError(Jit.submitModule(std::move(M), std::move(C)));

    substract = exitOnError(Jit.getFunction<int(int, int)>(JitedFnName));
    int *z = integerDistances(x,y);

    printf("Integer Distances: %d, %d, %d\n\n", z[0], z[1], z[2]);
    return 0;
}
//https://github.com/weliveindetail/JitFromScratch