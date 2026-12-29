#include "Runtime.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace
{
    struct ReturnSignal
    {
        Value value;
    };
}

Runtime::Runtime()
{
    environments.emplace_back();
}

std::string Runtime::valueToString(const Value &value)
{
    if (std::holds_alternative<double>(value))
    {
        std::ostringstream stream;
        stream << std::get<double>(value);
        return stream.str();
    }

    if (std::holds_alternative<std::string>(value))
        return std::get<std::string>(value);

    return std::get<bool>(value) ? "true" : "false";
}

bool Runtime::isTruthy(const Value &value)
{
    if (std::holds_alternative<bool>(value))
        return std::get<bool>(value);

    if (std::holds_alternative<double>(value))
        return std::get<double>(value) != 0.0;

    return !std::get<std::string>(value).empty();
}

Variable *Runtime::findVariable(const std::string &name)
{
    for (auto it = environments.rbegin(); it != environments.rend(); ++it)
    {
        auto found = it->find(name);
        if (found != it->end())
            return &found->second;
    }

    return nullptr;
}

Value Runtime::evaluate(const Expression *expression)
{
    if (auto literal = dynamic_cast<const LiteralExpr *>(expression))
    {
        if (literal->isString)
            return literal->value;
        return std::stod(literal->value);
    }

    if (auto boolean = dynamic_cast<const BooleanExpr *>(expression))
        return boolean->value;

    if (auto variable = dynamic_cast<const VariableExpr *>(expression))
    {
        Variable *found = findVariable(variable->name);

        if (found == nullptr)
            throw std::runtime_error("Undefined variable: " + variable->name);

        return found->value;
    }

    if (auto input = dynamic_cast<const InputExpr *>(expression))
    {
        Value prompt = evaluate(input->prompt.get());
        std::cout << valueToString(prompt);

        std::string result;
        if (!std::getline(std::cin, result))
            throw std::runtime_error("Failed to read input.");

        return result;
    }

    if (auto call = dynamic_cast<const FunctionCallExpr *>(expression))
    {
        auto functionIt = functions.find(call->name);

        if (functionIt == functions.end())
            throw std::runtime_error("Undefined function: " + call->name);

        const FunctionDecl *function = functionIt->second;

        if (call->arguments.size() != function->parameters.size())
        {
            throw std::runtime_error(
                "Function '" + call->name + "' expects " +
                std::to_string(function->parameters.size()) +
                " argument(s), but got " +
                std::to_string(call->arguments.size()) + ".");
        }

        std::vector<Value> argumentValues;
        argumentValues.reserve(call->arguments.size());

        for (const auto &argument : call->arguments)
            argumentValues.push_back(evaluate(argument.get()));

        environments.emplace_back();

        for (std::size_t i = 0; i < argumentValues.size(); ++i)
        {
            environments.back().emplace(
                function->parameters[i],
                Variable{argumentValues[i], false});
        }

        try
        {
            execute(function->body.get());
        }
        catch (const ReturnSignal &returned)
        {
            environments.pop_back();
            return returned.value;
        }
        catch (...)
        {
            environments.pop_back();
            throw;
        }

        environments.pop_back();
        return false;
    }

    if (auto unary = dynamic_cast<const UnaryExpr *>(expression))
    {
        Value right = evaluate(unary->right.get());

        if (unary->op == "!")
            return !isTruthy(right);

        if (unary->op == "-")
        {
            if (!std::holds_alternative<double>(right))
                throw std::runtime_error("Unary '-' operator requires a number.");

            return -std::get<double>(right);
        }

        throw std::runtime_error("Unknown unary operator: " + unary->op);
    }

    if (auto binary = dynamic_cast<const BinaryExpr *>(expression))
    {
        const std::string &op = binary->op;

        if (op == "&&" || op == "and")
        {
            Value left = evaluate(binary->left.get());
            if (!isTruthy(left))
                return false;
            return isTruthy(evaluate(binary->right.get()));
        }

        if (op == "||" || op == "or")
        {
            Value left = evaluate(binary->left.get());
            if (isTruthy(left))
                return true;
            return isTruthy(evaluate(binary->right.get()));
        }

        Value left = evaluate(binary->left.get());
        Value right = evaluate(binary->right.get());

        if (op == "+")
        {
            if (std::holds_alternative<double>(left) &&
                std::holds_alternative<double>(right))
                return std::get<double>(left) + std::get<double>(right);

            if (std::holds_alternative<std::string>(left) &&
                std::holds_alternative<std::string>(right))
                return std::get<std::string>(left) + std::get<std::string>(right);

            throw std::runtime_error(
                "The '+' operator requires two numbers or two strings.");
        }

        if (op == "==" || op == "!=")
        {
            bool equal = false;

            if (left.index() == right.index())
            {
                if (std::holds_alternative<double>(left))
                    equal = std::get<double>(left) == std::get<double>(right);
                else if (std::holds_alternative<std::string>(left))
                    equal = std::get<std::string>(left) == std::get<std::string>(right);
                else
                    equal = std::get<bool>(left) == std::get<bool>(right);
            }

            return op == "==" ? equal : !equal;
        }

        if (!std::holds_alternative<double>(left) ||
            !std::holds_alternative<double>(right))
            throw std::runtime_error("Operator '" + op + "' requires two numbers.");

        double a = std::get<double>(left);
        double b = std::get<double>(right);

        if (op == "-") return a - b;
        if (op == "*") return a * b;

        if (op == "/")
        {
            if (b == 0.0)
                throw std::runtime_error("Division by zero.");
            return a / b;
        }

        if (op == ">") return a > b;
        if (op == "<") return a < b;
        if (op == ">=") return a >= b;
        if (op == "<=") return a <= b;

        throw std::runtime_error("Unknown binary operator: " + op);
    }

    throw std::runtime_error("Unknown expression.");
}

