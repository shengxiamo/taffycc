//
// Created by yagami_light on 26-5-30.
//
// AST 节点定义 — 严格对应 grammar.md 中的每条文法产生式
// 使用 Visitor 模式：打印 AST（已实现），LLVM IR 生成（预留扩展点）
//

#ifndef AST_H
#define AST_H

#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace taffycc {

// ============================================================
// 基础枚举
// ============================================================

enum class TypeKind { Int, Float, Char, Void, Struct };

enum class BinaryOp {
    Add, Sub, Mul, Div, Mod,        // 算术
    Eq, Neq, Lt, Gt, Le, Ge,        // 比较
    And, Or                          // 逻辑
};

enum class UnaryOp { Not, Neg };     // !  -

// ============================================================
// Visitor 基类 — 打印 / LLVM 等所有 pass 的扩展点
// ============================================================

class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;

    // --- 顶层 ---
    virtual void visit(class Program&)       = 0;
    virtual void visit(class FuncDecl&)      = 0;
    virtual void visit(class GlobalVarDecl&) = 0;
    virtual void visit(class StructDecl&)    = 0;

    // --- 语句 ---
    virtual void visit(class BlockStmt&)     = 0;
    virtual void visit(class VarDeclStmt&)   = 0;
    virtual void visit(class IfStmt&)        = 0;
    virtual void visit(class ForStmt&)       = 0;
    virtual void visit(class WhileStmt&)     = 0;
    virtual void visit(class ReturnStmt&)    = 0;
    virtual void visit(class BreakStmt&)     = 0;
    virtual void visit(class ContinueStmt&)  = 0;
    virtual void visit(class ExprStmt&)      = 0;

    // --- 表达式 ---
    virtual void visit(class IntLiteral&)    = 0;
    virtual void visit(class FloatLiteral&)  = 0;
    virtual void visit(class CharLiteral&)   = 0;
    virtual void visit(class Variable&)      = 0;
    virtual void visit(class BinaryExpr&)    = 0;
    virtual void visit(class UnaryExpr&)     = 0;
    virtual void visit(class CallExpr&)      = 0;
    virtual void visit(class AssignExpr&)    = 0;
    virtual void visit(class StringLiteral&) = 0;
    virtual void visit(class SubscriptExpr&) = 0;
    virtual void visit(class MemberExpr&)    = 0;
    virtual void visit(class InitListExpr&)  = 0;
};

// ============================================================
// AST 节点基类
// ============================================================

class ASTNode {
public:
    virtual ~ASTNode() = default;
    virtual void accept(ASTVisitor& v) = 0;
};

// ============================================================
// 辅助：函数参数
//   对应产生式：Param → Type id
// ============================================================

struct Param {
    TypeKind type;
    std::string name;
};

// 结构体字段定义（同时用于 AST 和结构布局信息）
struct StructField {
    TypeKind type;
    std::string structName;
    std::string name;
    int arraySize = 0;  // 0 = 非数组
    int offset = 0;     // 字节偏移
};

// ============================================================
// 表达式基类 (产生式 27–45)
// ============================================================

class Expr : public ASTNode {};

// --- 字面量 ---
// PrimaryExpr → IntLiteral | FloatLiteral | CharLiteral

