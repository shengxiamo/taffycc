//
// Created by yagami_light on 26-5-30.
//
// 语法分析器测试 — 覆盖 C98 子集尽可能多的文法结构
//

#include <gtest/gtest.h>
#include <taffycc/lexer.h>
#include <taffycc/parser.h>
#include <sstream>

using namespace taffycc;

// ============================================================
// 辅助函数
// ============================================================

/// 源码 → Token → AST
static std::unique_ptr<Program> parseSource(const std::string& source) {
    Lexer lexer;
    lexer.setSource(source);
    lexer.tokenize();
    Parser parser(lexer.getTokens());
    return parser.parse();
}

/// 解析源码并在有语法错误时抛出异常（用于错误处理测试）
static std::unique_ptr<Program> parseSourceExpectError(const std::string& source) {
    Lexer lexer;
    lexer.setSource(source);
    lexer.tokenize();
    Parser parser(lexer.getTokens());
    auto prog = parser.parse();
    if (parser.hasErrors())
        throw std::runtime_error(parser.getErrors()[0]);
    return prog;
}

/// 取出 Program 中唯一的 FuncDecl
static FuncDecl& getFunc(Program& p) {
    EXPECT_EQ(p.topLevels.size(), 1);
    auto* f = dynamic_cast<FuncDecl*>(p.topLevels[0].get());
    EXPECT_NE(f, nullptr);
    return *f;
}

/// 取出 BlockStmt 中第 i 条语句
static Stmt& getStmt(BlockStmt& b, size_t i) {
    EXPECT_LT(i, b.stmts.size());
    return *b.stmts[i];
}

/// 类型转换快捷
template<typename T>
static T& as(Stmt& s) { return dynamic_cast<T&>(s); }

template<typename T>
static T& as(Expr& e) { return dynamic_cast<T&>(e); }

// ============================================================
// 1. 最小程序
// ============================================================

TEST(ParserTest, MinimalProgram) {
    auto p = parseSource("int main() { return 0; }");
    auto& f = getFunc(*p);
    EXPECT_EQ(f.returnType, TypeKind::Int);
    EXPECT_EQ(f.name, "main");
    EXPECT_EQ(f.params.size(), 0);
    ASSERT_EQ(f.body->stmts.size(), 1);
    auto& ret = as<ReturnStmt>(*f.body->stmts[0]);
    EXPECT_EQ(as<IntLiteral>(*ret.expr).val, 0);
}

// ============================================================
// 2. 变量声明 — 各种类型和初始化
// ============================================================

TEST(ParserTest, VarDeclIntNoInit) {
    auto p = parseSource("int main() { int a; return 0; }");
    auto& b = *getFunc(*p).body;
    auto& v = as<VarDeclStmt>(getStmt(b, 0));
    EXPECT_EQ(v.type, TypeKind::Int);
    EXPECT_EQ(v.name, "a");
    EXPECT_EQ(v.init, nullptr);
}

TEST(ParserTest, VarDeclIntWithInit) {
    auto p = parseSource("int main() { int a = 42; return 0; }");
    auto& v = as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(v.type, TypeKind::Int);
    EXPECT_EQ(v.name, "a");
    EXPECT_EQ(as<IntLiteral>(*v.init).val, 42);
}

TEST(ParserTest, VarDeclFloat) {
    auto p = parseSource("int main() { float x = 3.14; return 0; }");
    auto& v = as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(v.type, TypeKind::Float);
    EXPECT_EQ(v.name, "x");
    EXPECT_FLOAT_EQ(as<FloatLiteral>(*v.init).val, 3.14f);
}

TEST(ParserTest, VarDeclChar) {
    auto p = parseSource("int main() { char c = 'A'; return 0; }");
    auto& v = as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(v.type, TypeKind::Char);
    EXPECT_EQ(v.name, "c");
    EXPECT_EQ(as<CharLiteral>(*v.init).val, 'A');
}

TEST(ParserTest, VarDeclInitWithExpression) {
    auto p = parseSource("int main() { int sum = 1 + 2 * 3; return 0; }");
    auto& v = as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(v.name, "sum");
    auto& bin = as<BinaryExpr>(*v.init);
    EXPECT_EQ(bin.op, BinaryOp::Add);
    EXPECT_EQ(as<IntLiteral>(*bin.left).val, 1);
    auto& mul = as<BinaryExpr>(*bin.right);
    EXPECT_EQ(mul.op, BinaryOp::Mul);
}

