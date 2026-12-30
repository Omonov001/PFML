#include "Parser.hpp"

#include <stdexcept>
#include <utility>

Parser::Parser(std::vector<Token> tokens) : tokens(std::move(tokens)) {}

const Token &Parser::peek() const { return tokens[current]; }
bool Parser::isAtEnd() const { return peek().type == TokenType::EndOfFile; }

Token Parser::advance()
{
    Token token = tokens[current];
    if (!isAtEnd()) ++current;
    return token;
}

bool Parser::check(const std::string &symbol) const
{
    return peek().type == TokenType::Symbol && peek().value == symbol;
}

bool Parser::match(const std::string &symbol)
{
    if (!check(symbol)) return false;
    advance();
    return true;
}

bool Parser::match(TokenType type)
{
    if (peek().type != type) return false;
    advance();
    return true;
}

void Parser::error(const std::string &message) const
{
    throw std::runtime_error(
        "line " + std::to_string(peek().line) + ", column " +
        std::to_string(peek().column) + ": " + message);
}

void Parser::expect(const std::string &symbol)
{
    if (!match(symbol)) error("'" + symbol + "' expected");
}

std::string Parser::identifier(const std::string &what)
{
    if (peek().type != TokenType::Identifier) error(what + " expected");
    return advance().value;
}

// Semicolons are optional: a new line or '}' also ends a statement.
void Parser::endStatement()
{
    if (match(";")) return;
    if (peek().newlineBefore || check("}") || isAtEnd()) return;
    error("';' or new line expected");
}

NodePtr Parser::make(Kind kind, int line) const
{
    auto node = std::make_shared<Node>();
    node->kind = kind;
    node->line = line;
    return node;
}

Program Parser::parse()
{
    Program program;
    while (!isAtEnd())
    {
        if (match(";")) continue;
        program.statements.push_back(statement());
    }
    return program;
}

NodePtr Parser::block()
{
    NodePtr node = make(Kind::Block, peek().line);
    expect("{");
    while (!check("}") && !isAtEnd())
    {
        if (match(";")) continue;
        node->kids.push_back(statement());
    }
    expect("}");
    return node;
}

NodePtr Parser::loopBody()
{
    ++loopDepth;
    NodePtr body = block();
    --loopDepth;
    return body;
}

NodePtr Parser::ifTail(int line)
{
    NodePtr node = make(Kind::If, line);
    expect("(");
    node->kids.push_back(expression());
    expect(")");
    node->kids.push_back(block());

    int next = peek().line;
    if (match(TokenType::ElseIf))
        node->kids.push_back(ifTail(next));
    else if (match(TokenType::Else))
        node->kids.push_back(match(TokenType::If) ? ifTail(next) : block());
    return node;
}

NodePtr Parser::functionRest(const std::string &name, int line)
{
    NodePtr node = make(Kind::Function, line);
    node->text = name;
    expect("(");
    if (!check(")"))
    {
        do
        {
            std::string parameter = identifier("parameter name");
            for (const auto &existing : node->params)
                if (existing == parameter) error("duplicate parameter: " + parameter);
            node->params.push_back(parameter);
        } while (match(","));
    }
    expect(")");

    int savedLoops = loopDepth;
    loopDepth = 0;
    ++functionDepth;
    if (match("=>"))
    {
        NodePtr body = make(Kind::Return, peek().line);
        body->kids.push_back(expression());
        node->kids.push_back(body);
    }
    else
        node->kids.push_back(block());
    --functionDepth;
    loopDepth = savedLoops;
    return node;
}

