#include "lexer/Lexer.hpp"
#include "parser/Parser.hpp"
#include "runtime/Runtime.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace
{
    const char *const version = "PFML 10.0.0";

    void report(const std::exception &error)
    {
        std::cerr << "[PFML Error] ";
        if (auto pfml = dynamic_cast<const PfmlError *>(&error); pfml && pfml->line)
            std::cerr << "line " << pfml->line << ": ";
        std::cerr << error.what() << '\n';
    }

    // true while brackets are still open, so the REPL keeps reading
    bool isOpen(const std::string &source)
    {
        int depth = 0;
        try
        {
            for (const Token &t : Lexer(source).tokenize())
            {
                if (t.type != TokenType::Symbol) continue;
                if (t.value == "{" || t.value == "(" || t.value == "[") ++depth;
                if (t.value == "}" || t.value == ")" || t.value == "]") --depth;
            }
        }
        catch (const std::exception &error)
        {
            // an unclosed <lang> block: keep reading lines
            return std::string(error.what()).find("missing </") != std::string::npos;
        }
        return depth > 0;
    }

    int repl()
    {
        std::cout << version << "  (type 'exit' to quit)\n";
        Runtime runtime;
        std::string source, line;
        while (std::cout << (source.empty() ? ">>> " : "... ") && std::getline(std::cin, line))
        {
            if (source.empty() && line == "exit") break;
            source += line + "\n";
            if (isOpen(source)) continue;
            try
            {
                Parser parser(Lexer(source).tokenize());
                runtime.run(parser.parse(), true);
            }
            catch (const std::exception &error) { report(error); }
            source.clear();
        }
        return 0;
    }
}

int main(int argc, char *argv[])
{
    if (argc < 2) return repl();

    const std::filesystem::path path = argv[1];
    if (path.string() == "--version")
    {
        std::cout << version << '\n';
        return 0;
    }
    if (path.extension() != ".pfml")
    {
        std::cerr << "[PFML Error] Expected a .pfml file.\n";
        return 1;
    }

    std::ifstream file(path);
    if (!file)
    {
        std::cerr << "[PFML Error] Cannot open file: " << path.string() << '\n';
        return 1;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();

    try
    {
        Parser parser(Lexer(buffer.str()).tokenize());
        Runtime runtime(path.has_parent_path() ? path.parent_path().string() : ".");
        runtime.run(parser.parse());
    }
    catch (const std::exception &error)
    {
        report(error);
        return 1;
    }
    return 0;
}
