cmake_minimum_required(VERSION 3.15)
project(llvmtest)
set(CMAKE_VERBOSE_MAKEFILE ON)
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")
include_directories(${LLVM_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})

set(CMAKE_CXX_STANDARD 14)


add_executable(llvmtest main.cpp JitFromScratch.cpp JitFromScratch.hpp Expr.hpp Expr.cpp GlobalState.hpp KaleidoscopeJIT.hpp)


llvm_map_components_to_libnames(llvm_libs
        AggressiveInstCombine
        Analysis
        AsmParser
        AsmPrinter
        BinaryFormat
        BitReader
        BitWriter
        BitstreamReader
        CodeGen
        Core
        DebugInfoCodeView
        DebugInfoDWARF
        DebugInfoMSF
        Demangle
        ExecutionEngine
        GlobalISel
        InstCombine
        Instrumentation
        JITLink
        Linker
        IRReader
        MC
        MCDisassembler
        MCParser
        native
        Object
        OrcJIT
        ProfileData
        Remarks
        RuntimeDyld
        ScalarOpts
        SelectionDAG
        Support
        Target
        TransformUtils
        X86AsmParser
        X86CodeGen
        X86Desc
        X86Info
        X86Utils
        )

target_link_libraries(llvmtest ${llvm_libs})