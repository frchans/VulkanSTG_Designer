#include "framework/mathexpr/Expression.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace vstg::designer::mathexpr
{
    namespace
    {
        constexpr double kPi = 3.14159265358979323846;

        // ---------------------------------------------------------------------------
        // Tokenizer
        // ---------------------------------------------------------------------------

        enum class TokenType { Number, Identifier, Operator, LeftParen, RightParen, Comma, Colon, Question, End };

        struct Token
        {
            TokenType type{TokenType::End};
            std::string text;
            double number{0.0};
            int position{0};
        };

        class Lexer
        {
        public:
            explicit Lexer(const std::string &source) : source_(source) {}

            Token next()
            {
                skipSpaces();
                Token token;
                token.position = position_;
                if (position_ >= source_.size())
                {
                    token.type = TokenType::End;
                    return token;
                }
                const char c = source_[position_];
                if (std::isdigit(static_cast<unsigned char>(c)) ||
                    (c == '.' && position_ + 1 < source_.size() &&
                     std::isdigit(static_cast<unsigned char>(source_[position_ + 1])))) { return number(); }
                if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') { return identifier(); }
                ++position_;
                switch (c)
                {
                    case '(': token.type = TokenType::LeftParen;
                        token.text = "(";
                        return token;
                    case ')': token.type = TokenType::RightParen;
                        token.text = ")";
                        return token;
                    case ',': token.type = TokenType::Comma;
                        token.text = ",";
                        return token;
                    case ':': token.type = TokenType::Colon;
                        token.text = ":";
                        return token;
                    case '?': token.type = TokenType::Question;
                        token.text = "?";
                        return token;
                    default: break;
                }
                // Multi-character operators
                const std::string two = source_.substr(position_ - 1, 2);
                for (const char *op: {"<=", ">=", "==", "!=", "&&", "||"})
                {
                    if (two == op)
                    {
                        token.type = TokenType::Operator;
                        token.text = two;
                        ++position_;
                        return token;
                    }
                }
                for (const char *op: {"+", "-", "*", "/", "%", "^", "<", ">", "!"})
                {
                    if (two[0] == op[0])
                    {
                        token.type = TokenType::Operator;
                        token.text = std::string(1, op[0]);
                        return token;
                    }
                }
                throw std::runtime_error(std::string("unexpected character '") + c + "' at " +
                                         std::to_string(position_ - 1));
            }

        private:
            void skipSpaces()
            {
                while (position_ < source_.size() &&
                       std::isspace(static_cast<unsigned char>(source_[position_]))) { ++position_; }
            }

            Token number()
            {
                Token token;
                token.type = TokenType::Number;
                size_t start = position_;
                bool seenDot = false;
                while (position_ < source_.size())
                {
                    const char c = source_[position_];
                    if (std::isdigit(static_cast<unsigned char>(c))) { ++position_; } else if (c == '.' && !seenDot)
                    {
                        seenDot = true;
                        ++position_;
                    } else if ((c == 'e' || c == 'E') && position_ + 1 < source_.size() &&
                               (std::isdigit(static_cast<unsigned char>(source_[position_ + 1])) ||
                                source_[position_ + 1] == '-' || source_[position_ + 1] == '+'))
                    {
                        ++position_;
                        if (source_[position_] == '-' || source_[position_] == '+') ++position_;
                    } else { break; }
                }
                token.text = source_.substr(start, position_ - start);
                token.number = std::strtod(token.text.c_str(), nullptr);
                return token;
            }

            Token identifier()
            {
                Token token;
                token.type = TokenType::Identifier;
                const size_t start = position_;
                while (position_ < source_.size() &&
                       (std::isalnum(static_cast<unsigned char>(source_[position_])) ||
                        source_[position_] == '_')) { ++position_; }
                token.text = source_.substr(start, position_ - start);
                return token;
            }

            const std::string &source_;
            size_t position_{0};
        };

        // ---------------------------------------------------------------------------
        // AST
        // ---------------------------------------------------------------------------

        enum class NodeKind
        {
            Number,
            Variable,
            Unary,
            Binary,
            Function,
            Conditional,
        };

        struct Node
        {
            NodeKind kind{NodeKind::Number};
            double number{0.0};
            std::string name; // variable or function name, unary/binary operator symbol
            std::vector<std::unique_ptr<Node> > children;
        };

        bool isFunctionName(const std::string &name)
        {
            static const std::set<std::string> functions = {
                "sin", "cos", "tan", "asin", "acos", "atan", "atan2", "sqrt",
                "abs", "min", "max", "clamp", "floor", "ceil", "round", "trunc",
                "exp", "ln", "log", "log10", "pow", "sign", "step", "smoothstep",
                "lerp", "if",
            };
            return functions.count(name) != 0;
        }

        int expectedArgCount(const std::string &name)
        {
            static const std::map<std::string, int> counts = {
                {"sin", 1}, {"cos", 1}, {"tan", 1}, {"asin", 1}, {"acos", 1},
                {"atan", 1}, {"atan2", 2}, {"sqrt", 1}, {"abs", 1}, {"min", 2},
                {"max", 2}, {"clamp", 3}, {"floor", 1}, {"ceil", 1}, {"round", 1},
                {"trunc", 1}, {"exp", 1}, {"ln", 1}, {"log", 1}, {"log10", 1},
                {"pow", 2}, {"sign", 1}, {"step", 2}, {"smoothstep", 3},
                {"lerp", 3}, {"if", 3},
            };
            const auto it = counts.find(name);
            return it == counts.end() ? -1 : it->second;
        }

        bool isKnownVariable(const std::string &name)
        {
            static const std::set<std::string> variables = {
                "t", "tick", "speed", "angle", "x", "y", "playerX", "playerY", "size", "count",
                "pi", "e", "tau",
            };
            return variables.count(name) != 0;
        }

        // Recursive-descent parser.
        class Parser
        {
        public:
            explicit Parser(const std::string &source) : lexer_(source) { advance(); }

            std::unique_ptr<Node> parseExpression()
            {
                auto node = parseTernary();
                if (current_.type != TokenType::End)
                {
                    throw std::runtime_error("unexpected '" + current_.text + "' at " +
                                             std::to_string(current_.position));
                }
                return node;
            }

        private:
            void advance() { current_ = lexer_.next(); }

            bool matchOperator(const char *op)
            {
                if (current_.type == TokenType::Operator && current_.text == op)
                {
                    advance();
                    return true;
                }
                return false;
            }

            std::unique_ptr<Node> makeBinary(const std::string &op, std::unique_ptr<Node> left,
                                             std::unique_ptr<Node> right)
            {
                auto node = std::make_unique<Node>();
                node->kind = NodeKind::Binary;
                node->name = op;
                node->children.push_back(std::move(left));
                node->children.push_back(std::move(right));
                return node;
            }

            std::unique_ptr<Node> parseTernary()
            {
                auto condition = parseLogicalOr();
                if (current_.type == TokenType::Question)
                {
                    advance();
                    auto thenBranch = parseTernary();
                    if (current_.type != TokenType::Colon)
                    {
                        throw std::runtime_error("expected ':' in conditional expression");
                    }
                    advance();
                    auto elseBranch = parseTernary();
                    auto node = std::make_unique<Node>();
                    node->kind = NodeKind::Conditional;
                    node->children.push_back(std::move(condition));
                    node->children.push_back(std::move(thenBranch));
                    node->children.push_back(std::move(elseBranch));
                    return node;
                }
                return condition;
            }

            std::unique_ptr<Node> parseLogicalOr()
            {
                auto left = parseLogicalAnd();
                while (matchOperator("||")) { left = makeBinary("||", std::move(left), parseLogicalAnd()); }
                return left;
            }

            std::unique_ptr<Node> parseLogicalAnd()
            {
                auto left = parseComparison();
                while (matchOperator("&&")) { left = makeBinary("&&", std::move(left), parseComparison()); }
                return left;
            }

            std::unique_ptr<Node> parseComparison()
            {
                auto left = parseAdditive();
                while (current_.type == TokenType::Operator &&
                       (current_.text == "<" || current_.text == "<=" || current_.text == ">" ||
                        current_.text == ">=" || current_.text == "==" || current_.text == "!="))
                {
                    const std::string op = current_.text;
                    advance();
                    left = makeBinary(op, std::move(left), parseAdditive());
                }
                return left;
            }

            std::unique_ptr<Node> parseAdditive()
            {
                auto left = parseMultiplicative();
                while (current_.type == TokenType::Operator &&
                       (current_.text == "+" || current_.text == "-"))
                {
                    const std::string op = current_.text;
                    advance();
                    left = makeBinary(op, std::move(left), parseMultiplicative());
                }
                return left;
            }

            std::unique_ptr<Node> parseMultiplicative()
            {
                auto left = parseUnary();
                while (current_.type == TokenType::Operator &&
                       (current_.text == "*" || current_.text == "/" || current_.text == "%"))
                {
                    const std::string op = current_.text;
                    advance();
                    left = makeBinary(op, std::move(left), parseUnary());
                }
                return left;
            }

            std::unique_ptr<Node> parseUnary()
            {
                if (current_.type == TokenType::Operator &&
                    (current_.text == "-" || current_.text == "+" || current_.text == "!"))
                {
                    const std::string op = current_.text;
                    advance();
                    auto node = std::make_unique<Node>();
                    node->kind = NodeKind::Unary;
                    node->name = op;
                    node->children.push_back(parseUnary());
                    return node;
                }
                return parsePower();
            }

            std::unique_ptr<Node> parsePower()
            {
                auto base = parsePrimary();
                if (matchOperator("^"))
                {
                    // right associative
                    return makeBinary("^", std::move(base), parseUnary());
                }
                return base;
            }

            std::unique_ptr<Node> parsePrimary()
            {
                if (current_.type == TokenType::Number)
                {
                    auto node = std::make_unique<Node>();
                    node->kind = NodeKind::Number;
                    node->number = current_.number;
                    advance();
                    return node;
                }
                if (current_.type == TokenType::LeftParen)
                {
                    advance();
                    auto node = parseTernary();
                    if (current_.type != TokenType::RightParen) { throw std::runtime_error("missing ')'"); }
                    advance();
                    return node;
                }
                if (current_.type == TokenType::Identifier)
                {
                    const std::string name = current_.text;
                    advance();
                    if (current_.type == TokenType::LeftParen)
                    {
                        if (!isFunctionName(name)) { throw std::runtime_error("unknown function '" + name + "'"); }
                        advance();
                        auto node = std::make_unique<Node>();
                        node->kind = NodeKind::Function;
                        node->name = name;
                        if (current_.type != TokenType::RightParen)
                        {
                            while (true)
                            {
                                node->children.push_back(parseTernary());
                                if (current_.type == TokenType::Comma)
                                {
                                    advance();
                                    continue;
                                }
                                break;
                            }
                        }
                        if (current_.type != TokenType::RightParen)
                        {
                            throw std::runtime_error("missing ')' after " + name + " arguments");
                        }
                        advance();
                        const int expected = expectedArgCount(name);
                        if (expected >= 0 && static_cast<int>(node->children.size()) != expected)
                        {
                            throw std::runtime_error(name + " expects " + std::to_string(expected) +
                                                     " argument(s), got " +
                                                     std::to_string(node->children.size()));
                        }
                        return node;
                    }
                    if (!isKnownVariable(name)) { throw std::runtime_error("unknown variable '" + name + "'"); }
                    auto node = std::make_unique<Node>();
                    node->kind = NodeKind::Variable;
                    node->name = name;
                    return node;
                }
                throw std::runtime_error("unexpected token '" + current_.text + "'");
            }

            Lexer lexer_;
            Token current_;
        };

        // ---------------------------------------------------------------------------
        // Evaluation
        // ---------------------------------------------------------------------------

        double variableValue(const std::string &name, const EvalContext &context)
        {
            if (name == "pi") return kPi;
            if (name == "e") return 2.71828182845904523536;
            if (name == "tau") return kPi * 2.0;
            if (name == "t") return context.t;
            if (name == "tick") return context.tick;
            if (name == "speed") return context.speed;
            if (name == "angle") return context.angle;
            if (name == "x") return context.x;
            if (name == "y") return context.y;
            if (name == "playerX") return context.playerX;
            if (name == "playerY") return context.playerY;
            if (name == "size") return context.size;
            if (name == "count") return context.count;
            return 0.0;
        }

        double evaluateNode(const Node &node, const EvalContext &context)
        {
            switch (node.kind)
            {
                case NodeKind::Number:
                    return node.number;
                case NodeKind::Variable:
                    return variableValue(node.name, context);
                case NodeKind::Unary:
                {
                    const double value = evaluateNode(*node.children[0], context);
                    if (node.name == "-") return -value;
                    if (node.name == "!") return value == 0.0 ? 1.0 : 0.0;
                    return value;
                }
                case NodeKind::Conditional:
                {
                    const double condition = evaluateNode(*node.children[0], context);
                    return condition != 0.0
                               ? evaluateNode(*node.children[1], context)
                               : evaluateNode(*node.children[2], context);
                }
                case NodeKind::Binary:
                {
                    const std::string &op = node.name;
                    const double left = evaluateNode(*node.children[0], context);
                    if (op == "&&") return (left != 0.0 && evaluateNode(*node.children[1], context) != 0.0) ? 1.0 : 0.0;
                    if (op == "||") return (left != 0.0 || evaluateNode(*node.children[1], context) != 0.0) ? 1.0 : 0.0;
                    const double right = evaluateNode(*node.children[1], context);
                    if (op == "+") return left + right;
                    if (op == "-") return left - right;
                    if (op == "*") return left * right;
                    if (op == "/") return right == 0.0 ? 0.0 : left / right;
                    if (op == "%") return right == 0.0 ? 0.0 : std::fmod(left, right);
                    if (op == "^") return std::pow(left, right);
                    if (op == "<") return left < right ? 1.0 : 0.0;
                    if (op == "<=") return left <= right ? 1.0 : 0.0;
                    if (op == ">") return left > right ? 1.0 : 0.0;
                    if (op == ">=") return left >= right ? 1.0 : 0.0;
                    if (op == "==") return left == right ? 1.0 : 0.0;
                    if (op == "!=") return left != right ? 1.0 : 0.0;
                    return 0.0;
                }
                case NodeKind::Function:
                {
                    const std::string &name = node.name;
                    auto arg = [&](size_t index) { return evaluateNode(*node.children[index], context); };
                    if (name == "sin") return std::sin(arg(0));
                    if (name == "cos") return std::cos(arg(0));
                    if (name == "tan") return std::tan(arg(0));
                    if (name == "asin") return std::asin(std::clamp(arg(0), -1.0, 1.0));
                    if (name == "acos") return std::acos(std::clamp(arg(0), -1.0, 1.0));
                    if (name == "atan") return std::atan(arg(0));
                    if (name == "atan2") return std::atan2(arg(0), arg(1));
                    if (name == "sqrt") return std::sqrt(std::max(0.0, arg(0)));
                    if (name == "abs") return std::fabs(arg(0));
                    if (name == "min") return std::min(arg(0), arg(1));
                    if (name == "max") return std::max(arg(0), arg(1));
                    if (name == "clamp")
                    {
                        const double low = arg(1);
                        const double high = arg(2);
                        return std::clamp(arg(0), std::min(low, high), std::max(low, high));
                    }
                    if (name == "floor") return std::floor(arg(0));
                    if (name == "ceil") return std::ceil(arg(0));
                    if (name == "round") return std::round(arg(0));
                    if (name == "trunc") return std::trunc(arg(0));
                    if (name == "exp") return std::exp(arg(0));
                    if (name == "ln" || name == "log") return std::log(std::max(1e-12, arg(0)));
                    if (name == "log10") return std::log10(std::max(1e-12, arg(0)));
                    if (name == "pow") return std::pow(arg(0), arg(1));
                    if (name == "sign") return arg(0) > 0.0 ? 1.0 : (arg(0) < 0.0 ? -1.0 : 0.0);
                    if (name == "step") return arg(0) >= arg(1) ? 1.0 : 0.0;
                    if (name == "smoothstep")
                    {
                        const double edge0 = arg(0);
                        const double edge1 = arg(1);
                        if (edge0 == edge1) return arg(2) >= edge0 ? 1.0 : 0.0;
                        const double t = std::clamp((arg(2) - edge0) / (edge1 - edge0), 0.0, 1.0);
                        return t * t * (3.0 - 2.0 * t);
                    }
                    if (name == "lerp")
                    {
                        const double t = arg(2);
                        return arg(0) + (arg(1) - arg(0)) * t;
                    }
                    if (name == "if") return arg(0) != 0.0 ? arg(1) : arg(2);
                    return 0.0;
                }
            }
            return 0.0;
        }

        // ---------------------------------------------------------------------------
        // C++ emission
        // ---------------------------------------------------------------------------

        std::string cppNumber(double value)
        {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.17g", value);
            std::string text(buffer);
            // Always emit a floating point literal so generated C++ cannot accidentally
            // use integer division / modulo (e.g. 1 / 2 == 0).
            if (text.find('.') == std::string::npos && text.find('e') == std::string::npos &&
                text.find('E') == std::string::npos && text.find("inf") == std::string::npos &&
                text.find("nan") == std::string::npos) { text += ".0"; }
            return text;
        }

        std::string cppNode(const Node &node)
        {
            switch (node.kind)
            {
                case NodeKind::Number: return cppNumber(node.number);
                case NodeKind::Variable: return node.name;
                case NodeKind::Unary: return std::string("(") + node.name + cppNode(*node.children[0]) + ")";
                case NodeKind::Conditional:
                    return "((" + cppNode(*node.children[0]) + ") != 0.0 ? (" +
                           cppNode(*node.children[1]) + ") : (" + cppNode(*node.children[2]) + "))";
                case NodeKind::Binary:
                {
                    if (node.name == "%")
                    {
                        return "std::fmod(" + cppNode(*node.children[0]) + ", " + cppNode(*node.children[1]) + ")";
                    }
                    if (node.name == "^")
                    {
                        return "std::pow(" + cppNode(*node.children[0]) + ", " + cppNode(*node.children[1]) + ")";
                    }
                    if (node.name == "&&" || node.name == "||")
                    {
                        return "((" + cppNode(*node.children[0]) + ") != 0.0 " + node.name + " (" +
                               cppNode(*node.children[1]) + ") != 0.0)";
                    }
                    return "(" + cppNode(*node.children[0]) + " " + node.name + " " + cppNode(*node.children[1]) + ")";
                }
                case NodeKind::Function:
                {
                    std::string args;
                    for (size_t index = 0; index < node.children.size(); ++index)
                    {
                        if (index > 0) args += ", ";
                        args += cppNode(*node.children[index]);
                    }
                    const std::string &name = node.name;
                    if (name == "ln" || name == "log") return "std::log(std::max(1e-12, " + args + "))";
                    if (name == "log10") return "std::log10(std::max(1e-12, " + args + "))";
                    if (name == "sqrt") return "std::sqrt(std::max(0.0, " + args + "))";
                    if (name == "abs") return "std::fabs(" + args + ")";
                    if (name == "min") return "std::min(" + args + ")";
                    if (name == "max") return "std::max(" + args + ")";
                    if (name == "clamp")
                    {
                        const std::string value = cppNode(*node.children[0]);
                        const std::string low = cppNode(*node.children[1]);
                        const std::string high = cppNode(*node.children[2]);
                        return "std::clamp(" + value + ", std::min(" + low + ", " + high + "), std::max(" + low +
                               ", " + high + "))";
                    }
                    if (name == "floor") return "std::floor(" + args + ")";
                    if (name == "ceil") return "std::ceil(" + args + ")";
                    if (name == "round") return "std::round(" + args + ")";
                    if (name == "trunc") return "std::trunc(" + args + ")";
                    if (name == "exp") return "std::exp(" + args + ")";
                    if (name == "pow") return "std::pow(" + args + ")";
                    if (name == "asin") return "std::asin(std::clamp(" + args + ", -1.0, 1.0))";
                    if (name == "acos") return "std::acos(std::clamp(" + args + ", -1.0, 1.0))";
                    if (name == "atan2") return "std::atan2(" + args + ")";
                    if (name == "sign")
                    {
                        const std::string a = cppNode(*node.children[0]);
                        return "(((" + a + ") > 0.0) ? 1.0 : (((" + a + ") < 0.0) ? -1.0 : 0.0))";
                    }
                    if (name == "step")
                    {
                        return "(((" + cppNode(*node.children[0]) + ") >= (" + cppNode(*node.children[1]) +
                               ")) ? 1.0 : 0.0)";
                    }
                    if (name == "smoothstep")
                    {
                        const std::string e0 = cppNode(*node.children[0]);
                        const std::string e1 = cppNode(*node.children[1]);
                        const std::string x = cppNode(*node.children[2]);
                        return "[&]() { const double e0 = " + e0 + "; const double e1 = " + e1 +
                               "; const double v = std::clamp((" + x + " - e0) / ((e0 == e1) ? 1e-12 : (e1 - e0)), "
                               "0.0, 1.0); return v * v * (3.0 - 2.0 * v); }()";
                    }
                    if (name == "lerp")
                    {
                        return "((" + cppNode(*node.children[0]) + ") + ((" + cppNode(*node.children[1]) +
                               ") - (" + cppNode(*node.children[0]) + ")) * (" + cppNode(*node.children[2]) + "))";
                    }
                    if (name == "if")
                    {
                        return "(((" + cppNode(*node.children[0]) + ") != 0.0) ? (" +
                               cppNode(*node.children[1]) + ") : (" + cppNode(*node.children[2]) + "))";
                    }
                    return "std::" + name + "(" + args + ")";
                }
            }
            return "0.0";
        }

        void collectVariables(const Node &node, std::set<std::string> &out)
        {
            if (node.kind == NodeKind::Variable)
            {
                if (node.name != "pi" && node.name != "e" && node.name != "tau") { out.insert(node.name); }
            }
            for (const auto &child: node.children) { if (child) collectVariables(*child, out); }
        }

        // ---------------------------------------------------------------------------
        // Minimal LaTeX lowering
        // ---------------------------------------------------------------------------

        class LatexReader
        {
        public:
            explicit LatexReader(const std::string &source) : source_(source) {}

            std::string convert()
            {
                const std::string result = readSequence();
                skipSpaces();
                if (position_ < source_.size())
                {
                    throw std::runtime_error("unsupported LaTeX near '" + source_.substr(position_, 16) + "'");
                }
                return result;
            }

        private:
            void skipSpaces()
            {
                while (position_ < source_.size() &&
                       (std::isspace(static_cast<unsigned char>(source_[position_])) ||
                        source_.compare(position_, 1, "~") == 0)) { ++position_; }
            }

            bool match(const char *text)
            {
                skipSpaces();
                const size_t length = std::char_traits<char>::length(text);
                if (source_.compare(position_, length, text) == 0)
                {
                    position_ += length;
                    return true;
                }
                return false;
            }

            char peek()
            {
                skipSpaces();
                return position_ < source_.size() ? source_[position_] : '\0';
            }

            // Balanced brace group -> raw content
            std::string readGroup()
            {
                skipSpaces();
                if (position_ >= source_.size() || source_[position_] != '{')
                {
                    throw std::runtime_error("expected '{' in LaTeX");
                }
                ++position_;
                int depth = 1;
                std::string content;
                while (position_ < source_.size())
                {
                    const char c = source_[position_++];
                    if (c == '{') ++depth;
                    else if (c == '}')
                    {
                        --depth;
                        if (depth == 0) return content;
                    }
                    content.push_back(c);
                }
                throw std::runtime_error("unbalanced braces in LaTeX");
            }

            std::string readCommand()
            {
                // position_ points at '\'
                ++position_;
                std::string name;
                while (position_ < source_.size() &&
                       std::isalpha(static_cast<unsigned char>(source_[position_])))
                {
                    name.push_back(source_[position_++]);
                }
                return name;
            }

            std::string convertGroup(const std::string &latex)
            {
                LatexReader nested(latex);
                return nested.convert();
            }

            // Reads a "term": a brace group, a command, a number, an identifier or a
            // parenthesised sequence.
            std::string readTerm()
            {
                skipSpaces();
                if (position_ >= source_.size()) throw std::runtime_error("unexpected end of LaTeX");
                const char c = source_[position_];
                if (c == '{') { return "(" + convertGroup(readGroup()) + ")"; }
                if (c == '\\')
                {
                    const std::string command = readCommand();
                    return expandCommand(command, true);
                }
                if (c == '(')
                {
                    ++position_;
                    const std::string inner = readSequence();
                    if (peek() != ')') throw std::runtime_error("missing ')' in LaTeX");
                    ++position_;
                    return "(" + inner + ")";
                }
                if (std::isdigit(static_cast<unsigned char>(c)) || c == '.')
                {
                    const size_t start = position_;
                    while (position_ < source_.size() &&
                           (std::isdigit(static_cast<unsigned char>(source_[position_])) ||
                            source_[position_] == '.')) { ++position_; }
                    return source_.substr(start, position_ - start);
                }
                if (std::isalpha(static_cast<unsigned char>(c)))
                {
                    if (source_.compare(position_, 2, "pi") == 0 &&
                        (position_ + 2 >= source_.size() ||
                         !std::isalpha(static_cast<unsigned char>(source_[position_ + 2]))))
                    {
                        position_ += 2;
                        return "pi";
                    }
                    if (source_.compare(position_, 5, "infty") == 0)
                    {
                        throw std::runtime_error("infinity is not supported");
                    }
                    const size_t start = position_;
                    while (position_ < source_.size() &&
                           (std::isalnum(static_cast<unsigned char>(source_[position_])) ||
                            source_[position_] == '_')) { ++position_; }
                    return source_.substr(start, position_ - start);
                }
                throw std::runtime_error(std::string("unsupported LaTeX character '") + c + "'");
            }

            std::string readSequence()
            {
                std::string result;
                bool lastWasOperand = false;
                while (true)
                {
                    skipSpaces();
                    if (position_ >= source_.size()) break;
                    const char c = source_[position_];
                    if (c == '}' || c == ')' || c == ']' || c == '&') break;
                    if (c == ',')
                    {
                        ++position_;
                        result.push_back(',');
                        lastWasOperand = false;
                        continue;
                    }

                    // Explicit operators come before terms so unary signs are preserved.
                    if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^' || c == '=' ||
                        c == '<' || c == '>' || c == '|')
                    {
                        const std::string two = source_.substr(position_, 2);
                        static const char *kTwoChar[] = {"<=", ">=", "==", "!=", "&&", "||"};
                        bool matched = false;
                        for (const char *candidate: kTwoChar)
                        {
                            if (two == candidate)
                            {
                                position_ += 2;
                                result += candidate;
                                matched = true;
                                break;
                            }
                        }
                        if (!matched)
                        {
                            ++position_;
                            result.push_back(c);
                        }
                        lastWasOperand = false;
                        continue;
                    }

                    const std::string term = readTerm();
                    if (term.empty()) continue;
                    const char first = term.front();
                    const bool startsOperand =
                            std::isalnum(static_cast<unsigned char>(first)) || first == '(';
                    if (lastWasOperand && startsOperand)
                    {
                        result.push_back('*'); // implicit multiplication: 2x, 3\pi, (a)(b)
                    }
                    result += term;
                    const char last = term.back();
                    lastWasOperand = std::isalnum(static_cast<unsigned char>(last)) || last == ')';
                }
                return result;
            }

            std::string expandCommand(const std::string &command, bool /*asTerm*/)
            {
                const auto requireGroup = [this]() { return "(" + convertGroup(readGroup()) + ")"; };
                if (command == "frac")
                {
                    const std::string numerator = requireGroup();
                    const std::string denominator = requireGroup();
                    return numerator + "/" + denominator;
                }
                if (command == "sqrt")
                {
                    skipSpaces();
                    if (peek() == '[')
                    {
                        ++position_;
                        std::string index;
                        while (position_ < source_.size() && source_[position_] != ']')
                        {
                            index.push_back(source_[position_++]);
                        }
                        if (position_ < source_.size()) ++position_;
                        const std::string value = requireGroup();
                        return "pow(" + value + ", 1.0/(" + convertGroup(index) + "))";
                    }
                    return "sqrt" + requireGroup();
                }
                if (command == "sin" || command == "cos" || command == "tan" || command == "arcsin" ||
                    command == "arccos" || command == "arctan" || command == "exp" || command == "ln" ||
                    command == "log" || command == "min" || command == "max" || command == "abs")
                {
                    std::string name = command;
                    if (name == "arcsin") name = "asin";
                    if (name == "arccos") name = "acos";
                    if (name == "arctan") name = "atan";
                    const std::string argument = readTerm();
                    if (!argument.empty() && argument.front() == '(' && argument.back() == ')')
                    {
                        return name + argument;
                    }
                    return name + "(" + argument + ")";
                }
                if (command == "operatorname")
                {
                    const std::string name = readGroup();
                    std::string argument = readTerm();
                    if (!argument.empty() && argument.front() == '(' && argument.back() == ')')
                    {
                        argument = argument.substr(1, argument.size() - 2);
                    }
                    return name + "(" + argument + ")";
                }
                if (command == "left" || command == "right")
                {
                    // consume the delimiter
                    skipSpaces();
                    if (position_ < source_.size())
                    {
                        const char delimiter = source_[position_++];
                        if (delimiter == '(' || delimiter == '[') return "(";
                        if (delimiter == ')' || delimiter == ']') return ")";
                        if (delimiter == '.') return "";
                        return std::string(1, delimiter);
                    }
                    return {};
                }
                if (command == "cdot" || command == "times" || command == "ast") return "*";
                if (command == "div") return "/";
                if (command == "pm") throw std::runtime_error("\\pm is ambiguous; write the two branches explicitly");
                if (command == "le" || command == "leq") return "<=";
                if (command == "ge" || command == "geq") return ">=";
                if (command == "ne" || command == "neq") return "!=";
                if (command == "lt") return "<";
                if (command == "gt") return ">";
                if (command == "to" || command == "rightarrow") return "=";
                if (command == "pi") return "pi";
                if (command == "infty") throw std::runtime_error("infinity is not supported");
                if (command == "mathrm" || command == "mathit" || command == "text" ||
                    command == "operatorname*") { return convertGroup(readGroup()); }
                if (command == "sum" || command == "int" || command == "prod" || command == "lim" ||
                    command == "matrix" || command == "begin" || command == "end")
                {
                    throw std::runtime_error("\\" + command + " is not supported in bullet math");
                }
                // Unknown command: treat as a function/variable name
                return command;
            }

            const std::string &source_;
            size_t position_{0};
        };
    } // namespace

    // ---------------------------------------------------------------------------
    // Expression::Impl
    // ---------------------------------------------------------------------------

    struct Expression::Impl
    {
        std::unique_ptr<Node> root{};
        std::string source{}; // displayed source (expression or LaTeX)
        std::string plain{}; // plain expression used for re-parsing on copy
        std::string error{};
        std::vector<std::string> variables{};
    };

    Expression::Expression() : impl_(std::make_unique<Impl>()) {}

    Expression::~Expression() = default;

    Expression::Expression(const Expression &other) : impl_(std::make_unique<Impl>())
    {
        if (!other.impl_->plain.empty())
        {
            std::string error;
            Expression copy = compile(other.impl_->plain, &error);
            impl_ = std::move(copy.impl_);
            impl_->source = other.impl_->source;
        }
    }

    Expression &Expression::operator=(const Expression &other)
    {
        if (this == &other) return *this;
        *this = Expression(other);
        return *this;
    }

    Expression::Expression(Expression &&) noexcept = default;

    Expression &Expression::operator=(Expression &&) noexcept = default;

    Expression Expression::compile(const std::string &source, std::string *error)
    {
        Expression expression;
        expression.impl_->source = source;
        expression.impl_->plain = source;
        try
        {
            Parser parser(source);
            expression.impl_->root = parser.parseExpression();
            std::set<std::string> variables;
            collectVariables(*expression.impl_->root, variables);
            expression.impl_->variables.assign(variables.begin(), variables.end());
        } catch (const std::exception &exception)
        {
            expression.impl_->error = exception.what();
            expression.impl_->root.reset();
        }
        if (error != nullptr) *error = expression.impl_->error;
        return expression;
    }

    Expression Expression::compileLatex(const std::string &latex, std::string *error)
    {
        std::string conversionError;
        const std::string plain = latexToExpression(latex, &conversionError);
        if (!conversionError.empty())
        {
            Expression expression;
            expression.impl_->source = latex;
            expression.impl_->error = conversionError;
            if (error != nullptr) *error = conversionError;
            return expression;
        }
        Expression expression = compile(plain, error);
        expression.impl_->source = latex;
        return expression;
    }

    bool Expression::valid() const noexcept { return impl_->root != nullptr && impl_->error.empty(); }

    const std::string &Expression::source() const noexcept { return impl_->source; }

    const std::string &Expression::error() const noexcept { return impl_->error; }

    std::vector<std::string> Expression::variables() const { return impl_->variables; }

    double Expression::evaluate(const EvalContext &context) const
    {
        if (!valid()) return 0.0;
        const double result = evaluateNode(*impl_->root, context);
        return std::isfinite(result) ? result : 0.0;
    }

    double Expression::at(double t) const
    {
        EvalContext context;
        context.t = t;
        context.tick = t;
        return evaluate(context);
    }

    std::string Expression::toCpp() const
    {
        if (!valid()) return "0.0";
        return cppNode(*impl_->root);
    }

    std::string latexToExpression(const std::string &latex, std::string *error)
    {
        try
        {
            // \left and \right only affect delimiter sizing; dropping them keeps the
            // delimiters and lets the reader treat the groups normally, including
            // nested cases such as \sin\left(\frac{\pi}{2}\right).
            std::string simplified;
            simplified.reserve(latex.size());
            for (std::size_t index = 0; index < latex.size();)
            {
                if (latex.compare(index, 5, "\\left") == 0) { index += 5; } else if (
                    latex.compare(index, 6, "\\right") == 0) { index += 6; } else
                {
                    simplified.push_back(latex[index]);
                    ++index;
                }
            }
            LatexReader reader(simplified);
            const std::string result = reader.convert();
            if (error != nullptr) error->clear();
            return result;
        } catch (const std::exception &exception)
        {
            if (error != nullptr) *error = exception.what();
            return {};
        }
    }

    std::vector<std::string> knownVariables()
    {
        return {"t", "tick", "speed", "angle", "x", "y", "playerX", "playerY", "size", "count", "pi", "e", "tau"};
    }

    std::vector<std::string> knownFunctions()
    {
        return {
            "sin", "cos", "tan", "asin", "acos", "atan", "atan2", "sqrt", "abs", "min", "max",
            "clamp", "floor", "ceil", "round", "trunc", "exp", "ln", "log", "log10", "pow",
            "sign", "step", "smoothstep", "lerp", "if"
        };
    }

    std::vector<std::string> selfTest()
    {
        std::vector<std::string> failures;
        struct Case
        {
            const char *source;
            double t;
            double expected;
        };
        const Case cases[] = {
            {"1 + 2 * 3", 0.0, 7.0},
            {"2 ^ 3 ^ 2", 0.0, 512.0},
            {"sin(pi / 2)", 0.0, 1.0},
            {"abs(-4) + sqrt(9)", 0.0, 7.0},
            {"clamp(5, 0, 3)", 0.0, 3.0},
            {"if(t > 2, 10, 20)", 3.0, 10.0},
            {"t > 2 ? 10 : 20", 1.0, 20.0},
            {"min(2, max(5, 1))", 0.0, 2.0},
            {"floor(-1.2)", 0.0, -2.0},
            {"round(2.6)", 0.0, 3.0},
            {"1 / 0", 0.0, 0.0},
            {"((t + 1) * 2) % 3", 1.0, 1.0},
            {"sign(-3) + sign(3)", 0.0, 0.0},
            {"lerp(0, 10, 0.5)", 0.0, 5.0},
            {"smoothstep(0, 1, 0.5)", 0.0, 0.5},
        };
        for (const Case &item: cases)
        {
            const Expression expression = Expression::compile(item.source);
            if (!expression.valid())
            {
                failures.push_back(std::string("failed to compile: ") + item.source + " (" +
                                   expression.error() + ")");
                continue;
            }
            const double value = expression.at(item.t);
            if (std::fabs(value - item.expected) > 1e-9)
            {
                failures.push_back(std::string("wrong result for ") + item.source + ": " +
                                   std::to_string(value) + " != " + std::to_string(item.expected));
            }
        }
        // Errors that must be rejected.
        for (const char *bad: {"foo(1)", "1 +", "unknownVar + 1", "sin(1, 2)", "sqrt()"})
        {
            const Expression expression = Expression::compile(bad);
            if (expression.valid()) { failures.push_back(std::string("should have failed to compile: ") + bad); }
        }
        // LaTeX lowering
        struct LatexCase
        {
            const char *latex;
            const char *plain;
        };
        const LatexCase latexCases[] = {
            {"\\frac{a}{b}", "(a)/(b)"},
            {"\\sqrt{x}", "sqrt(x)"},
            {"2 \\cdot \\pi", "2*pi"},
            {"\\sin(t)", "sin(t)"},
        };
        for (const LatexCase &item: latexCases)
        {
            std::string error;
            const std::string plain = latexToExpression(item.latex, &error);
            if (!error.empty() || plain != item.plain)
            {
                failures.push_back(std::string("latex '") + item.latex + "' -> '" + plain + "' (expected '" +
                                   item.plain + "' error='" + error + "')");
            }
        }
        return failures;
    }
} // namespace vstg::designer::mathexpr