// ============================================================
// 3. 赋值语句
// ============================================================

TEST(ParserTest, AssignSimple) {
    auto p = parseSource("int main() { a = 5; return 0; }");
    auto& es = as<ExprStmt>(getStmt(*getFunc(*p).body, 0));
    auto& assign = as<AssignExpr>(*es.expr);
    EXPECT_EQ(assign.name, "a");
    EXPECT_EQ(as<IntLiteral>(*assign.value).val, 5);
}

TEST(ParserTest, AssignWithComplexRHS) {
    auto p = parseSource("int main() { x = a + b * c; return 0; }");
    auto& assign = as<AssignExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(assign.name, "x");
    auto& bin = as<BinaryExpr>(*assign.value);
    EXPECT_EQ(bin.op, BinaryOp::Add);
}

// ============================================================
// 4. 字面量类型
// ============================================================

TEST(ParserTest, LiteralInt) {
    auto p = parseSource("int main() { return 2147483647; }");
    EXPECT_EQ(as<IntLiteral>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr).val, 2147483647);
}

TEST(ParserTest, LiteralFloat) {
    auto p = parseSource("int main() { float x = 0.001; return 0; }");
    EXPECT_FLOAT_EQ(as<FloatLiteral>(*as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0)).init).val, 0.001f);
}

TEST(ParserTest, LiteralCharEscape) {
    auto p = parseSource("int main() { char c = '\\n'; return 0; }");
    EXPECT_EQ(as<CharLiteral>(*as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0)).init).val, '\n');
}

// ============================================================
// 5. 二元运算符 — 覆盖全部 14 种
// ============================================================

TEST(ParserTest, BinaryAddSub) {
    auto p = parseSource("int main() { return 1 + 2 - 3; }");
    auto& bin = as<BinaryExpr>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(bin.op, BinaryOp::Sub); // 左结合: (1+2)-3
    EXPECT_EQ(as<BinaryExpr>(*bin.left).op, BinaryOp::Add);
    EXPECT_EQ(as<IntLiteral>(*as<BinaryExpr>(*bin.left).left).val, 1);
    EXPECT_EQ(as<IntLiteral>(*as<BinaryExpr>(*bin.left).right).val, 2);
    EXPECT_EQ(as<IntLiteral>(*bin.right).val, 3);
}

TEST(ParserTest, BinaryMulDivMod) {
    auto p = parseSource("int main() { return 10 * 5 / 2 % 3; }");
    auto& bin = as<BinaryExpr>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(bin.op, BinaryOp::Mod);
}

TEST(ParserTest, BinaryRelationalAll) {
    // < > <= >=
    auto p = parseSource("int main() { if (a < b) return 1; return 0; }");
    auto& cond = as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond;
    EXPECT_EQ(as<BinaryExpr>(*cond).op, BinaryOp::Lt);

    p = parseSource("int main() { if (a > b) return 1; return 0; }");
    EXPECT_EQ(as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond).op, BinaryOp::Gt);

    p = parseSource("int main() { if (a <= b) return 1; return 0; }");
    EXPECT_EQ(as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond).op, BinaryOp::Le);

    p = parseSource("int main() { if (a >= b) return 1; return 0; }");
    EXPECT_EQ(as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond).op, BinaryOp::Ge);
}

TEST(ParserTest, BinaryEquality) {
    auto p = parseSource("int main() { if (a == b) return 1; return 0; }");
    EXPECT_EQ(as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond).op, BinaryOp::Eq);

    p = parseSource("int main() { if (a != b) return 1; return 0; }");
    EXPECT_EQ(as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond).op, BinaryOp::Neq);
}

TEST(ParserTest, BinaryLogical) {
    auto p = parseSource("int main() { if (a && b) return 1; return 0; }");
    EXPECT_EQ(as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond).op, BinaryOp::And);

    p = parseSource("int main() { if (a || b) return 1; return 0; }");
    EXPECT_EQ(as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond).op, BinaryOp::Or);
}

// ============================================================
// 6. 运算符优先级
// ============================================================

TEST(ParserTest, PrecedenceMulOverAdd) {
    // 1 + 2 * 3  →  1 + (2 * 3)
    auto p = parseSource("int main() { return 1 + 2 * 3; }");
    auto& bin = as<BinaryExpr>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(bin.op, BinaryOp::Add);
    EXPECT_EQ(as<IntLiteral>(*bin.left).val, 1);
    EXPECT_EQ(as<BinaryExpr>(*bin.right).op, BinaryOp::Mul);
}

