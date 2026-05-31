//
// Created by yagami_light on 26-5-30.
//

#include "taffycc/parser.h"

namespace taffycc {

    // ---------- 辅助函数 ----------
static TypeKind tokenToTypeKind(TokenKind kind) {
    switch (kind) {
        case TokenKind::KwInt:    return TypeKind::Int;
        case TokenKind::KwFloat:  return TypeKind::Float;
        case TokenKind::KwChar:   return TypeKind::Char;
        case TokenKind::KwVoid:   return TypeKind::Void;
        default: throw std::logic_error("Not a type token");
    }
}

static BinaryOp tokenToBinaryOp(TokenKind kind) {
    switch (kind) {
        case TokenKind::Plus:  return BinaryOp::Add;
        case TokenKind::Minus: return BinaryOp::Sub;
        case TokenKind::Star:  return BinaryOp::Mul;
        case TokenKind::Slash: return BinaryOp::Div;
        case TokenKind::Percent: return BinaryOp::Mod;
        case TokenKind::Eq:    return BinaryOp::Eq;
        case TokenKind::Neq:   return BinaryOp::Neq;
        case TokenKind::Lt:    return BinaryOp::Lt;
        case TokenKind::Gt:    return BinaryOp::Gt;
        case TokenKind::Le:    return BinaryOp::Le;
        case TokenKind::Ge:    return BinaryOp::Ge;
        case TokenKind::And:   return BinaryOp::And;
        case TokenKind::Or:    return BinaryOp::Or;
        default: throw std::logic_error("Not a binary operator token");
    }
}

// ---------- Parser ----------
Parser::Parser(const std::vector<Token>& tokens) : tokens(tokens), pos(0) {}

void Parser::error(const std::string& msg) {
    errors.push_back(msg);
}

void Parser::synchronize() {
    while (pos < tokens.size() &&
           tokens[pos].kind != TokenKind::Semicolon &&
           tokens[pos].kind != TokenKind::RBrace &&
           tokens[pos].kind != TokenKind::EndOfFile) {
        pos++;
    }
    if (pos < tokens.size() && tokens[pos].kind == TokenKind::Semicolon)
        pos++; // 跳过分号
}

const Token& Parser::peek() const {
    if (pos >= tokens.size())
        throw std::runtime_error("Unexpected end of file");
    return tokens[pos];
}

Token Parser::advance() {
    if (pos >= tokens.size())
        throw std::runtime_error("Unexpected end of file");
    return tokens[pos++];
}

bool Parser::check(TokenKind kind) const {
    return pos < tokens.size() && tokens[pos].kind == kind;
}

bool Parser::match(TokenKind kind) {
    if (check(kind)) {
        advance();
        return true;
    }
    return false;
}

// ---------- 类型解析 ----------
TypeKind Parser::parseType() {
    if (match(TokenKind::KwInt))   return TypeKind::Int;
    if (match(TokenKind::KwFloat)) return TypeKind::Float;
    if (match(TokenKind::KwChar))  return TypeKind::Char;
    if (match(TokenKind::KwVoid))  return TypeKind::Void;
    throw std::runtime_error("Expected type (int/float/char/void)");
}

// ---------- 函数参数 ----------
// Params → ParamList | ε
// ParamList → Param MoreParam
// MoreParam → , Param MoreParam | ε
std::vector<Param> Parser::parseParams() {
    std::vector<Param> params;
    if (check(TokenKind::RParen)) return params;  // ε

    // ParamList → Param MoreParam
    do {
        TypeKind type = parseType();
        if (!check(TokenKind::Identifier))
            throw std::runtime_error("Expected parameter name");
        std::string name = advance().asString();
        params.push_back({type, name});
    } while (match(TokenKind::Comma));

    return params;
}

// ---------- 顶层解析 ----------
// Program → TopLevelList
// TopLevelList → TopLevel TopLevelList | ε
// TopLevel → Type id TopLevelTail
// TopLevelTail → ( Params ) Block  |  VarInit MoreVarDef ;
std::unique_ptr<Program> Parser::parse() {
    auto prog = std::make_unique<Program>();
    while (!check(TokenKind::EndOfFile)) {
        try {
            parseTopLevel(*prog);
        } catch (const std::runtime_error& e) {
            error(e.what());
            synchronize();
        }
    }
    return prog;
}

void Parser::parseTopLevel(Program& prog) {
    try {
        TypeKind type = parseType();
        if (!check(TokenKind::Identifier)) {
            error("Expected identifier after type");
            synchronize();
            return;
        }
        std::string name = advance().asString();

        if (match(TokenKind::LParen)) {
            auto params = parseParams();
            if (!match(TokenKind::RParen)) {
                error("Expected ')' after parameters");
                synchronize();
                return;
            }
            auto body = parseBlock();
            prog.topLevels.push_back(
                std::make_unique<FuncDecl>(type, name, std::move(params), std::move(body)));
        } else {
            std::unique_ptr<Expr> init = nullptr;
            if (match(TokenKind::Assign))
                init = parseExpression();
            prog.topLevels.push_back(
                std::make_unique<GlobalVarDecl>(type, name, std::move(init)));

            while (match(TokenKind::Comma)) {
                if (!check(TokenKind::Identifier)) {
                    error("Expected variable name after ','");
                    synchronize();
                    return;
                }
                std::string varName = advance().asString();
                std::unique_ptr<Expr> varInit = nullptr;
                if (match(TokenKind::Assign))
                    varInit = parseExpression();
                prog.topLevels.push_back(
                    std::make_unique<GlobalVarDecl>(type, varName, std::move(varInit)));
            }
            if (!match(TokenKind::Semicolon)) {
                error("Expected ';' after declaration");
                synchronize();
                return;
            }
        }
    } catch (const std::runtime_error& e) {
        error(e.what());
        synchronize();
    }
}

// ---------- 语句块 ----------
std::unique_ptr<BlockStmt> Parser::parseBlock() {
    if (!match(TokenKind::LBrace))
        throw std::runtime_error("Expected '{'");
    std::vector<std::unique_ptr<Stmt>> stmts;
    while (!check(TokenKind::RBrace)) {
        stmts.push_back(parseStatement());
    }
    match(TokenKind::RBrace); // consume '}'
    return std::make_unique<BlockStmt>(std::move(stmts));
}

// ---------- 语句分发 ----------
std::unique_ptr<Stmt> Parser::parseStatement() {
    try {
        // 变量声明
        if (check(TokenKind::KwInt) || check(TokenKind::KwFloat) ||
            check(TokenKind::KwChar) || check(TokenKind::KwVoid)) {
            return parseVarDecl();
        }
    // 赋值语句（需要向前看）
    if (check(TokenKind::Identifier)) {
        // 如果下一个 token 是 '='，则一定是赋值语句
        if (pos+1 < tokens.size() && tokens[pos+1].kind == TokenKind::Assign) {
            return parseAssignStmt();
        }
        // 否则作为表达式语句处理（例如函数调用或单独的变量）
        return parseExprStmt();
    }
    // 控制流语句
    if (match(TokenKind::KwIf))
        return parseIfStmt();
    if (match(TokenKind::KwWhile))
        return parseWhileStmt();
    if (match(TokenKind::KwFor))
        return parseForStmt();
    if (match(TokenKind::KwReturn))
        return parseReturnStmt();
    if (match(TokenKind::KwBreak))
        return parseBreakStmt();
    if (match(TokenKind::KwContinue))
        return parseContinueStmt();
    // 表达式语句（包括 putchar/getchar 调用）
    if (check(TokenKind::KwPutchar) || check(TokenKind::KwGetchar) ||
        check(TokenKind::IntLiteral) || check(TokenKind::FloatLiteral) ||
        check(TokenKind::CharLiteral) || check(TokenKind::LParen) ||
        check(TokenKind::Plus) || check(TokenKind::Minus) || check(TokenKind::Not)) {
        return parseExprStmt();
    }
    // 空语句
    if (match(TokenKind::Semicolon))
        return std::make_unique<ExprStmt>(nullptr);
    // 语句块
    if (check(TokenKind::LBrace))
        return parseBlock();

    throw std::runtime_error("Unexpected token in statement");

    } catch (const std::runtime_error& e) {
        error(e.what());
        synchronize();
        return std::make_unique<ExprStmt>(nullptr); // 占位，跳过错误语句
    }
}

// ---------- 变量声明 ----------
// DeclStmt → Type VarDefList ;
// VarDefList → VarDef MoreVarDef
// 单变量返回 VarDeclStmt；多变量用 BlockStmt 包裹多条 VarDeclStmt
std::unique_ptr<Stmt> Parser::parseVarDecl() {
    TypeKind type = parseType();
    if (!check(TokenKind::Identifier))
        throw std::runtime_error("Expected variable name");
    std::string name = advance().asString();

    std::unique_ptr<Expr> init = nullptr;
    if (match(TokenKind::Assign))
        init = parseExpression();

    // 单变量声明
    if (!check(TokenKind::Comma)) {
        if (!match(TokenKind::Semicolon))
            throw std::runtime_error("Expected ';' or ',' after variable declaration");
        return std::make_unique<VarDeclStmt>(type, name, std::move(init));
    }

    // 多变量声明：打包成 BlockStmt
    std::vector<std::unique_ptr<Stmt>> decls;
    decls.push_back(std::make_unique<VarDeclStmt>(type, name, std::move(init)));

    // MoreVarDef → , VarDef MoreVarDef | ε
    while (match(TokenKind::Comma)) {
        if (!check(TokenKind::Identifier))
            throw std::runtime_error("Expected variable name after ','");
        std::string varName = advance().asString();
        std::unique_ptr<Expr> varInit = nullptr;
        if (match(TokenKind::Assign))
            varInit = parseExpression();
        decls.push_back(std::make_unique<VarDeclStmt>(type, varName, std::move(varInit)));
    }

    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' after declaration");
    return std::make_unique<BlockStmt>(std::move(decls));
}

// ---------- 赋值语句 ----------
std::unique_ptr<Stmt> Parser::parseAssignStmt() {
    std::string name = advance().asString(); // 消费 ID
    if (!match(TokenKind::Assign))
        throw std::runtime_error("Expected '=' in assignment");
    auto value = parseExpression();
    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' after assignment");
    // 语法：ExprStmt(AssignExpr)
    return std::make_unique<ExprStmt>(
        std::make_unique<AssignExpr>(name, std::move(value)));
}

// ---------- if 语句 ----------
std::unique_ptr<Stmt> Parser::parseIfStmt() {
    // 'if' 已由 parseStatement 消费
    if (!match(TokenKind::LParen))
        throw std::runtime_error("Expected '(' after if");
    auto cond = parseExpression();
    if (!match(TokenKind::RParen))
        throw std::runtime_error("Expected ')' after condition");
    auto thenBody = parseStatement();
    std::unique_ptr<Stmt> elseBody = nullptr;
    if (match(TokenKind::KwElse)) {
        elseBody = parseStatement();
    }
    return std::make_unique<IfStmt>(std::move(cond), std::move(thenBody),
                                   std::move(elseBody));
}

// ---------- while 语句 ----------
std::unique_ptr<Stmt> Parser::parseWhileStmt() {
    if (!match(TokenKind::LParen))
        throw std::runtime_error("Expected '(' after while");
    auto cond = parseExpression();
    if (!match(TokenKind::RParen))
        throw std::runtime_error("Expected ')' after condition");
    auto body = parseStatement();
    return std::make_unique<WhileStmt>(std::move(cond), std::move(body));
}

// ---------- for 语句 ----------
// ForStmt → for ( ForInit ForCond ForIter ) Stmt
// ForInit → DeclStmt | ExprStmt | ;
std::unique_ptr<Stmt> Parser::parseForStmt() {
    if (!match(TokenKind::LParen))
        throw std::runtime_error("Expected '(' after for");

    auto forNode = std::make_unique<ForStmt>();

    // ForInit
    if (check(TokenKind::KwInt) || check(TokenKind::KwFloat) ||
        check(TokenKind::KwChar) || check(TokenKind::KwVoid)) {
        // 声明初始化：int i = 0
        // parseVarDecl 会消费尾部的 ';'，正好作为 ForInit 的分隔符
        forNode->init.push_back(parseVarDecl());
    } else if (!check(TokenKind::Semicolon)) {
        // 表达式初始化：i = 0
        auto initExpr = parseExpression();
        forNode->init.push_back(std::make_unique<ExprStmt>(std::move(initExpr)));
        if (!match(TokenKind::Semicolon))
            throw std::runtime_error("Expected ';' in for");
    } else {
        // 空初始化：;
        match(TokenKind::Semicolon);
    }

    // ForCond
    if (!check(TokenKind::Semicolon))
        forNode->cond = parseExpression();
    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' in for");

    // ForIter
    if (!check(TokenKind::RParen))
        forNode->iter = parseExpression();
    if (!match(TokenKind::RParen))
        throw std::runtime_error("Expected ')' after for clauses");

    forNode->body = parseStatement();
    return forNode;
}

// ---------- return 语句 ----------
std::unique_ptr<Stmt> Parser::parseReturnStmt() {
    std::unique_ptr<Expr> expr = nullptr;
    if (!check(TokenKind::Semicolon))
        expr = parseExpression();
    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' after return");
    return std::make_unique<ReturnStmt>(std::move(expr));
}

// ---------- break / continue ----------
std::unique_ptr<Stmt> Parser::parseBreakStmt() {
    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' after break");
    return std::make_unique<BreakStmt>();
}

std::unique_ptr<Stmt> Parser::parseContinueStmt() {
    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' after continue");
    return std::make_unique<ContinueStmt>();
}

// ---------- 表达式语句 ----------
std::unique_ptr<Stmt> Parser::parseExprStmt() {
    auto expr = parseExpression();
    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' after expression");
    return std::make_unique<ExprStmt>(std::move(expr));
}

// ========== 表达式解析 ==========

std::unique_ptr<Expr> Parser::parseExpression() {
    // Expr → OrExpr AssignTail
    auto left = parseLogicalOr();
    if (match(TokenKind::Assign)) {
        // AssignTail → = Expr    (右结合)
        auto right = parseExpression();
        if (auto* var = dynamic_cast<Variable*>(left.get())) {
            return std::make_unique<AssignExpr>(var->name, std::move(right));
        }
        throw std::runtime_error("Invalid assignment target");
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseLogicalOr() {
    auto left = parseLogicalAnd();
    while (match(TokenKind::Or)) {
        auto right = parseLogicalAnd();
        left = std::make_unique<BinaryExpr>(BinaryOp::Or, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseLogicalAnd() {
    auto left = parseEquality();
    while (match(TokenKind::And)) {
        auto right = parseEquality();
        left = std::make_unique<BinaryExpr>(BinaryOp::And, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseEquality() {
    auto left = parseRelational();
    while (match(TokenKind::Eq) || match(TokenKind::Neq)) {
        BinaryOp op = (tokens[pos-1].kind == TokenKind::Eq) ? BinaryOp::Eq : BinaryOp::Neq;
        auto right = parseRelational();
        left = std::make_unique<BinaryExpr>(op, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseRelational() {
    auto left = parseAdditive();
    while (match(TokenKind::Lt) || match(TokenKind::Gt) ||
           match(TokenKind::Le) || match(TokenKind::Ge)) {
        BinaryOp op = tokenToBinaryOp(tokens[pos-1].kind);
        auto right = parseAdditive();
        left = std::make_unique<BinaryExpr>(op, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseAdditive() {
    auto left = parseMultiplicative();
    while (match(TokenKind::Plus) || match(TokenKind::Minus)) {
        BinaryOp op = (tokens[pos-1].kind == TokenKind::Plus) ? BinaryOp::Add : BinaryOp::Sub;
        auto right = parseMultiplicative();
        left = std::make_unique<BinaryExpr>(op, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseMultiplicative() {
    auto left = parseUnary();
    while (match(TokenKind::Star) || match(TokenKind::Slash) || match(TokenKind::Percent)) {
        BinaryOp op = tokenToBinaryOp(tokens[pos-1].kind);
        auto right = parseUnary();
        left = std::make_unique<BinaryExpr>(op, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseUnary() {
    if (match(TokenKind::Not)) {
        auto operand = parseUnary();
        return std::make_unique<UnaryExpr>(UnaryOp::Not, std::move(operand));
    }
    if (match(TokenKind::Minus)) {
        auto operand = parseUnary();
        return std::make_unique<UnaryExpr>(UnaryOp::Neg, std::move(operand));
    }
    return parsePrimary();
}

std::unique_ptr<Expr> Parser::parsePrimary() {
    // 整数字面量
    if (match(TokenKind::IntLiteral)) {
        return std::make_unique<IntLiteral>(tokens[pos-1].asInt());
    }
    // 浮点数字面量
    if (match(TokenKind::FloatLiteral)) {
        return std::make_unique<FloatLiteral>(tokens[pos-1].asFloat());
    }
    // 字符字面量
    if (match(TokenKind::CharLiteral)) {
        return std::make_unique<CharLiteral>(tokens[pos-1].asChar());
    }
    // 标识符（变量引用 或 函数调用）
    // PrimaryExpr → id PrimaryTail
    // PrimaryTail → ( Args ) | ε
    if (match(TokenKind::Identifier)) {
        std::string idName = tokens[pos-1].asString();
        if (match(TokenKind::LParen)) {
            // 函数调用: id ( Args )
            std::vector<std::unique_ptr<Expr>> args;
            if (!check(TokenKind::RParen)) {
                args.push_back(parseExpression());
                while (match(TokenKind::Comma))
                    args.push_back(parseExpression());
            }
            if (!match(TokenKind::RParen))
                throw std::runtime_error("Expected ')' after function arguments");
            return std::make_unique<CallExpr>(idName, std::move(args));
        }
        return std::make_unique<Variable>(idName);
    }
    // 括号
    if (match(TokenKind::LParen)) {
        auto expr = parseExpression();
        if (!match(TokenKind::RParen))
            throw std::runtime_error("Expected ')'");
        return expr;
    }
    // putchar 调用
    if (match(TokenKind::KwPutchar)) {
        if (!match(TokenKind::LParen))
            throw std::runtime_error("Expected '(' after putchar");
        auto arg = parseExpression();
        if (!match(TokenKind::RParen))
            throw std::runtime_error("Expected ')' after putchar argument");
        std::vector<std::unique_ptr<Expr>> args;
        args.push_back(std::move(arg));
        return std::make_unique<CallExpr>("putchar", std::move(args));
    }
    // getchar 调用
    if (match(TokenKind::KwGetchar)) {
        if (!match(TokenKind::LParen))
            throw std::runtime_error("Expected '(' after getchar");
        if (!match(TokenKind::RParen))
            throw std::runtime_error("Expected ')' after getchar");
        return std::make_unique<CallExpr>("getchar", std::vector<std::unique_ptr<Expr>>{});
    }
    throw std::runtime_error("Unexpected token in expression");
}
} // taffycc