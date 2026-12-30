#include "Runtime.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>

namespace
{
    void need(const Args &args, std::size_t count, const char *name)
    {
        if (args.size() != count)
            fail(std::string(name) + " expects " + std::to_string(count) + " argument(s)");
    }

    std::string &text(Value &value)
    {
        if (auto s = std::get_if<std::string>(&value)) return *s;
        fail("string expected, got " + typeName(value));
    }

    std::vector<Value> &items(Value &value)
    {
        if (auto list = std::get_if<std::shared_ptr<List>>(&value)) return (*list)->items;
        fail("list expected, got " + typeName(value));
    }

    Value listOf(std::vector<Value> values)
    {
        auto list = std::make_shared<List>();
        list->items = std::move(values);
        return Value{list};
    }
}

void Runtime::installBuiltins()
{
    define("print", [](Args &a) {
        for (std::size_t i = 0; i < a.size(); ++i)
            std::cout << (i ? " " : "") << toText(a[i]);
        std::cout << '\n';
        return Value{};
    });
    define("input", [](Args &a) {
        if (!a.empty()) std::cout << toText(a[0]) << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) fail("failed to read input");
        return Value{line};
    });
    define("str", [](Args &a) { need(a, 1, "str"); return Value{toText(a[0])}; });
    define("type", [](Args &a) { need(a, 1, "type"); return Value{typeName(a[0])}; });
    define("num", [](Args &a) {
        need(a, 1, "num");
        if (std::holds_alternative<double>(a[0])) return a[0];
        const std::string source = text(a[0]);
        try
        {
            std::size_t used = 0;
            double result = std::stod(source, &used);
            if (used == source.size()) return Value{result};
        }
        catch (const std::exception &) {}
        fail("not a number: " + source);
    });
    define("len", [](Args &a) {
        need(a, 1, "len");
        if (auto s = std::get_if<std::string>(&a[0])) return Value{static_cast<double>(s->size())};
        if (auto m = std::get_if<std::shared_ptr<Map>>(&a[0])) return Value{static_cast<double>((*m)->items.size())};
        return Value{static_cast<double>(items(a[0]).size())};
    });
    define("assert", [](Args &a) {
        if (a.empty() || !isTruthy(a[0]))
            fail(a.size() > 1 ? "assert failed: " + toText(a[1]) : "assert failed");
        return Value{};
    });

    // terminal colors: color("salom", "green")
    define("color", [](Args &a) {
        need(a, 2, "color");
        static const std::map<std::string, std::string> codes = {
            {"red", "31"}, {"green", "32"}, {"yellow", "33"}, {"blue", "34"},
            {"purple", "35"}, {"cyan", "36"}, {"bold", "1"}};
        auto found = codes.find(text(a[1]));
        if (found == codes.end()) fail("unknown color: " + text(a[1]));
        return Value{"\033[" + found->second + "m" + toText(a[0]) + "\033[0m"};
    });

    // lists
    define("push", [](Args &a) { need(a, 2, "push"); items(a[0]).push_back(a[1]); return a[0]; });
    define("pop", [](Args &a) {
        need(a, 1, "pop");
        auto &list = items(a[0]);
        if (list.empty()) fail("pop from an empty list");
        Value last = list.back();
        list.pop_back();
        return last;
    });
    define("range", [](Args &a) {
        if (a.empty() || a.size() > 3) fail("range(end) or range(start, end, step)");
        double start = a.size() > 1 ? toNumber(a[0], "range") : 0;
        double end = toNumber(a[a.size() > 1 ? 1 : 0], "range");
        double step = a.size() > 2 ? toNumber(a[2], "range") : 1;
        if (step == 0) fail("range step cannot be 0");
        std::vector<Value> out;
        for (double i = start; step > 0 ? i < end : i > end; i += step)
        {
            if (out.size() >= 10000000) fail("range is too large");
            out.push_back(Value{i});
        }
        return listOf(std::move(out));
    });
    define("sort", [](Args &a) {
        need(a, 1, "sort");
        std::vector<Value> out = items(a[0]);
        for (const auto &v : out)
            if (v.index() != out.front().index() || (v.index() != 2 && v.index() != 3))
                fail("sort needs only numbers or only strings");
        std::sort(out.begin(), out.end());
        return listOf(std::move(out));
    });
    define("reverse", [](Args &a) {
        need(a, 1, "reverse");
        std::vector<Value> out = items(a[0]);
        std::reverse(out.begin(), out.end());
        return listOf(std::move(out));
    });
    define("map", [this](Args &a) {
        need(a, 2, "map");
        std::vector<Value> out, source = items(a[0]);
        for (const auto &v : source) { Args args{v}; out.push_back(call(a[1], args)); }
        return listOf(std::move(out));
    });
    define("filter", [this](Args &a) {
        need(a, 2, "filter");
        std::vector<Value> out, source = items(a[0]);
        for (const auto &v : source) { Args args{v}; if (isTruthy(call(a[1], args))) out.push_back(v); }
        return listOf(std::move(out));
    });
    define("reduce", [this](Args &a) {
        need(a, 3, "reduce");
        Value total = a[2];
        std::vector<Value> source = items(a[0]);
        for (const auto &v : source) { Args args{total, v}; total = call(a[1], args); }
        return total;
    });

    // maps
    define("keys", [](Args &a) {
        need(a, 1, "keys");
        auto map = std::get_if<std::shared_ptr<Map>>(&a[0]);
        if (!map) fail("keys needs a map");
        std::vector<Value> out;
        for (const auto &entry : (*map)->items) out.push_back(Value{entry.first});
        return listOf(std::move(out));
    });

    // strings
    define("split", [](Args &a) {
        need(a, 2, "split");
        const std::string source = text(a[0]), separator = text(a[1]);
        if (separator.empty()) fail("split separator cannot be empty");
        std::vector<Value> out;
        std::size_t start = 0, found;
        while ((found = source.find(separator, start)) != std::string::npos)
        {
            out.push_back(Value{source.substr(start, found - start)});
            start = found + separator.size();
        }
        out.push_back(Value{source.substr(start)});
        return listOf(std::move(out));
    });
    define("join", [](Args &a) {
        need(a, 2, "join");
        std::string out;
        const auto &list = items(a[0]);
        for (std::size_t i = 0; i < list.size(); ++i)
            out += (i ? text(a[1]) : std::string()) + toText(list[i]);
        return Value{out};
    });
    define("upper", [](Args &a) {
        need(a, 1, "upper");
        std::string s = text(a[0]);
        for (char &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return Value{s};
    });
    define("lower", [](Args &a) {
        need(a, 1, "lower");
        std::string s = text(a[0]);
        for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return Value{s};
    });

    // math
    auto math = [this](const char *name, double (*f)(double)) {
        define(name, [name, f](Args &a) { need(a, 1, name); return Value{f(toNumber(a[0], name))}; });
    };
    math("abs", [](double x) { return std::fabs(x); });
    math("floor", [](double x) { return std::floor(x); });
    math("ceil", [](double x) { return std::ceil(x); });
    math("round", [](double x) { return std::round(x); });
    math("sqrt", [](double x) { return std::sqrt(x); });
    define("pow", [](Args &a) {
        need(a, 2, "pow");
        return Value{std::pow(toNumber(a[0], "pow"), toNumber(a[1], "pow"))};
    });
    define("random", [](Args &a) {
        need(a, 0, "random");
        static std::mt19937 engine{std::random_device{}()};
        return Value{std::uniform_real_distribution<double>(0, 1)(engine)};
    });
    define("clock", [](Args &a) {
        need(a, 0, "clock");
        auto now = std::chrono::steady_clock::now().time_since_epoch();
        return Value{std::chrono::duration<double>(now).count()};
    });

    // files
    define("read_file", [](Args &a) {
        need(a, 1, "read_file");
        std::ifstream file(text(a[0]), std::ios::binary);
        if (!file) fail("cannot read: " + text(a[0]));
        std::stringstream buffer;
        buffer << file.rdbuf();
        return Value{buffer.str()};
    });
    define("write_file", [](Args &a) {
        need(a, 2, "write_file");
        std::ofstream file(text(a[0]), std::ios::binary);
        if (!(file << toText(a[1]))) fail("cannot write: " + text(a[0]));
        return Value{};
    });
}
