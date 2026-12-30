#include "Runtime.hpp"
#include "../lexer/Lexer.hpp"
#include "../parser/Parser.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <utility>

namespace
{
    struct ReturnSignal { Value value; };
    struct BreakSignal {};
    struct ContinueSignal {};

    Env childOf(const Env &parent)
    {
        auto env = std::make_shared<Environment>();
        env->parent = parent;
        return env;
    }

    std::size_t toIndex(const Value &value, std::size_t size)
    {
        double i = toNumber(value, "index");
        if (i < 0) i += static_cast<double>(size); // -1 is the last item
        if (i != std::floor(i) || i < 0 || i >= static_cast<double>(size))
            fail("index out of range");
        return static_cast<std::size_t>(i);
    }

    std::string toKey(const Value &value)
    {
        if (auto text = std::get_if<std::string>(&value)) return *text;
        fail("map key must be a string");
    }

    Value getItem(const Value &object, const Value &key)
    {
        if (auto list = std::get_if<std::shared_ptr<List>>(&object))
            return (*list)->items[toIndex(key, (*list)->items.size())];
        if (auto text = std::get_if<std::string>(&object))
            return std::string(1, (*text)[toIndex(key, text->size())]);
        if (auto map = std::get_if<std::shared_ptr<Map>>(&object))
        {
            auto found = (*map)->items.find(toKey(key));
            if (found == (*map)->items.end()) return Value{};
            return found->second;
        }
        fail("cannot index a " + typeName(object));
    }

    void setItem(const Value &object, const Value &key, Value value)
    {
        if (auto list = std::get_if<std::shared_ptr<List>>(&object))
            (*list)->items[toIndex(key, (*list)->items.size())] = std::move(value);
        else if (auto map = std::get_if<std::shared_ptr<Map>>(&object))
            (*map)->items[toKey(key)] = std::move(value);
        else
            fail("cannot change an item of a " + typeName(object));
    }

    Value apply(const std::string &op, const Value &a, const Value &b)
    {
        if (op == "==") return Value{a == b};
        if (op == "!=") return Value{a != b};

        if (op == "in")
        {
            if (auto list = std::get_if<std::shared_ptr<List>>(&b))
            {
                for (const auto &item : (*list)->items)
                    if (item == a) return Value{true};
                return Value{false};
            }
            if (auto map = std::get_if<std::shared_ptr<Map>>(&b))
                return Value{(*map)->items.count(toKey(a)) > 0};
            if (auto text = std::get_if<std::string>(&b))
                return Value{text->find(toText(a)) != std::string::npos};
            fail("'in' needs a list, map or string");
        }

        const std::string *x = std::get_if<std::string>(&a);
        const std::string *y = std::get_if<std::string>(&b);

        // "Age: " + 17 works
        if (op == "+" && (x || y)) return Value{toText(a) + toText(b)};

        if (x && y)
        {
            if (op == "<") return Value{*x < *y};
            if (op == ">") return Value{*x > *y};
            if (op == "<=") return Value{*x <= *y};
            if (op == ">=") return Value{*x >= *y};
        }

        double l = toNumber(a, "operator " + op);
        double r = toNumber(b, "operator " + op);
        if (op == "+") return Value{l + r};
        if (op == "-") return Value{l - r};
        if (op == "*") return Value{l * r};
        if (op == "/" || op == "%")
        {
            if (r == 0) fail("division by zero");
            return Value{op == "/" ? l / r : std::fmod(l, r)};
        }
        if (op == "<") return Value{l < r};
        if (op == ">") return Value{l > r};
        if (op == "<=") return Value{l <= r};
        if (op == ">=") return Value{l >= r};
        fail("unknown operator " + op);
    }
}

void fail(const std::string &message)
{
    throw PfmlError(message, Value{message});
}

std::string typeName(const Value &value)
{
    static const char *const names[] = {"null", "bool", "number", "string", "list", "map", "function"};
    return names[value.index()];
}

