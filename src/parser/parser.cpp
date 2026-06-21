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
    errors.push_back("[token " + std::to_string(pos) + "] " + msg);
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
    else if (pos < tokens.size() && tokens[pos].kind == TokenKind::RBrace)
        pos++; // 跳过右花括号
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

bool Parser::
check(TokenKind kind) const {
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
    if (match(TokenKind::KwStruct)) {
        // struct TypeName — 消费 struct 关键字和类型名
        if (!check(TokenKind::Identifier))
            throw std::runtime_error("Expected struct name after 'struct'");
        advance(); // 消费结构体名（不存储，由调用方处理）
        return TypeKind::Struct;
    }
    if (match(TokenKind::KwInt))   return TypeKind::Int;
    if (match(TokenKind::KwFloat)) return TypeKind::Float;
    if (match(TokenKind::KwChar))  return TypeKind::Char;
    if (match(TokenKind::KwVoid))  return TypeKind::Void;
    throw std::runtime_error("Expected type (int/float/char/void/struct)");
}

// 解析 struct 类型名，返回结构体名（用于变量声明）
std::string Parser::parseStructType() {
    if (!match(TokenKind::KwStruct))
        throw std::runtime_error("Expected 'struct'");
    if (!check(TokenKind::Identifier))
        throw std::runtime_error("Expected struct name after 'struct'");
    return advance().asString();
}

