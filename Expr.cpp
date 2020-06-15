#include "Expr.hpp"
#include "TestFctPass.hpp"
#include <iostream>

static std::map<std::string, AllocaInst*> namedValues_;
static std::map<std::string, Type*> globalTypes;

StructType *getStruct(Module &module) {
    auto structType = StructType::create(module.getContext(), "struct.st");
    auto structTypePtr = PointerType::get(structType, 0);
    structType->setBody({Type::getDoubleTy(module.getContext()), Type::getDoubleTy(module.getContext()), Type::getInt8PtrTy(module.getContext()), structTypePtr}, false);
    return structType;
}

template <size_t N>
std::vector<Value*> getIndex(Module &M, int (&dims)[N]) {
    std::vector<Value*> idx;
    for (auto i : dims) {
        idx.push_back(ConstantInt::get(M.getContext(), APInt(32, i, true)));
    }
    return idx;
}

static AllocaInst *CreateEntryBlockAlloca(IRBuilder<> Builder, Module &module, Function *fct, Type *type, const std::string &varName) {
    IRBuilder<> tmpB(&fct->getEntryBlock(), fct->getEntryBlock().begin());
    return tmpB.CreateAlloca(type, 0, varName.c_str());
}

Function *getFunction(Module &module, std::string name) {
    if(auto *f = module.getFunction(name))
        return f;
    return nullptr;
}

Value *NumberExpr::codegen(IRBuilder<> &Builder, Module &module) {
    LLVMContext &ctx = module.getContext();
    auto num = ConstantFP::get(ctx, APFloat(this->val_));
    num->setName("Number"+std::to_string(this->val_));
    return num;
}

Value *VariableExpr::codegen(IRBuilder<> &Builder, Module &module) {
    auto load = Builder.CreateLoad(namedValues_[name_], name_);
    AllocaInst *Alloca = Builder.CreateAlloca(globalTypes["ParamType1"], 0, "next");
    int dims[] = {0};
    std::vector<Value*> indx = getIndex(module, dims);
    auto* gepInst = Builder.CreateGEP(load, indx);
    Builder.CreateStore(gepInst, Alloca);
    auto val = Builder.CreateStructGEP((Builder.CreateLoad(Alloca, "stnext")), 1);
    val->getType()->dump();

    /*auto str = Builder.CreateLoad(Builder.CreateStructGEP(main, 2), "loadstr");
    str->getType()->dump();
    auto printfSig = FunctionType::get(Type::getInt32Ty(module.getContext()), {Type::getInt8PtrTy(module.getContext())}, true);
    FunctionCallee membFunction = module.getOrInsertFunction("printf", printfSig);
    //auto x = Builder.CreateCall(membFunction, {str, val});
    //auto x = Builder.CreateCall(membFunction, {str, val});
    //x->dump();*/

    return val;
}

Value *BinaryExpr::codegen(IRBuilder<> &Builder, Module &module) {
    LLVMContext &ctx = module.getContext();
    if(op_ == '=') {
        auto *LHSE = dynamic_cast<VariableExpr*>(lhs_.get());
        if(!LHSE)
            return nullptr;
        Value *Val = rhs_->codegen(Builder, module);
        Value *Var = namedValues_[LHSE->getName()];

        Builder.CreateStore(Val, Var);
        return Val;
    }

    Value *L = lhs_->codegen(Builder, module);
    Value *R = rhs_->codegen(Builder, module);

    if(!L || !R)
        return nullptr;

    switch (op_) {
        case '+':
            return Builder.CreateFAdd(L, R, "addtmp");
        case '-':
            return Builder.CreateFSub(L, R, "subtmp");
        case '*':
            return Builder.CreateFMul(L, R, "multmp");
        case '<':
            L = Builder.CreateFCmpULT(L, R, "cmptmp");
            return Builder.CreateUIToFP(L, Type::getDoubleTy(ctx), "booltmp");
        default:
            return nullptr;
    }

    Function *F = getFunction(module, "binary" + op_);
    assert(F && "binary operator not found");

    Value *Ops[2] = {L, R};
    return Builder.CreateCall(F, Ops, "binop");
}

Value *VarExpr::codegen(IRBuilder<> &Builder, Module &module) {
    std::vector<AllocaInst*> oldBinding;

    Function *fn = Builder.GetInsertBlock()->getParent();

    for(unsigned i = 0, e = varNames_.size(); i != e; ++i) {
        const std::string &varName = varNames_[i].first;
        BaseExpr *init = varNames_[i].second.get();
        Value *initVal;
        if(init) {
            initVal = init->codegen(Builder, module);
            if(!initVal)
                return nullptr;
        } else {
            initVal = ConstantFP::get(module.getContext(), APFloat(0.0));
        }
        AllocaInst *alloca = CreateEntryBlockAlloca(Builder, module, fn, Type::getDoubleTy(module.getContext()), varName);
        Builder.CreateStore(initVal, alloca);

        oldBinding.push_back(namedValues_[varName]);
        namedValues_[varName] = alloca;
    }

    Value *body = Body->codegen(Builder, module);
    if(!body)
        return nullptr;

    for(unsigned i = 0, e = varNames_.size(); i != e; ++i)
        namedValues_[varNames_[i].first] = oldBinding[i];

    return body;
}

