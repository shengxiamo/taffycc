//
// Created by yagami_light on 26-5-30.
//

#include "taffycc/codegen.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/Support/raw_ostream.h>
#include <stdexcept>

namespace taffycc {

// ============================================================
// 构造 & 基础设施
// ============================================================

LLVMCodeGen::LLVMCodeGen(const std::string& moduleName) {
    ctx     = std::make_unique<llvm::LLVMContext>();
    module  = std::make_unique<llvm::Module>(moduleName, *ctx);
    builder = std::make_unique<llvm::IRBuilder<>>(*ctx);
}

void LLVMCodeGen::generate(ASTNode& root) {
    declareBuiltins();
    root.accept(*this);
}

void LLVMCodeGen::printIR(std::ostream& os) {
    std::string s;
    llvm::raw_string_ostream rso(s);
    module->print(rso, nullptr);
    os << s;
}

// ---- 类型 ----
llvm::Type* LLVMCodeGen::int32Ty() const { return llvm::Type::getInt32Ty(*ctx); }
llvm::Type* LLVMCodeGen::floatTy() const { return llvm::Type::getFloatTy(*ctx); }
llvm::Type* LLVMCodeGen::charTy()  const { return llvm::Type::getInt8Ty(*ctx); }
llvm::Type* LLVMCodeGen::voidTy()  const { return llvm::Type::getVoidTy(*ctx); }
llvm::Type* LLVMCodeGen::boolTy()  const { return llvm::Type::getInt1Ty(*ctx); }

llvm::Type* LLVMCodeGen::toLLVMType(TypeKind tk) {
    switch (tk) {
        case TypeKind::Int:   return int32Ty();
        case TypeKind::Float: return floatTy();
        case TypeKind::Char:  return charTy();
        case TypeKind::Void:  return voidTy();
        case TypeKind::Struct: return llvm::ArrayType::get(charTy(), 0);  // opaque, 实际分配时用具体大小
    }
    return int32Ty();
}

// ---- 内建函数 ----
void LLVMCodeGen::declareBuiltins() {
    // int putchar(int)
    auto* putTy = llvm::FunctionType::get(int32Ty(), {int32Ty()}, false);
    putcharFunc = module->getOrInsertFunction("putchar", putTy);

    // int getchar()
    auto* getTy = llvm::FunctionType::get(int32Ty(), {}, false);
    getcharFunc = module->getOrInsertFunction("getchar", getTy);

    // int printf(const char*, ...)
    auto* printfTy = llvm::FunctionType::get(int32Ty(), {llvm::PointerType::get(charTy(), 0)}, true);
    printfFunc = module->getOrInsertFunction("printf", printfTy);
}

// ============================================================
// 顶层
// ============================================================

void LLVMCodeGen::visit(Program& p) {
    // 第一遍：收集所有函数名，用于提前声明（支持前向引用）
    for (auto& tl : p.topLevels) {
        if (auto* f = dynamic_cast<FuncDecl*>(tl.get())) {   // 判断是否是函数声明
            // 收集参数类型，创建 LLVM 函数类型
            std::vector<llvm::Type*> paramTypes;
            for (auto& param : f->params)
                paramTypes.push_back(toLLVMType(param.type));
            auto* ft = llvm::FunctionType::get(toLLVMType(f->returnType), paramTypes, false);
            llvm::Function::Create(ft, llvm::Function::ExternalLinkage, f->name, module.get());  
        }
    }

    // 第二遍：生成全局变量和函数体
    for (auto& tl : p.topLevels)
        tl->accept(*this);
}

void LLVMCodeGen::visit(GlobalVarDecl& g) {
    if (g.type == TypeKind::Struct) {
        if (!structDefs) throw std::runtime_error("No struct definitions available");

        std::string structName = g.structName;
        if (structName.empty() && structDefs->size() == 1)
            structName = structDefs->begin()->first;

        auto it = structDefs->find(structName);
        if (it == structDefs->end())
            throw std::runtime_error("Unknown struct type");

        auto* arrayTy = llvm::ArrayType::get(charTy(), it->second.totalSize);
        auto* gv = new llvm::GlobalVariable(
            *module, arrayTy, false,
            llvm::GlobalValue::InternalLinkage,
            llvm::Constant::getNullValue(arrayTy),
            g.name);
        globalVars[g.name] = gv;
        return;
    }

    auto* init = g.init
        ? llvm::ConstantInt::get(toLLVMType(g.type), 0)  // 占位，真正初始化在下面
        : llvm::Constant::getNullValue(toLLVMType(g.type));

    auto* gv = new llvm::GlobalVariable(
        *module, toLLVMType(g.type), false,
        llvm::GlobalValue::InternalLinkage,
        llvm::Constant::getNullValue(toLLVMType(g.type)), // 先用零初始化
        g.name);

    globalVars[g.name] = gv;

    // 如果有初始值，生成初始化表达式并设置
    if (g.init) {
        g.init->accept(*this);
        auto* val = popLast();
        if (auto* ci = llvm::dyn_cast<llvm::ConstantInt>(val))
            gv->setInitializer(ci);
        else if (auto* cf = llvm::dyn_cast<llvm::ConstantFP>(val))
            gv->setInitializer(cf);
        // 非编译时常量留待运行时初始化（简化处理）
    }
}

void LLVMCodeGen::visit(StructDecl&) {
    // 结构体定义只提供布局信息，不直接生成 IR 指令。
}

void LLVMCodeGen::visit(FuncDecl& f) {
    // 获取已声明的函数
    auto* func = module->getFunction(f.name);
    if (!func) throw std::runtime_error("Function not pre-declared: " + f.name);

    // 创建入口基本块
    auto* entry = llvm::BasicBlock::Create(*ctx, "entry", func);
    builder->SetInsertPoint(entry);

    // 清空作用域栈，创建函数级作用域（存放参数）
    scopes.clear();
    pushScope();
    currentFunction  = func;

    // 设置参数
    size_t idx = 0;
    for (auto& arg : func->args()) {
        // 为参数创建 alloca 并 store
        auto* alloca = builder->CreateAlloca(arg.getType(), nullptr, f.params[idx].name + ".addr");
        builder->CreateStore(&arg, alloca);
        addVar(f.params[idx].name, alloca);
        ++idx;
    }

    // 生成函数体
    f.body->accept(*this);

    // 如果函数体没有正确终止（没有 return/break/continue），插入默认返回
    if (!builder->GetInsertBlock()->getTerminator()) {
        if (f.returnType == TypeKind::Void) {
            builder->CreateRetVoid();
        } else {
            builder->CreateRet(llvm::Constant::getNullValue(toLLVMType(f.returnType)));
        }
    }

    // 验证函数
    llvm::verifyFunction(*func);
    currentFunction = nullptr;
}

// ============================================================
// 语句
// ============================================================

void LLVMCodeGen::visit(BlockStmt& b) {
    pushScope();
    for (auto& s : b.stmts) {
        s->accept(*this);
        if (builder->GetInsertBlock()->getTerminator())
            break; // 遇到了 return/break/continue，不再继续
    }
    popScope();
}

void LLVMCodeGen::visit(VarDeclStmt& v) {
    if (v.type == TypeKind::Struct) {
        // 结构体变量：分配 i8 数组
        if (!structDefs) throw std::runtime_error("No struct definitions available");

        std::string structName = v.structName;
        if (structName.empty() && structDefs->size() == 1)
            structName = structDefs->begin()->first;

        auto it = structDefs->find(structName);
        if (it == structDefs->end())
            throw std::runtime_error("Unknown struct type");

        int totalSize = it->second.totalSize;
        auto* arrayTy = llvm::ArrayType::get(charTy(), totalSize);
        auto* alloca = builder->CreateAlloca(arrayTy, nullptr, v.name);
        structVars[v.name] = {alloca, structName};

        // 处理初始化列表
        if (v.init) {
            if (auto* initList = dynamic_cast<InitListExpr*>(v.init.get())) {
                int offset = 0;
                auto fields = it->second.fields;
                for (size_t fi = 0; fi < fields.size() && fi < initList->values.size(); ++fi) {
                    auto& field = fields[fi];
                    auto& val = initList->values[fi];

                    if (auto* nestedInit = dynamic_cast<InitListExpr*>(val.get())) {
                        // 数组初始化: field 是数组
                        for (size_t ai = 0; ai < nestedInit->values.size(); ++ai) {
                            nestedInit->values[ai]->accept(*this);
                            auto* elemVal = popLast();
                            int elemOffset = offset + ai * 4;
                            auto* gep = builder->CreateGEP(arrayTy, alloca,
                                {builder->getInt32(0), builder->getInt32(elemOffset)});
                            // 转换为 i32* 并 store
                            auto* ptr = builder->CreateBitCast(gep, llvm::PointerType::get(int32Ty(), 0));
                            if (elemVal->getType() != int32Ty())
                                elemVal = builder->CreateSExt(elemVal, int32Ty(), "ext");
                            builder->CreateStore(elemVal, ptr);
                        }
                        offset = field.offset + field.arraySize * 4;
                    } else if (auto* strLit = dynamic_cast<StringLiteral*>(val.get())) {
                        // 字符串初始化 char* 字段: 创建全局字符串并存储指针
                        auto* strVal = builder->CreateGlobalStringPtr(strLit->val, "str");
                        int fieldSize = 8; // pointer size
                        auto* gep = builder->CreateGEP(arrayTy, alloca,
                            {builder->getInt32(0), builder->getInt32(offset)});
                        auto* ptr = builder->CreateBitCast(gep, llvm::PointerType::get(int32Ty(), 0));
                        // Store pointer as two i32s (for simplicity, just store the raw pointer)
                        auto* ptrAsInt = builder->CreatePtrToInt(strVal, int32Ty(), "ptr2int");
                        builder->CreateStore(ptrAsInt, ptr);
                        offset = field.offset + fieldSize;
                    } else {
                        // 标量字段
                        val->accept(*this);
                        auto* elemVal = popLast();
                        int fieldSize = (field.type == TypeKind::Char) ? 1 : 4;
                        auto* gep = builder->CreateGEP(arrayTy, alloca,
                            {builder->getInt32(0), builder->getInt32(offset)});
                        auto* ptr = builder->CreateBitCast(gep, llvm::PointerType::get(int32Ty(), 0));
                        if (elemVal->getType() != int32Ty())
                            elemVal = builder->CreateSExt(elemVal, int32Ty(), "ext");
                        builder->CreateStore(elemVal, ptr);
                        offset = field.offset + fieldSize;
                    }
                }
            }
        }
        return;
    }

    auto* alloca = builder->CreateAlloca(toLLVMType(v.type), nullptr, v.name);
    addVar(v.name, alloca);

    if (v.init) {
        v.init->accept(*this);
        auto* val = popLast();
        // 类型转换：char literal → sext to i32 if needed
        if (val->getType() == charTy() && toLLVMType(v.type) == int32Ty())
            val = builder->CreateSExt(val, int32Ty(), "ext");
        // i1 → i32 (比较结果)
        else if (val->getType()->isIntegerTy(1) && toLLVMType(v.type)->isIntegerTy(32))
            val = builder->CreateZExt(val, int32Ty(), "zext");
        else if (val->getType()->isIntegerTy() && toLLVMType(v.type) == floatTy())
            val = builder->CreateSIToFP(val, floatTy(), "conv");
        else if (val->getType()->isFloatingPointTy() && toLLVMType(v.type)->isIntegerTy())
            val = builder->CreateFPToSI(val, toLLVMType(v.type), "conv");
        builder->CreateStore(val, alloca);
    }
}

void LLVMCodeGen::visit(IfStmt& i) {
    i.cond->accept(*this);
    auto* condVal = popLast();

    // 转为 i1
    if (!condVal->getType()->isIntegerTy(1))
        condVal = builder->CreateICmpNE(condVal,
            llvm::ConstantInt::get(condVal->getType(), 0), "ifcond");

    auto* func = builder->GetInsertBlock()->getParent();
    auto* thenBB  = llvm::BasicBlock::Create(*ctx, "then", func);
    auto* elseBB  = i.elseBody ? llvm::BasicBlock::Create(*ctx, "else", func) : nullptr;
    auto* mergeBB = llvm::BasicBlock::Create(*ctx, "ifmerge", func);

    if (elseBB)
        builder->CreateCondBr(condVal, thenBB, elseBB);
    else
        builder->CreateCondBr(condVal, thenBB, mergeBB);

    // then
    builder->SetInsertPoint(thenBB);
    i.thenBody->accept(*this);
    if (!builder->GetInsertBlock()->getTerminator())
        builder->CreateBr(mergeBB);

    // else
    if (elseBB) {
        builder->SetInsertPoint(elseBB);
        i.elseBody->accept(*this);
        if (!builder->GetInsertBlock()->getTerminator())
            builder->CreateBr(mergeBB);
    }

    builder->SetInsertPoint(mergeBB);
}

void LLVMCodeGen::visit(ForStmt& f) {
    pushScope();  // for 循环作用域 (init/cond/iter/body 共享)

    auto* func = builder->GetInsertBlock()->getParent();
    auto* condBB   = llvm::BasicBlock::Create(*ctx, "forcond", func);
    auto* bodyBB   = llvm::BasicBlock::Create(*ctx, "forbody", func);
    auto* iterBB   = llvm::BasicBlock::Create(*ctx, "foriter", func);
    auto* afterBB  = llvm::BasicBlock::Create(*ctx, "forafter", func);

    // init
    for (auto& s : f.init) s->accept(*this);

    // 压入 break/continue 上下文
    loopStack.push({iterBB, afterBB});

    builder->CreateBr(condBB);

    // cond
    builder->SetInsertPoint(condBB);
    if (f.cond) {
        f.cond->accept(*this);
        auto* cv = popLast();
        if (!cv->getType()->isIntegerTy(1))
            cv = builder->CreateICmpNE(cv,
                llvm::ConstantInt::get(cv->getType(), 0), "forcond");
        builder->CreateCondBr(cv, bodyBB, afterBB);
    } else {
        builder->CreateBr(bodyBB);
    }

    // body
    builder->SetInsertPoint(bodyBB);
    f.body->accept(*this);
    if (!builder->GetInsertBlock()->getTerminator())
        builder->CreateBr(iterBB);

    // iter
    builder->SetInsertPoint(iterBB);
    if (f.iter) f.iter->accept(*this);
    builder->CreateBr(condBB);

    // after
    builder->SetInsertPoint(afterBB);

    loopStack.pop();
    popScope();  // 弹出 for 循环作用域
}

void LLVMCodeGen::visit(WhileStmt& w) {
    auto* func = builder->GetInsertBlock()->getParent();
    auto* condBB  = llvm::BasicBlock::Create(*ctx, "whilecond", func);
    auto* bodyBB  = llvm::BasicBlock::Create(*ctx, "whilebody", func);
    auto* afterBB = llvm::BasicBlock::Create(*ctx, "whileafter", func);

    loopStack.push({condBB, afterBB});

    builder->CreateBr(condBB);

    // cond
    builder->SetInsertPoint(condBB);
    w.cond->accept(*this);
    auto* cv = popLast();
    if (!cv->getType()->isIntegerTy(1))
        cv = builder->CreateICmpNE(cv,
            llvm::ConstantInt::get(cv->getType(), 0), "whilecond");
    builder->CreateCondBr(cv, bodyBB, afterBB);

    // body
    builder->SetInsertPoint(bodyBB);
    w.body->accept(*this);
    if (!builder->GetInsertBlock()->getTerminator())
        builder->CreateBr(condBB);

    builder->SetInsertPoint(afterBB);
    loopStack.pop();
}

void LLVMCodeGen::visit(ReturnStmt& r) {
    if (r.expr) {
        r.expr->accept(*this);
        auto* val = popLast();
        builder->CreateRet(val);
    } else {
        builder->CreateRetVoid();
    }
}

void LLVMCodeGen::visit(BreakStmt&) {
    if (loopStack.empty())
        throw std::runtime_error("break outside loop");
    builder->CreateBr(loopStack.top().breakBlock);
}

void LLVMCodeGen::visit(ContinueStmt&) {
    if (loopStack.empty())
        throw std::runtime_error("continue outside loop");
    builder->CreateBr(loopStack.top().continueBlock);
}

void LLVMCodeGen::visit(ExprStmt& e) {
    if (e.expr) {
        e.expr->accept(*this);
        popLast(); // 丢弃结果
    }
}

// ============================================================
// 表达式
// ============================================================

void LLVMCodeGen::visit(IntLiteral& i) {
    setLast(llvm::ConstantInt::get(int32Ty(), i.val, true));
}

void LLVMCodeGen::visit(FloatLiteral& f) {
    setLast(llvm::ConstantFP::get(floatTy(), f.val));
}

void LLVMCodeGen::visit(CharLiteral& c) {
    // char 字面量用 i8 表示
    setLast(llvm::ConstantInt::get(charTy(), (uint64_t)(unsigned char)c.val));
}

void LLVMCodeGen::visit(Variable& v) {
    // 先查局部变量（从内向外遍历作用域栈）
    auto* alloca = lookupVar(v.name);
    if (alloca) {
        auto* loaded = builder->CreateLoad(alloca->getAllocatedType(), alloca, v.name);
        setLast(loaded);
        return;
    }

    // 结构体变量（返回 alloca 指针用于成员访问）
    auto svIt = structVars.find(v.name);
    if (svIt != structVars.end()) {
        setLast(svIt->second.first);  // 返回 alloca
        return;
    }

    // 再查全局变量
    auto git = globalVars.find(v.name);
    if (git != globalVars.end()) {
        auto* loaded = builder->CreateLoad(git->second->getValueType(), git->second, v.name);
        setLast(loaded);
        return;
    }

    throw std::runtime_error("Undefined variable: " + v.name);
}

void LLVMCodeGen::visit(BinaryExpr& b) {
    // 逻辑运算符 && / || → 简单求值（非短路，后续可优化为短路）
    if (b.op == BinaryOp::And || b.op == BinaryOp::Or) {
        b.left->accept(*this);  auto* lhs = popLast();
        b.right->accept(*this); auto* rhs = popLast();

        // 转 i1
        if (!lhs->getType()->isIntegerTy(1))
            lhs = builder->CreateICmpNE(lhs, llvm::ConstantInt::get(lhs->getType(), 0), "lbool");
        if (!rhs->getType()->isIntegerTy(1))
            rhs = builder->CreateICmpNE(rhs, llvm::ConstantInt::get(rhs->getType(), 0), "rbool");

        if (b.op == BinaryOp::And)
            setLast(builder->CreateAnd(lhs, rhs, "andtmp"));
        else
            setLast(builder->CreateOr(lhs, rhs, "ortmp"));
        return;
    }

    // 普通二元运算符
    b.left->accept(*this);
    auto* lhs = popLast();
    b.right->accept(*this);
    auto* rhs = popLast();

    // 类型提升：如果一边是 float，将整数转为 float
    if (lhs->getType()->isFloatingPointTy() && rhs->getType()->isIntegerTy())
        rhs = builder->CreateSIToFP(rhs, lhs->getType(), "conv");
    else if (rhs->getType()->isFloatingPointTy() && lhs->getType()->isIntegerTy())
        lhs = builder->CreateSIToFP(lhs, rhs->getType(), "conv");
    // 小整数提升到 i32
    else if (lhs->getType()->isIntegerTy() && lhs->getType()->getIntegerBitWidth() < 32)
        lhs = builder->CreateSExt(lhs, int32Ty(), "ext");
    if (rhs->getType()->isIntegerTy() && rhs->getType()->getIntegerBitWidth() < 32)
        rhs = builder->CreateSExt(rhs, int32Ty(), "ext");

    bool isFloat = lhs->getType()->isFloatingPointTy();

    switch (b.op) {
        case BinaryOp::Add: setLast(isFloat ? builder->CreateFAdd(lhs, rhs, "addtmp") : builder->CreateAdd(lhs, rhs, "addtmp")); break;
        case BinaryOp::Sub: setLast(isFloat ? builder->CreateFSub(lhs, rhs, "subtmp") : builder->CreateSub(lhs, rhs, "subtmp")); break;
        case BinaryOp::Mul: setLast(isFloat ? builder->CreateFMul(lhs, rhs, "multmp") : builder->CreateMul(lhs, rhs, "multmp")); break;
        case BinaryOp::Div: setLast(isFloat ? builder->CreateFDiv(lhs, rhs, "divtmp") : builder->CreateSDiv(lhs, rhs, "divtmp")); break;
        case BinaryOp::Mod: setLast(isFloat ? builder->CreateFRem(lhs, rhs, "remtmp") : builder->CreateSRem(lhs, rhs, "remtmp")); break;
        case BinaryOp::Eq:  setLast(isFloat ? builder->CreateFCmpOEQ(lhs, rhs, "eqtmp") : builder->CreateICmpEQ(lhs, rhs, "eqtmp")); break;
        case BinaryOp::Neq: setLast(isFloat ? builder->CreateFCmpONE(lhs, rhs, "neqtmp") : builder->CreateICmpNE(lhs, rhs, "neqtmp")); break;
        case BinaryOp::Lt:  setLast(isFloat ? builder->CreateFCmpOLT(lhs, rhs, "lttmp") : builder->CreateICmpSLT(lhs, rhs, "lttmp")); break;
        case BinaryOp::Gt:  setLast(isFloat ? builder->CreateFCmpOGT(lhs, rhs, "gttmp") : builder->CreateICmpSGT(lhs, rhs, "gttmp")); break;
        case BinaryOp::Le:  setLast(isFloat ? builder->CreateFCmpOLE(lhs, rhs, "letmp") : builder->CreateICmpSLE(lhs, rhs, "letmp")); break;
        case BinaryOp::Ge:  setLast(isFloat ? builder->CreateFCmpOGE(lhs, rhs, "getmp") : builder->CreateICmpSGE(lhs, rhs, "getmp")); break;
        default: throw std::runtime_error("Unknown binary operator");
    }
}

void LLVMCodeGen::visit(UnaryExpr& u) {
    u.operand->accept(*this);
    auto* op = popLast();

    switch (u.op) {
        case UnaryOp::Neg:
            if (op->getType()->isFloatingPointTy())
                setLast(builder->CreateFNeg(op, "negtmp"));
            else
                setLast(builder->CreateNeg(op, "negtmp"));
            break;
        case UnaryOp::Not:
            if (!op->getType()->isIntegerTy(1))
                op = builder->CreateICmpNE(op,
                    llvm::ConstantInt::get(op->getType(), 0), "notcond");
            setLast(builder->CreateNot(op, "nottmp"));
            break;
    }
}

void LLVMCodeGen::visit(CallExpr& c) {
    std::vector<llvm::Value*> args;
    for (auto& a : c.args) {
        a->accept(*this);
        args.push_back(popLast());
    }

    if (c.callee == "putchar") {
        // putchar(expr) → 调用 @putchar(i32)
        if (args.size() != 1) throw std::runtime_error("putchar expects 1 argument");
        // 确保是 i32
        auto* val = args[0];
        if (val->getType()->isIntegerTy(8))
            val = builder->CreateSExt(val, int32Ty(), "ext");
        setLast(builder->CreateCall(putcharFunc, {val}, "putchar"));
    } else if (c.callee == "getchar") {
        setLast(builder->CreateCall(getcharFunc, {}, "getchar"));
    } else if (c.callee == "printf") {
        // printf(format, ...) → 调用 @printf(i8*, ...)
        setLast(builder->CreateCall(printfFunc, args, "printf"));
    } else {
        // 普通函数调用
        auto* func = module->getFunction(c.callee);
        if (!func) throw std::runtime_error("Undefined function: " + c.callee);
        setLast(builder->CreateCall(func, args, "calltmp"));
    }
}

void LLVMCodeGen::visit(AssignExpr& a) {
    a.value->accept(*this);
    auto* val = popLast();

    // 查找变量（从内向外遍历作用域栈）
    auto* alloca = lookupVar(a.name);
    if (alloca) {
        // 类型适配
        auto* destTy = alloca->getAllocatedType();
        if (val->getType() != destTy) {
            if (destTy->isIntegerTy() && val->getType()->isIntegerTy(1))
                val = builder->CreateZExt(val, destTy, "zext");
            else if (destTy->isIntegerTy() && val->getType()->isIntegerTy())
                val = builder->CreateSExtOrTrunc(val, destTy, "cast");
            else if (destTy->isFloatingPointTy() && val->getType()->isIntegerTy())
                val = builder->CreateSIToFP(val, destTy, "cast");
            else if (destTy->isIntegerTy() && val->getType()->isFloatingPointTy())
                val = builder->CreateFPToSI(val, destTy, "cast");
        }
        builder->CreateStore(val, alloca);
        setLast(val);
        return;
    }

    // 全局变量赋值
    auto git = globalVars.find(a.name);
    if (git != globalVars.end()) {
        auto* destTy = git->second->getValueType();
        if (val->getType() != destTy) {
            if (destTy->isIntegerTy() && val->getType()->isIntegerTy())
                val = builder->CreateSExtOrTrunc(val, destTy, "cast");
        }
        builder->CreateStore(val, git->second);
        setLast(val);
        return;
    }

    throw std::runtime_error("Assignment to undeclared variable: " + a.name);
}

// ============================================================
// 新增表达式
// ============================================================

int LLVMCodeGen::getFieldOffset(const std::string& structName, const std::string& fieldName) {
    if (!structDefs) throw std::runtime_error("No struct definitions");
    auto it = structDefs->find(structName);
    if (it == structDefs->end())
        throw std::runtime_error("Unknown struct: " + structName);
    for (auto& field : it->second.fields) {
        if (field.name == fieldName)
            return field.offset;
    }
    throw std::runtime_error("Unknown field: " + fieldName + " in struct " + structName);
}

void LLVMCodeGen::visit(StringLiteral& s) {
    // 创建全局字符串常量，返回 i8* 指针
    auto* strVal = builder->CreateGlobalStringPtr(s.val, "str");
    setLast(strVal);
}

void LLVMCodeGen::visit(SubscriptExpr& s) {
    s.base->accept(*this);
    auto* baseVal = popLast();
    s.index->accept(*this);
    auto* idxVal = popLast();

    // 确保 index 是 i32
    if (idxVal->getType() != int32Ty())
        idxVal = builder->CreateSExt(idxVal, int32Ty(), "idxext");

    // baseVal 应该是一个指向 i32 数组的指针
    // 使用 GEP: getelementptr inbounds [N x i32], [N x i32]* %base, i32 0, i32 %idx
    auto* ptrTy = llvm::PointerType::get(int32Ty(), 0);
    auto* ptr = builder->CreateBitCast(baseVal, ptrTy);
    auto* gep = builder->CreateGEP(int32Ty(), ptr, idxVal, "arrgep");
    auto* loaded = builder->CreateLoad(int32Ty(), gep, "arrload");
    setLast(loaded);
}

void LLVMCodeGen::visit(MemberExpr& m) {
    // 获取结构体变量名
    std::string varName;
    if (auto* var = dynamic_cast<Variable*>(m.base.get())) {
        varName = var->name;
    } else {
        throw std::runtime_error("Member access on non-variable");
    }

    auto svIt = structVars.find(varName);
    if (svIt == structVars.end())
        throw std::runtime_error("Not a struct variable: " + varName);

    auto* alloca = svIt->second.first;
    auto& structName = svIt->second.second;
    int offset = getFieldOffset(structName, m.member);

    // 获取字段信息
    auto sit = structDefs->find(structName);
    if (sit == structDefs->end())
        throw std::runtime_error("Unknown struct: " + structName);

    const StructField* fieldInfo = nullptr;
    for (auto& f : sit->second.fields) {
        if (f.name == m.member) { fieldInfo = &f; break; }
    }
    if (!fieldInfo) throw std::runtime_error("Field not found: " + m.member);

    auto* arrayTy = llvm::ArrayType::get(charTy(), sit->second.totalSize);

    // 对于数组成员，返回指向第一个元素的指针（用于后续下标）
    if (fieldInfo->arraySize > 0) {
        auto* gep = builder->CreateGEP(arrayTy, alloca,
            {builder->getInt32(0), builder->getInt32(offset)});
        auto* ptr = builder->CreateBitCast(gep, llvm::PointerType::get(int32Ty(), 0));
        setLast(ptr);
    } else {
        // 标量字段：加载值
        auto* gep = builder->CreateGEP(arrayTy, alloca,
            {builder->getInt32(0), builder->getInt32(offset)});
        auto* ptr = builder->CreateBitCast(gep, llvm::PointerType::get(int32Ty(), 0));
        auto* loaded = builder->CreateLoad(int32Ty(), ptr, "fldload");
        setLast(loaded);
    }
}

void LLVMCodeGen::visit(InitListExpr& il) {
    // InitListExpr 本身不产生值，由 VarDeclStmt 处理
    // 如果作为独立表达式出现，只求值最后一个元素
    for (auto& v : il.values) {
        v->accept(*this);
    }
    // 返回最后一个值（如果存在）
    if (!il.values.empty()) {
        popLast(); // 丢弃中间值
        il.values.back()->accept(*this);
    } else {
        setLast(llvm::ConstantInt::get(int32Ty(), 0));
    }
}

} // namespace taffycc
