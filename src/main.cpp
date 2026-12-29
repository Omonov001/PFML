
#include "lexer/Lexer.hpp"
#include "parser/Parser.hpp"
#include "runtime/Runtime.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <exception>

int main(int argc, char *argv[])
{
    std::cout << "PFML Language v0.4.0\n";

    // Check command-line arguments
    if (argc < 2)
    {
        std::cout << "Usage: pfml <file.pfml>\n";
        return 1;
    }

    const std::string filePath = argv[1];

    // Check file extension
    if (
        filePath.size() < 5 ||
        filePath.substr(filePath.size() - 5) != ".pfml")
    {
        std::cerr << "[PFML Error] Expected a .pfml file.\n";
        return 1;
    }

    // Open source file
    std::ifstream file(filePath);

    if (!file.is_open())
    {
        std::cerr << "[PFML Error] Cannot open file: "
                  << filePath << '\n';
        return 1;
    }

    // Read source code
    std::stringstream buffer;
    buffer << file.rdbuf();

    const std::string source = buffer.str();
    file.close();

    try
    {
        // Lexer
        Lexer lexer(source);
        auto tokens = lexer.tokenize();

        // Parser
        Parser parser(std::move(tokens));
        Program program = parser.parse();

        // Runtime
        Runtime runtime;
        runtime.run(program);
    }
    catch (const std::exception &error)
    {
        std::cerr << "[PFML Error] "
                  << error.what() << '\n';

        return 1;
    }

    return 0;
}
