#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>

#include <taffycc/lexer.h>

std::string_view tokenKindName(taffycc::TokenKind kind) {
    using enum taffycc::TokenKind;
    switch (kind) {
        case KwInt:      return "KwInt";
        case KwFloat:    return "KwFloat";
        case KwChar:     return "KwChar";
        case KwVoid:     return "KwVoid";
        case KwIf:       return "KwIf";
        case KwElse:     return "KwElse";
        case KwFor:      return "KwFor";
        case KwWhile:    return "KwWhile";
        case KwReturn:   return "KwReturn";
        case KwBreak:    return "KwBreak";
        case KwContinue: return "KwContinue";
        case KwPutchar:  return "KwPutchar";
        case KwGetchar:  return "KwGetchar";
        case Eq:         return "Eq";
        case Neq:        return "Neq";
        case Le:         return "Le";
        case Ge:         return "Ge";
        case And:        return "And";
        case Or:         return "Or";
        case Assign:     return "Assign";
        case Plus:       return "Plus";
        case Minus:      return "Minus";
        case Star:       return "Star";
        case Slash:      return "Slash";
        case Percent:    return "Percent";
        case Lt:         return "Lt";
        case Gt:         return "Gt";
        case Not:        return "Not";
        case Semicolon:  return "Semicolon";
        case Comma:      return "Comma";
        case LParen:     return "LParen";
        case RParen:     return "RParen";
        case LBrace:     return "LBrace";
        case RBrace:     return "RBrace";
        case FloatLiteral: return "FloatLiteral";
        case IntLiteral:   return "IntLiteral";
        case CharLiteral:  return "CharLiteral";
        case Identifier:   return "Identifier";
        case EndOfFile:    return "EndOfFile";
        case Error:        return "Error";
        default:           return "Unknown";
    }
}

void printTokenValue(const taffycc::Token& tok) {
    if (auto* s = std::get_if<std::string>(&tok.value)) {
        std::cout << " \"" << *s << "\"";
    } else if (auto* i = std::get_if<int>(&tok.value)) {
        std::cout << " " << *i;
    } else if (auto* f = std::get_if<float>(&tok.value)) {
        std::cout << " " << *f;
    } else if (auto* c = std::get_if<char>(&tok.value)) {
        std::cout << " '" << *c << "'";
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <source_file>" << std::endl;
        return 1;
    }

    std::ifstream file(argv[1]);
    if (!file) {
        std::cerr << "Error: cannot open file " << argv[1] << std::endl;
        return 1;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string sourceCode = buffer.str();

    taffycc::Lexer lexer;
    lexer.setSource(sourceCode);
    lexer.tokenize();

    int i = 0;
    for (const auto& tok : lexer.getTokens()) {
        std::cout << std::setw(3) << i++ << " | "
                  << std::setw(14) << tokenKindName(tok.kind);
        printTokenValue(tok);
        std::cout << "\n";
    }

    return 0;
}
