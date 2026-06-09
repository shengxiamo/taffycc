//
// Created by Yang Shengjun on 26-5-27.
//

#include "taffycc/lexer.h"

#include <cassert>

namespace taffycc {
    Lexer::Lexer() {
        initPatterns();
    }

    void Lexer::tokenize() {
        while (pos < source_code.size()) {
            while (true) {
                auto skipLen = trySkipLength();
                if (skipLen == 0) break;
                pos += skipLen;
            }
            if (pos >= source_code.size()) break;

            auto [lexeme, kind] = tryToken();
            if (lexeme.empty()) {
                // 兜底：手动消费一个字符
                lexeme = source_code.substr(pos, 1);
                kind = TokenKind::Error;
            }

            Token tok;
            tok.kind = kind;

            // 根据 Token 种类填充 value
        switch (kind) {
            // 关键字、运算符、分隔符、Error → 不需要附加数据
            case TokenKind::KwInt:
            case TokenKind::KwFloat:
            case TokenKind::KwChar:
            case TokenKind::KwVoid:
            case TokenKind::KwIf:
            case TokenKind::KwElse:
            case TokenKind::KwFor:
            case TokenKind::KwWhile:
            case TokenKind::KwReturn:
            case TokenKind::KwBreak:
            case TokenKind::KwContinue:
            case TokenKind::KwPutchar:
            case TokenKind::KwGetchar:
            case TokenKind::KwStruct:
            case TokenKind::Eq:
            case TokenKind::Neq:
            case TokenKind::Le:
            case TokenKind::Ge:
            case TokenKind::And:
            case TokenKind::Or:
            case TokenKind::Assign:
            case TokenKind::Plus:
            case TokenKind::Minus:
            case TokenKind::Star:
            case TokenKind::Slash:
            case TokenKind::Percent:
            case TokenKind::Lt:
            case TokenKind::Gt:
            case TokenKind::Not:
            case TokenKind::Semicolon:
            case TokenKind::Comma:
            case TokenKind::LParen:
            case TokenKind::RParen:
            case TokenKind::LBrace:
            case TokenKind::RBrace:
            case TokenKind::LBracket:
            case TokenKind::RBracket:
            case TokenKind::Dot:
            case TokenKind::Error:
                tok.value = std::monostate{};
                break;

            // 标识符
            case TokenKind::Identifier:
                tok.value = lexeme;
                break;

            // 整数字面量
            case TokenKind::IntLiteral:
                tok.value = std::stoi(lexeme);
                break;

            // 浮点数字面量
            case TokenKind::FloatLiteral:
                tok.value = std::stof(lexeme);
                break;

            // 字符字面量
            case TokenKind::CharLiteral:
                tok.value = parseCharLiteral(lexeme);
                break;

            // 字符串字面量
            case TokenKind::StringLiteral:
                tok.value = parseStringLiteral(lexeme);
                break;

            default:
                tok.value = std::monostate{};
                break;
        }

            tokens.push_back(tok);
            pos += lexeme.size();
        }

        // 末尾插入 EndOfFile
        tokens.push_back({TokenKind::EndOfFile, std::monostate{}});
    }

