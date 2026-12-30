#pragma once

#include <memory>
#include <string>
#include <vector>

enum class Kind
{
    // expressions
    Number, String, Bool, Null, Variable, ListLit, MapLit,
    Unary, Binary, Logical, Call, Index, Member, Function, Foreign,
    // statements
    Let, FuncDecl, Assign, ExprStmt, Block, If, While, For, ForIn,
    Break, Continue, Return, Throw, Try, Import
};

struct Node;
using NodePtr = std::shared_ptr<Node>;

struct Node
{
    Kind kind;
    int line = 0;
    std::string text;                // name, operator or string value
    double number = 0;               // number or boolean literal
    bool isConst = false;
    std::vector<std::string> params; // function parameters
    std::vector<NodePtr> kids;       // children (may hold nullptr)
};

struct Program
{
    std::vector<NodePtr> statements;
};