TEST(ParserTest, PrecedenceParenOverrides) {
    // (1 + 2) * 3
    auto p = parseSource("int main() { return (1 + 2) * 3; }");
    auto& bin = as<BinaryExpr>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(bin.op, BinaryOp::Mul);
    auto& inner = as<BinaryExpr>(*bin.left);
    EXPECT_EQ(inner.op, BinaryOp::Add);
}

TEST(ParserTest, PrecedenceRelOverLogical) {
    // a < b && c > d  →  (a < b) && (c > d)
    auto p = parseSource("int main() { if (a < b && c > d) return 1; return 0; }");
    auto& bin = as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond);
    EXPECT_EQ(bin.op, BinaryOp::And);
    EXPECT_EQ(as<BinaryExpr>(*bin.left).op, BinaryOp::Lt);
    EXPECT_EQ(as<BinaryExpr>(*bin.right).op, BinaryOp::Gt);
}

TEST(ParserTest, PrecedenceFullChain) {
    // a + b * c < d && e == f || g != h
    auto p = parseSource("int main() { if (a + b * c < d && e == f || g != h) return 1; return 0; }");
    auto& bin = as<BinaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond);
    EXPECT_EQ(bin.op, BinaryOp::Or); // 最外层: ||
}

// ============================================================
// 7. 一元运算符
// ============================================================

TEST(ParserTest, UnaryNot) {
    auto p = parseSource("int main() { if (!flag) return 1; return 0; }");
    auto& u = as<UnaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond);
    EXPECT_EQ(u.op, UnaryOp::Not);
    EXPECT_EQ(as<Variable>(*u.operand).name, "flag");
}

TEST(ParserTest, UnaryNeg) {
    auto p = parseSource("int main() { return -x; }");
    auto& u = as<UnaryExpr>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(u.op, UnaryOp::Neg);
    EXPECT_EQ(as<Variable>(*u.operand).name, "x");
}

TEST(ParserTest, UnaryNegLiteral) {
    auto p = parseSource("int main() { return -42; }");
    auto& u = as<UnaryExpr>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(u.op, UnaryOp::Neg);
    EXPECT_EQ(as<IntLiteral>(*u.operand).val, 42);
}

TEST(ParserTest, UnaryDoubleNot) {
    auto p = parseSource("int main() { if (!!x) return 1; return 0; }");
    auto& u1 = as<UnaryExpr>(*as<IfStmt>(getStmt(*getFunc(*p).body, 0)).cond);
    EXPECT_EQ(u1.op, UnaryOp::Not);
    auto& u2 = as<UnaryExpr>(*u1.operand);
    EXPECT_EQ(u2.op, UnaryOp::Not);
    EXPECT_EQ(as<Variable>(*u2.operand).name, "x");
}

