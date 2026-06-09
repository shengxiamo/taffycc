//
// Created by yagami_light on 26-5-30.
//

#ifndef PARSER_H
#define PARSER_H

#include "taffycc/ast.h"
#include "taffycc/lexer.h"

#include <map>

namespace taffycc {

// 结构体字段信息
struct StructField {
    std::string name;
    TypeKind type;
    int arraySize;  // 0 = 非数组
    int offset;     // 字节偏移
};

struct StructInfo {
    std::string name;
    std::vector<StructField> fields;
    int totalSize;
};

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);
    ~Parser()=default;

    std::unique_ptr<Program> parse();

    /// 错误处理
    [[nodiscard]] bool hasErrors() const { return !errors.empty(); }
    [[nodiscard]] const std::vector<std::string>& getErrors() const { return errors; }

    /// 结构体布局查询（供 codegen 使用）
    [[nodiscard]] const StructInfo* getStructInfo(const std::string& name) const {
        auto it = structDefs.find(name);
        return it != structDefs.end() ? &it->second : nullptr;
    }
    [[nodiscard]] const std::map<std::string, StructInfo>& getStructDefs() const {
        return structDefs;
    }

private:
    const std::vector<Token>& tokens;
    size_t pos = 0;
    std::vector<std::string> errors;
    std::map<std::string, StructInfo> structDefs;

    /// 记录错误（不抛异常）
    void error(const std::string& msg);

    /// 错误恢复：跳过 token 直到分号或 }
    void synchronize();

    // Token 操作
    const Token& peek() const;
    Token advance();
    bool check(TokenKind kind) const;
    bool match(TokenKind kind);

    // 递归下降解析函数
    TypeKind parseType();
    std::string parseStructType();  // 解析 struct TypeName，记录类型名
    void parseStructDef();          // 解析 struct 定义
    void parseTopLevel(Program& prog);
    std::vector<Param> parseParams();

    std::unique_ptr<BlockStmt> parseBlock();
    std::unique_ptr<Stmt> parseStatement();
    std::unique_ptr<Stmt> parseVarDecl();
    std::unique_ptr<Stmt> parseAssignStmt();
    std::unique_ptr<Stmt> parseIfStmt();
    std::unique_ptr<Stmt> parseWhileStmt();
    std::unique_ptr<Stmt> parseForStmt();
    std::unique_ptr<Stmt> parseReturnStmt();
    std::unique_ptr<Stmt> parseBreakStmt();
    std::unique_ptr<Stmt> parseContinueStmt();
    std::unique_ptr<Stmt> parseExprStmt();

    // 表达式解析
    std::unique_ptr<Expr> parseExpression();
    std::unique_ptr<Expr> parseLogicalOr();
    std::unique_ptr<Expr> parseLogicalAnd();
    std::unique_ptr<Expr> parseEquality();
    std::unique_ptr<Expr> parseRelational();
    std::unique_ptr<Expr> parseAdditive();
    std::unique_ptr<Expr> parseMultiplicative();
    std::unique_ptr<Expr> parseUnary();
    std::unique_ptr<Expr> parsePrimary();
    std::unique_ptr<Expr> parsePostfix(std::unique_ptr<Expr> base);  // [], ., ()
    std::unique_ptr<Expr> parseInitList();  // { ... }
};

} // taffycc

#endif //PARSER_H
