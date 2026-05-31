//
// Created by yagami_light on 26-5-28.
//

#include <gtest/gtest.h>
#include <taffycc/lexer.h>
#include <string>

using namespace taffycc;

// ---------- 辅助函数：从字符串直接获取 Token 列表 ----------
std::vector<Token> tokenize(const std::string& source) {
    Lexer lexer;
    lexer.setSource(source);
    lexer.tokenize();
    return lexer.getTokens();
}

// ---------- 关键字测试 ----------
TEST(LexerTest, Keywords) {
    auto tokens = tokenize("int float char void if else for while return break continue putchar getchar");
    ASSERT_EQ(tokens.size(), 14);  // 13 keywords + EndOfFile
    EXPECT_EQ(tokens[0].kind, TokenKind::KwInt);
    EXPECT_EQ(tokens[1].kind, TokenKind::KwFloat);
    EXPECT_EQ(tokens[2].kind, TokenKind::KwChar);
    EXPECT_EQ(tokens[3].kind, TokenKind::KwVoid);
    EXPECT_EQ(tokens[4].kind, TokenKind::KwIf);
    EXPECT_EQ(tokens[5].kind, TokenKind::KwElse);
    EXPECT_EQ(tokens[6].kind, TokenKind::KwFor);
    EXPECT_EQ(tokens[7].kind, TokenKind::KwWhile);
    EXPECT_EQ(tokens[8].kind, TokenKind::KwReturn);
    EXPECT_EQ(tokens[9].kind, TokenKind::KwBreak);
    EXPECT_EQ(tokens[10].kind, TokenKind::KwContinue);
    EXPECT_EQ(tokens[11].kind, TokenKind::KwPutchar);
    EXPECT_EQ(tokens[12].kind, TokenKind::KwGetchar);
}

// ---------- 标识符测试 ----------
TEST(LexerTest, Identifiers) {
    auto tokens = tokenize("x y123 _test foo_bar");
    ASSERT_EQ(tokens.size(), 5);  // 4 identifiers + EndOfFile
    EXPECT_EQ(tokens[0].kind, TokenKind::Identifier);
    EXPECT_EQ(std::get<std::string>(tokens[0].value), "x");
    EXPECT_EQ(std::get<std::string>(tokens[1].value), "y123");
    EXPECT_EQ(std::get<std::string>(tokens[2].value), "_test");
    EXPECT_EQ(std::get<std::string>(tokens[3].value), "foo_bar");
}

// ---------- 整数和浮点数字面量 ----------
TEST(LexerTest, NumericLiterals) {
    auto tokens = tokenize("42 0 3.14 10.0");
    ASSERT_EQ(tokens.size(), 5);  // 4 literals + EndOfFile
    EXPECT_EQ(tokens[0].kind, TokenKind::IntLiteral);
    EXPECT_EQ(std::get<int>(tokens[0].value), 42);
    EXPECT_EQ(tokens[1].kind, TokenKind::IntLiteral);
    EXPECT_EQ(std::get<int>(tokens[1].value), 0);
    EXPECT_EQ(tokens[2].kind, TokenKind::FloatLiteral);
    EXPECT_FLOAT_EQ(std::get<float>(tokens[2].value), 3.14f);
    EXPECT_EQ(tokens[3].kind, TokenKind::FloatLiteral);
    EXPECT_FLOAT_EQ(std::get<float>(tokens[3].value), 10.0f);
}

// ---------- 字符字面量（含转义） ----------
TEST(LexerTest, CharLiterals) {
    auto tokens = tokenize("'a' '\\n' '\\\\' '\\''");
    ASSERT_EQ(tokens.size(), 5);  // 4 char literals + EndOfFile
    EXPECT_EQ(tokens[0].kind, TokenKind::CharLiteral);
    EXPECT_EQ(std::get<char>(tokens[0].value), 'a');
    EXPECT_EQ(tokens[1].kind, TokenKind::CharLiteral);
    EXPECT_EQ(std::get<char>(tokens[1].value), '\n');
    EXPECT_EQ(tokens[2].kind, TokenKind::CharLiteral);
    EXPECT_EQ(std::get<char>(tokens[2].value), '\\');
    EXPECT_EQ(tokens[3].kind, TokenKind::CharLiteral);
    EXPECT_EQ(std::get<char>(tokens[3].value), '\'');
}

// ---------- 运算符和分隔符 ----------
TEST(LexerTest, OperatorsAndDelimiters) {
    auto tokens = tokenize("+ - * / % = == != < > <= >= && || ! ; , ( ) { }");
    ASSERT_EQ(tokens.size(), 22);  // 21 operators + EndOfFile
    EXPECT_EQ(tokens[0].kind, TokenKind::Plus);
    EXPECT_EQ(tokens[1].kind, TokenKind::Minus);
    EXPECT_EQ(tokens[2].kind, TokenKind::Star);
    EXPECT_EQ(tokens[3].kind, TokenKind::Slash);
    EXPECT_EQ(tokens[4].kind, TokenKind::Percent);
    EXPECT_EQ(tokens[5].kind, TokenKind::Assign);
    EXPECT_EQ(tokens[6].kind, TokenKind::Eq);
    EXPECT_EQ(tokens[7].kind, TokenKind::Neq);
    EXPECT_EQ(tokens[8].kind, TokenKind::Lt);
    EXPECT_EQ(tokens[9].kind, TokenKind::Gt);
    EXPECT_EQ(tokens[10].kind, TokenKind::Le);
    EXPECT_EQ(tokens[11].kind, TokenKind::Ge);
    EXPECT_EQ(tokens[12].kind, TokenKind::And);
    EXPECT_EQ(tokens[13].kind, TokenKind::Or);
    EXPECT_EQ(tokens[14].kind, TokenKind::Not);
    EXPECT_EQ(tokens[15].kind, TokenKind::Semicolon);
    EXPECT_EQ(tokens[16].kind, TokenKind::Comma);
    EXPECT_EQ(tokens[17].kind, TokenKind::LParen);
    EXPECT_EQ(tokens[18].kind, TokenKind::RParen);
    EXPECT_EQ(tokens[19].kind, TokenKind::LBrace);
    EXPECT_EQ(tokens[20].kind, TokenKind::RBrace);
}

// ---------- 注释被跳过 ----------
TEST(LexerTest, CommentsAreSkipped) {
    auto tokens = tokenize("int a; // comment\nfloat b;");
    ASSERT_EQ(tokens.size(), 7); // int, a, ;, float, b, ;, EndOfFile
    EXPECT_EQ(tokens[3].kind, TokenKind::KwFloat);
}

// ---------- 复杂源码片段 ----------
TEST(LexerTest, ComplexProgram) {
    std::string code = R"(
        int main() {
            int a = 10;
            if (a > 0) return a;
            return 0;
        }
    )";
    auto tokens = tokenize(code);
    ASSERT_GT(tokens.size(), 10);
    // 检查头几个 token
    EXPECT_EQ(tokens[0].kind, TokenKind::KwInt);
    EXPECT_EQ(tokens[1].kind, TokenKind::Identifier);
    EXPECT_EQ(std::get<std::string>(tokens[1].value), "main");
}