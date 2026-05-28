//
// Created by Yang Shengjun on 26-5-27.
//

#ifndef LEXER_H
#define LEXER_H

#include <regex>

namespace taffycc {
    enum class TokenKind {
        // 关键字
        KwInt, KwFloat, KwChar, KwVoid,
        KwIf, KwElse, KwFor, KwWhile,
        KwReturn, KwBreak, KwContinue,
        KwPutchar, KwGetchar,

        // 运算符
        Eq, Neq, Le, Ge, And, Or,
        Assign, Plus, Minus, Star, Slash, Percent,
        Lt, Gt, Not,

        // 分隔符
        Semicolon, Comma, LParen, RParen, LBrace, RBrace,

        // 字面量
        FloatLiteral, IntLiteral, CharLiteral,

        // 标识符
        Identifier,

        // 特殊
        EndOfFile,
        Error
    };
class Lexer {
public:
    std::string source_code;
};

} // taffycc

#endif //LEXER_H
