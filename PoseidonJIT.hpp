#ifndef LLVMTEST_POSEIDONJIT_HPP
#define LLVMTEST_POSEIDONJIT_HPP

#include "llvm/ADT/StringMap.h"
#include "llvm/ExecutionEngine/ObjectCache.h"
#include "llvm/ExecutionEngine/Orc/LLJIT.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/iterator_range.h"
#include "llvm/ExecutionEngine/ExecutionEngine.h"
#include "llvm/ExecutionEngine/JITSymbol.h"
#include "llvm/ExecutionEngine/Orc/CompileUtils.h"
#include "llvm/ExecutionEngine/Orc/IRCompileLayer.h"
#include "llvm/ExecutionEngine/Orc/LambdaResolver.h"
#include "llvm/ExecutionEngine/Orc/RTDyldObjectLinkingLayer.h"
#include "llvm/ExecutionEngine/Orc/Core.h"
#include "llvm/ExecutionEngine/RTDyldMemoryManager.h"
#include "llvm/ExecutionEngine/SectionMemoryManager.h"
#include <llvm/ExecutionEngine/JITEventListener.h>
#include "llvm/IR/DataLayout.h"
#include "llvm/IR/Mangler.h"
#include "llvm/Support/DynamicLibrary.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include <llvm/Transforms/IPO/PassManagerBuilder.h>
#include <llvm/IR/LegacyPassManager.h>
#include <iostream>

#include "PJitObjectCache.hpp"

using namespace llvm;
using namespace llvm::orc;

class JITObjectCache : public ObjectCache {
    StringMap<std::unique_ptr<MemoryBuffer>> CachedObjects;
    std::string Dir_;
public:
    JITObjectCache(std::string Dir) : Dir_(Dir) {
        if (!sys::fs::exists(Dir)) {
            std::cout << "Create new cache directory '%s'\n\n" <<
                                        Dir.c_str();
            std::error_code EC = sys::fs::create_directories(Dir);
            if (EC) {
                std::cout <<
                        "Creating new cache directory '%s' failed with "
                        "error code %d; Caching disabled\n\n" << Dir.c_str() << " " << EC.value();
            }
        }
    }
    void notifyObjectCompiled(const Module *M, MemoryBufferRef Obj) override {
        assert(M && "Caching requires module");

        auto R = getCacheFileName(M->getModuleIdentifier());
        if (!R.hasValue())
            return;

        std::string F = std::move(R.getValue());
        if (auto EC = sys::fs::create_directories(sys::path::parent_path(F))) {
            std::cout <<
                    "Writing cached object '%s' failed with error code %d\n\n" << F.c_str() << " " << EC.value();
            return;
        }

        std::error_code EC;
        raw_fd_ostream OS(F, EC, sys::fs::F_None);
        if (EC) {
            std::cout << "Writing cached object '%s' failed with error code %d\n\n" << F.c_str() << " " << EC.value();
            return;
        }

        std::cout << "Write cached object '%s'\n\n" << F.c_str();

        OS.write(Obj.getBufferStart(), Obj.getBufferSize());
        OS.close();
    }

    std::unique_ptr<MemoryBuffer> getObject(const Module *M) override {
        assert(M && "Lookup requires module");

        auto R = getCachedObject(*M);
        if (!R) {
            logAllUnhandledErrors(R.takeError(), dbgs(), "SimpleObjectCache: ");
            return nullptr; // Error
        }

        if (!R->hasValue())
            return nullptr; // No cache entry

        return std::forward<std::unique_ptr<MemoryBuffer>>(R->getValue());
    }

    Expected<Optional<std::unique_ptr<MemoryBuffer>>> getCachedObject(const Module &M) const {
        auto R = getCacheFileName(M.getModuleIdentifier());
        if (!R.hasValue())
            return None;

        std::string F = std::move(R.getValue());
        if (!sys::fs::exists(F))
            return None;

        auto B = MemoryBuffer::getFile(F, -1, false);
        if (!B)
            return createStringError(
                    B.getError(),
                    "Reading cached object '%s' failed with error code %d\n\n", F.c_str(),
                    B.getError().value());

        std::cout << "Read cached object '%s'\n\n" << F.c_str();
        return std::forward<std::unique_ptr<MemoryBuffer>>(*B);
    }

    Optional<std::string> getCacheFileName(StringRef ModID) const {

        StringRef Prefix = "file:";
        if (!ModID.startswith(Prefix))
            return None;

        std::string Name = Twine(Dir_ + ModID.substr(Prefix.size())).str();
        size_t DotPos = Name.rfind('.');
        if (DotPos != std::string::npos)
            Name.replace(DotPos, Name.size() - DotPos, ".o");

        return Name;
    }

    void setCacheModuleName(Module &M) const {
        if(!M.getName().startswith("file:"))
            M.setModuleIdentifier("file:" + M.getModuleIdentifier() + ".o");
    }
};

class Optimizer {
    PassManagerBuilder B;
public:
    Optimizer(unsigned optLevel) {
        B.OptLevel = optLevel;
    }

    Expected<ThreadSafeModule>
    operator()(ThreadSafeModule TSM,
               const MaterializationResponsibility &) {
        Module &M = *TSM.getModuleUnlocked();
        legacy::FunctionPassManager  fpm(&M);
        B.populateFunctionPassManager(fpm);
        fpm.doInitialization();
        for(auto & F : M)
            fpm.run(F);
        fpm.doFinalization();

        legacy::PassManager mpm;
        B.populateModulePassManager(mpm);
        mpm.run(M);

        return std::move(TSM);
    }
};

class PoseidonJIT {
    using GetMemoryManagerFunction = RTDyldObjectLinkingLayer::GetMemoryManagerFunction;

    std::unique_ptr<ExecutionSession> ES;
    std::unique_ptr<TargetMachine> TM;
    std::unique_ptr<PJitObjectCache> ObjCache;
    JITEventListener *GDBListener;

    RTDyldObjectLinkingLayer ObjLinkingLayer;
    IRCompileLayer CompilerLayer;
    IRTransformLayer OptimizeLayer;

    std::unique_ptr<TargetMachine> createTargetMachine(ExitOnError ExitOnErr);
    std::unique_ptr<llvm::orc::DynamicLibrarySearchGenerator> createHostProcessResolver();
    RTDyldObjectLinkingLayer::GetMemoryManagerFunction createMemoryManagerFtor();
    RTDyldObjectLinkingLayer::NotifyLoadedFunction createNotifyLoadedFtor();

    std::string mangle(StringRef unmangledName);
    Error applyDataLayout(Module &M);

    Expected<JITTargetAddress> getFunctionAddr(StringRef name);
public:
    PoseidonJIT(ExitOnError err, const std::string &cacheDir = "");


    Error submitModule(std::unique_ptr<Module> M, std::unique_ptr<LLVMContext> C, unsigned optLevel, bool addToCache);

    llvm::DataLayout getDataLayout() const {
        return TM->createDataLayout();
    }

    template <class Signature_t>
    llvm::Expected<std::function<Signature_t>> getFunction(llvm::StringRef Name) {
        if (auto A = getFunctionAddr(Name))
            return std::function<Signature_t>(
                    llvm::jitTargetAddressToPointer<Signature_t *>(*A));
        else
            return A.takeError();
    }
};


#endif //LLVMTEST_POSEIDONJIT_HPP
