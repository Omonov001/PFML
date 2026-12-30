#pragma once

#include <string>
#include <vector>

enum class TokenType
{
    Let, Const, If, Else, ElseIf, Function, Return, While, For, In,
    Break, Continue, Try, Catch, Throw, Import, True, False, Null,
    And, Or, Not,
    Identifier, Number, String, Symbol, Foreign, EndOfFile
};

struct Token
{
    TokenType type;
    std::string value;
    int line;
    int column;
    bool newlineBefore;
    std::string code{}; // body of a <lang>...</lang> block
    std::string flags{}; // <cpp flags="-lm">
};

class Lexer
{
public:
    explicit Lexer(std::string source);
    std::vector<Token> tokenize();

private:
    std::string source;
};
