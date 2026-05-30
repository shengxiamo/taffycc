//
// Created by yagami_light on 26-5-30.
//

#ifndef AST_H
#define AST_H

#include <string>
#include <memory>
#include <vector>

namespace taffycc {
    enum class TypeKind { Int, Float, Char, Void };

    class ASTNode {
    public:
        virtual ~ASTNode() = default;
    };

    // 表达式
    class Expr : public ASTNode {};
    class IntLiteral : public Expr {
    public:
        int val;
        explicit IntLiteral(int v) : val(v) {}
    };

    class FloatLiteral final : public Expr {
    public:
        float val;
        explicit FloatLiteral(float v) : val(v) {}
    };

    class CharLiteral : public Expr {
    public:
        char val;
        explicit CharLiteral(char c) : val(c) {}
    };

    class Variable : public Expr {
    public:
        std::string name;
        explicit Variable(const std::string& n) : name(n) {}
    };

    enum class BinaryOp {
        Add, Sub, Mul, Div, Mod,
        Eq, Neq, Lt, Gt, Le, Ge,
        And, Or
    };

    class BinaryExpr : public Expr {
    public:
        BinaryOp op;
        std::unique_ptr<Expr> left;
        std::unique_ptr<Expr> right;
        BinaryExpr(BinaryOp op, std::unique_ptr<Expr> L, std::unique_ptr<Expr> R)
            : op(op), left(std::move(L)), right(std::move(R)) {}
    };

    enum class UnaryOp { Not, Neg }; // ! 和 -

    class UnaryExpr : public Expr {
    public:
        UnaryOp op;
        std::unique_ptr<Expr> operand;
        UnaryExpr(UnaryOp op, std::unique_ptr<Expr> O)
            : op(op), operand(std::move(O)) {}
    };

    class CallExpr : public Expr {
    public:
        std::string callee; // putchar, getchar 等
        std::vector<std::unique_ptr<Expr>> args;
        CallExpr(const std::string& name, std::vector<std::unique_ptr<Expr>> args)
            : callee(name), args(std::move(args)) {}
    };

    // 语句
    class Stmt : public ASTNode {};

class BlockStmt : public Stmt {
public:
    std::vector<std::unique_ptr<Stmt>> stmts;
    explicit BlockStmt(std::vector<std::unique_ptr<Stmt>> s)
        : stmts(std::move(s)) {}
};

class VarDeclStmt : public Stmt {
public:
    TypeKind type;
    std::string name;
    std::unique_ptr<Expr> init; // 可为空
    VarDeclStmt(TypeKind t, const std::string& n, std::unique_ptr<Expr> i = nullptr)
        : type(t), name(n), init(std::move(i)) {}
};

class AssignStmt : public Stmt {
public:
    std::string name;
    std::unique_ptr<Expr> value;
    AssignStmt(const std::string& n, std::unique_ptr<Expr> v)
        : name(n), value(std::move(v)) {}
};

class IfStmt : public Stmt {
public:
    std::unique_ptr<Expr> cond;
    std::unique_ptr<Stmt> thenBody;
    std::unique_ptr<Stmt> elseBody; // 可为空
    IfStmt(std::unique_ptr<Expr> c, std::unique_ptr<Stmt> t,
           std::unique_ptr<Stmt> e = nullptr)
        : cond(std::move(c)), thenBody(std::move(t)), elseBody(std::move(e)) {}
};

class WhileStmt : public Stmt {
public:
    std::unique_ptr<Expr> cond;
    std::unique_ptr<Stmt> body;
    WhileStmt(std::unique_ptr<Expr> c, std::unique_ptr<Stmt> b)
        : cond(std::move(c)), body(std::move(b)) {}
};

class ForStmt : public Stmt {
public:
    std::unique_ptr<Expr> init;
    std::unique_ptr<Expr> cond;
    std::unique_ptr<Expr> iter;
    std::unique_ptr<Stmt> body;
    ForStmt(std::unique_ptr<Expr> i, std::unique_ptr<Expr> c,
            std::unique_ptr<Expr> it, std::unique_ptr<Stmt> b)
        : init(std::move(i)), cond(std::move(c)),
          iter(std::move(it)), body(std::move(b)) {}
};

class ReturnStmt : public Stmt {
public:
    std::unique_ptr<Expr> expr; // 可为空
    explicit ReturnStmt(std::unique_ptr<Expr> e = nullptr)
        : expr(std::move(e)) {}
};

class BreakStmt : public Stmt {};
class ContinueStmt : public Stmt {};

class ExprStmt : public Stmt {
public:
    std::unique_ptr<Expr> expr;
    explicit ExprStmt(std::unique_ptr<Expr> e) : expr(std::move(e)) {}
};

// ---------- 顶层函数 ----------
class FuncDecl : public ASTNode {
public:
    std::string name;
    std::unique_ptr<BlockStmt> body;
    FuncDecl(const std::string& n, std::unique_ptr<BlockStmt> b)
        : name(n), body(std::move(b)) {}
};
}// taffycc
#endif //AST_H