std::string toText(const Value &value, int depth)
{
    if (std::holds_alternative<std::monostate>(value)) return "null";
    if (auto b = std::get_if<bool>(&value)) return *b ? "true" : "false";
    if (auto s = std::get_if<std::string>(&value)) return *s;
    if (auto n = std::get_if<double>(&value))
    {
        std::ostringstream out;
        if (std::isfinite(*n) && std::floor(*n) == *n && std::fabs(*n) < 1e15)
            out << static_cast<long long>(*n);
        else
        {
            out.precision(15);
            out << *n;
        }
        return out.str();
    }
    if (depth > 16) return "..."; // a list that contains itself

    auto quoted = [&](const Value &item) {
        std::string text = toText(item, depth + 1);
        return std::holds_alternative<std::string>(item) ? "\"" + text + "\"" : text;
    };
    if (auto list = std::get_if<std::shared_ptr<List>>(&value))
    {
        std::string out = "[";
        for (const auto &item : (*list)->items)
        {
            if (out.size() > 1) out += ", ";
            out += quoted(item);
        }
        return out + "]";
    }
    if (auto map = std::get_if<std::shared_ptr<Map>>(&value))
    {
        std::string out = "{";
        for (const auto &[key, item] : (*map)->items)
        {
            if (out.size() > 1) out += ", ";
            out += key + ": " + quoted(item);
        }
        return out + "}";
    }
    return "<function " + std::get<std::shared_ptr<Function>>(value)->name + ">";
}

bool isTruthy(const Value &value)
{
    if (std::holds_alternative<std::monostate>(value)) return false;
    if (auto b = std::get_if<bool>(&value)) return *b;
    if (auto n = std::get_if<double>(&value)) return *n != 0;
    if (auto s = std::get_if<std::string>(&value)) return !s->empty();
    return true;
}

double toNumber(const Value &value, const std::string &what)
{
    if (auto n = std::get_if<double>(&value)) return *n;
    fail(what + " needs a number, got " + typeName(value));
}

Runtime::Runtime(std::string baseDirectory)
    : globals(std::make_shared<Environment>()), baseDirectory(std::move(baseDirectory))
{
    installBuiltins();
}

void Runtime::define(const std::string &name, std::function<Value(Args &)> native)
{
    auto function = std::make_shared<Function>();
    function->name = name;
    function->native = std::move(native);
    builtins[name] = function;
}

Variable &Runtime::lookup(const std::string &name, const Env &env)
{
    for (Environment *scope = env.get(); scope; scope = scope->parent.get())
    {
        auto found = scope->variables.find(name);
        if (found != scope->variables.end()) return found->second;
    }
    fail("undefined variable: " + name);
}

void Runtime::declare(const std::string &name, Value value, bool isConst, const Env &env)
{
    if (!env->variables.emplace(name, Variable{std::move(value), isConst}).second)
        fail("already declared: " + name);
}

// Functions can be called before the line where they are written.
void Runtime::hoist(const std::vector<NodePtr> &statements, const Env &env)
{
    for (const auto &node : statements)
    {
        if (node->kind != Kind::FuncDecl) continue;
        auto function = std::make_shared<Function>();
        function->name = node->text;
        function->node = node->kids[0];
        function->closure = env;
        declare(node->text, Value{function}, true, env);
    }
}

void Runtime::run(const Program &program, bool echo)
{
    hoist(program.statements, globals);
    for (const auto &node : program.statements)
    {
        if (echo && node->kind == Kind::ExprStmt && node->kids[0]->kind != Kind::Foreign)
        {
            Value result = evaluate(node->kids[0], globals);
            if (!std::holds_alternative<std::monostate>(result))
                std::cout << toText(result) << '\n';
        }
        else
            execute(node, globals);
    }
}

void Runtime::execute(const NodePtr &node, const Env &env)
{
    try
    {
        executeInner(node, env);
    }
    catch (PfmlError &error)
    {
        if (error.line == 0) error.line = node->line;
        throw;
    }
}

