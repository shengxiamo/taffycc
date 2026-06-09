//
// Created by Yang Shengjun on 26-5-27.
//

#ifndef LEXER_H
#define LEXER_H

#include <variant>
#include <regex>

namespace taffycc {
    enum class TokenKind {
        // 关键字
        KwInt, KwFloat, KwChar, KwVoid,
        KwIf, KwElse, KwFor, KwWhile,
        KwReturn, KwBreak, KwContinue,
        KwPutchar, KwGetchar, KwStruct,

        // 运算符
        Eq, Neq, Le, Ge, And, Or,
        Assign, Plus, Minus, Star, Slash, Percent,
        Lt, Gt, Not,

        // 分隔符
        Semicolon, Comma, LParen, RParen, LBrace, RBrace,
        LBracket, RBracket, Dot,

        // 字面量
        FloatLiteral, IntLiteral, CharLiteral, StringLiteral,

        // 标识符
        Identifier,

        // 特殊
        EndOfFile,
        Error
    };

    struct Token {
        TokenKind kind;
        std::variant<std::monostate, std::string, int, float, char> value;

        // ---- 便捷取值（调用者需保证 kind 匹配） ----
        [[nodiscard]] bool is(TokenKind k) const { return kind == k; }

        [[nodiscard]] const std::string& asString() const { return std::get<std::string>(value); }
        [[nodiscard]] int               asInt()    const { return std::get<int>(value); }
        [[nodiscard]] float             asFloat()  const { return std::get<float>(value); }
        [[nodiscard]] char              asChar()   const { return std::get<char>(value); }
    };


    class Lexer {
    public:
        Lexer();

        ~Lexer() = default;

        void setSource(std::string source);

        void tokenize();

        const std::vector<Token> &getTokens() const { return tokens; }

    private:
        std::string source_code;
        size_t pos = 0; // 当前扫描位置
        std::vector<std::pair<std::regex, TokenKind> > tokenPatterns; // 产生 Token 的规则
        std::vector<std::regex> skipPatterns; // 跳过规则（空白、注释）
        std::vector<Token> tokens;

        void initPatterns();

        inline size_t trySkipLength();

        std::pair<std::string, TokenKind> tryToken();

        char parseCharLiteral(const std::string &lexeme);
        std::string parseStringLiteral(const std::string &lexeme);
    };
} // taffycc

#endif //LEXER_H
