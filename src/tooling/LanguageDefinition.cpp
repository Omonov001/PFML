#include "LanguageDefinition.hpp"

const std::vector<KeywordDefinition> &LanguageDefinition::keywords()
{
    static const std::vector<KeywordDefinition> definitions =
        {
            {"let", TokenType::Let, "Declares a variable.", "let"},
            {"const", TokenType::Const, "Declares a constant.", "const"},
            {"if", TokenType::If, "Conditional.", "if"},
            {"else", TokenType::Else, "Alternative branch.", "else"},
            {"elseif", TokenType::ElseIf, "Another condition.", "elseif"},
            {"function", TokenType::Function, "Declares a function.", "function"},
            {"fn", TokenType::Function, "Short form of function.", "fn"},
            {"return", TokenType::Return, "Returns a value.", "return"},
            {"while", TokenType::While, "Loop while true.", "while"},
            {"for", TokenType::For, "Counted or for-in loop.", "for"},
            {"in", TokenType::In, "Used in for-in.", "in"},
            {"break", TokenType::Break, "Leaves a loop.", "break"},
            {"continue", TokenType::Continue, "Next iteration.", "continue"},
            {"try", TokenType::Try, "Handles errors.", "try"},
            {"catch", TokenType::Catch, "Catches an error.", "catch"},
            {"throw", TokenType::Throw, "Raises an error.", "throw"},
            {"import", TokenType::Import, "Runs another file.", "import"},
            {"true", TokenType::True, "Boolean true.", "true"},
            {"false", TokenType::False, "Boolean false.", "false"},
            {"null", TokenType::Null, "No value.", "null"},
            {"and", TokenType::And, "Logical AND.", "and"},
            {"or", TokenType::Or, "Logical OR.", "or"},
            {"not", TokenType::Not, "Logical NOT.", "not"}};

    return definitions;
}

const KeywordDefinition *LanguageDefinition::findKeyword(
    const std::string &name)
{
    for (const auto &keyword : keywords())
    {
        if (keyword.name == name)
            return &keyword;
    }

    return nullptr;
}

bool LanguageDefinition::isKeyword(const std::string &name)
{
    return findKeyword(name) != nullptr;
}
