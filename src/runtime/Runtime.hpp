#pragma once

#include "../ast/AST.hpp"

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

struct List;
struct Map;
struct Function;
struct Environment;

using Value = std::variant<std::monostate, bool, double, std::string,
                           std::shared_ptr<List>, std::shared_ptr<Map>,
                           std::shared_ptr<Function>>;
using Args = std::vector<Value>;
using Env = std::shared_ptr<Environment>;

struct List { std::vector<Value> items; };
struct Map { std::map<std::string, Value> items; };

struct Function
{
    std::string name;
    NodePtr node;                       // user function
    Env closure;
    std::function<Value(Args &)> native; // built-in function
};

struct Variable { Value value; bool isConst; };

struct Environment
{
    std::unordered_map<std::string, Variable> variables;
    Env parent;
};

struct PfmlError : std::runtime_error
{
    Value value;
    int line = 0;
    PfmlError(const std::string &message, Value value)
        : std::runtime_error(message), value(std::move(value)) {}
};

[[noreturn]] void fail(const std::string &message);
std::string toText(const Value &value, int depth = 0);
std::string typeName(const Value &value);
bool isTruthy(const Value &value);
double toNumber(const Value &value, const std::string &what);

class Runtime
{
public:
    explicit Runtime(std::string baseDirectory = ".");
    void run(const Program &program, bool echo = false);

private:
    Env globals;
    std::unordered_map<std::string, std::shared_ptr<Function>> builtins;
    std::set<std::string> imported;
    std::string baseDirectory;
    int depth = 0;

    void installBuiltins();
    void define(const std::string &name, std::function<Value(Args &)> native);

    void hoist(const std::vector<NodePtr> &statements, const Env &env);
    void execute(const NodePtr &node, const Env &env);
    void executeInner(const NodePtr &node, const Env &env);
    Value evaluate(const NodePtr &node, const Env &env);
    Value call(const Value &callee, Args &args);
    Variable &lookup(const std::string &name, const Env &env);
    void declare(const std::string &name, Value value, bool isConst, const Env &env);
    void importFile(const std::string &path);
    Value runForeign(const NodePtr &node, const Env &env, bool capture);
    int pageCount = 0;
};