    void Lexer::initPatterns() {
        skipPatterns.emplace_back(R"([ \t\n\r]+)");
        skipPatterns.emplace_back(R"(//[^\n]*)");
        skipPatterns.emplace_back(R"(#[^\n]*)");       // 预处理指令: #include, #define 等

        // 关键字
        tokenPatterns.emplace_back(R"(struct\b)", TokenKind::KwStruct);
        tokenPatterns.emplace_back(R"(int\b)", TokenKind::KwInt);
        tokenPatterns.emplace_back(R"(float\b)", TokenKind::KwFloat);
        tokenPatterns.emplace_back(R"(char\b)", TokenKind::KwChar);
        tokenPatterns.emplace_back(R"(void\b)", TokenKind::KwVoid);
        tokenPatterns.emplace_back(R"(if\b)", TokenKind::KwIf);
        tokenPatterns.emplace_back(R"(else\b)", TokenKind::KwElse);
        tokenPatterns.emplace_back(R"(for\b)", TokenKind::KwFor);
        tokenPatterns.emplace_back(R"(while\b)", TokenKind::KwWhile);
        tokenPatterns.emplace_back(R"(return\b)", TokenKind::KwReturn);
        tokenPatterns.emplace_back(R"(break\b)", TokenKind::KwBreak);
        tokenPatterns.emplace_back(R"(continue\b)", TokenKind::KwContinue);
        tokenPatterns.emplace_back(R"(putchar\b)", TokenKind::KwPutchar);
        tokenPatterns.emplace_back(R"(getchar\b)", TokenKind::KwGetchar);

        // 双字符运算符
        tokenPatterns.emplace_back(R"(==)", TokenKind::Eq);
        tokenPatterns.emplace_back(R"(!=)", TokenKind::Neq);
        tokenPatterns.emplace_back(R"(<=)", TokenKind::Le);
        tokenPatterns.emplace_back(R"(>=)", TokenKind::Ge);
        tokenPatterns.emplace_back(R"(&&)", TokenKind::And);
        tokenPatterns.emplace_back(R"(\|\|)", TokenKind::Or);

        // 字面量（字符串必须在浮点数之前，因为 " 不会匹配其他模式）
        tokenPatterns.emplace_back(R"("([^"\\]|\\.)*")", TokenKind::StringLiteral);
        tokenPatterns.emplace_back(R"([0-9]+\.[0-9]+)", TokenKind::FloatLiteral);
        tokenPatterns.emplace_back(R"([0-9]+)", TokenKind::IntLiteral);
        tokenPatterns.emplace_back(R"('([^'\\]|\\.)')", TokenKind::CharLiteral);

        // 标识符
        tokenPatterns.emplace_back(R"([a-zA-Z_][a-zA-Z0-9_]*)", TokenKind::Identifier);

        // 单字符运算符与分隔符
        tokenPatterns.emplace_back(R"(=)", TokenKind::Assign);
        tokenPatterns.emplace_back(R"(\+)", TokenKind::Plus);
        tokenPatterns.emplace_back(R"(-)", TokenKind::Minus);
        tokenPatterns.emplace_back(R"(\*)", TokenKind::Star);
        tokenPatterns.emplace_back(R"(/)", TokenKind::Slash);
        tokenPatterns.emplace_back(R"(%)", TokenKind::Percent);
        tokenPatterns.emplace_back(R"(<)", TokenKind::Lt);
        tokenPatterns.emplace_back(R"(>)", TokenKind::Gt);
        tokenPatterns.emplace_back(R"(!)", TokenKind::Not);
        tokenPatterns.emplace_back(R"(;)", TokenKind::Semicolon);
        tokenPatterns.emplace_back(R"(,)", TokenKind::Comma);
        tokenPatterns.emplace_back(R"(\()", TokenKind::LParen);
        tokenPatterns.emplace_back(R"(\))", TokenKind::RParen);
        tokenPatterns.emplace_back(R"(\{)", TokenKind::LBrace);
        tokenPatterns.emplace_back(R"(\})", TokenKind::RBrace);
        tokenPatterns.emplace_back(R"(\[)", TokenKind::LBracket);
        tokenPatterns.emplace_back(R"(\])", TokenKind::RBracket);
        tokenPatterns.emplace_back(R"(\.)", TokenKind::Dot);

        // 错误回退（兜底）
        tokenPatterns.emplace_back(R"(.)", TokenKind::Error);
    }

    void Lexer::setSource(std::string source) {
        source_code = std::move(source);
        pos = 0;
        tokens.clear();        // 重置 token 列表
    }

    inline size_t Lexer::trySkipLength() {
        std::string remaining = source_code.substr(pos);
        for (const auto& pattern : skipPatterns) {
            std::smatch match;
            if (std::regex_search(remaining, match, pattern,
                                  std::regex_constants::match_continuous)) {
                return match.length();  // 跳过的字符数
                                  }
        }
        return 0;  // 没匹配到空白
    }

    std::pair<std::string, TokenKind> Lexer::tryToken() {
        std::string remaining = source_code.substr(pos);
        for (const auto& [pattern, kind] : tokenPatterns) {
            std::smatch match;
            if (std::regex_search(remaining, match, pattern,
                                  std::regex_constants::match_continuous)) {
                return { match.str(), kind };
                                  }
        }
        return { "", TokenKind::Error };
    }

    char Lexer::parseCharLiteral(const std::string& lexeme) {
        // 例如 "'a'", "'\n'", "'\\'", "'\''"
        assert(lexeme.size() >= 3 && lexeme.front() == '\'' && lexeme.back() == '\'');
        std::string inner = lexeme.substr(1, lexeme.size() - 2);
        if (inner[0] == '\\') {
            switch (inner[1]) {
                case 'n':  return '\n';
                case 't':  return '\t';
                case 'r':  return '\r';
                case '\\': return '\\';
                case '\'': return '\'';
                default:   return inner[1];
            }
        } else {
            return inner[0];
        }
    }

    std::string Lexer::parseStringLiteral(const std::string& lexeme) {
        // 例如 "\"hello\"", "\"Li ping\"", "\"%d\""
        assert(lexeme.size() >= 2 && lexeme.front() == '"' && lexeme.back() == '"');
        std::string inner = lexeme.substr(1, lexeme.size() - 2);
        std::string result;
        for (size_t i = 0; i < inner.size(); ++i) {
            if (inner[i] == '\\' && i + 1 < inner.size()) {
                switch (inner[i + 1]) {
                    case 'n':  result += '\n'; break;
                    case 't':  result += '\t'; break;
                    case 'r':  result += '\r'; break;
                    case '\\': result += '\\'; break;
                    case '"':  result += '"'; break;
                    default:   result += inner[i + 1]; break;
                }
                ++i;
            } else {
                result += inner[i];
            }
        }
        return result;
    }
} // taffycc