// let / const / assignment / expression (without the terminator)
NodePtr Parser::simpleStatement()
{
    int line = peek().line;
    bool isConst = peek().type == TokenType::Const;

    if (match(TokenType::Let) || match(TokenType::Const))
    {
        NodePtr node = make(Kind::Let, line);
        node->isConst = isConst;
        node->text = identifier("variable name");
        expect("=");
        node->kids.push_back(expression());
        return node;
    }

    NodePtr target = expression();

    if (check("=") || check("+=") || check("-=") || check("*=") || check("/=") || check("%="))
    {
        if (target->kind != Kind::Variable && target->kind != Kind::Index && target->kind != Kind::Member)
            error("cannot assign to this expression");
        NodePtr node = make(Kind::Assign, line);
        node->text = advance().value;
        node->kids = {target, expression()};
        return node;
    }

    NodePtr node = make(Kind::ExprStmt, line);
    node->kids.push_back(target);
    return node;
}

NodePtr Parser::statement()
{
    int line = peek().line;

    if (check("{")) return block();

    if (peek().type == TokenType::Function && tokens[current + 1].type == TokenType::Identifier)
    {
        advance();
        NodePtr node = make(Kind::FuncDecl, line);
        node->text = identifier("function name");
        node->kids.push_back(functionRest(node->text, line));
        return node;
    }

    if (match(TokenType::If)) return ifTail(line);

    if (match(TokenType::While))
    {
        NodePtr node = make(Kind::While, line);
        expect("(");
        node->kids.push_back(expression());
        expect(")");
        node->kids.push_back(loopBody());
        return node;
    }

    if (match(TokenType::For))
    {
        expect("(");
        // for (x in items)
        if (peek().type == TokenType::Identifier && tokens[current + 1].type == TokenType::In)
        {
            NodePtr node = make(Kind::ForIn, line);
            node->text = advance().value;
            advance();
            node->kids.push_back(expression());
            expect(")");
            node->kids.push_back(loopBody());
            return node;
        }
        // for (init; condition; step)
        NodePtr node = make(Kind::For, line);
        node->kids.push_back(check(";") ? nullptr : simpleStatement());
        expect(";");
        node->kids.push_back(check(";") ? nullptr : expression());
        expect(";");
        node->kids.push_back(check(")") ? nullptr : simpleStatement());
        expect(")");
        node->kids.push_back(loopBody());
        return node;
    }

    if (peek().type == TokenType::Break || peek().type == TokenType::Continue)
    {
        if (loopDepth == 0) error("'break' and 'continue' only work inside a loop");
        NodePtr node = make(advance().type == TokenType::Break ? Kind::Break : Kind::Continue, line);
        endStatement();
        return node;
    }

    if (match(TokenType::Return))
    {
        if (functionDepth == 0) error("'return' only works inside a function");
        NodePtr node = make(Kind::Return, line);
        if (!(check(";") || check("}") || isAtEnd() || peek().newlineBefore))
            node->kids.push_back(expression());
        endStatement();
        return node;
    }

    if (match(TokenType::Throw))
    {
        NodePtr node = make(Kind::Throw, line);
        node->kids.push_back(expression());
        endStatement();
        return node;
    }

    if (match(TokenType::Try))
    {
        NodePtr node = make(Kind::Try, line);
        node->kids.push_back(block());
        if (!match(TokenType::Catch)) error("'catch' expected");
        expect("(");
        node->text = identifier("error name");
        expect(")");
        node->kids.push_back(block());
        return node;
    }

    if (match(TokenType::Import))
    {
        if (peek().type != TokenType::String) error("file name in quotes expected");
        NodePtr node = make(Kind::Import, line);
        node->text = advance().value;
        endStatement();
        return node;
    }

    NodePtr node = simpleStatement();
    endStatement();
    return node;
}

NodePtr Parser::expression() { return binary(0); }