TEST(ParserTest, UnaryChainedNeg) {
    // --a  →  -(-a)
    auto p = parseSource("int main() { return --a; }");
    auto& u1 = as<UnaryExpr>(*as<ReturnStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(u1.op, UnaryOp::Neg);
    auto& u2 = as<UnaryExpr>(*u1.operand);
    EXPECT_EQ(u2.op, UnaryOp::Neg);
    EXPECT_EQ(as<Variable>(*u2.operand).name, "a");
}

// ============================================================
// 8. if-else 语句
// ============================================================

TEST(ParserTest, IfWithoutElse) {
    auto p = parseSource("int main() { if (x) return 1; return 0; }");
    auto& stmt = as<IfStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(as<Variable>(*stmt.cond).name, "x");
    EXPECT_NE(stmt.thenBody, nullptr);
    EXPECT_EQ(stmt.elseBody, nullptr);
}

TEST(ParserTest, IfWithElse) {
    auto p = parseSource("int main() { if (x) return 1; else return 0; }");
    auto& stmt = as<IfStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_NE(stmt.thenBody, nullptr);
    EXPECT_NE(stmt.elseBody, nullptr);
}

TEST(ParserTest, IfNested) {
    auto p = parseSource("int main() { if (a) if (b) return 1; else return 2; return 0; }");
    auto& outer = as<IfStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(outer.elseBody, nullptr); // else 绑定到内层 if
    auto& inner = as<IfStmt>(*outer.thenBody);
    EXPECT_NE(inner.elseBody, nullptr);
}

TEST(ParserTest, IfElseChain) {
    auto p = parseSource("int main() { if (a) return 1; else if (b) return 2; else return 3; }");
    auto& outer = as<IfStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_NE(outer.elseBody, nullptr);
    auto& inner = as<IfStmt>(*outer.elseBody);
    EXPECT_NE(inner.elseBody, nullptr);
}

// ============================================================
// 9. while 循环
// ============================================================

TEST(ParserTest, WhileSimple) {
    auto p = parseSource("int main() { while (1) return 0; }");
    auto& w = as<WhileStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(as<IntLiteral>(*w.cond).val, 1);
    EXPECT_NE(w.body, nullptr);
}

TEST(ParserTest, WhileWithBlock) {
    auto p = parseSource("int main() { while (i < 10) { i = i + 1; } return 0; }");
    auto& w = as<WhileStmt>(getStmt(*getFunc(*p).body, 0));
    auto& cond = as<BinaryExpr>(*w.cond);
    EXPECT_EQ(cond.op, BinaryOp::Lt);
    EXPECT_EQ(as<BlockStmt>(*w.body).stmts.size(), 1);
}

// ============================================================
// 10. for 循环
// ============================================================

TEST(ParserTest, ForFull) {
    auto p = parseSource("int main() { for (i = 0; i < 10; i = i + 1) { } return 0; }");
    auto& f = as<ForStmt>(getStmt(*getFunc(*p).body, 0));
    ASSERT_EQ(f.init.size(), 1);
    EXPECT_NE(f.cond, nullptr);
    EXPECT_NE(f.iter, nullptr);
    EXPECT_EQ(as<BlockStmt>(*f.body).stmts.size(), 0);
}

TEST(ParserTest, ForEmptyInit) {
    auto p = parseSource("int main() { for ( ; i < 10; i = i + 1) { } return 0; }");
    auto& f = as<ForStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(f.init.size(), 0);
    EXPECT_NE(f.cond, nullptr);
    EXPECT_NE(f.iter, nullptr);
}

TEST(ParserTest, ForEmptyCond) {
    auto p = parseSource("int main() { for (i = 0; ; i = i + 1) break; return 0; }");
    auto& f = as<ForStmt>(getStmt(*getFunc(*p).body, 0));
    ASSERT_EQ(f.init.size(), 1);
    EXPECT_EQ(f.cond, nullptr);
    EXPECT_NE(f.iter, nullptr);
}

TEST(ParserTest, ForEmptyIter) {
    auto p = parseSource("int main() { for (i = 0; i < 10; ) { i = i + 1; } return 0; }");
    auto& f = as<ForStmt>(getStmt(*getFunc(*p).body, 0));
    ASSERT_EQ(f.init.size(), 1);
    EXPECT_NE(f.cond, nullptr);
    EXPECT_EQ(f.iter, nullptr);
}

TEST(ParserTest, ForAllEmpty) {
    auto p = parseSource("int main() { for ( ; ; ) break; return 0; }");
    auto& f = as<ForStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(f.init.size(), 0);
    EXPECT_EQ(f.cond, nullptr);
    EXPECT_EQ(f.iter, nullptr);
    EXPECT_NE(f.body, nullptr);
}

TEST(ParserTest, ForExpressionInit) {
    auto p = parseSource("int main() { for (i = 0; i < 5; i = i + 1) return 0; }");
    auto& f = as<ForStmt>(getStmt(*getFunc(*p).body, 0));
    ASSERT_EQ(f.init.size(), 1);
    auto& initExpr = as<ExprStmt>(*f.init[0]);
    auto& assign = as<AssignExpr>(*initExpr.expr);
    EXPECT_EQ(assign.name, "i");
}

// ============================================================
// 11. return 语句
// ============================================================

TEST(ParserTest, ReturnVoid) {
    auto p = parseSource("int main() { return; }");
    auto& r = as<ReturnStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(r.expr, nullptr);
}

TEST(ParserTest, ReturnExpr) {
    auto p = parseSource("int main() { return x + 1; }");
    auto& r = as<ReturnStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_NE(r.expr, nullptr);
    EXPECT_EQ(as<BinaryExpr>(*r.expr).op, BinaryOp::Add);
}

// ============================================================
// 12. break / continue
// ============================================================

TEST(ParserTest, BreakInLoop) {
    auto p = parseSource("int main() { while (1) break; return 0; }");
    auto& w = as<WhileStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_NO_THROW(as<BreakStmt>(*w.body));
}

TEST(ParserTest, ContinueInLoop) {
    auto p = parseSource("int main() { while (1) continue; return 0; }");
    auto& w = as<WhileStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_NO_THROW(as<ContinueStmt>(*w.body));
}

TEST(ParserTest, BreakInFor) {
    auto p = parseSource("int main() { for (;;) break; return 0; }");
    EXPECT_NO_THROW(as<BreakStmt>(*as<ForStmt>(getStmt(*getFunc(*p).body, 0)).body));
}

// ============================================================
// 13. 嵌套语句块
// ============================================================

TEST(ParserTest, NestedBlock) {
    auto p = parseSource("int main() { { int a = 1; } return 0; }");
    auto& block = as<BlockStmt>(getStmt(*getFunc(*p).body, 0));
    ASSERT_EQ(block.stmts.size(), 1);
    EXPECT_NO_THROW(as<VarDeclStmt>(*block.stmts[0]));
}

TEST(ParserTest, DeeplyNested) {
    auto p = parseSource("int main() { {{{ return 0; }}} }");
    auto& b1 = as<BlockStmt>(getStmt(*getFunc(*p).body, 0));
    auto& b2 = as<BlockStmt>(*b1.stmts[0]);
    auto& b3 = as<BlockStmt>(*b2.stmts[0]);
    EXPECT_NO_THROW(as<ReturnStmt>(*b3.stmts[0]));
}

// ============================================================
// 14. putchar / getchar 内建函数
// ============================================================

TEST(ParserTest, PutcharLiteral) {
    auto p = parseSource("int main() { putchar('A'); return 0; }");
    auto& es = as<ExprStmt>(getStmt(*getFunc(*p).body, 0));
    auto& call = as<CallExpr>(*es.expr);
    EXPECT_EQ(call.callee, "putchar");
    ASSERT_EQ(call.args.size(), 1);
    EXPECT_EQ(as<CharLiteral>(*call.args[0]).val, 'A');
}

TEST(ParserTest, PutcharExpression) {
    auto p = parseSource("int main() { putchar(x + 1); return 0; }");
    auto& call = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(call.callee, "putchar");
    EXPECT_EQ(as<BinaryExpr>(*call.args[0]).op, BinaryOp::Add);
}

TEST(ParserTest, GetcharSimple) {
    auto p = parseSource("int main() { getchar(); return 0; }");
    auto& call = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(call.callee, "getchar");
    EXPECT_EQ(call.args.size(), 0);
}

TEST(ParserTest, GetcharInAssignment) {
    auto p = parseSource("int main() { c = getchar(); return 0; }");
    auto& assign = as<AssignExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(assign.name, "c");
    EXPECT_EQ(as<CallExpr>(*assign.value).callee, "getchar");
}

TEST(ParserTest, PutcharGetcharNested) {
    auto p = parseSource("int main() { putchar(getchar()); return 0; }");
    auto& outer = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(outer.callee, "putchar");
    ASSERT_EQ(outer.args.size(), 1);
    EXPECT_EQ(as<CallExpr>(*outer.args[0]).callee, "getchar");
}

// ============================================================
// 15. 复杂程序 — 组合多种结构
// ============================================================

TEST(ParserTest, ComplexIfElseWhile) {
    std::string code = R"(
int main() {
    int x = 10;
    if (x > 5) {
        while (x > 0) {
            x = x - 1;
        }
    } else {
        x = 0;
    }
    return x;
}
)";
    auto prog = parseSource(code);
    auto& b = *getFunc(*prog).body;
    ASSERT_EQ(b.stmts.size(), 3);
    EXPECT_NO_THROW(as<VarDeclStmt>(getStmt(b, 0)));
    auto& ifStmt = as<IfStmt>(getStmt(b, 1));
    EXPECT_NE(ifStmt.elseBody, nullptr);
    // thenBody 是 BlockStmt { while... }
    auto& thenBlock = as<BlockStmt>(*ifStmt.thenBody);
    EXPECT_NO_THROW(as<WhileStmt>(*thenBlock.stmts[0]));
    EXPECT_NO_THROW(as<ReturnStmt>(getStmt(b, 2)));
}

