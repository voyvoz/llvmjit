#include <llvm/ExecutionEngine/Orc/CompileUtils.h>
#include <llvm/ExecutionEngine/Orc/ExecutionUtils.h>
#include <llvm/ExecutionEngine/Orc/ThreadSafeModule.h>
#include <llvm/ExecutionEngine/Orc/Core.h>
#include <llvm/ExecutionEngine/SectionMemoryManager.h>
#include <llvm/IR/Mangler.h>
#include <llvm/Support/Debug.h>
#include <llvm/Support/raw_ostream.h>
#include "JitFromScratch.hpp"

#define DEBUG_TYPE "jitfromscratch"

using namespace llvm;
using namespace llvm::orc;

JitFromScratch::JitFromScratch(ExitOnError ExitOnErr)
        : ES(std::make_unique<ExecutionSession>()),
          TM(createTargetMachine(ExitOnErr)),
          ObjLinkingLayer(*ES, createMemoryManagerFtor()),
          CompileLayer(*ES, ObjLinkingLayer, std::make_unique<SimpleCompiler>((*TM))) {
    ES->createJITDylib("Main");
    if(auto R = createHostProcessResolver())
        ES->getJITDylibByName("Main")->addGenerator(std::move(R));
}

Error JitFromScratch::submitModule(std::unique_ptr<llvm::Module> M, std::unique_ptr<llvm::LLVMContext> C) {
    LLVM_DEBUG(dbgs() << "Submit IR module:\n\n" << *M << "\n\n");
    if(auto Err = applyDataLayout(*M))
        return Err;
    return CompileLayer.add(*ES->getJITDylibByName("Main"), ThreadSafeModule(std::move(M), std::move(C)), ES->allocateVModule());
}

std::unique_ptr<TargetMachine> JitFromScratch::createTargetMachine(llvm::ExitOnError ExitOnErr) {
    auto JTMP = ExitOnErr(JITTargetMachineBuilder::detectHost());
    return ExitOnErr(JTMP.createTargetMachine());
}

using GetMemoryManagerFunction =
        RTDyldObjectLinkingLayer::GetMemoryManagerFunction;

GetMemoryManagerFunction JitFromScratch::createMemoryManagerFtor() {
    return []() -> GetMemoryManagerFunction::result_type {
        return std::make_unique<SectionMemoryManager>();
    };
}

std::string JitFromScratch::mangle(llvm::StringRef UnmangledName) {
    std::string MangledName;
    {
        DataLayout DL = TM->createDataLayout();
        raw_string_ostream MangledNameStream(MangledName);
        Mangler::getNameWithPrefix(MangledNameStream, UnmangledName, DL);
    }
    return MangledName;
}

Error JitFromScratch::applyDataLayout(llvm::Module &M) {
    DataLayout DL = TM->createDataLayout();
    if(M.getDataLayout().isDefault())
        M.setDataLayout(DL);

    if(M.getDataLayout() != DL)
        return make_error<StringError>(
                "Added modules have incompatible data layouts",
                inconvertibleErrorCode());
    return Error::success();
}

Expected<JITTargetAddress> JitFromScratch::getFunctionAddr(llvm::StringRef Name) {
    SymbolStringPtr NamePtr = ES->intern(mangle(Name));
    JITDylibSearchOrder JDs{{ES->getJITDylibByName("Main"), JITDylibLookupFlags::MatchAllSymbols}};
    Expected<JITEvaluatedSymbol> S = ES->lookup(JDs, NamePtr);
    if(!S)
        return S.takeError();
    JITTargetAddress A = S->getAddress();
    if(!A)
        printf("Error!!!\n");
    return A;
}

std::unique_ptr<DynamicLibrarySearchGenerator> JitFromScratch::createHostProcessResolver() {
    char Prefix = TM->createDataLayout().getGlobalPrefix();
    auto R = DynamicLibrarySearchGenerator::GetForCurrentProcess(Prefix);
    if(!R) {
        ES->reportError(R.takeError());
        return nullptr;
    }

    if(!*R) {
        return nullptr;
    }
    return std::move(*R);
}