//
// Created by yagami_light on 26-5-30.
//
// LLVM IR 代码生成 — 实现 ASTVisitor，将 AST 翻译为 LLVM IR
//

#ifndef CODEGEN_H
#define CODEGEN_H

#include "taffycc/ast.h"
#include "taffycc/parser.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Verifier.h>

#include <map>
#include <stack>
#include <string>
#include <memory>

namespace taffycc {

class LLVMCodeGen final : public ASTVisitor {
public:
    explicit LLVMCodeGen(const std::string& moduleName = "taffycc");
    ~LLVMCodeGen() override = default;

    /// 运行代码生成，返回生成的 Module（所有权仍在本对象内）
    void generate(ASTNode& root);

    /// 获取生成的 Module
    llvm::Module& getModule() { return *module; }

    /// 打印 IR 到 ostream
    void printIR(std::ostream& os);

    /// 设置结构体布局信息（从 parser 获取）
    void setStructDefs(const std::map<std::string, StructInfo>* defs) {
        structDefs = defs;
    }

private:
    // ---- LLVM 基础设施 ----
    std::unique_ptr<llvm::LLVMContext> ctx;
    std::unique_ptr<llvm::Module>      module;
    std::unique_ptr<llvm::IRBuilder<>> builder;

    // ---- 符号表（作用域栈） ----
    // 每个作用域是一个独立的 map；查找时从内向外
    std::vector<std::map<std::string, llvm::AllocaInst*>> scopes;
    std::map<std::string, llvm::GlobalVariable*> globalVars;

    // 结构体变量: 变量名 → {alloca, structName}
    std::map<std::string, std::pair<llvm::AllocaInst*, std::string>> structVars;
    const std::map<std::string, StructInfo>* structDefs = nullptr;

    void pushScope() { scopes.emplace_back(); }
    void popScope()  { if (!scopes.empty()) scopes.pop_back(); }

    /// 在当前（最内层）作用域添加变量
    void addVar(const std::string& name, llvm::AllocaInst* alloca) {
        if (scopes.empty()) pushScope();
        scopes.back()[name] = alloca;
    }

    /// 从内向外查找变量；找不到返回 nullptr
    llvm::AllocaInst* lookupVar(const std::string& name) {
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) return found->second;
        }
        return nullptr;
    }

    /// 获取结构体字段的字节偏移
    int getFieldOffset(const std::string& structName, const std::string& fieldName);

    // ---- 上下文 ----
    llvm::Function*  currentFunction = nullptr;

    // ---- break/continue 栈 ----
    struct LoopCtx {
        llvm::BasicBlock* continueBlock;
        llvm::BasicBlock* breakBlock;
    };
    std::stack<LoopCtx> loopStack;

    // ---- 结果暂存 ----
    llvm::Value* lastValue = nullptr;

    // ---- 类型映射 ----
    llvm::Type* toLLVMType(TypeKind tk);
    llvm::Type* int32Ty()  const;
    llvm::Type* floatTy()  const;
    llvm::Type* charTy()   const;
    llvm::Type* voidTy()   const;
    llvm::Type* boolTy()   const;

    // ---- 辅助 ----
    void setLast(llvm::Value* v) { lastValue = v; }
    llvm::Value* popLast() { auto v = lastValue; lastValue = nullptr; return v; }

    /// 声明外部函数 putchar / getchar / printf
    void declareBuiltins();
    llvm::FunctionCallee putcharFunc;
    llvm::FunctionCallee getcharFunc;
    llvm::FunctionCallee printfFunc;

    // ======== Visitor 方法 ========

    // 顶层
    void visit(Program&       p) override;
    void visit(FuncDecl&      f) override;
    void visit(GlobalVarDecl& g) override;
    void visit(StructDecl&    s) override;

    // 语句
    void visit(BlockStmt&     b) override;
    void visit(VarDeclStmt&   v) override;
    void visit(IfStmt&        i) override;
    void visit(ForStmt&       f) override;
    void visit(WhileStmt&     w) override;
    void visit(ReturnStmt&    r) override;
    void visit(BreakStmt&     b) override;
    void visit(ContinueStmt&  c) override;
    void visit(ExprStmt&      e) override;

    // 表达式
    void visit(IntLiteral&    i) override;
    void visit(FloatLiteral&  f) override;
    void visit(CharLiteral&   c) override;
    void visit(Variable&      v) override;
    void visit(BinaryExpr&    b) override;
    void visit(UnaryExpr&     u) override;
    void visit(CallExpr&      c) override;
    void visit(AssignExpr&    a) override;
    void visit(StringLiteral& s) override;
    void visit(SubscriptExpr& s) override;
    void visit(MemberExpr&    m) override;
    void visit(InitListExpr&  il) override;
};

} // namespace taffycc

#endif // CODEGEN_H