TEST(ParserTest, ComplexForWithBreakContinue) {
    std::string code = R"(
int main() {
    int sum = 0;
    for (i = 0; i < 100; i = i + 1) {
        if (i == 50) continue;
        if (i == 80) break;
        sum = sum + i;
    }
    return sum;
}
)";
    auto prog2 = parseSource(code);
    auto& b2 = *getFunc(*prog2).body;
    ASSERT_EQ(b2.stmts.size(), 3);
    auto& forStmt = as<ForStmt>(getStmt(b2, 1));
    auto& forBody = as<BlockStmt>(*forStmt.body);
    ASSERT_EQ(forBody.stmts.size(), 3);
    EXPECT_NO_THROW(as<IfStmt>(*forBody.stmts[0]));
    EXPECT_NO_THROW(as<IfStmt>(*forBody.stmts[1]));
}

TEST(ParserTest, ComplexMultiVarDecl) {
    std::string code = R"(
int main() {
    int a = 10;
    float b = 3.14;
    char c = 'Z';
    int d = a + 1;
    return d;
}
)";
    auto prog3 = parseSource(code);
    auto& b3 = *getFunc(*prog3).body;
    ASSERT_EQ(b3.stmts.size(), 5);
    EXPECT_EQ(as<VarDeclStmt>(getStmt(b3, 0)).type, TypeKind::Int);
    EXPECT_EQ(as<VarDeclStmt>(getStmt(b3, 1)).type, TypeKind::Float);
    EXPECT_EQ(as<VarDeclStmt>(getStmt(b3, 2)).type, TypeKind::Char);
    EXPECT_EQ(as<VarDeclStmt>(getStmt(b3, 3)).type, TypeKind::Int);
}