// 解析 struct 定义: struct id { fields... } ;
std::unique_ptr<StructDecl> Parser::parseStructDef() {
    // 'struct' 已被消费，当前在结构名
    if (!check(TokenKind::Identifier))
        throw std::runtime_error("Expected struct name");
    std::string name = advance().asString();

    if (!match(TokenKind::LBrace))
        throw std::runtime_error("Expected '{' after struct name");

    StructInfo info;
    info.name = name;
    int offset = 0;

    while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
        StructField field;
        if (check(TokenKind::KwStruct)) {
            field.type = TypeKind::Struct;
            field.structName = parseStructType();
        } else {
            field.type = parseType();  // 字段类型（可能是 struct）
        }

        // 处理指针: Type *name
        bool isPointer = false;
        if (match(TokenKind::Star)) {
            isPointer = true;
        }

        if (!check(TokenKind::Identifier))
            throw std::runtime_error("Expected field name");
        field.name = advance().asString();

        // 处理数组: name[size]
        field.arraySize = 0;
        if (match(TokenKind::LBracket)) {
            if (!check(TokenKind::IntLiteral))   // 只支持整数字面量
                throw std::runtime_error("Expected array size");
            field.arraySize = advance().asInt();
            if (!match(TokenKind::RBracket))
                throw std::runtime_error("Expected ']'");
        }

        if (!match(TokenKind::Semicolon))
            throw std::runtime_error("Expected ';' after field");

        // 计算字段大小和偏移
        int fieldSize = 4;  // 默认 int/float 大小
        if (isPointer) fieldSize = 8;  // x86-64 指针
        if (field.arraySize > 0) fieldSize *= field.arraySize;
        if (field.type == TypeKind::Char && !isPointer && field.arraySize == 0) fieldSize = 1;

        field.offset = offset;
        offset += fieldSize;
        info.fields.push_back(field);
    }

    info.totalSize = offset;
    structDefs[name] = info;

    auto decl = std::make_unique<StructDecl>(name, std::move(info.fields));

    if (!match(TokenKind::RBrace))
        throw std::runtime_error("Expected '}' at end of struct");
    if (!match(TokenKind::Semicolon))
        throw std::runtime_error("Expected ';' after struct definition");

    return decl;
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
        // 结构体定义: struct id { ... } ;
        if (check(TokenKind::KwStruct)) {
            // 向前看：struct id { 是定义，struct id id 是变量声明
            if (pos + 2 < tokens.size() && tokens[pos+2].kind == TokenKind::LBrace) {
                advance(); // 消费 struct
                prog.topLevels.push_back(parseStructDef());
                return;
            }
        }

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
            std::string structName;
            if (type == TypeKind::Struct) {
                structName = name;
                if (!check(TokenKind::Identifier)) {
                    error("Expected variable name after struct type");
                    synchronize();
                    return;
                }
                name = advance().asString();
            }

            std::unique_ptr<Expr> init = nullptr;
            if (match(TokenKind::Assign))
                init = parseExpression();
            prog.topLevels.push_back(
                std::make_unique<GlobalVarDecl>(type, name, std::move(init), structName));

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
                    std::make_unique<GlobalVarDecl>(type, varName, std::move(varInit), structName));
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
        // 变量声明（包括 struct 变量声明）
        if (check(TokenKind::KwInt) || check(TokenKind::KwFloat) ||
            check(TokenKind::KwChar) || check(TokenKind::KwVoid) ||
            check(TokenKind::KwStruct)) {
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
    TypeKind type;
    std::string structName;
    if (check(TokenKind::KwStruct)) {
        type = TypeKind::Struct;
        structName = parseStructType();
    } else {
        type = parseType();
    }
    if (!check(TokenKind::Identifier))
        throw std::runtime_error("Expected variable name");
    std::string name = advance().asString();

    std::unique_ptr<Expr> init = nullptr;
    if (match(TokenKind::Assign)) {
        if (check(TokenKind::LBrace))
            init = parseInitList();
        else
            init = parseExpression();
    }

    // 单变量声明
    if (!check(TokenKind::Comma)) {
        if (!match(TokenKind::Semicolon))
            throw std::runtime_error("Expected ';' or ',' after variable declaration");
        return std::make_unique<VarDeclStmt>(type, name, std::move(init), structName);
    }

    // 多变量声明：打包成 BlockStmt
    std::vector<std::unique_ptr<Stmt>> decls;
    decls.push_back(std::make_unique<VarDeclStmt>(type, name, std::move(init), structName));

    // MoreVarDef → , VarDef MoreVarDef | ε
    while (match(TokenKind::Comma)) {
        if (!check(TokenKind::Identifier))
            throw std::runtime_error("Expected variable name after ','");
        std::string varName = advance().asString();
        std::unique_ptr<Expr> varInit = nullptr;
        if (match(TokenKind::Assign)) {
            if (check(TokenKind::LBrace))
                varInit = parseInitList();
            else
                varInit = parseExpression();
        }
        decls.push_back(std::make_unique<VarDeclStmt>(type, varName, std::move(varInit), structName));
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
        check(TokenKind::KwChar) || check(TokenKind::KwVoid) ||
        check(TokenKind::KwStruct)) {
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
    // 字符串字面量
    if (match(TokenKind::StringLiteral)) {
        return std::make_unique<StringLiteral>(tokens[pos-1].asString());
    }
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
    // 初始化列表
    if (check(TokenKind::LBrace)) {
        return parseInitList();
    }
    // 标识符（变量引用 或 函数调用）
    // PrimaryExpr → id PrimaryTail
    // PrimaryTail → ( Args ) | ε
    if (match(TokenKind::Identifier)) {
        std::string idName = tokens[pos-1].asString();
        auto base = std::make_unique<Variable>(idName);
        return parsePostfix(std::move(base));
    }
    // 括号
    if (match(TokenKind::LParen)) {
        auto expr = parseExpression();
        if (!match(TokenKind::RParen))
            throw std::runtime_error("Expected ')'");
        return parsePostfix(std::move(expr));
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

// 后缀运算符: [expr], .id, (args), ++
std::unique_ptr<Expr> Parser::parsePostfix(std::unique_ptr<Expr> base) {
    while (true) {
        if (match(TokenKind::LBracket)) {
            // 数组下标: base[expr]
            auto index = parseExpression();
            if (!match(TokenKind::RBracket))
                throw std::runtime_error("Expected ']'");
            base = std::make_unique<SubscriptExpr>(std::move(base), std::move(index));
        } else if (match(TokenKind::Dot)) {
            // 成员访问: base.id
            if (!check(TokenKind::Identifier))
                throw std::runtime_error("Expected member name after '.'");
            std::string member = advance().asString();
            base = std::make_unique<MemberExpr>(std::move(base), std::move(member));
        } else if (match(TokenKind::LParen)) {
            // 函数调用: base(args)
            std::vector<std::unique_ptr<Expr>> args;
            if (!check(TokenKind::RParen)) {
                args.push_back(parseExpression());
                while (match(TokenKind::Comma))
                    args.push_back(parseExpression());
            }
            if (!match(TokenKind::RParen))
                throw std::runtime_error("Expected ')' after function arguments");
            // base 必须是 Variable
            if (auto* var = dynamic_cast<Variable*>(base.get())) {
                return std::make_unique<CallExpr>(var->name, std::move(args));
            }
            throw std::runtime_error("Invalid function call target");
        } else if (check(TokenKind::Plus) && pos + 1 < tokens.size()
                   && tokens[pos + 1].kind == TokenKind::Plus) {
            // i++ → i = i + 1 (后缀自增)
            advance(); // 消费第一个 +
            advance(); // 消费第二个 +
            if (auto* var = dynamic_cast<Variable*>(base.get())) {
                auto addExpr = std::make_unique<BinaryExpr>(BinaryOp::Add,
                    std::make_unique<Variable>(var->name),
                    std::make_unique<IntLiteral>(1));
                base = std::make_unique<AssignExpr>(var->name, std::move(addExpr));
            } else {
                throw std::runtime_error("Invalid ++ target");
            }
        } else {
            break;
        }
    }
    return base;
}

// 初始化列表: { expr, expr, ... }
std::unique_ptr<Expr> Parser::parseInitList() {
    if (!match(TokenKind::LBrace))
        throw std::runtime_error("Expected '{'");
    std::vector<std::unique_ptr<Expr>> values;
    if (!check(TokenKind::RBrace)) {
        if (check(TokenKind::LBrace))
            values.push_back(parseInitList());
        else if (check(TokenKind::StringLiteral))
            values.push_back(std::make_unique<StringLiteral>(advance().asString()));
        else
            values.push_back(parseExpression());
        while (match(TokenKind::Comma)) {
            if (check(TokenKind::RBrace)) break;  // 允许尾随逗号
            if (check(TokenKind::LBrace))
                values.push_back(parseInitList());
            else if (check(TokenKind::StringLiteral))
                values.push_back(std::make_unique<StringLiteral>(advance().asString()));
            else
                values.push_back(parseExpression());
        }
    }
    if (!match(TokenKind::RBrace))
        throw std::runtime_error("Expected '}'");
    return std::make_unique<InitListExpr>(std::move(values));
}
} // taffycc