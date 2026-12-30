// Runs <lang>...</lang> blocks with the tools installed on this computer.
#include "Runtime.hpp"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>

namespace fs = std::filesystem;

namespace
{
    // Removes the indentation shared by all lines (Python needs this).
    std::string dedent(const std::string &code)
    {
        std::istringstream in(code);
        std::vector<std::string> lines;
        std::string line;
        std::size_t common = std::string::npos;
        while (std::getline(in, line))
        {
            std::size_t first = line.find_first_not_of(" \t\r");
            if (first == std::string::npos) line.clear();
            else if (first < common) common = first;
            lines.push_back(line);
        }
        std::string out;
        for (const auto &l : lines)
        {
            if (l.empty() && out.empty()) continue; // leading blank lines
            out += (l.empty() ? l : l.substr(common)) + "\n";
        }
        return out;
    }

    std::string quote(const fs::path &path) { return "\"" + path.string() + "\""; }

    int shell(const std::string &command)
    {
        std::cout << std::flush;
#ifdef _WIN32
        return std::system(("\"" + command + "\"").c_str()); // cmd strips one pair
#else
        return std::system(command.c_str());
#endif
    }

    void save(const fs::path &path, const std::string &content)
    {
        std::ofstream file(path, std::ios::binary);
        if (!(file << content)) fail("cannot write: " + path.string());
    }

    // Source files live next to the script, so local modules, headers and
    // node_modules are found. They are deleted after the block has run.
    struct TempFile
    {
        fs::path path;
        ~TempFile()
        {
            std::error_code ignored;
            fs::remove(path, ignored);
        }
    };

    struct TempDir
    {
        fs::path path;
        TempDir()
        {
            std::random_device random;
            do path = fs::temp_directory_path() / ("pfml-" + std::to_string(random()));
            while (!fs::create_directory(path));
        }
        ~TempDir()
        {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    };
}

Value Runtime::runForeign(const NodePtr &node, const Env &env, bool capture)
{
    const std::string &language = node->text;
    const std::string &raw = node->params[0];

    // ${{name}} is replaced with the PFML variable
    std::string code;
    std::size_t done = 0, start;
    while ((start = raw.find("${{", done)) != std::string::npos)
    {
        std::size_t end = raw.find("}}", start + 3);
        if (end == std::string::npos) break;
        std::string name = raw.substr(start + 3, end - start - 3);
        while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front()))) name.erase(0, 1);
        while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) name.pop_back();
        code += raw.substr(done, start - done) + toText(lookup(name, env).value);
        done = end + 2;
    }
    code = dedent(code + raw.substr(done));

    if (language == "html")
    {
        if (code.rfind("<!", 0) != 0) code = "<!doctype html>\n<meta charset=\"utf-8\">\n" + code;
        if (capture) return Value{code};

        fs::path page = "pfml_page_" + std::to_string(++pageCount) + ".html";
        save(page, code);
        std::cout << "HTML saved: " << page.string() << '\n';
#if defined(_WIN32)
        shell("start \"\" " + quote(page));
#elif defined(__APPLE__)
        shell("open " + quote(page));
#else
        shell("xdg-open " + quote(page));
#endif
        return Value{};
    }

    TempDir dir;
#ifdef _WIN32
    const std::string python = "python";
    const fs::path program = dir.path / "program.exe";
#else
    const std::string python = "python3";
    const fs::path program = dir.path / "program";
#endif

    std::string file, runner, compiler;
    if (language == "py" || language == "python") { file = "main.py"; runner = python; }
    else if (language == "js") { file = "main.js"; runner = "node"; }
    else if (language == "ts") { file = "main.ts"; runner = "tsx"; }
    else if (language == "java") { file = "Main.java"; runner = "java"; }
    else if (language == "cs" || language == "csharp" || language == "c#") { file = "main.cs"; runner = "dotnet run"; }
    else if (language == "c") { file = "main.c"; compiler = "gcc"; }
    else { file = "main.cpp"; compiler = "g++ -std=c++20"; }

    const std::string id = dir.path.filename().string();
    TempFile temp{fs::path(baseDirectory) / (".pfml_tmp_" + id + fs::path(file).extension().string())};
    const fs::path &source = temp.path;
    save(source, code);
    const std::string flags = node->params[1].empty() ? "" : " " + node->params[1];

    const std::string help = "<" + language + "> block failed (is '" +
                             (compiler.empty() ? runner : compiler) + "' installed?)";
    std::string command;
    if (compiler.empty())
        command = runner + flags + " " + quote(source);
    else
    {
        if (shell(compiler + " " + quote(source) + " -o " + quote(program) + flags) != 0) fail(help);
        command = quote(program);
    }

    const fs::path output = dir.path / "output.txt";
    if (capture) command += " > " + quote(output);
    if (shell(command) != 0) fail(help);
    if (!capture) return Value{};

    std::ifstream in(output);
    std::stringstream buffer;
    buffer << in.rdbuf();
    std::string result = buffer.str();
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r')) result.pop_back();
    return Value{result};
}