TEST(ParserTest, ComplexNestedIfForWhile) {
    std::string code = R"(
int main() {
    for (i = 0; i < 10; i = i + 1) {
        if (i % 2 == 0) {
            while (j < i) {
                j = j + 1;
            }
        }
    }
    return 0;
}
)";
    auto prog4 = parseSource(code);
    auto& f = as<ForStmt>(getStmt(*getFunc(*prog4).body, 0));
    auto& forBody = as<BlockStmt>(*f.body);
    auto& ifStmt2 = as<IfStmt>(*forBody.stmts[0]);
    // if-body 是 BlockStmt { while... }
    auto& thenBlock2 = as<BlockStmt>(*ifStmt2.thenBody);
    auto& whileStmt = as<WhileStmt>(*thenBlock2.stmts[0]);
    EXPECT_NE(whileStmt.cond, nullptr);
}

// ============================================================
// 16. 表达式语句 — 单独的变量和字面量
// ============================================================

TEST(ParserTest, ExprStmtVariable) {
    auto p = parseSource("int main() { x; return 0; }");
    auto& es = as<ExprStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(as<Variable>(*es.expr).name, "x");
}

TEST(ParserTest, ExprStmtLiteral) {
    auto p = parseSource("int main() { 42; return 0; }");
    auto& es = as<ExprStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(as<IntLiteral>(*es.expr).val, 42);
}

// ============================================================
// 17. 空语句
// ============================================================

TEST(ParserTest, EmptyStatementInBlock) {
    auto p = parseSource("int main() { ; return 0; }");
    auto& es = as<ExprStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(es.expr, nullptr);
}

// ============================================================
// 18. 边界情况
// ============================================================

TEST(ParserTest, EmptyBlock) {
    auto p = parseSource("int main() { }");
    EXPECT_EQ(getFunc(*p).body->stmts.size(), 0);
}

TEST(ParserTest, LargeLiteralValues) {
    auto p = parseSource("int main() { int a = 2147483647; return a; }");
    auto& v = as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(as<IntLiteral>(*v.init).val, 2147483647);
}

TEST(ParserTest, CharEscapeTab) {
    auto p = parseSource("int main() { char c = '\\t'; return 0; }");
    EXPECT_EQ(as<CharLiteral>(*as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0)).init).val, '\t');
}

TEST(ParserTest, CharEscapeBackslash) {
    auto p = parseSource("int main() { char c = '\\\\'; return 0; }");
    EXPECT_EQ(as<CharLiteral>(*as<VarDeclStmt>(getStmt(*getFunc(*p).body, 0)).init).val, '\\');
}

TEST(ParserTest, ForWithComplexCondition) {
    auto p = parseSource("int main() { for (i = 0; i < 10 && j > 0; i = i + 1) { } return 0; }");
    auto& f = as<ForStmt>(getStmt(*getFunc(*p).body, 0));
    EXPECT_EQ(as<BinaryExpr>(*f.cond).op, BinaryOp::And);
}

// ============================================================
// 19. 错误处理 — 语法错误应抛出异常
// ============================================================

