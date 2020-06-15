cmake_minimum_required(VERSION 3.15)
project(llvmtest)
set(CMAKE_VERBOSE_MAKEFILE ON)
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")
include_directories(${LLVM_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})


set(CMAKE_CXX_STANDARD 17)

find_program(CCACHE_FOUND ccache)
if(CCACHE_FOUND)
    set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE ccache)
endif(CCACHE_FOUND)
set(CMAKE_CXX_COMPILER_LAUNCHER ccache)

add_executable(llvmtest main.cpp JitFromScratch.cpp JitFromScratch.hpp Expr.hpp Expr.cpp KaleidoscopeJIT.hpp TestFctPass.hpp VMI.hpp Compiler.hpp operator.hpp operator.cpp visitor.hpp expr.cpp expr.hpp PoseidonJIT.cpp PoseidonJIT.hpp)


llvm_map_components_to_libnames(llvm_libs
        AllTargetsAsmParsers
        AllTargetsCodeGens
        AllTargetsDescs
        AllTargetsInfos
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
        MIRParser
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
        Vectorize
        X86AsmParser
        X86CodeGen
        X86Desc
        X86Info
        X86Utils
        )

target_link_libraries(llvmtest ${llvm_libs})