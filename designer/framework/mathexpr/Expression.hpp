#pragma once

// =============================================================================
// mathexpr — safe expression language for user-authored bullet behaviour.
//
// The Bullet Designer lets creators write motion functions two ways:
//   1. plain expressions:  "4 + sin(t * 0.05) * 2"
//   2. LaTeX math:         "\\frac{4 + \\sin(t \\cdot 0.05)}{2}"
// Both are parsed into the same AST, validated (unknown variables/functions are
// compile errors, not silent NaNs) and evaluated for the canvas preview.
//
// The AST can also emit C++ source so the generated game gets a compiled-in,
// allocation-free motion function instead of an interpreter.
//
// Supported grammar
//   numbers      1  2.5  .5  1e-3
//   constants    pi e tau
//   variables    t tick speed angle x y playerX playerY size count
//   operators    + - * / % ^ (right-assoc), comparison < <= > >= == !=,
//                logical && || !, ternary cond ? a : b
//   functions    sin cos tan asin acos atan atan2 sqrt abs min max clamp
//                floor ceil round trunc exp ln log log10 pow sign step
//                smoothstep lerp if
// =============================================================================

#include <memory>
#include <string>
#include <vector>

namespace vstg::designer::mathexpr
{
    // Per-evaluation variable values. Missing variables are compile errors when the
    // expression is parsed, so the callback is only consulted for known names.
    struct EvalContext
    {
        double t{0.0};
        double tick{0.0};
        double speed{0.0};
        double angle{0.0};
        double x{0.0};
        double y{0.0};
        double playerX{0.0};
        double playerY{0.0};
        double size{0.0};
        double count{0.0};
    };

    [[nodiscard]] std::vector<std::string> knownVariables();

    [[nodiscard]] std::vector<std::string> knownFunctions();

    class Expression
    {
    public:
        Expression();

        ~Expression();

        Expression(const Expression &);

        Expression &operator=(const Expression &);

        Expression(Expression &&) noexcept;

        Expression &operator=(Expression &&) noexcept;

        // Compiles `source`. On failure valid() == false and error() explains why.
        static Expression compile(const std::string &source, std::string *error = nullptr);

        // Recognises a LaTeX subset, lowers it to an expression and compiles it.
        static Expression compileLatex(const std::string &latex, std::string *error = nullptr);

        [[nodiscard]] bool valid() const noexcept;

        [[nodiscard]] const std::string &source() const noexcept;

        [[nodiscard]] const std::string &error() const noexcept;

        [[nodiscard]] std::vector<std::string> variables() const;

        // Evaluates the AST. Invalid expressions and non-finite results return 0.
        [[nodiscard]] double evaluate(const EvalContext &context) const;

        // Emits a C++17 expression string using the same variable names.
        [[nodiscard]] std::string toCpp() const;

        // Convenience: evaluate at t with all other variables zero.
        [[nodiscard]] double at(double t) const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };

    // Converts a supported LaTeX subset to a plain expression. Empty result + error
    // when the construct is unsupported (e.g. matrices, sums, integrals).
    [[nodiscard]] std::string latexToExpression(const std::string &latex, std::string *error = nullptr);

    // Self-test used by the Designer's math panel and by tests. Returns a list of
    // human readable failures; empty means every case passed.
    [[nodiscard]] std::vector<std::string> selfTest();
} // namespace vstg::designer::mathexpr
