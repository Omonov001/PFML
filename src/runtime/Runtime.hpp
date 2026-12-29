#pragma once

#include "../ast/AST.hpp"

#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

using Value = std::variant<double, std::string, bool>;

struct Variable
{
    Value value;
    bool isConst;
};

class Runtime
{
public:
    Runtime();
    void run(const Program &program);

private:
    using Environment = std::unordered_map<std::string, Variable>;

    std::vector<Environment> environments;
    std::unordered_map<std::string, const FunctionDecl *> functions;

    Value evaluate(const Expression *expression);
    void execute(const Statement *statement);

    Variable *findVariable(const std::string &name);
    std::string valueToString(const Value &value);
    bool isTruthy(const Value &value);
};
