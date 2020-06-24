//
// Created by alex on 14.06.20.
//

#include "PoseidonJIT.hpp"

PoseidonJIT::PoseidonJIT(ExitOnError err, const std::string &cacheDir)
    : ES(std::make_unique<ExecutionSession>()),
    TM(createTargetMachine(err)),
    ObjCache(std::make_unique<PJitObjectCache>("/home/alba8561/llvm/test")),
    GDBListener(JITEventListener::createGDBRegistrationListener()),
    ObjLinkingLayer(*ES, createMemoryManagerFtor()),
    CompilerLayer(*ES, ObjLinkingLayer, std::make_unique<SimpleCompiler>(*TM, ObjCache.get())),
    OptimizeLayer(*ES, CompilerLayer) {
    ES->createJITDylib("Main");
    if(auto R = createHostProcessResolver())
        ES->getJITDylibByName("Main")->addGenerator(std::move(R));
}


std::unique_ptr<TargetMachine>
PoseidonJIT::createTargetMachine(ExitOnError ExitOnErr) {
    auto JTMB = ExitOnErr(JITTargetMachineBuilder::detectHost());
    return ExitOnErr(JTMB.createTargetMachine());
}

std::unique_ptr<DynamicLibrarySearchGenerator> PoseidonJIT::createHostProcessResolver() {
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

RTDyldObjectLinkingLayer::GetMemoryManagerFunction PoseidonJIT::createMemoryManagerFtor() {
    return []() -> GetMemoryManagerFunction::result_type {
        return std::make_unique<SectionMemoryManager>();
    };
}

RTDyldObjectLinkingLayer::NotifyLoadedFunction PoseidonJIT::createNotifyLoadedFtor() {
    return std::bind(&JITEventListener::notifyObjectLoaded, GDBListener, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
}

std::string PoseidonJIT::mangle(StringRef unmangledName) {
    std::string mangledName;
    {
        DataLayout DL = TM->createDataLayout();
        raw_string_ostream mangledNameStream(mangledName);
        Mangler::getNameWithPrefix(mangledNameStream, unmangledName, DL);
    }
    return mangledName;
}

Error PoseidonJIT::applyDataLayout(Module &M) {
    auto DL = TM->createDataLayout();
    if( M.getDataLayout().isDefault())
        M.setDataLayout(DL);

    if(M.getDataLayout() != DL)
        return make_error<StringError>("Added modules have incompatible data layouts", inconvertibleErrorCode());
    return Error::success();
}

Error PoseidonJIT::submitModule(std::unique_ptr<Module> M, std::unique_ptr<LLVMContext> C, unsigned int optLevel, bool addToCache) {
    if(addToCache)
        ObjCache->setCacheModuleName(*M);

    auto obj = ObjCache->getCachedObject(*M);
    if(!obj) {
        M.~unique_ptr();
        return obj.takeError();
    }

    if(obj->hasValue()) {
        M.~unique_ptr();
        return ObjLinkingLayer.add(*ES->getJITDylibByName("Main"), std::move(obj->getValue()));
    }

    if(auto Err = applyDataLayout(*M))
        return Err;

    OptimizeLayer.setTransform(Optimizer(optLevel));
    return OptimizeLayer.add(*ES->getJITDylibByName("Main"), ThreadSafeModule(std::move(M), std::move(C)), ES->allocateVModule());
}

Expected<JITTargetAddress> PoseidonJIT::getFunctionAddr(StringRef name) {
    SymbolStringPtr NamePtr = ES->intern(mangle(name));
    JITDylibSearchOrder JDs{{ES->getJITDylibByName("Main"), JITDylibLookupFlags::MatchAllSymbols}};
    Expected<JITEvaluatedSymbol> S = ES->lookup(JDs, NamePtr);
    if(!S)
        return S.takeError();
    JITTargetAddress A = S->getAddress();
    if(!A)
        printf("Error!!!\n");
    return A;
}