void Runtime::executeInner(const NodePtr &node, const Env &env)
{
    switch (node->kind)
    {
    case Kind::Let:
        declare(node->text, evaluate(node->kids[0], env), node->isConst, env);
        break;

    case Kind::FuncDecl: // already hoisted
        break;

    case Kind::Assign:
    {
        const NodePtr &target = node->kids[0];
        const std::string op = node->text.substr(0, node->text.size() - 1);

        if (target->kind == Kind::Variable)
        {
            Value value = evaluate(node->kids[1], env);
            Variable &variable = lookup(target->text, env);
            if (variable.isConst) fail("cannot change a constant: " + target->text);
            variable.value = op.empty() ? value : apply(op, variable.value, value);
        }
        else
        {
            Value object = evaluate(target->kids[0], env);
            Value key = target->kind == Kind::Index ? evaluate(target->kids[1], env)
                                                    : Value{target->text};
            Value value = evaluate(node->kids[1], env);
            if (!op.empty()) value = apply(op, getItem(object, key), value);
            setItem(object, key, std::move(value));
        }
        break;
    }

    case Kind::ExprStmt:
        if (node->kids[0]->kind == Kind::Foreign)
            runForeign(node->kids[0], env, false); // output goes to the screen
        else
            evaluate(node->kids[0], env);
        break;

    case Kind::Block:
    {
        Env scope = childOf(env);
        hoist(node->kids, scope);
        for (const auto &child : node->kids) execute(child, scope);
        break;
    }

    case Kind::If:
        if (isTruthy(evaluate(node->kids[0], env)))
            execute(node->kids[1], env);
        else if (node->kids.size() > 2)
            execute(node->kids[2], env);
        break;

    case Kind::While:
        while (isTruthy(evaluate(node->kids[0], env)))
        {
            try { execute(node->kids[1], env); }
            catch (const BreakSignal &) { break; }
            catch (const ContinueSignal &) {}
        }
        break;

    case Kind::For:
    {
        Env scope = childOf(env);
        if (node->kids[0]) execute(node->kids[0], scope);
        while (!node->kids[1] || isTruthy(evaluate(node->kids[1], scope)))
        {
            try { execute(node->kids[3], scope); }
            catch (const BreakSignal &) { break; }
            catch (const ContinueSignal &) {}
            if (node->kids[2]) execute(node->kids[2], scope);
        }
        break;
    }

    case Kind::ForIn:
    {
        Value source = evaluate(node->kids[0], env);
        std::vector<Value> items;
        if (auto list = std::get_if<std::shared_ptr<List>>(&source))
            items = (*list)->items;
        else if (auto map = std::get_if<std::shared_ptr<Map>>(&source))
            for (const auto &entry : (*map)->items) items.push_back(Value{entry.first});
        else if (auto text = std::get_if<std::string>(&source))
            for (char c : *text) items.push_back(Value{std::string(1, c)});
        else
            fail("for-in needs a list, map or string");

        for (const auto &item : items)
        {
            Env scope = childOf(env);
            declare(node->text, item, false, scope);
            try { execute(node->kids[1], scope); }
            catch (const BreakSignal &) { break; }
            catch (const ContinueSignal &) {}
        }
        break;
    }

    case Kind::Break: throw BreakSignal{};
    case Kind::Continue: throw ContinueSignal{};

    case Kind::Return:
        throw ReturnSignal{node->kids.empty() ? Value{} : evaluate(node->kids[0], env)};

    case Kind::Throw:
    {
        Value value = evaluate(node->kids[0], env);
        throw PfmlError(toText(value), value);
    }

    case Kind::Try:
        try
        {
            execute(node->kids[0], env);
        }
        catch (const PfmlError &error)
        {
            Env scope = childOf(env);
            declare(node->text, error.value, false, scope);
            execute(node->kids[1], scope);
        }
        break;

    case Kind::Import:
        importFile(node->text);
        break;

    default:
        fail("unknown statement");
    }
}

