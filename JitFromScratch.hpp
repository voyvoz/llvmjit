#ifndef LLVMTEST_JITFROMSCRATCH_HPP
#define LLVMTEST_JITFROMSCRATCH_HPP
#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/ADT/Triple.h>
#include <llvm/ExecutionEngine/JITSymbol.h>

#include <memory>
#include <functional>

class JitFromScratch {
public:
    JitFromScratch(llvm::ExitOnError exitOnError);
    JitFromScratch(const JitFromScratch &) = delete;
    JitFromScratch &operator=(const JitFromScratch &) = delete;
    JitFromScratch(JitFromScratch &&) = delete;
    JitFromScratch &operator=(JitFromScratch &&) = delete;

    llvm::DataLayout getDataLayout() const {
        return LLJIT->getDataLayout();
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
        return TT;
    }

private:
    llvm::Expected<llvm::JITTargetAddress> getFunctionAddr(llvm::StringRef Name);

    std::unique_ptr<llvm::orc::LLJIT> LLJIT;
    llvm::Triple TT;
};


#endif //LLVMTEST_JITFROMSCRATCH_HPP
