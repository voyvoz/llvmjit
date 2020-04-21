#include <cstdio>
#include "JitFromScratch.hpp"

#define DEBUG_TYPE "jitfromscratch"

using namespace llvm;
using namespace llvm::orc;

JitFromScratch::JitFromScratch(ExitOnError ExitOnErr)
        : LLJIT(ExitOnErr(LLJITBuilder().create())) {
    LLJITBuilder Builder;
    ExitOnErr(Builder.prepareForConstruction());
    TT = Builder.JTMB->getTargetTriple();
    LLJIT = ExitOnErr(Builder.create());
}

Error JitFromScratch::submitModule(std::unique_ptr<llvm::Module> M, std::unique_ptr<llvm::LLVMContext> C) {

    LLVM_DEBUG(dbgs() << "Submit IR module:\n\n" << *M << "\n\n");
    return LLJIT->addIRModule(ThreadSafeModule(std::move(M), std::move(C)));
}

Expected<JITTargetAddress> JitFromScratch::getFunctionAddr(llvm::StringRef Name) {
    Expected<JITEvaluatedSymbol> S = LLJIT->lookup(Name);
    if(!S)
        return S.takeError();
    JITTargetAddress A = S->getAddress();
    if(!A)
        printf("Error!!!\n");
    return A;
}