TEST(ParserTest, ErrorMissingReturnType) {
    EXPECT_THROW(parseSourceExpectError("main() { return 0; }"), std::runtime_error);
}

TEST(ParserTest, ErrorMissingSemicolon) {
    EXPECT_THROW(parseSourceExpectError("int main() { int a return 0; }"), std::runtime_error);
}

TEST(ParserTest, ErrorUnmatchedParen) {
    EXPECT_THROW(parseSourceExpectError("int main() { return (1 + 2; }"), std::runtime_error);
}

TEST(ParserTest, ErrorMissingRParenIf) {
    EXPECT_THROW(parseSourceExpectError("int main() { if (a return 0; }"), std::runtime_error);
}

// ============================================================
// 20. 多变量声明 (Multi-VarDecl)
// ============================================================

TEST(ParserTest, MultiVarDeclGlobal) {
    auto prog = parseSource("int a, b = 5, c;");
    ASSERT_EQ(prog->topLevels.size(), 3);
    auto& g1 = dynamic_cast<GlobalVarDecl&>(*prog->topLevels[0]);
    EXPECT_EQ(g1.name, "a");
    EXPECT_EQ(g1.init, nullptr);
    auto& g2 = dynamic_cast<GlobalVarDecl&>(*prog->topLevels[1]);
    EXPECT_EQ(g2.name, "b");
    EXPECT_EQ(as<IntLiteral>(*g2.init).val, 5);
    auto& g3 = dynamic_cast<GlobalVarDecl&>(*prog->topLevels[2]);
    EXPECT_EQ(g3.name, "c");
    EXPECT_EQ(g3.init, nullptr);
}

TEST(ParserTest, MultiVarDeclLocal) {
    auto p = parseSource("int main() { int x = 1, y = 2, z; return 0; }");
    auto& block = as<BlockStmt>(getStmt(*getFunc(*p).body, 0));
    // 多变量声明包装在 BlockStmt 中
    ASSERT_EQ(block.stmts.size(), 3);
    EXPECT_EQ(as<VarDeclStmt>(*block.stmts[0]).name, "x");
    EXPECT_EQ(as<VarDeclStmt>(*block.stmts[1]).name, "y");
    EXPECT_EQ(as<VarDeclStmt>(*block.stmts[2]).name, "z");
}

TEST(ParserTest, MultiVarDeclFloat) {
    auto prog = parseSource("float pi = 3.14, e = 2.71;");
    ASSERT_EQ(prog->topLevels.size(), 2);
    EXPECT_FLOAT_EQ(as<FloatLiteral>(*dynamic_cast<GlobalVarDecl&>(*prog->topLevels[0]).init).val, 3.14f);
    EXPECT_FLOAT_EQ(as<FloatLiteral>(*dynamic_cast<GlobalVarDecl&>(*prog->topLevels[1]).init).val, 2.71f);
}

// ============================================================
// 21. 函数调用 (Function Calls)
// ============================================================

TEST(ParserTest, FuncCallNoArgs) {
    auto p = parseSource("int main() { foo(); return 0; }");
    auto& call = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(call.callee, "foo");
    EXPECT_EQ(call.args.size(), 0);
}

TEST(ParserTest, FuncCallOneArg) {
    auto p = parseSource("int main() { bar(x); return 0; }");
    auto& call = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(call.callee, "bar");
    ASSERT_EQ(call.args.size(), 1);
    EXPECT_EQ(as<Variable>(*call.args[0]).name, "x");
}

TEST(ParserTest, FuncCallMultipleArgs) {
    auto p = parseSource("int main() { sum(a, b, c); return 0; }");
    auto& call = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(call.callee, "sum");
    ASSERT_EQ(call.args.size(), 3);
}

TEST(ParserTest, FuncCallWithExpressionArgs) {
    auto p = parseSource("int main() { calc(a + 1, b * 2); return 0; }");
    auto& call = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(call.callee, "calc");
    ASSERT_EQ(call.args.size(), 2);
    EXPECT_EQ(as<BinaryExpr>(*call.args[0]).op, BinaryOp::Add);
    EXPECT_EQ(as<BinaryExpr>(*call.args[1]).op, BinaryOp::Mul);
}

TEST(ParserTest, FuncCallInAssignment) {
    auto p = parseSource("int main() { x = max(a, b); return 0; }");
    auto& assign = as<AssignExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(assign.name, "x");
    EXPECT_EQ(as<CallExpr>(*assign.value).callee, "max");
}

