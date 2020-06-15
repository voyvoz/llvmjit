#include <llvm/ExecutionEngine/Orc/CompileUtils.h>
#include <llvm/ExecutionEngine/Orc/ExecutionUtils.h>
#include <llvm/ExecutionEngine/Orc/ThreadSafeModule.h>
#include <llvm/ExecutionEngine/Orc/Core.h>
#include <llvm/ExecutionEngine/SectionMemoryManager.h>
#include <llvm/IR/Mangler.h>
#include <llvm/Support/Debug.h>
#include <llvm/Support/raw_ostream.h>
#include "JitFromScratch.hpp"
#include <cstdio>
#define DEBUG_TYPE "jitfromscratch"

using namespace llvm;
using namespace llvm::orc;

template<typename T, size_t arrSize>
constexpr unsigned arrayElements(T (&)[arrSize]) {
    return arrSize;
}

extern "C" int *customIntAllocator(int items) {
    static int memory[100];
    static unsigned allocIdx = 0;

    if(allocIdx + items > arrayElements(memory))
        exit(-1);

    int *block = memory + allocIdx;
    allocIdx += items;

    return block;
}

extern "C" double stsum(st *s) {
    return s->sum();
}


JitFromScratch::JitFromScratch(ExitOnError ExitOnErr)
        : ES(std::make_unique<ExecutionSession>()),
          TM(createTargetMachine(ExitOnErr)),
          ctx(std::make_unique<LLVMContext>()),
          ObjLinkingLayer(*ES, createMemoryManagerFtor()),
          CompileLayer(*ES, ObjLinkingLayer, std::make_unique<SimpleCompiler>((*TM))) {
    ES->createJITDylib("Main");
    if(auto R = createHostProcessResolver())
        ES->getJITDylibByName("Main")->addGenerator(std::move(R));

    SymbolMap M;
    MangleAndInterner Mangle(*ES, getDataLayout());
    // Register every symbol that can be accessed from the JIT'ed code.
    M[Mangle("customIntAllocator")] = JITEvaluatedSymbol(
            pointerToJITTargetAddress(&customIntAllocator), JITSymbolFlags());
    M[Mangle("stsum")] = JITEvaluatedSymbol(
            pointerToJITTargetAddress(&stsum), JITSymbolFlags());
    ExitOnErr(ES->getJITDylibByName("Main")->define(absoluteSymbols(M)));
}
/*
Error JitFromScratch::submitModule(std::unique_ptr<llvm::Module> M, std::unique_ptr<llvm::LLVMContext> C) {
    LLVM_DEBUG(dbgs() << "Submit IR module:\n\n" << *M << "\n\n");
    if(auto Err = applyDataLayout(*M))
        return Err;
    auto K = ES->allocateVModule();
    ModuleKeys.push_back(K);
    return CompileLayer.add(*ES->getJITDylibByName("Main"), ThreadSafeModule(std::move(M), std::move(C)), K);
}
*/

VModuleKey JitFromScratch::addModule(std::unique_ptr<Module> M) {
    auto K = ES->allocateVModule();
    ModuleKeys.push_back(K);
    cantFail(CompileLayer.add(*ES->getJITDylibByName("Main"), ThreadSafeModule(std::move(M), ctx)));
    return K;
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