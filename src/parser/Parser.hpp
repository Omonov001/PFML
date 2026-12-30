#pragma once

#include "../ast/AST.hpp"
#include "../lexer/Lexer.hpp"

#include <string>
#include <vector>

class Parser
{
public:
    explicit Parser(std::vector<Token> tokens);
    Program parse();

private:
    std::vector<Token> tokens;
    std::size_t current = 0;
    int loopDepth = 0;
    int functionDepth = 0;

    const Token &peek() const;
    Token advance();
    bool isAtEnd() const;
    bool check(const std::string &symbol) const;
    bool match(const std::string &symbol);
    bool match(TokenType type);
    void expect(const std::string &symbol);
    std::string identifier(const std::string &what);
    void endStatement();

    NodePtr make(Kind kind, int line) const;
    NodePtr statement();
    NodePtr simpleStatement();
    NodePtr block();
    NodePtr loopBody();
    NodePtr ifTail(int line);
    NodePtr functionRest(const std::string &name, int line);

    NodePtr expression();
    NodePtr binary(int level);
    NodePtr unary();
    NodePtr postfix();
    NodePtr primary();

    [[noreturn]] void error(const std::string &message) const;
};