TEST(ParserTest, FuncCallNested) {
    auto p = parseSource("int main() { f(g(x)); return 0; }");
    auto& outer = as<CallExpr>(*as<ExprStmt>(getStmt(*getFunc(*p).body, 0)).expr);
    EXPECT_EQ(outer.callee, "f");
    ASSERT_EQ(outer.args.size(), 1);
    EXPECT_EQ(as<CallExpr>(*outer.args[0]).callee, "g");
}

// ============================================================
// 22. 多函数 + 全局变量 (Integration)
// ============================================================

TEST(ParserTest, MultipleFunctions) {
    auto prog = parseSource("int foo() { return 1; } int bar() { return 2; }");
    ASSERT_EQ(prog->topLevels.size(), 2);
    EXPECT_EQ(dynamic_cast<FuncDecl&>(*prog->topLevels[0]).name, "foo");
    EXPECT_EQ(dynamic_cast<FuncDecl&>(*prog->topLevels[1]).name, "bar");
}

TEST(ParserTest, GlobalVarsAndFunctions) {
    auto prog = parseSource("int x = 5; int getX() { return x; }");
    ASSERT_EQ(prog->topLevels.size(), 2);
    EXPECT_NO_THROW(dynamic_cast<GlobalVarDecl&>(*prog->topLevels[0]));
    EXPECT_NO_THROW(dynamic_cast<FuncDecl&>(*prog->topLevels[1]));
}

TEST(ParserTest, FunctionWithParams) {
    auto prog = parseSource("int max(int a, int b) { if (a > b) return a; return b; }");
    auto& f = dynamic_cast<FuncDecl&>(*prog->topLevels[0]);
    EXPECT_EQ(f.name, "max");
    ASSERT_EQ(f.params.size(), 2);
    EXPECT_EQ(f.params[0].type, TypeKind::Int);
    EXPECT_EQ(f.params[0].name, "a");
    EXPECT_EQ(f.params[1].name, "b");
}

TEST(ParserTest, VoidFunction) {
    auto prog = parseSource("void nop() { return; }");
    auto& f = dynamic_cast<FuncDecl&>(*prog->topLevels[0]);
    EXPECT_EQ(f.returnType, TypeKind::Void);
}

TEST(ParserTest, FullAddProgram) {
    std::string code = R"(
int a, b = 0;
int add(int a, int b) {
    return a + b;
}
int main() {
    int c = add(a, b + 1);
    putchar(c + '0');
    return 0;
}
)";
    auto prog = parseSource(code);
    ASSERT_EQ(prog->topLevels.size(), 4);

    // GlobalVarDecl a
    auto& g1 = dynamic_cast<GlobalVarDecl&>(*prog->topLevels[0]);
    EXPECT_EQ(g1.name, "a");
    EXPECT_EQ(g1.init, nullptr);

    // GlobalVarDecl b = 0
    auto& g2 = dynamic_cast<GlobalVarDecl&>(*prog->topLevels[1]);
    EXPECT_EQ(g2.name, "b");
    EXPECT_EQ(as<IntLiteral>(*g2.init).val, 0);

    // FuncDecl add(int a, int b)
    auto& addFunc = dynamic_cast<FuncDecl&>(*prog->topLevels[2]);
    EXPECT_EQ(addFunc.name, "add");
    ASSERT_EQ(addFunc.params.size(), 2);

    // FuncDecl main()
    auto& mainFunc = dynamic_cast<FuncDecl&>(*prog->topLevels[3]);
    EXPECT_EQ(mainFunc.name, "main");
    ASSERT_EQ(mainFunc.body->stmts.size(), 3);
}

// ============================================================
// 23. 边界情况 — 空程序
// ============================================================

TEST(ParserTest, EmptyProgram) {
    auto prog = parseSource("");
    EXPECT_EQ(prog->topLevels.size(), 0);
}

// ============================================================
// 24. 错误 — 函数定义相关
// ============================================================

TEST(ParserTest, ErrorMissingParamName) {
    EXPECT_THROW(parseSourceExpectError("int f(int) { return 0; }"), std::runtime_error);
}

TEST(ParserTest, ErrorMissingRParenAfterParams) {
    EXPECT_THROW(parseSourceExpectError("int f(int a { return 0; }"), std::runtime_error);
}

TEST(ParserTest, ErrorMissingCommaInGlobalDecl) {
    EXPECT_THROW(parseSourceExpectError("int a b;"), std::runtime_error);
}
