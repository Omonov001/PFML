#include "Lexer.hpp"
#include "tooling/LanguageDefinition.hpp"

#include <cctype>
#include <stdexcept>
#include <utility>

namespace
{
    // True when a value may start here, so '<' cannot be a comparison.
    bool canStartBlock(const std::vector<Token> &tokens, bool newline)
    {
        if (tokens.empty() || newline) return true;
        const Token &last = tokens.back();
        if (last.type == TokenType::Identifier || last.type == TokenType::Number ||
            last.type == TokenType::String || last.type == TokenType::True ||
            last.type == TokenType::False || last.type == TokenType::Null ||
            last.type == TokenType::Foreign)
            return false;
        return last.value != ")" && last.value != "]" && last.value != "}";
    }
}

Lexer::Lexer(std::string source) : source(std::move(source)) {}

std::vector<Token> Lexer::tokenize()
{
    std::vector<Token> tokens;
    std::size_t pos = 0;
    int line = 1;
    int column = 1;
    bool newline = false;

    auto at = [&](std::size_t i) { return i < source.size() ? source[i] : '\0'; };
    auto advance = [&]() {
        char c = source[pos++];
        if (c == '\n') { ++line; column = 1; newline = true; }
        else ++column;
        return c;
    };
    auto isDigit = [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; };
    auto isWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; };

    // Skip a UTF-8 byte order mark (common with Windows editors).
    if (source.rfind("\xEF\xBB\xBF", 0) == 0)
        pos = 3;

    while (pos < source.size())
    {
        char c = source[pos];

        if (std::isspace(static_cast<unsigned char>(c))) { advance(); continue; }

        if (c == '#' || (c == '/' && at(pos + 1) == '/'))
        {
            while (pos < source.size() && source[pos] != '\n') advance();
            continue;
        }

        Token token{TokenType::Symbol, "", line, column, newline};
        newline = false;

        // <cpp> ... </cpp> and friends: keep the body exactly as written
        if (c == '<' && canStartBlock(tokens, token.newlineBefore))
        {
            static const char *const languages[] = {
                "cpp", "c++", "c", "cs", "csharp", "c#", "java", "js", "ts", "py", "python", "html"};
            for (const char *language : languages)
            {
                const std::string open = "<" + std::string(language) + ">";
                if (source.compare(pos, open.size(), open) != 0) continue;

                const std::string close = "</" + std::string(language) + ">";
                const std::size_t start = pos + open.size();
                std::size_t end = start;
                int depth = 1; // <html> may contain its own <html lang="..">
                for (; end < source.size(); ++end)
                {
                    if (source.compare(end, close.size(), close) == 0)
                    {
                        if (--depth == 0) break;
                    }
                    else if (source.compare(end, open.size() - 1, open, 0, open.size() - 1) == 0)
                    {
                        char after = at(end + open.size() - 1);
                        if (after == '>' || std::isspace(static_cast<unsigned char>(after))) ++depth;
                    }
                }
                if (depth != 0)
                    throw std::runtime_error("line " + std::to_string(line) + ": missing " + close);

                token.type = TokenType::Foreign;
                token.value = language;
                token.code = source.substr(start, end - start);
                while (pos < end + close.size()) advance();
                newline = false;
                break;
            }
            if (token.type == TokenType::Foreign)
            {
                tokens.push_back(token);
                continue;
            }
        }

        if (isDigit(c))
        {
            token.type = TokenType::Number;
            while (isDigit(at(pos))) token.value += advance();
            if (at(pos) == '.' && isDigit(at(pos + 1)))
            {
                token.value += advance();
                while (isDigit(at(pos))) token.value += advance();
            }
        }
        else if (isWord(c))
        {
            while (isWord(at(pos))) token.value += advance();
            const KeywordDefinition *keyword = LanguageDefinition::findKeyword(token.value);
            token.type = keyword ? keyword->tokenType : TokenType::Identifier;
        }
        else if (c == '"' || c == '\'')
        {
            token.type = TokenType::String;
            char quote = advance();
            while (pos < source.size() && source[pos] != quote)
            {
                char next = advance();
                if (next == '\\' && pos < source.size())
                {
                    char e = advance();
                    if (e == 'n') token.value += '\n';
                    else if (e == 't') token.value += '\t';
                    else if (e == '"' || e == '\'' || e == '\\') token.value += e;
                    else { token.value += '\\'; token.value += e; }
                }
                else token.value += next;
            }
            if (pos >= source.size())
                throw std::runtime_error("line " + std::to_string(token.line) + ": unterminated string");
            advance();
        }
        else
        {
            static const char *const pairs[] = {"==", "!=", "<=", ">=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "=>"};
            for (const char *pair : pairs)
            {
                if (c == pair[0] && at(pos + 1) == pair[1])
                {
                    token.value = pair;
                    advance();
                    advance();
                    break;
                }
            }
            if (token.value.empty())
            {
                if (std::string("+-*/%=<>!(){}[],;.:").find(c) == std::string::npos)
                    throw std::runtime_error("line " + std::to_string(line) + ": unexpected character '" + std::string(1, c) + "'");
                token.value = std::string(1, advance());
            }
        }

        tokens.push_back(token);
    }

    tokens.push_back({TokenType::EndOfFile, "", line, column, true});
    return tokens;
}