Value Runtime::evaluate(const NodePtr &node, const Env &env)
{
    switch (node->kind)
    {
    case Kind::Number: return Value{node->number};
    case Kind::String: return Value{node->text};
    case Kind::Bool: return Value{node->number != 0};
    case Kind::Null: return Value{};
    case Kind::Foreign: return runForeign(node, env, true); // returns the output

    case Kind::Variable:
    {
        // user variables win over built-ins
        for (Environment *scope = env.get(); scope; scope = scope->parent.get())
        {
            auto found = scope->variables.find(node->text);
            if (found != scope->variables.end()) return found->second.value;
        }
        auto builtin = builtins.find(node->text);
        if (builtin != builtins.end()) return Value{builtin->second};
        fail("undefined variable: " + node->text);
    }

    case Kind::ListLit:
    {
        auto list = std::make_shared<List>();
        for (const auto &child : node->kids) list->items.push_back(evaluate(child, env));
        return Value{list};
    }

    case Kind::MapLit:
    {
        auto map = std::make_shared<Map>();
        for (std::size_t i = 0; i + 1 < node->kids.size(); i += 2)
            map->items[node->kids[i]->text] = evaluate(node->kids[i + 1], env);
        return Value{map};
    }

    case Kind::Function:
    {
        auto function = std::make_shared<Function>();
        function->name = node->text;
        function->node = node;
        function->closure = env;
        return Value{function};
    }

    case Kind::Unary:
    {
        Value right = evaluate(node->kids[0], env);
        if (node->text == "!") return Value{!isTruthy(right)};
        return Value{-toNumber(right, "unary '-'")};
    }

    case Kind::Binary:
    {
        Value left = evaluate(node->kids[0], env);
        Value right = evaluate(node->kids[1], env);
        return apply(node->text, left, right);
    }

    case Kind::Logical:
    {
        bool left = isTruthy(evaluate(node->kids[0], env));
        if (node->text == "or" ? left : !left) return Value{left};
        return Value{isTruthy(evaluate(node->kids[1], env))};
    }

    case Kind::Index:
    {
        Value object = evaluate(node->kids[0], env);
        Value key = evaluate(node->kids[1], env);
        return getItem(object, key);
    }

    case Kind::Member:
        return getItem(evaluate(node->kids[0], env), Value{node->text});

    case Kind::Call:
    {
        const NodePtr &target = node->kids[0];
        Value callee;
        Args args;

        if (target->kind == Kind::Member)
        {
            // map.method(...) or value.builtin(...)
            Value object = evaluate(target->kids[0], env);
            auto map = std::get_if<std::shared_ptr<Map>>(&object);
            if (map && (*map)->items.count(target->text))
                callee = (*map)->items[target->text];
            else
            {
                auto builtin = builtins.find(target->text);
                if (builtin == builtins.end()) fail("unknown method: " + target->text);
                callee = Value{builtin->second};
                args.push_back(object);
            }
        }
        else
            callee = evaluate(target, env);

        for (std::size_t i = 1; i < node->kids.size(); ++i)
            args.push_back(evaluate(node->kids[i], env));
        return call(callee, args);
    }

    default:
        fail("unknown expression");
    }
}

Value Runtime::call(const Value &callee, Args &args)
{
    auto holder = std::get_if<std::shared_ptr<Function>>(&callee);
    if (!holder) fail("cannot call a " + typeName(callee));
    std::shared_ptr<Function> function = *holder;

    if (function->native) return function->native(args);

    const NodePtr &node = function->node;
    if (args.size() != node->params.size())
        fail(function->name + " expects " + std::to_string(node->params.size()) +
             " argument(s), got " + std::to_string(args.size()));
    if (depth >= 1000) fail("recursion is too deep");

    Env scope = childOf(function->closure);
    for (std::size_t i = 0; i < args.size(); ++i)
        declare(node->params[i], args[i], false, scope);

    struct DepthGuard
    {
        int &depth;
        explicit DepthGuard(int &d) : depth(d) { ++depth; }
        ~DepthGuard() { --depth; }
    } guard(depth);

    try
    {
        execute(node->kids[0], scope);
    }
    catch (const ReturnSignal &signal)
    {
        return signal.value;
    }
    return Value{};
}

void Runtime::importFile(const std::string &path)
{
    namespace fs = std::filesystem;
    fs::path full = fs::path(baseDirectory) / path;
    std::ifstream file(full);
    if (!file) fail("cannot import: " + path);

    std::string key = fs::weakly_canonical(full).string();
    if (!imported.insert(key).second) return; // only once

    std::stringstream buffer;
    buffer << file.rdbuf();

    const std::string saved = baseDirectory;
    baseDirectory = full.parent_path().string();
    Parser parser(Lexer(buffer.str()).tokenize());
    run(parser.parse());
    baseDirectory = saved;
}