class IntLiteral final : public Expr {
public:
    int val;
    explicit IntLiteral(int v) : val(v) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class FloatLiteral final : public Expr {
public:
    float val;
    explicit FloatLiteral(float v) : val(v) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class CharLiteral final : public Expr {
public:
    char val;
    explicit CharLiteral(char c) : val(c) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 变量引用 ---
// PrimaryExpr → id PrimaryTail   (PrimaryTail → ε)

class Variable final : public Expr {
public:
    std::string name;
    explicit Variable(std::string n) : name(std::move(n)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 二元表达式 ---
// 对应：OrExpr / AndExpr / EqExpr / RelExpr / AddExpr / MulExpr 中
//       XxxTail → op ... 时构造

class BinaryExpr final : public Expr {
public:
    BinaryOp op;
    std::unique_ptr<Expr> left;
    std::unique_ptr<Expr> right;
    BinaryExpr(BinaryOp o, std::unique_ptr<Expr> l, std::unique_ptr<Expr> r)
        : op(o), left(std::move(l)), right(std::move(r)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 一元表达式 ---
// UnaryExpr → ! UnaryExpr | - UnaryExpr

class UnaryExpr final : public Expr {
public:
    UnaryOp op;
    std::unique_ptr<Expr> operand;
    UnaryExpr(UnaryOp o, std::unique_ptr<Expr> e)
        : op(o), operand(std::move(e)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 函数调用 ---
// PrimaryExpr → id PrimaryTail   (PrimaryTail → ( Args ))
// PrimaryExpr → putchar ( Expr )
// PrimaryExpr → getchar ( )

class CallExpr final : public Expr {
public:
    std::string callee;                          // 函数名 / putchar / getchar
    std::vector<std::unique_ptr<Expr>> args;     // 实参列表 (Args)
    CallExpr(std::string name, std::vector<std::unique_ptr<Expr>> a)
        : callee(std::move(name)), args(std::move(a)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 字符串字面量 ---
class StringLiteral final : public Expr {
public:
    std::string val;
    explicit StringLiteral(std::string v) : val(std::move(v)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 数组下标 ---
// PrimaryExpr [ Expr ]

class SubscriptExpr final : public Expr {
public:
    std::unique_ptr<Expr> base;
    std::unique_ptr<Expr> index;
    SubscriptExpr(std::unique_ptr<Expr> b, std::unique_ptr<Expr> i)
        : base(std::move(b)), index(std::move(i)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 成员访问 ---
// PrimaryExpr . id

class MemberExpr final : public Expr {
public:
    std::unique_ptr<Expr> base;
    std::string member;
    MemberExpr(std::unique_ptr<Expr> b, std::string m)
        : base(std::move(b)), member(std::move(m)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 初始化列表 ---
// { Expr, Expr, ... }  用于数组/结构体初始化

class InitListExpr final : public Expr {
public:
    std::vector<std::unique_ptr<Expr>> values;
    explicit InitListExpr(std::vector<std::unique_ptr<Expr>> v)
        : values(std::move(v)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 赋值表达式 ---
// Expr → OrExpr AssignTail
// AssignTail → = Expr
// 左部限定为标识符（lvalue）

class AssignExpr final : public Expr {
public:
    std::string name;                    // 被赋值的变量名
    std::unique_ptr<Expr> value;         // 右值
    AssignExpr(std::string n, std::unique_ptr<Expr> v)
        : name(std::move(n)), value(std::move(v)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ============================================================
// 语句基类 (产生式 11–26)
// ============================================================

class Stmt : public ASTNode {};

// --- 复合语句 (Block) ---
// Block → { StmtList }

class BlockStmt final : public Stmt {
public:
    std::vector<std::unique_ptr<Stmt>> stmts;
    BlockStmt() = default;
    explicit BlockStmt(std::vector<std::unique_ptr<Stmt>> s)
        : stmts(std::move(s)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 变量声明语句 ---
// DeclStmt → Type VarDefList ;
// 一条 VarDeclStmt 表示一个变量定义 (VarDef)
// 例如 int a = 5, b; → 两条 VarDeclStmt

class VarDeclStmt final : public Stmt {
public:
    TypeKind type;
    std::string structName;
    std::string name;
    std::unique_ptr<Expr> init;   // VarInit → = Expr | ε  (nullptr = 无初始化)
    VarDeclStmt(TypeKind t, std::string n, std::unique_ptr<Expr> i = nullptr,
                std::string sn = {})
        : type(t), structName(std::move(sn)), name(std::move(n)), init(std::move(i)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- if 语句 ---
// IfStmt → if ( Expr ) Stmt ElsePart

class IfStmt final : public Stmt {
public:
    std::unique_ptr<Expr> cond;
    std::unique_ptr<Stmt> thenBody;
    std::unique_ptr<Stmt> elseBody;   // nullptr = ElsePart → ε
    IfStmt(std::unique_ptr<Expr> c, std::unique_ptr<Stmt> t,
           std::unique_ptr<Stmt> e = nullptr)
        : cond(std::move(c)), thenBody(std::move(t)), elseBody(std::move(e)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- for 循环 ---
// ForStmt → for ( ForInit ForCond ForIter ) Stmt
// ForInit → DeclStmt | ExprStmt | ;    → init 列表
// ForCond → Expr ; | ;                 → cond (nullptr = 恒真)
// ForIter → Expr | ε                   → iter (nullptr = 无)

class ForStmt final : public Stmt {
public:
    std::vector<std::unique_ptr<Stmt>> init;  // VarDeclStmt(s) / ExprStmt / 空
    std::unique_ptr<Expr> cond;               // nullptr → 恒真
    std::unique_ptr<Expr> iter;               // nullptr → 无迭代
    std::unique_ptr<Stmt> body;
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- while 循环 ---
// WhileStmt → while ( Expr ) Stmt

class WhileStmt final : public Stmt {
public:
    std::unique_ptr<Expr> cond;
    std::unique_ptr<Stmt> body;
    WhileStmt(std::unique_ptr<Expr> c, std::unique_ptr<Stmt> b)
        : cond(std::move(c)), body(std::move(b)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- return 语句 ---
// ReturnStmt → return Expr ; | return ;

class ReturnStmt final : public Stmt {
public:
    std::unique_ptr<Expr> expr;   // nullptr → return ;
    explicit ReturnStmt(std::unique_ptr<Expr> e = nullptr)
        : expr(std::move(e)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- break / continue ---

class BreakStmt final : public Stmt {
public:
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class ContinueStmt final : public Stmt {
public:
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 表达式语句 ---
// ExprStmt → Expr ;
// 涵盖赋值 (a=5;)、函数调用 (putchar('A');)、空语句 (;)

class ExprStmt final : public Stmt {
public:
    std::unique_ptr<Expr> expr;   // nullptr → 空语句 (;)
    explicit ExprStmt(std::unique_ptr<Expr> e = nullptr)
        : expr(std::move(e)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ============================================================
// 顶层元素 (产生式 1–4)
// ============================================================

class TopLevel : public ASTNode {};
// TopLevel      → FuncDecl | GlobalVarDecl | StructDecl

// --- 函数定义 ---
// FuncDef → Type id ( Params ) Block

class FuncDecl final : public TopLevel {
public:
    TypeKind returnType;
    std::string name;
    std::vector<Param> params;              // Params → ParamList | ε
    std::unique_ptr<BlockStmt> body;
    FuncDecl(TypeKind rt, std::string n,
             std::vector<Param> p, std::unique_ptr<BlockStmt> b)
        : returnType(rt), name(std::move(n)),
          params(std::move(p)), body(std::move(b)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 全局变量声明 ---
// TopLevelTail → VarInit MoreVarDef ;
// 一条 GlobalVarDecl 表示一个全局变量

class GlobalVarDecl final : public TopLevel {
public:
    TypeKind type;
    std::string structName;
    std::string name;
    std::unique_ptr<Expr> init;             // VarInit → = Expr | ε
    GlobalVarDecl(TypeKind t, std::string n, std::unique_ptr<Expr> i = nullptr,
                  std::string sn = {})
        : type(t), structName(std::move(sn)), name(std::move(n)), init(std::move(i)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 结构体定义 ---
// TopLevel → struct id { StructFieldList } ;

class StructDecl final : public TopLevel {
public:
    std::string name;
    std::vector<StructField> fields;
    StructDecl(std::string n, std::vector<StructField> f)
        : name(std::move(n)), fields(std::move(f)) {}
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// --- 程序根节点 ---
// Program → TopLevelList

class Program final : public ASTNode {
public:
    std::vector<std::unique_ptr<TopLevel>> topLevels;
    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ============================================================
// AST 打印器 (Visitor 实现)
// ============================================================

class ASTPrinter final : public ASTVisitor {
public:
    explicit ASTPrinter(std::ostream& os) : out(os) {}

private:
    std::ostream& out;
    int indent = 0;

    void pad() { for (int i = 0; i < indent; ++i) out << "  "; }
    void open(const char* label)  { pad(); out << label << "\n"; ++indent; }
    void close()                  { --indent; }

    static const char* typeName(TypeKind t) {
        switch (t) {
            case TypeKind::Int:   return "int";
            case TypeKind::Float: return "float";
            case TypeKind::Char:  return "char";
            case TypeKind::Void:  return "void";
            case TypeKind::Struct:return "struct";
        }
        return "?";
    }

    static std::string typeDesc(TypeKind t, const std::string& structName = {}) {
        if (t == TypeKind::Struct) {
            return structName.empty() ? std::string("struct ?") : ("struct " + structName);
        }
        return typeName(t);
    }

    static const char* binOpName(BinaryOp op) {
        switch (op) {
            case BinaryOp::Add: return "+";   case BinaryOp::Sub: return "-";
            case BinaryOp::Mul: return "*";   case BinaryOp::Div: return "/";
            case BinaryOp::Mod: return "%";
            case BinaryOp::Eq:  return "==";  case BinaryOp::Neq: return "!=";
            case BinaryOp::Lt:  return "<";   case BinaryOp::Gt:  return ">";
            case BinaryOp::Le:  return "<=";  case BinaryOp::Ge:  return ">=";
            case BinaryOp::And: return "&&";  case BinaryOp::Or:  return "||";
        }
        return "?";
    }

    static const char* unaryOpName(UnaryOp op) {
        switch (op) {
            case UnaryOp::Not: return "!";
            case UnaryOp::Neg: return "-";
        }
        return "?";
    }

    // ---- 顶层 ----
    void visit(Program& p) override {
        open("Program");
        for (auto& tl : p.topLevels) tl->accept(*this);
        close();
    }

    void visit(FuncDecl& f) override {
        pad(); out << "FuncDecl '" << f.name << "' : " << typeName(f.returnType);
        out << "  params(" << f.params.size() << ")\n";
        ++indent;
        for (auto& p : f.params) {
            pad(); out << "Param '" << p.name << "' : " << typeName(p.type) << "\n";
        }
        if (f.body) f.body->accept(*this);
        else { pad(); out << "(no body)\n"; }
        --indent;
    }

    void visit(GlobalVarDecl& g) override {
        pad(); out << "GlobalVarDecl '" << g.name << "' : " << typeDesc(g.type, g.structName);
        if (g.init) { out << " =\n"; ++indent; g.init->accept(*this); --indent; }
        else out << "\n";
    }

    void visit(StructDecl& s) override {
        pad(); out << "StructDecl '" << s.name << "'\n";
        ++indent;
        for (auto& field : s.fields) {
            pad(); out << "StructField '" << field.name << "' : "
                       << typeDesc(field.type, field.structName);
            if (field.arraySize > 0) out << "[" << field.arraySize << "]";
            out << " @offset " << field.offset << "\n";
        }
        --indent;
    }

    // ---- 语句 ----
    void visit(BlockStmt& b) override {
        open("BlockStmt");
        for (auto& s : b.stmts) s->accept(*this);
        close();
    }

    void visit(VarDeclStmt& v) override {
        pad(); out << "VarDeclStmt '" << v.name << "' : " << typeDesc(v.type, v.structName);
        if (v.init) { out << " =\n"; ++indent; v.init->accept(*this); --indent; }
        else out << "\n";
    }

    void visit(IfStmt& i) override {
        open("IfStmt");
        pad(); out << "cond:\n";  ++indent; i.cond->accept(*this); --indent;
        pad(); out << "then:\n";  ++indent; i.thenBody->accept(*this); --indent;
        if (i.elseBody) {
            pad(); out << "else:\n"; ++indent; i.elseBody->accept(*this); --indent;
        } else { pad(); out << "else: (none)\n"; }
        close();
    }

    void visit(ForStmt& f) override {
        open("ForStmt");
        if (!f.init.empty()) {
            pad(); out << "init:\n";
            ++indent; for (auto& s : f.init) s->accept(*this); --indent;
        } else { pad(); out << "init: (none)\n"; }

        pad(); out << "cond:\n";
        if (f.cond) { ++indent; f.cond->accept(*this); --indent; }
        else { ++indent; pad(); out << "(true)\n"; --indent; }

        pad(); out << "iter:\n";
        if (f.iter) { ++indent; f.iter->accept(*this); --indent; }
        else { ++indent; pad(); out << "(none)\n"; --indent; }

        pad(); out << "body:\n";
        ++indent; f.body->accept(*this); --indent;
        close();
    }

    void visit(WhileStmt& w) override {
        open("WhileStmt");
        pad(); out << "cond:\n";  ++indent; w.cond->accept(*this); --indent;
        pad(); out << "body:\n";  ++indent; w.body->accept(*this); --indent;
        close();
    }

    void visit(ReturnStmt& r) override {
        pad(); out << "ReturnStmt";
        if (r.expr) { out << "\n"; ++indent; r.expr->accept(*this); --indent; }
        else out << " (void)\n";
    }

    void visit(BreakStmt&)    override { pad(); out << "BreakStmt\n"; }
    void visit(ContinueStmt&) override { pad(); out << "ContinueStmt\n"; }

    void visit(ExprStmt& e) override {
        if (e.expr) { open("ExprStmt"); e.expr->accept(*this); close(); }
        else { pad(); out << "ExprStmt (empty)\n"; }
    }

    // ---- 表达式 ----
    void visit(IntLiteral& i)   override { pad(); out << "IntLiteral "    << i.val << "\n"; }
    void visit(FloatLiteral& f) override { pad(); out << "FloatLiteral "  << f.val << "\n"; }
    void visit(CharLiteral& c)  override { pad(); out << "CharLiteral '"  << c.val << "'\n"; }
    void visit(Variable& v)     override { pad(); out << "Variable '"     << v.name << "'\n"; }

    void visit(BinaryExpr& b) override {
        open("BinaryExpr");
        pad(); out << "op: " << binOpName(b.op) << "\n";
        pad(); out << "left:\n";  ++indent; b.left->accept(*this);  --indent;
        pad(); out << "right:\n"; ++indent; b.right->accept(*this); --indent;
        close();
    }

    void visit(UnaryExpr& u) override {
        open("UnaryExpr");
        pad(); out << "op: " << unaryOpName(u.op) << "\n";
        pad(); out << "operand:\n"; ++indent; u.operand->accept(*this); --indent;
        close();
    }

    void visit(CallExpr& c) override {
        pad(); out << "CallExpr '" << c.callee << "'  args(" << c.args.size() << ")\n";
        ++indent;
        for (auto& a : c.args) a->accept(*this);
        --indent;
    }

    void visit(AssignExpr& a) override {
        open("AssignExpr");
        pad(); out << "lhs: '" << a.name << "'\n";
        pad(); out << "rhs:\n"; ++indent; a.value->accept(*this); --indent;
        close();
    }

    void visit(StringLiteral& s) override { pad(); out << "StringLiteral \"" << s.val << "\"\n"; }

    void visit(SubscriptExpr& s) override {
        open("SubscriptExpr");
        pad(); out << "base:\n";  ++indent; s.base->accept(*this);  --indent;
        pad(); out << "index:\n"; ++indent; s.index->accept(*this); --indent;
        close();
    }

    void visit(MemberExpr& m) override {
        open("MemberExpr");
        pad(); out << "member: '" << m.member << "'\n";
        pad(); out << "base:\n"; ++indent; m.base->accept(*this); --indent;
        close();
    }

    void visit(InitListExpr& il) override {
        open("InitListExpr");
        for (auto& v : il.values) v->accept(*this);
        close();
    }
};

// ============================================================
// 便捷函数：打印 AST
// ============================================================

inline void printAST(ASTNode& root, std::ostream& os = std::cout) {
    ASTPrinter printer(os);
    root.accept(printer);
}

} // namespace taffycc

#endif // AST_H
