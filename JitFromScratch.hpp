#ifndef LLVMTEST_JITFROMSCRATCH_HPP
#define LLVMTEST_JITFROMSCRATCH_HPP
#include <llvm/ADT/StringRef.h>
#include <llvm/ADT/Triple.h>
#include <llvm/ExecutionEngine/JITSymbol.h>
#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/ExecutionEngine/Orc/Core.h>
#include <llvm/ExecutionEngine/Orc/IRCompileLayer.h>
#include <llvm/ExecutionEngine/Orc/IRTransformLayer.h>
#include <llvm/ExecutionEngine/Orc/RTDyldObjectLinkingLayer.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/Error.h>
#include <llvm/Target/TargetMachine.h>

#include <functional>
#include <memory>
#include <string>
#include <iostream>

struct st {
    double x;
    double y;
    std::string str;
    st *next;
    double sum() const { return x+y; }
};


class JitFromScratch {
public:
    JitFromScratch(llvm::ExitOnError exitOnError);
    JitFromScratch(const JitFromScratch &) = delete;
    JitFromScratch &operator=(const JitFromScratch &) = delete;
    JitFromScratch(JitFromScratch &&) = delete;
    JitFromScratch &operator=(JitFromScratch &&) = delete;

    llvm::DataLayout getDataLayout() const {
        return TM->createDataLayout();
    }

    llvm::Error submitModule(std::unique_ptr<llvm::Module> M, std::unique_ptr<llvm::LLVMContext> C);

    template<class Signaure_t>
    llvm::Expected<std::function<Signaure_t>> getFunction(llvm::StringRef Name) {
        if(auto A = getFunctionAddr(Name))
            return std::function<Signaure_t>(
                    llvm::jitTargetAddressToPointer<Signaure_t *>(*A));
        else
            return A.takeError();
    }

    const llvm::Triple &getTargetTriple() const {
        return TM->getTargetTriple();
    }

    llvm::LLVMContext &getContext() {
        return *ctx.getContext();
    }

    llvm::orc::VModuleKey addModule(std::unique_ptr<llvm::Module> M);

private:
    llvm::orc::ThreadSafeContext ctx;
    llvm::Expected<llvm::JITTargetAddress> getFunctionAddr(llvm::StringRef Name);
    std::unique_ptr<llvm::orc::ExecutionSession> ES;
    std::unique_ptr<llvm::TargetMachine> TM;


    llvm::orc::RTDyldObjectLinkingLayer ObjLinkingLayer;
    llvm::orc::IRCompileLayer CompileLayer;
    std::unique_ptr<llvm::orc::DynamicLibrarySearchGenerator> createHostProcessResolver();
    std::unique_ptr<llvm::TargetMachine> createTargetMachine(llvm::ExitOnError ExitOnErr);

    llvm::orc::RTDyldObjectLinkingLayer::GetMemoryManagerFunction createMemoryManagerFtor();

    std::string mangle(llvm::StringRef UnmangledName);
    llvm::Error applyDataLayout(llvm::Module &M);
    std::vector<llvm::orc::VModuleKey> ModuleKeys;
};


#endif //LLVMTEST_JITFROMSCRATCH_HPP
