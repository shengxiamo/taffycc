#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdio>

#include <taffycc/lexer.h>
#include <taffycc/parser.h>
#include <taffycc/codegen.h>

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
        case KwStruct:   return "KwStruct";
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
        case LBracket:   return "LBracket";
        case RBracket:   return "RBracket";
        case Dot:        return "Dot";
        case FloatLiteral: return "FloatLiteral";
        case IntLiteral:   return "IntLiteral";
        case CharLiteral:  return "CharLiteral";
        case StringLiteral: return "StringLiteral";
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
        std::cerr << "Usage: " << argv[0] << " <source.c> [-o <output>] [-O<level>] [-v]" << std::endl;
        std::cerr << "  -o <output>  输出文件名（默认与源文件同名）" << std::endl;
        std::cerr << "  -O<level>    LLVM 优化级别: 0(无) 1(基本) 2(中等,默认) 3(激进)" << std::endl;
        std::cerr << "  -v           详细模式（打印 Token 流和 AST）" << std::endl;
        return 1;
    }


    printf("%s\n","  _____      __  __        ____ ____ ");
    printf("%s\n"," |_   _|_ _ / _|/ _|_   _ / ___/ ___|");
    printf("%s\n","   | |/ _` | |_| |_| | | | |  | |    ");
    printf("%s\n","   | | (_| |  _|  _| |_| | |__| |___ ");
    printf("%s\n","   |_|\\__,_|_| |_|  \\__, |\\____\\____|");
    printf("%s\n","                    |___/            ");


    std::string srcFile;
    std::string outFile;
    int optLevel = 2;  // 默认 -O2
    bool verbose = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-o" && i + 1 < argc) outFile = argv[++i];
        else if (arg.rfind("-O", 0) == 0 && arg.size() == 3) {
            // -O0, -O1, -O2, -O3
            optLevel = arg[2] - '0';
        }
        else if (arg == "-v") verbose = true;
        else if (!arg.empty() && arg[0] != '-') srcFile = arg;
    }

    if (srcFile.empty()) {
        std::cerr << "Error: no source file specified" << std::endl;
        return 1;
    }

    // 默认输出名：取文件名（去目录），去后缀
    if (outFile.empty()) {
        outFile = srcFile;
        auto slash = outFile.rfind('/');
        if (slash != std::string::npos) outFile = outFile.substr(slash + 1);
        auto dot = outFile.rfind('.');
        if (dot != std::string::npos) outFile = outFile.substr(0, dot);
    }

    std::ifstream file(srcFile);
    if (!file) {
        std::cerr << "Error: cannot open file " << srcFile << std::endl;
        return 1;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string sourceCode = buffer.str();

    // ---- 词法分析 + 语法分析 + 代码生成 ----
    taffycc::Lexer lexer;
    lexer.setSource(sourceCode);
    lexer.tokenize();

    taffycc::Parser parser(lexer.getTokens());
    auto program = parser.parse();

    // ---- 错误报告 ----
    if (parser.hasErrors()) {
        std::cerr << "Parse errors:\n";
        for (auto& err : parser.getErrors())
            std::cerr << "  " << err << "\n";
        std::cerr << "Compilation aborted due to errors.\n";
        return 1;
    }

    if (verbose) {
        std::cout << "=== Tokens ===\n";
        int i = 0;
        for (const auto& tok : lexer.getTokens()) {
            std::cout << std::setw(3) << i++ << " | "
                      << std::setw(14) << tokenKindName(tok.kind);
            printTokenValue(tok);
            std::cout << "\n";
        }
        std::cout << "\n=== AST ===\n";
        taffycc::printAST(*program);
    }

    taffycc::LLVMCodeGen cg("taffycc");
    cg.setStructDefs(&parser.getStructDefs());
    cg.generate(*program);

    // ---- 写 .ll 文件 ----
    std::string llFile = outFile + ".ll";
    {
        std::ofstream ofs(llFile);
        cg.printIR(ofs);
    }

    // ---- llc: .ll → .s ----
    std::string sFile = outFile + ".s";
    std::string cmd = "llc-14 -O" + std::to_string(optLevel) + " \"" + llFile + "\" -o \"" + sFile + "\" 2>&1";
    if (std::system(cmd.c_str()) != 0) {
        std::cerr << "Error: llc failed" << std::endl;
        return 1;
    }

    // ---- gcc: .s → executable ----
    cmd = "gcc \"" + sFile + "\" -o \"" + outFile + "\" -no-pie 2>&1";
    if (std::system(cmd.c_str()) != 0) {
        std::cerr << "Error: gcc failed" << std::endl;
        return 1;
    }

    // ---- 清理中间文件 ----
    // std::remove(llFile.c_str());
    // std::remove(sFile.c_str());

    std::cout << "Compiled: " << srcFile << " → " << outFile
              << "  [-O" << optLevel << "]" << std::endl;
    return 0;
}