void Runtime::execute(const Statement *statement)
{
    if (auto function = dynamic_cast<const FunctionDecl *>(statement))
    {
        auto existing = functions.find(function->name);

        if (existing != functions.end() && existing->second != function)
            throw std::runtime_error("Function already exists: " + function->name);

        functions[function->name] = function;
        return;
    }

    if (auto returned = dynamic_cast<const ReturnStmt *>(statement))
    {
        if (environments.size() <= 1)
            throw std::runtime_error("'return' can only be used inside a function.");

        throw ReturnSignal{evaluate(returned->expression.get())};
    }

    if (auto declaration = dynamic_cast<const VariableDecl *>(statement))
    {
        auto &current = environments.back();

        if (current.find(declaration->name) != current.end())
            throw std::runtime_error("Variable already exists: " + declaration->name);

        Value value = evaluate(declaration->initializer.get());

        current.emplace(
            declaration->name,
            Variable{value, declaration->isConst});
        return;
    }

    if (auto print = dynamic_cast<const PrintStmt *>(statement))
    {
        Value value = evaluate(print->expression.get());
        std::cout << valueToString(value) << '\n';
        return;
    }

    if (auto expressionStmt = dynamic_cast<const ExpressionStmt *>(statement))
    {
        evaluate(expressionStmt->expression.get());
        return;
    }

    if (auto block = dynamic_cast<const BlockStmt *>(statement))
    {
        for (const auto &child : block->statements)
            execute(child.get());
        return;
    }

    if (auto ifStmt = dynamic_cast<const IfStmt *>(statement))
    {
        Value condition = evaluate(ifStmt->condition.get());

        if (isTruthy(condition))
            execute(ifStmt->thenBranch.get());
        else if (ifStmt->elseBranch)
            execute(ifStmt->elseBranch.get());

        return;
    }

    throw std::runtime_error("Unknown statement.");
}

void Runtime::run(const Program &program)
{
    // Register top-level functions first, allowing calls before declarations
    // and recursive calls.
    for (const auto &statement : program.statements)
    {
        if (auto function =
                dynamic_cast<const FunctionDecl *>(statement.get()))
        {
            if (functions.find(function->name) != functions.end())
                throw std::runtime_error("Function already exists: " + function->name);

            functions.emplace(function->name, function);
        }
    }

    for (const auto &statement : program.statements)
        execute(statement.get());
}
