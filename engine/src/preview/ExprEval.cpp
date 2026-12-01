#include "ExprEval.hpp"

#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

namespace vstg::preview
{
    namespace
    {
        // Authored expressions are untrusted content: keep the input and the recursion
        // bounded so malformed/hostile documents cannot exhaust the stack.
        constexpr std::size_t kMaxExpressionLength = 4096;
        constexpr int kMaxNestingDepth = 64;
        constexpr int kMaxArguments = 3;

        struct FunctionInfo
        {
            std::string_view name;
            int arity;
        };

        constexpr FunctionInfo kFunctions[] = {
            {"sin", 1}, {"cos", 1}, {"tan", 1}, {"asin", 1}, {"acos", 1},
            {"atan", 1}, {"sqrt", 1}, {"abs", 1}, {"floor", 1}, {"ceil", 1},
            {"round", 1}, {"sign", 1}, {"exp", 1}, {"log", 1}, {"atan2", 2},
            {"pow", 2}, {"min", 2}, {"max", 2}, {"clamp", 3},
        };

        bool isDigit(char c) noexcept { return c >= '0' && c <= '9'; }
        bool isIdentifierStart(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
        bool isIdentifierChar(char c) noexcept { return isIdentifierStart(c) || isDigit(c); }

        class Parser
        {
        public:
            Parser(std::string_view text, const ExprVariables &variables)
                : text_(text), variables_(variables) {}

            bool parse(float &value, std::string &error)
            {
                if (text_.size() > kMaxExpressionLength)
                {
                    error = "expression is longer than " + std::to_string(kMaxExpressionLength) + " characters";
                    return false;
                }
                skipWhitespace();
                if (atEnd())
                {
                    error = "empty expression";
                    return false;
                }
                const float parsed = parseExpression();
                if (!ok_)
                {
                    error = error_;
                    return false;
                }
                skipWhitespace();
                if (!atEnd())
                {
                    error = "unexpected character '" + describe(text_[position_]) + "' at position " +
                            std::to_string(position_);
                    return false;
                }
                if (!std::isfinite(parsed))
                {
                    error = "expression produced a non-finite value";
                    return false;
                }
                value = parsed;
                return true;
            }

        private:
            // ---- token helpers ----------------------------------------------------
            [[nodiscard]] bool atEnd() const noexcept { return position_ >= text_.size(); }
            [[nodiscard]] char peek() const noexcept { return atEnd() ? '\0' : text_[position_]; }

            void skipWhitespace() noexcept
            {
                while (!atEnd())
                {
                    const char c = text_[position_];
                    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { ++position_; } else { break; }
                }
            }

            // Consumes `c` when it is the next non-whitespace character.
            bool match(char c)
            {
                skipWhitespace();
                if (!atEnd() && text_[position_] == c)
                {
                    ++position_;
                    return true;
                }
                return false;
            }

            static std::string describe(char c)
            {
                if (c >= 32 && c < 127) { return std::string(1, c); }
                return "\\x" + std::string(1, c);
            }

            void fail(std::string message)
            {
                if (ok_)
                {
                    ok_ = false;
                    error_ = std::move(message);
                }
            }

            // ---- grammar ----------------------------------------------------------
            float parseExpression()
            {
                float value = parseTerm();
                while (ok_)
                {
                    if (match('+')) { value += parseTerm(); } else if (match('-')) { value -= parseTerm(); } else
                    {
                        break;
                    }
                }
                return value;
            }

            float parseTerm()
            {
                float value = parseUnary();
                while (ok_)
                {
                    if (match('*')) { value *= parseUnary(); } else if (match('/'))
                    {
                        const float rhs = parseUnary();
                        if (!ok_) return 0.0f;
                        if (rhs == 0.0f)
                        {
                            fail("division by zero");
                            return 0.0f;
                        }
                        value /= rhs;
                    } else if (match('%'))
                    {
                        const float rhs = parseUnary();
                        if (!ok_) return 0.0f;
                        if (rhs == 0.0f)
                        {
                            fail("division by zero");
                            return 0.0f;
                        }
                        value = std::fmod(value, rhs);
                    } else { break; }
                }
                return value;
            }

            float parseUnary()
            {
                if (!ok_) return 0.0f;
                if (depth_ >= kMaxNestingDepth)
                {
                    fail("expression is nested too deeply");
                    return 0.0f;
                }
                ++depth_;
                float value = 0.0f;
                if (match('+')) { value = parseUnary(); } else if (match('-')) { value = -parseUnary(); } else
                {
                    value = parsePower();
                }
                --depth_;
                return value;
            }

            float parsePower()
            {
                float base = parsePrimary();
                if (!ok_) return 0.0f;
                if (match('^'))
                {
                    const float exponent = parseUnary();
                    if (!ok_) return 0.0f;
                    base = std::pow(base, exponent);
                }
                return base;
            }

            float parsePrimary()
            {
                if (!ok_) return 0.0f;
                skipWhitespace();
                if (atEnd())
                {
                    fail("unexpected end of expression");
                    return 0.0f;
                }
                const char c = peek();
                if (c == '(')
                {
                    ++position_;
                    const float value = parseExpression();
                    if (!ok_) return 0.0f;
                    if (!match(')'))
                    {
                        fail("expected ')'");
                        return 0.0f;
                    }
                    return value;
                }
                if (isDigit(c) || (c == '.' && position_ + 1 < text_.size() && isDigit(text_[position_ + 1])))
                {
                    return parseNumber();
                }
                if (isIdentifierStart(c)) { return parseIdentifierValue(); }
                fail("unexpected character '" + describe(c) + "' at position " + std::to_string(position_));
                return 0.0f;
            }

            float parseNumber()
            {
                double mantissa = 0.0;
                while (!atEnd() && isDigit(peek()))
                {
                    mantissa = mantissa * 10.0 + static_cast<double>(peek() - '0');
                    ++position_;
                }
                if (!atEnd() && peek() == '.')
                {
                    ++position_;
                    double scale = 0.1;
                    while (!atEnd() && isDigit(peek()))
                    {
                        mantissa += static_cast<double>(peek() - '0') * scale;
                        scale *= 0.1;
                        ++position_;
                    }
                }
                int exponent = 0;
                if (!atEnd() && (peek() == 'e' || peek() == 'E'))
                {
                    const std::size_t saved = position_;
                    ++position_;
                    int sign = 1;
                    if (!atEnd() && (peek() == '+' || peek() == '-'))
                    {
                        if (peek() == '-') sign = -1;
                        ++position_;
                    }
                    bool anyExponentDigit = false;
                    while (!atEnd() && isDigit(peek()))
                    {
                        if (exponent < 400) { exponent = exponent * 10 + static_cast<int>(peek() - '0'); }
                        anyExponentDigit = true;
                        ++position_;
                    }
                    if (!anyExponentDigit)
                    {
                        // Not an exponent after all ("1e" -> "1" followed by identifier).
                        position_ = saved;
                    } else { exponent *= sign; }
                }
                double value = mantissa;
                if (exponent != 0)
                {
                    const int steps = exponent < 0 ? -exponent : exponent;
                    double factor = 1.0;
                    for (int i = 0; i < steps && i < 400; ++i) { factor *= 10.0; }
                    value = exponent > 0 ? value * factor : value / factor;
                }
                return static_cast<float>(value);
            }

            std::string parseIdentifier()
            {
                const std::size_t start = position_;
                while (!atEnd() && isIdentifierChar(peek())) { ++position_; }
                return std::string(text_.substr(start, position_ - start));
            }

            bool lookupVariable(std::string_view name, float &out) const
            {
                if (name == "t")
                {
                    out = variables_.t;
                    return true;
                }
                if (name == "tick")
                {
                    out = variables_.tick;
                    return true;
                }
                if (name == "speed")
                {
                    out = variables_.speed;
                    return true;
                }
                if (name == "angle")
                {
                    out = variables_.angle;
                    return true;
                }
                if (name == "x")
                {
                    out = variables_.x;
                    return true;
                }
                if (name == "y")
                {
                    out = variables_.y;
                    return true;
                }
                if (name == "playerX")
                {
                    out = variables_.playerX;
                    return true;
                }
                if (name == "playerY")
                {
                    out = variables_.playerY;
                    return true;
                }
                if (name == "pi")
                {
                    out = 3.14159265358979323846f;
                    return true;
                }
                if (name == "e")
                {
                    out = 2.71828182845904523536f;
                    return true;
                }
                return false;
            }

            static int functionArity(std::string_view name)
            {
                for (const FunctionInfo &info: kFunctions) { if (info.name == name) return info.arity; }
                return -1;
            }

            bool applyFunction(std::string_view name, const float *args, int count, float &out)
            {
                const int arity = functionArity(name);
                if (arity < 0)
                {
                    fail("unknown function '" + std::string(name) + "'");
                    return false;
                }
                if (count != arity)
                {
                    fail("function '" + std::string(name) + "' expects " + std::to_string(arity) +
                         " argument(s)");
                    return false;
                }
                if (name == "sin") { out = std::sin(args[0]); } else if (
                    name == "cos") { out = std::cos(args[0]); } else if (
                    name == "tan") { out = std::tan(args[0]); } else if (name == "asin")
                {
                    if (args[0] < -1.0f || args[0] > 1.0f)
                    {
                        fail("asin domain error");
                        return false;
                    }
                    out = std::asin(args[0]);
                } else if (name == "acos")
                {
                    if (args[0] < -1.0f || args[0] > 1.0f)
                    {
                        fail("acos domain error");
                        return false;
                    }
                    out = std::acos(args[0]);
                } else if (name == "atan") { out = std::atan(args[0]); } else if (name == "sqrt")
                {
                    if (args[0] < 0.0f)
                    {
                        fail("sqrt of a negative value");
                        return false;
                    }
                    out = std::sqrt(args[0]);
                } else if (name == "abs") { out = std::fabs(args[0]); } else if (
                    name == "floor") { out = std::floor(args[0]); } else if (
                    name == "ceil") { out = std::ceil(args[0]); } else if (
                    name == "round") { out = std::round(args[0]); } else if (name == "sign")
                {
                    out = args[0] > 0.0f ? 1.0f : (args[0] < 0.0f ? -1.0f : 0.0f);
                } else if (name == "exp") { out = std::exp(args[0]); } else if (name == "log")
                {
                    if (args[0] <= 0.0f)
                    {
                        fail("log of a non-positive value");
                        return false;
                    }
                    out = std::log(args[0]);
                } else if (name == "atan2") { out = std::atan2(args[0], args[1]); } else if (
                    name == "pow") { out = std::pow(args[0], args[1]); } else if (name == "min")
                {
                    out = args[0] < args[1] ? args[0] : args[1];
                } else if (name == "max") { out = args[0] > args[1] ? args[0] : args[1]; } else if (name == "clamp")
                {
                    if (args[1] > args[2])
                    {
                        fail("clamp requires minimum <= maximum");
                        return false;
                    }
                    out = args[0] < args[1] ? args[1] : (args[0] > args[2] ? args[2] : args[0]);
                } else
                {
                    fail("unknown function '" + std::string(name) + "'");
                    return false;
                }
                if (!std::isfinite(out))
                {
                    fail("function '" + std::string(name) + "' produced a non-finite value");
                    return false;
                }
                return true;
            }

            float parseIdentifierValue()
            {
                const std::string name = parseIdentifier();
                if (name.empty())
                {
                    fail("expected an identifier");
                    return 0.0f;
                }
                if (match('('))
                {
                    float args[kMaxArguments]{};
                    int count = 0;
                    skipWhitespace();
                    if (!match(')'))
                    {
                        while (true)
                        {
                            if (count >= kMaxArguments)
                            {
                                fail("too many function arguments");
                                return 0.0f;
                            }
                            args[count++] = parseExpression();
                            if (!ok_) return 0.0f;
                            if (match(',')) { continue; }
                            if (match(')')) { break; }
                            fail("expected ',' or ')' in the argument list of '" + name + "'");
                            return 0.0f;
                        }
                    }
                    float value = 0.0f;
                    if (!applyFunction(name, args, count, value)) { return 0.0f; }
                    return value;
                }
                float value = 0.0f;
                if (!lookupVariable(name, value))
                {
                    fail("unknown variable '" + name + "'");
                    return 0.0f;
                }
                return value;
            }

            std::string_view text_{};
            const ExprVariables &variables_;
            std::size_t position_{0};
            int depth_{0};
            bool ok_{true};
            std::string error_{};
        };
    } // namespace

    ExprResult evaluateExpression(std::string_view expression, const ExprVariables &variables)
    {
        ExprResult result{};
        Parser parser(expression, variables);
        float value = 0.0f;
        std::string error;
        if (!parser.parse(value, error))
        {
            result.ok = false;
            result.value = 0.0f;
            result.error = std::move(error);
            return result;
        }
        result.ok = true;
        result.value = value;
        return result;
    }
} // namespace vstg::preview
