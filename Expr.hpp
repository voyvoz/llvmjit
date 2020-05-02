#ifndef LLVMTEST_EXPR_HPP
#define LLVMTEST_EXPR_HPP

#include <llvm/ExecutionEngine/ExecutionEngine.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/Transforms/InstCombine/InstCombine.h>
#include <llvm/Transforms/Scalar.h>
#include <llvm/Transforms/Scalar/GVN.h>
#include <llvm/Transforms/Utils.h>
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
#include <iostream>

#include "GlobalState.hpp"
using namespace llvm;

class BaseExpr {
protected:
public:
    virtual ~BaseExpr() = default;

    virtual Value *codegen(IRBuilder<> &Builder, Module &module) = 0;
};

class NumberExpr : public BaseExpr {
    double val_;
public:
    NumberExpr(double val) : val_(val) {
    }

    Value *codegen(IRBuilder<> &Builder, Module &module) override;
};

class VariableExpr : public BaseExpr {
    std::string name_;
public:
    VariableExpr(const std::string &name) : name_(name) {
    }

    const std::string &getName() const { return name_; }

    Value *codegen(IRBuilder<> &Builder, Module &module) override;
};

class UnaryExpr : public BaseExpr {
    char opcode_;
    std::unique_ptr<BaseExpr> operand_;
public:
    UnaryExpr(char opcode, std::unique_ptr<BaseExpr> operand) : operand_(std::move(operand)), opcode_(opcode) {}

    Value *codegen(IRBuilder<> &Builder, Module &module) override;
};

class BinaryExpr : public BaseExpr {
    char op_;
    std::unique_ptr<BaseExpr> lhs_;
    std::unique_ptr<BaseExpr> rhs_;
public:
    BinaryExpr(char op, std::unique_ptr<BaseExpr> lhs, std::unique_ptr<BaseExpr> rhs) : lhs_(std::move(lhs)),
                                                                                        rhs_(std::move(rhs)), op_(op) {
    }

    Value *codegen(IRBuilder<> &Builder, Module &module) override;
};

class ProtoExpr {
    std::string name_;
    std::vector<std::string> args_;
    bool isOperator_;
    unsigned precedence_;

public:
    ProtoExpr(const std::string &name, std::vector<std::string> args,
              bool isOperator = false, unsigned precedence = 0) :
        name_(name), args_(std::move(args)), isOperator_(isOperator), precedence_(precedence) {}

    Function *codegen(IRBuilder<> &Builder, Module &module);
    const std::string &getName() const { return name_; }

    bool isUnaryOp() const { return isOperator_ && args_.size() == 1; }
    bool isBinaryOp() const { return isOperator_ && args_.size() == 2; }

    char getOperatorName() const {
        assert(isUnaryOp() || isBinaryOp());
        return name_[name_.size() - 1];
    }

    unsigned getBinaryPrecedence() const { return precedence_; }
};

class FunctionExpr {
    std::unique_ptr<ProtoExpr> proto_;
    std::unique_ptr<BaseExpr> body_;

public:
    FunctionExpr(std::unique_ptr<ProtoExpr> proto, std::unique_ptr<BaseExpr> body) :
            proto_(std::move(proto)), body_(std::move(body)) {}

    Function *codegen(IRBuilder<> &Builder, Module &module);
};

class CallExpr : public BaseExpr {
    std::string callee_;
    std::vector<std::unique_ptr<BaseExpr>> args_;
public:
    CallExpr(const std::string &callee, std::vector<std::unique_ptr<BaseExpr>> args) :
        callee_(callee), args_(std::move(args)) {}

    Value *codegen(IRBuilder<> &Builder, Module &module) override;
};

class VarExpr : public BaseExpr {
    std::vector<std::pair<std::string, std::unique_ptr<BaseExpr>>> varNames_;
    std::unique_ptr<BaseExpr> Body;
public:
    VarExpr(std::vector<std::pair<std::string, std::unique_ptr<BaseExpr>>> varNames,
    std::unique_ptr<BaseExpr> Body)
    : varNames_(std::move(varNames)), Body(std::move(Body)) {}

    Value *codegen(IRBuilder<> &Builder, Module &module) override;
};

class IfExpr : public BaseExpr {
    std::unique_ptr<BaseExpr> cond_, then_, else_;
public:
    IfExpr(std::unique_ptr<BaseExpr> cond, std::unique_ptr<BaseExpr> thenBlock, std::unique_ptr<BaseExpr> elseBlock)
    : cond_(std::move(cond)), then_(std::move(thenBlock)), else_(std::move(elseBlock)) {}

    Value *codegen(IRBuilder<> &Builder, Module &module) override;
};

#endif //LLVMTEST_EXPR_HPP