// Precedence climbing: or, and, equality, comparison, +-, */%
NodePtr Parser::binary(int level)
{
    if (level == 6) return unary();

    NodePtr left = binary(level + 1);
    while (true)
    {
        const Token &t = peek();
        const std::string &v = t.value;
        bool symbol = t.type == TokenType::Symbol;
        bool hit = false;
        switch (level)
        {
        case 0: hit = t.type == TokenType::Or || (symbol && v == "||"); break;
        case 1: hit = t.type == TokenType::And || (symbol && v == "&&"); break;
        case 2: hit = symbol && (v == "==" || v == "!="); break;
        case 3: hit = (symbol && (v == "<" || v == ">" || v == "<=" || v == ">=")) || t.type == TokenType::In; break;
        case 4: hit = symbol && (v == "+" || v == "-"); break;
        default: hit = symbol && (v == "*" || v == "/" || v == "%"); break;
        }
        if (!hit) return left;

        NodePtr node = make(level < 2 ? Kind::Logical : Kind::Binary, t.line);
        node->text = level == 0 ? "or" : level == 1 ? "and" : v;
        advance();
        NodePtr right = binary(level + 1);
        node->kids = {left, right};
        left = node;
    }
}

NodePtr Parser::unary()
{
    if (check("!") || check("-") || peek().type == TokenType::Not)
    {
        NodePtr node = make(Kind::Unary, peek().line);
        node->text = advance().value == "-" ? "-" : "!";
        node->kids.push_back(unary());
        return node;
    }
    return postfix();
}

NodePtr Parser::postfix()
{
    NodePtr expr = primary();
    while (true)
    {
        int line = peek().line;
        // '(' and '[' must be on the same line, because ';' is optional.
        if (!peek().newlineBefore && match("("))
        {
            NodePtr node = make(Kind::Call, line);
            node->kids.push_back(expr);
            while (!check(")"))
            {
                node->kids.push_back(expression());
                if (!match(",")) break;
            }
            expect(")");
            expr = node;
        }
        else if (!peek().newlineBefore && match("["))
        {
            NodePtr node = make(Kind::Index, line);
            node->kids = {expr, expression()};
            expect("]");
            expr = node;
        }
        else if (match("."))
        {
            NodePtr node = make(Kind::Member, line);
            node->text = identifier("member name");
            node->kids.push_back(expr);
            expr = node;
        }
        else
            return expr;
    }
}

NodePtr Parser::primary()
{
    int line = peek().line;

    if (peek().type == TokenType::Number)
    {
        NodePtr node = make(Kind::Number, line);
        try { node->number = std::stod(peek().value); }
        catch (const std::exception &) { error("number is too large"); }
        advance();
        return node;
    }
    if (peek().type == TokenType::String)
    {
        NodePtr node = make(Kind::String, line);
        node->text = advance().value;
        return node;
    }
    if (peek().type == TokenType::True || peek().type == TokenType::False)
    {
        NodePtr node = make(Kind::Bool, line);
        node->number = advance().type == TokenType::True ? 1 : 0;
        return node;
    }
    if (match(TokenType::Null)) return make(Kind::Null, line);
    if (peek().type == TokenType::Foreign)
    {
        NodePtr node = make(Kind::Foreign, line);
        Token token = advance();
        node->text = token.value;
        node->params = {token.code, token.flags};
        return node;
    }
    if (match(TokenType::Function)) return functionRest("anonymous", line);
    if (peek().type == TokenType::Identifier)
    {
        NodePtr node = make(Kind::Variable, line);
        node->text = advance().value;
        return node;
    }
    if (match("("))
    {
        NodePtr node = expression();
        expect(")");
        return node;
    }
    if (match("["))
    {
        NodePtr node = make(Kind::ListLit, line);
        while (!check("]"))
        {
            node->kids.push_back(expression());
            if (!match(",")) break;
        }
        expect("]");
        return node;
    }
    if (match("{"))
    {
        NodePtr node = make(Kind::MapLit, line);
        while (!check("}"))
        {
            NodePtr key = make(Kind::String, peek().line);
            if (peek().type != TokenType::Identifier && peek().type != TokenType::String)
                error("map key expected");
            key->text = advance().value;
            expect(":");
            node->kids.push_back(key);
            node->kids.push_back(expression());
            if (!match(",")) break;
        }
        expect("}");
        return node;
    }
    error("expression expected");
}