Value *CallExpr::codegen(IRBuilder<> &Builder, Module &module) {
    Function *calleef = getFunction(module, callee_);
    std::vector<Value*> argsV;
    for(unsigned i = 0, e = args_.size(); i != e; ++i) {
        argsV.push_back(args_[i]->codegen(Builder, module));
        if(!argsV.back())
            return nullptr;
    }
    return Builder.CreateCall(calleef, argsV, "calltmp");
}


Function *ProtoExpr::codegen(IRBuilder<> &Builder, Module &module) {
    auto st = getStruct(module)->getPointerTo();
    globalTypes["ParamType1"] = st;
    //std::vector<Type*> Doubles(args_.size(), st);
    FunctionType *FT = FunctionType::get(Type::getDoubleTy(module.getContext()), st, false);
    Function *F = Function::Create(FT, Function::ExternalLinkage, name_, module);

    unsigned i = 0;
    for(auto &arg : F->args()) {
        arg.setName(args_[i++]);
    }
    return F;
}



Function *FunctionExpr::codegen(IRBuilder<> &Builder, Module &module) {
    Function* fn = module.getFunction(proto_->getName());
    auto fpm = std::make_unique<legacy::FunctionPassManager>(&module);
    /*fpm->add(createInstructionCombiningPass());
    fpm->add(createPromoteMemoryToRegisterPass());
    fpm->add(createReassociatePass());
    fpm->add(createCFGSimplificationPass());
    fpm->add(createGVNPass());*/
    //fpm->add(createTestPass());
    fpm->doInitialization();

    if(!fn) {
        fn = proto_->codegen(Builder, module);
    }

    if(!fn) {
        return nullptr;
    }
    BasicBlock *BB = BasicBlock::Create(module.getContext(), "entry", fn);
    Builder.SetInsertPoint(BB);

    Type* I = IntegerType::getInt32Ty(module.getContext());
    namedValues_.clear();
    for(Value &arg : fn->args()) {

        AllocaInst *Alloca = CreateEntryBlockAlloca(Builder, module, fn, globalTypes["ParamType1"], arg.getName());
        int dims[] = {0};
        std::vector<Value*> indx = getIndex(module, dims);
        auto* gepInst = Builder.CreateGEP(&arg, indx);

        Builder.CreateStore(gepInst, Alloca);
        namedValues_[std::string(arg.getName())] = Alloca;
    }

    std::cout << namedValues_.size() << std::endl;

    if(Value *retVal = body_->codegen(Builder, module)) {
        Builder.CreateRet(retVal);

        verifyFunction(*fn);
        fpm->run(*fn);
        return fn;
    }

    return nullptr;
}

Value *IfExpr::codegen(IRBuilder<> &Builder, Module &module) {
    Value *condV = cond_->codegen(Builder, module);
    if(condV)
        return nullptr;

    condV = Builder.CreateFCmpONE(condV, ConstantFP::get(module.getContext(), APFloat(0.0)), "ifcond");
    Function *fct = Builder.GetInsertBlock()->getParent();

    BasicBlock *thenBB = BasicBlock::Create(module.getContext(), "then", fct);
    BasicBlock *elseBB = BasicBlock::Create(module.getContext(), "else", fct);
    BasicBlock *mergeBB = BasicBlock::Create(module.getContext(), "ifcont", fct);

    Builder.CreateCondBr(condV, thenBB, elseBB);

    Builder.SetInsertPoint(thenBB);

    Value *thenV = then_->codegen(Builder, module);
    if(!thenV)
        return nullptr;

    Builder.CreateBr(mergeBB);
    thenBB = Builder.GetInsertBlock();

    fct->getBasicBlockList().push_back(elseBB);
    Builder.SetInsertPoint(elseBB);

    Value *elseV = else_->codegen(Builder, module);
    if(!elseV)
        return nullptr;

    Builder.CreateBr(mergeBB);
    elseBB = Builder.GetInsertBlock();

    fct->getBasicBlockList().push_back(mergeBB);
    Builder.SetInsertPoint(mergeBB);
    PHINode *pn = Builder.CreatePHI(Type::getDoubleTy(module.getContext()), 1, "iftmp");
    pn->addIncoming(thenV, thenBB);
    pn->addIncoming(elseV, elseBB);
    return pn;
}

Value *UnaryExpr::codegen(IRBuilder<> &Builder, Module &module) {
    Value *operandV = operand_->codegen(Builder, module);
    if(!operandV)
        return nullptr;

    Function *F = getFunction(module, "unary" + opcode_);
    if(!F)
        return nullptr;

    return Builder.CreateCall(F, operandV, "unop");
}
