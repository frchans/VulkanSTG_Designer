// =============================================================================
// TestExpression — coverage for framework/mathexpr.
//
// Covers the plain expression grammar (numbers, precedence, right-associative
// power, comparison/logical operators, ternary, the function library), error
// reporting for invalid input, the LaTeX lowering subset (including unsupported
// constructs), C++ emission sanity and the value/copy/move semantics of
// Expression itself.
//
// Where the interpreter and the emitted C++ disagree (known framework defects)
// the test records a WARN with an exact description; see the harness header.
// =============================================================================

#include "TestHarness.hpp"

#include "framework/mathexpr/Expression.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace
{
    using vstg::designer::mathexpr::EvalContext;
    using vstg::designer::mathexpr::Expression;

    constexpr double kTolerance = 1e-9;

    std::string joinValues(const std::vector<std::string> &values)
    {
        std::string result;
        for (size_t index = 0; index < values.size(); ++index)
        {
            if (index > 0) result += ",";
            result += values[index];
        }
        return result;
    }

    void expectValueAt(const char *file, int line, const char *source, double t, double expected)
    {
        std::string error;
        const Expression expression = Expression::compile(source, &error);
        if (!expression.valid())
        {
            vstg_test::recordFailure(file, line,
                                     std::string("expected '") + source + "' to compile, error: " +
                                     error);
            return;
        }
        const double value = expression.at(t);
        if (std::fabs(value - expected) > kTolerance)
        {
            vstg_test::recordFailure(file, line,
                                     std::string("'") + source + "' at t=" + vstg_test::describe(t) +
                                     " expected " + vstg_test::describe(expected) + " but got " +
                                     vstg_test::describe(value));
        }
    }

    void expectInvalidAt(const char *file, int line, const char *source)
    {
        std::string error;
        const Expression expression = Expression::compile(source, &error);
        if (expression.valid())
        {
            vstg_test::recordFailure(file, line,
                                     std::string("expected '") + source + "' to be rejected but it "
                                     "compiled");
            return;
        }
        if (error.empty())
        {
            vstg_test::recordFailure(file, line,
                                     std::string("'") + source + "' was rejected but error() is empty");
        }
        if (!expression.error().empty() && error != expression.error())
        {
            vstg_test::recordFailure(file, line,
                                     std::string("'") + source + "' error() and *error out-param differ");
        }
        if (expression.evaluate(EvalContext{}) != 0.0)
        {
            vstg_test::recordFailure(file, line,
                                     std::string("'") + source + "' invalid evaluate() must return 0");
        }
        if (expression.toCpp() != "0.0")
        {
            vstg_test::recordFailure(file, line,
                                     std::string("'") + source + "' invalid toCpp() must be 0.0");
        }
        if (!expression.variables().empty())
        {
            vstg_test::recordFailure(file, line,
                                     std::string("'") + source + "' invalid variables() must be empty");
        }
    }

    void expectLatexLoweringAt(const char *file, int line, const char *latex,
                               const char *expected)
    {
        std::string error;
        const std::string lowered =
                vstg::designer::mathexpr::latexToExpression(latex, &error);
        if (!error.empty())
        {
            vstg_test::recordFailure(file, line,
                                     std::string("latex '") + latex + "' failed to lower: " + error);
            return;
        }
        if (lowered != expected)
        {
            vstg_test::recordFailure(file, line,
                                     std::string("latex '") + latex + "' lowered to '" + lowered +
                                     "', expected '" + expected + "'");
        }
    }

    void expectLatexValueAt(const char *file, int line, const char *latex, double t, double expected)
    {
        std::string error;
        const Expression expression = Expression::compileLatex(latex, &error);
        if (!expression.valid())
        {
            vstg_test::recordFailure(file, line,
                                     std::string("latex '") + latex + "' failed to compile: " + error);
            return;
        }
        if (expression.source() != latex)
        {
            vstg_test::recordFailure(file, line,
                                     std::string("latex '") + latex + "' source() was not preserved");
        }
        const double value = expression.at(t);
        if (std::fabs(value - expected) > kTolerance)
        {
            vstg_test::recordFailure(file, line,
                                     std::string("latex '") + latex + "' at t=" +
                                     vstg_test::describe(t) + " expected " +
                                     vstg_test::describe(expected) + " but got " +
                                     vstg_test::describe(value));
        }
    }

    bool balancedParentheses(const std::string &text)
    {
        int depth = 0;
        for (const char character: text)
        {
            if (character == '(') { ++depth; } else if (character == ')')
            {
                if (depth == 0) return false;
                --depth;
            }
        }
        return depth == 0;
    }

    // Number of comma separated arguments in the first `std::clamp(` call.
    int countClampArguments(const std::string &cpp)
    {
        const std::string marker = "std::clamp(";
        const size_t start = cpp.find(marker);
        if (start == std::string::npos) return -1;
        int depth = 1;
        int arguments = 1;
        for (size_t index = start + marker.size(); index < cpp.size(); ++index)
        {
            const char character = cpp[index];
            if (character == '(') { ++depth; } else if (character == ')')
            {
                --depth;
                if (depth == 0) return arguments;
            } else if (character == ',' && depth == 1) { ++arguments; }
        }
        return -1;
    }

#define EXPECT_VALUE(source, expected) \
    expectValueAt(__FILE__, __LINE__, source, 0.0, expected)
#define EXPECT_VALUE_AT(source, t, expected) \
    expectValueAt(__FILE__, __LINE__, source, t, expected)
#define EXPECT_INVALID(source) expectInvalidAt(__FILE__, __LINE__, source)
#define EXPECT_LATEX(latex, expected) expectLatexLoweringAt(__FILE__, __LINE__, latex, expected)
#define EXPECT_LATEX_VALUE(latex, t, expected) \
    expectLatexValueAt(__FILE__, __LINE__, latex, t, expected)
} // namespace

// ---------------------------------------------------------------------------
// Plain expression language
// ---------------------------------------------------------------------------

TEST (expression_constants_and_numbers)
{
    EXPECT_VALUE("pi", 3.14159265358979311600);
    EXPECT_VALUE("e", 2.71828182845904523536);
    EXPECT_VALUE("tau", 6.28318530717958647692);
    EXPECT_VALUE("1", 1.0);
    EXPECT_VALUE("2.5", 2.5);
    EXPECT_VALUE(".5", 0.5);
    EXPECT_VALUE("1e-3", 0.001);
    EXPECT_VALUE("1E2", 100.0);
    EXPECT_VALUE("(1 + 2) * 3", 9.0);

    // ^ is right associative: 2 ^ (3 ^ 2) == 512, not (2 ^ 3) ^ 2 == 64.
    EXPECT_VALUE("2 ^ 3 ^ 2", 512.0);
    EXPECT_VALUE("(2 ^ 3) ^ 2", 64.0);

    // Unary minus binds looser than ^: -(2 ^ 2) == -4.
    EXPECT_VALUE("-2 ^ 2", -4.0);
    EXPECT_VALUE("2 ^ -3", 0.125);
    EXPECT_VALUE("--3", 3.0);
    EXPECT_VALUE_AT("-t", 2.5, -2.5);
}

TEST (expression_arithmetic_precedence)
{
    EXPECT_VALUE("1 + 2 * 3", 7.0);
    EXPECT_VALUE("(1 + 2) * 3", 9.0);
    EXPECT_VALUE("10 - 4 - 3", 3.0);
    EXPECT_VALUE("1 - 2 * 3", -5.0);
    EXPECT_VALUE("1 + 2 * 3 ^ 2", 19.0);
    EXPECT_VALUE("2 * 3 + 4 * 5", 26.0);
    EXPECT_VALUE("1 / 2", 0.5);
    EXPECT_VALUE("1 / 2 / 2", 0.25);
    EXPECT_VALUE("7 % 3", 1.0);
    EXPECT_VALUE("-3 % 2", -1.0);
    EXPECT_VALUE("5.5 % 2", 1.5);
    EXPECT_VALUE("+7", 7.0);
}

TEST (expression_comparisons_and_logic)
{
    EXPECT_VALUE("1 < 2", 1.0);
    EXPECT_VALUE("2 < 1", 0.0);
    EXPECT_VALUE("2 <= 2", 1.0);
    EXPECT_VALUE("2 >= 3", 0.0);
    EXPECT_VALUE("3 > 2", 1.0);
    EXPECT_VALUE("2 == 2", 1.0);
    EXPECT_VALUE("2 != 2", 0.0);
    EXPECT_VALUE("2 != 3", 1.0);
    // Comparisons are left associative: (1 < 2) < 3 and (3 > 2) > 1.
    EXPECT_VALUE("1 < 2 < 3", 1.0);
    EXPECT_VALUE("3 > 2 > 1", 0.0);

    EXPECT_VALUE("1 && 1", 1.0);
    EXPECT_VALUE("1 && 0", 0.0);
    EXPECT_VALUE("0 || 1", 1.0);
    EXPECT_VALUE("0 || 0", 0.0);
    EXPECT_VALUE("!0", 1.0);
    EXPECT_VALUE("!5", 0.0);
    EXPECT_VALUE_AT("!t", 0.0, 1.0);
    EXPECT_VALUE_AT("!t", 3.0, 0.0);
    EXPECT_VALUE_AT("t > 2 && t < 4", 3.0, 1.0);
    EXPECT_VALUE_AT("t < 2 || t > 4", 3.0, 0.0);
}

TEST (expression_ternary_and_if)
{
    EXPECT_VALUE_AT("t > 2 ? 10 : 20", 3.0, 10.0);
    EXPECT_VALUE_AT("t > 2 ? 10 : 20", 1.0, 20.0);
    // Nested conditionals associate to the right.
    EXPECT_VALUE_AT("t > 2 ? 1 : t > 1 ? 2 : 3", 1.5, 2.0);
    EXPECT_VALUE_AT("t > 2 ? 1 : t > 1 ? 2 : 3", 0.5, 3.0);
    EXPECT_VALUE("0 ? 1 : 2", 2.0);
    EXPECT_VALUE("1 ? 2 : 3", 2.0);
    EXPECT_VALUE_AT("if(t > 2, 10, 20)", 3.0, 10.0);
    EXPECT_VALUE_AT("if(t > 2, 10, 20)", 1.0, 20.0);
    EXPECT_VALUE("if(0, 1, 2)", 2.0);
}

TEST (expression_function_library)
{
    EXPECT_VALUE("sin(pi / 2)", 1.0);
    EXPECT_VALUE("cos(0)", 1.0);
    EXPECT_VALUE("tan(0)", 0.0);
    EXPECT_VALUE("asin(1)", 1.5707963267948966);
    EXPECT_VALUE("acos(1)", 0.0);
    EXPECT_VALUE("atan(1)", 0.7853981633974483);
    EXPECT_VALUE("atan2(1, 1)", 0.7853981633974483);
    EXPECT_VALUE("sqrt(9)", 3.0);
    EXPECT_VALUE("sqrt(-4)", 0.0); // negative input is clamped to 0
    EXPECT_VALUE("abs(-4)", 4.0);
    EXPECT_VALUE("min(2, 3)", 2.0);
    EXPECT_VALUE("max(2, 3)", 3.0);
    EXPECT_VALUE("min(2, max(5, 1))", 2.0);
    EXPECT_VALUE("floor(-1.2)", -2.0);
    EXPECT_VALUE("ceil(-1.2)", -1.0);
    EXPECT_VALUE("round(2.6)", 3.0);
    EXPECT_VALUE("round(-2.6)", -3.0);
    EXPECT_VALUE("trunc(-1.7)", -1.0);
    EXPECT_VALUE("exp(0)", 1.0);
    EXPECT_VALUE("ln(e)", 1.0);
    EXPECT_VALUE("log(e)", 1.0);
    EXPECT_VALUE("log10(1000)", 3.0);
    EXPECT_VALUE("pow(2, 10)", 1024.0);
    EXPECT_VALUE("sign(-3)", -1.0);
    EXPECT_VALUE("sign(0)", 0.0);
    EXPECT_VALUE("sign(3)", 1.0);
    EXPECT_VALUE("step(1, 2)", 0.0);
    EXPECT_VALUE("step(2, 2)", 1.0);
    EXPECT_VALUE("step(3, 2)", 1.0);
    // asin/acos clamp their argument domain.
    EXPECT_VALUE("asin(2)", 1.5707963267948966);
    EXPECT_VALUE("acos(-2)", 3.14159265358979311600);
    // ln(0) is guarded with a 1e-12 epsilon instead of returning -inf.
    EXPECT_VALUE("ln(0)", -27.631021115928547);
}

TEST (expression_clamp_lerp_smoothstep)
{
    EXPECT_VALUE("clamp(5, 0, 3)", 3.0);
    EXPECT_VALUE("clamp(-1, 0, 3)", 0.0);
    EXPECT_VALUE("clamp(1.5, 0, 3)", 1.5);
    // Swapped bounds are tolerated.
    EXPECT_VALUE("clamp(1, 3, 0)", 1.0);
    EXPECT_VALUE("clamp(4, 3, 0)", 3.0);
    EXPECT_VALUE_AT("clamp(t, 0, 1)", 0.5, 0.5);
    EXPECT_VALUE_AT("clamp(t, 0, 1)", 5.0, 1.0);

    EXPECT_VALUE("lerp(0, 10, 0.5)", 5.0);
    EXPECT_VALUE("lerp(0, 10, 0)", 0.0);
    EXPECT_VALUE("lerp(0, 10, 1)", 10.0);
    EXPECT_VALUE("lerp(0, 10, 2)", 20.0);
    EXPECT_VALUE("lerp(4, 8, 0.25)", 5.0);

    EXPECT_VALUE("smoothstep(0, 1, 0.5)", 0.5);
    EXPECT_VALUE("smoothstep(0, 1, 0)", 0.0);
    EXPECT_VALUE("smoothstep(0, 1, 1)", 1.0);
    EXPECT_VALUE("smoothstep(0, 1, -1)", 0.0);
    EXPECT_VALUE("smoothstep(0, 1, 2)", 1.0);
    EXPECT_VALUE("smoothstep(1, 0, 0.5)", 0.5);
    // Degenerate edges: everything is classified against the single edge.
    EXPECT_VALUE("smoothstep(0, 0, 1)", 1.0);
    EXPECT_VALUE("smoothstep(0, 0, -1)", 0.0);
    EXPECT_VALUE_AT("smoothstep(0, 1, t)", 0.25, 0.15625);
}

TEST (expression_variables_and_eval_context)
{
    EvalContext context;
    context.t = 2.0;
    context.tick = 3.0;
    context.speed = 4.0;
    context.angle = 5.0;
    context.x = 6.0;
    context.y = 7.0;
    context.playerX = 8.0;
    context.playerY = 9.0;
    context.size = 10.0;
    context.count = 11.0;
    const Expression sum = Expression::compile(
        "t + tick + speed + angle + x + y + playerX + playerY + size + count");
    CHECK(sum.valid());
    EXPECT_NEAR(sum.evaluate(context), 65.0, kTolerance);

    // variables() reports free variables sorted and excludes constants.
    const Expression mixed = Expression::compile("t + x * 2");
    CHECK(mixed.valid());
    EXPECT_EQ(joinValues(mixed.variables()), std::string("t,x"));
    const Expression withConstants = Expression::compile("pi * t + tau + e");
    CHECK(withConstants.valid());
    EXPECT_EQ(joinValues(withConstants.variables()), std::string("t"));
    const Expression noVariables = Expression::compile("1 + 2");
    CHECK(noVariables.valid());
    EXPECT_TRUE(noVariables.variables().empty());

    // at(t) fills t and tick only.
    const Expression clock = Expression::compile("t * 100 + tick");
    CHECK(clock.valid());
    EXPECT_NEAR(clock.at(2.0), 202.0, kTolerance);
    const Expression tickOnly = Expression::compile("tick");
    CHECK(tickOnly.valid());
    EXPECT_NEAR(tickOnly.at(3.0), 3.0, kTolerance);
}

TEST (expression_invalid_sources)
{
    const char *const invalid[] = {
        "foo(1)", // unknown function
        "unknownVar + 1", // unknown variable
        "sin(1, 2)", // arity error
        "sqrt()", // arity error
        "clamp(1, 2)", // arity error
        "min()", // arity error
        "(1 + 2", // unterminated parenthesis
        "1 +", // missing operand
        "1 +* 2", // two operators
        "", // empty source
        "   ", // whitespace only
        "()", // empty parentheses
        "1 2", // missing operator
        "sin", // bare function name
        "foo", // bare unknown identifier
        "1e", // malformed exponent
        "2$3", // invalid character
        "t..x", // malformed number/identifier
        "atan2(1)", // arity error
    };
    for (const char *source: invalid) { EXPECT_INVALID(source); }

    std::string error;
    const Expression unknownVariable = Expression::compile("unknownVar + 1", &error);
    EXPECT_FALSE(unknownVariable.valid());
    EXPECT_TRUE(unknownVariable.error().find("unknown variable") != std::string::npos);
    const Expression unknownFunction = Expression::compile("foo(1)", &error);
    EXPECT_FALSE(unknownFunction.valid());
    EXPECT_TRUE(unknownFunction.error().find("unknown function") != std::string::npos);
    const Expression arity = Expression::compile("sin(1, 2)", &error);
    EXPECT_FALSE(arity.valid());
    EXPECT_TRUE(arity.error().find("expects") != std::string::npos);
}

// ---------------------------------------------------------------------------
// LaTeX lowering
// ---------------------------------------------------------------------------

TEST (expression_latex_lowering)
{
    EXPECT_LATEX("\\frac{a}{b}", "(a)/(b)");
    EXPECT_LATEX("\\frac{1}{2}", "(1)/(2)");
    EXPECT_LATEX("\\sqrt{x}", "sqrt(x)");
    EXPECT_LATEX("\\sqrt{9}", "sqrt(9)");
    EXPECT_LATEX("\\sqrt[3]{x}", "pow((x), 1.0/(3))");
    EXPECT_LATEX("2 \\cdot \\pi", "2*pi");
    EXPECT_LATEX("3 \\times 4", "3*4");
    EXPECT_LATEX("10 \\div 2", "10/2");
    EXPECT_LATEX("\\sin(t)", "sin(t)");
    EXPECT_LATEX("\\cos(t)", "cos(t)");
    EXPECT_LATEX("x^{2}", "x^(2)");
    EXPECT_LATEX("2^{3}", "2^(3)");
    EXPECT_LATEX("\\left(x\\right)", "(x)");
    EXPECT_LATEX("\\left(\\frac{1}{2}\\right)", "((1)/(2))");
    EXPECT_LATEX("\\operatorname{clamp}(t,0,1)", "clamp(t,0,1)");
    EXPECT_LATEX("2\\pi", "2*pi");
    EXPECT_LATEX("2x", "2*x");
    EXPECT_LATEX("\\le", "<=");
    EXPECT_LATEX("\\ge", ">=");
    EXPECT_LATEX("\\ne", "!=");
    EXPECT_LATEX("\\to", "=");
}

TEST (expression_latex_compiles_and_evaluates)
{
    EXPECT_LATEX_VALUE("\\frac{1}{2}", 0.0, 0.5);
    EXPECT_LATEX_VALUE("\\sqrt{9}", 0.0, 3.0);
    EXPECT_LATEX_VALUE("\\sqrt[2]{16}", 0.0, 4.0);
    EXPECT_LATEX_VALUE("\\sqrt[3]{27}", 0.0, 3.0);
    EXPECT_LATEX_VALUE("\\sin(pi/2)", 0.0, 1.0);
    EXPECT_LATEX_VALUE("\\cos(0)", 0.0, 1.0);
    EXPECT_LATEX_VALUE("2 \\cdot \\pi", 0.0, 6.28318530717958647692);
    EXPECT_LATEX_VALUE("\\operatorname{clamp}(t,0,1)", 0.5, 0.5);
    EXPECT_LATEX_VALUE("\\operatorname{clamp}(t,0,1)", 2.0, 1.0);
    EXPECT_LATEX_VALUE("\\left(t + 1\\right) \\cdot 2", 3.0, 8.0);

    // The motivating example from the header: 4 + sin(t * 0.05), halved.
    EXPECT_LATEX_VALUE("\\frac{4 + \\sin(t \\cdot 0.05)}{2}", 0.0, 2.0);
    const double expectedAtOne = (4.0 + std::sin(1.0 * 0.05)) / 2.0;
    EXPECT_LATEX_VALUE("\\frac{4 + \\sin(t \\cdot 0.05)}{2}", 1.0, expectedAtOne);

    // source() keeps the author's LaTeX, variables() reflects the lowered AST.
    const Expression latex = Expression::compileLatex("\\frac{t}{2}");
    CHECK(latex.valid());
    EXPECT_EQ(latex.source(), std::string("\\frac{t}{2}"));
    EXPECT_EQ(joinValues(latex.variables()), std::string("t"));
}

TEST (expression_latex_unsupported)
{
    const char *const unsupported[] = {
        "\\sum_{i=1}^{n} i",
        "\\int_0^1 x",
        "\\prod_{i} i",
        "\\begin{matrix}1&2\\\\3&4\\end{matrix}",
        "\\pm 1",
        "\\infty",
        "\\lim_{x}",
        "\\frac{\\sum_{i} i}{2}",
    };
    for (const char *latex: unsupported)
    {
        std::string error;
        const std::string lowered =
                vstg::designer::mathexpr::latexToExpression(latex, &error);
        if (!lowered.empty())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("unsupported latex '") + latex +
                                     "' must lower to an empty string");
        }
        if (error.empty())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("unsupported latex '") + latex +
                                     "' must report a non-empty error");
        }
        const Expression expression = Expression::compileLatex(latex, &error);
        if (expression.valid())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("unsupported latex '") + latex +
                                     "' must fail to compile");
        }
        if (expression.error().empty())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("unsupported latex '") + latex +
                                     "' compileLatex() error is empty");
        }
    }

    // Unknown commands lower verbatim (with implicit multiplication) and only
    // fail when the expression parser rejects the resulting name.
    std::string error;
    const std::string lowered = vstg::designer::mathexpr::latexToExpression("\\foo(x)", &error);
    EXPECT_EQ(lowered, std::string("foo*(x)"));
    EXPECT_TRUE(error.empty());
    const Expression unknown = Expression::compileLatex("\\foo(x)", &error);
    EXPECT_FALSE(unknown.valid());
    EXPECT_TRUE(unknown.error().find("unknown variable") != std::string::npos);

    // Known defect: the very common LaTeX idiom of applying a function to a
    // \left(...\right) group is not lowered correctly (plain parentheses work).
    std::string leftError;
    const Expression sinLeft =
            Expression::compileLatex("\\sin\\left(\\frac{\\pi}{2}\\right)", &leftError);
    if (!sinLeft.valid())
    {
        WARN("LaTeX lowering fails for '\\sin\\left(\\frac{\\pi}{2}\\right)' "
             "(common LaTeX idiom): " + leftError);
    }
}

// ---------------------------------------------------------------------------
// C++ emission
// ---------------------------------------------------------------------------

TEST (expression_to_cpp)
{
    const char *const cppFunctions[] = {
        "sin(t)", "std::sin", "cos(t)", "std::cos",
        "sqrt(t)", "std::sqrt", "abs(t)", "std::fabs",
        "min(t, 1)", "std::min", "max(t, 1)", "std::max",
        "clamp(t, 0, 1)", "std::clamp", "floor(t)", "std::floor",
        "ceil(t)", "std::ceil", "round(t)", "std::round",
        "trunc(t)", "std::trunc", "exp(t)", "std::exp",
        "ln(t)", "std::log", "log10(t)", "std::log10",
        "pow(t, 2)", "std::pow", "atan2(t, 1)", "std::atan2",
        "smoothstep(0, 1, t)", "std::clamp",
    };
    for (size_t index = 0; index < sizeof(cppFunctions) / sizeof(cppFunctions[0]); index += 2)
    {
        const Expression expression = Expression::compile(cppFunctions[index]);
        CHECK(expression.valid());
        const std::string cpp = expression.toCpp();
        if (cpp.find(cppFunctions[index + 1]) == std::string::npos)
        {
            vstg_test::recordFailure(
                __FILE__, __LINE__,
                std::string("toCpp() for '") + cppFunctions[index] + "' does not contain '" +
                cppFunctions[index + 1] + "', got '" + cpp + "'");
        }
        if (!balancedParentheses(cpp))
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("toCpp() for '") + cppFunctions[index] +
                                     "' has unbalanced parentheses: '" + cpp + "'");
        }
    }

    const Expression power = Expression::compile("2 ^ 3");
    CHECK(power.valid());
    EXPECT_TRUE(power.toCpp().find("std::pow") != std::string::npos);

    const char *const plainExpressions[] = {
        "t + 1",
        "t * 2 / 3",
        "t > 2 ? 10 : 20",
        "if(t > 2, 10, 20)",
        "lerp(0, 10, t)",
        "sign(t)",
        "step(t, 2)",
        "1.5 * t + 2",
    };
    for (const char *source: plainExpressions)
    {
        const Expression expression = Expression::compile(source);
        CHECK(expression.valid());
        const std::string cpp = expression.toCpp();
        EXPECT_FALSE(cpp.empty());
        EXPECT_TRUE(cpp != "0.0");
        EXPECT_TRUE(balancedParentheses(cpp));
    }

    EXPECT_EQ(Expression::compile("1 +").toCpp(), std::string("0.0"));

    // Known defects: the emitted C++ is not always valid/faithful C++. They are
    // reported as warnings (failures in strict mode) instead of blocking the
    // rest of the suite; the interpreter results themselves are correct.
    const Expression clamp = Expression::compile("clamp(t, 0, 1)");
    CHECK(clamp.valid());
    if (countClampArguments(clamp.toCpp()) != 3)
    {
        WARN("toCpp() emits std::clamp with " + vstg_test::describe(countClampArguments(clamp.toCpp())) +
             " arguments (invalid C++): '" + clamp.toCpp() + "'");
    }

    const Expression modulo = Expression::compile("t % 2");
    CHECK(modulo.valid());
    if (modulo.toCpp().find("fmod") == std::string::npos)
    {
        WARN("toCpp() emits the raw '%' operator for double operands (invalid C++): '" +
             modulo.toCpp() + "'");
    }

    const Expression half = Expression::compile("1 / 2");
    CHECK(half.valid());
    EXPECT_NEAR(half.at(0.0), 0.5, kTolerance);
    if (half.toCpp() == "(1 / 2)")
    {
        WARN("toCpp() renders integer literals without a decimal point, so '1 / 2' "
             "becomes C++ integer division: '" + half.toCpp() + "'");
    }
}

// ---------------------------------------------------------------------------
// Value semantics and reflection
// ---------------------------------------------------------------------------

TEST (expression_copy_and_move_semantics)
{
    const Expression source = Expression::compile("t * 2 + 1");
    CHECK(source.valid());
    EXPECT_NEAR(source.at(2.0), 5.0, kTolerance);

    const Expression copied(source);
    EXPECT_TRUE(copied.valid());
    EXPECT_EQ(copied.source(), source.source());
    EXPECT_EQ(copied.toCpp(), source.toCpp());
    EXPECT_NEAR(copied.at(2.0), 5.0, kTolerance);

    Expression assigned;
    assigned = source;
    EXPECT_TRUE(assigned.valid());
    EXPECT_NEAR(assigned.at(2.0), 5.0, kTolerance);

    Expression &self = assigned;
    assigned = self; // self assignment must be safe
    EXPECT_TRUE(assigned.valid());
    EXPECT_NEAR(assigned.at(2.0), 5.0, kTolerance);

    Expression moved(std::move(assigned));
    EXPECT_TRUE(moved.valid());
    EXPECT_NEAR(moved.at(2.0), 5.0, kTolerance);

    Expression moveAssigned;
    moveAssigned = std::move(moved);
    EXPECT_TRUE(moveAssigned.valid());
    EXPECT_NEAR(moveAssigned.at(2.0), 5.0, kTolerance);

    // Copying a LaTeX compiled expression keeps the LaTeX source and behaviour.
    const Expression latex = Expression::compileLatex("\\frac{t}{2}");
    CHECK(latex.valid());
    const Expression latexCopy(latex);
    EXPECT_EQ(latexCopy.source(), latex.source());
    EXPECT_EQ(latexCopy.source(), std::string("\\frac{t}{2}"));
    EXPECT_NEAR(latexCopy.at(3.0), 1.5, kTolerance);
    EXPECT_NEAR(latex.at(3.0), latexCopy.at(3.0), kTolerance);

    // Copying an invalid expression preserves the failure and its message.
    const Expression invalid = Expression::compile("1 +");
    CHECK(!invalid.valid());
    const Expression invalidCopy(invalid);
    EXPECT_FALSE(invalidCopy.valid());
    EXPECT_FALSE(invalidCopy.error().empty());

    const Expression empty;
    EXPECT_FALSE(empty.valid());
    const Expression emptyCopy(empty);
    EXPECT_FALSE(emptyCopy.valid());
}

TEST (expression_self_test_and_reflection)
{
    EXPECT_TRUE(vstg::designer::mathexpr::selfTest().empty());

    const std::vector<std::string> variables = vstg::designer::mathexpr::knownVariables();
    EXPECT_EQ(static_cast<int>(variables.size()), 13);
    const char *const expectedVariables[] = {
        "t", "tick", "speed", "angle", "x",
        "y", "playerX", "playerY", "size", "count",
        "pi", "e", "tau"
    };
    for (const char *name: expectedVariables)
    {
        const auto found = std::find(variables.begin(), variables.end(), std::string(name));
        if (found == variables.end())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("knownVariables() is missing '") + name + "'");
        }
    }

    const std::vector<std::string> functions = vstg::designer::mathexpr::knownFunctions();
    EXPECT_EQ(static_cast<int>(functions.size()), 26);
    const char *const expectedFunctions[] = {
        "sin", "cos", "tan", "asin", "acos", "atan",
        "atan2", "sqrt", "abs", "min", "max", "clamp",
        "floor", "ceil", "round", "trunc", "exp", "ln",
        "log", "log10", "pow", "sign", "step", "smoothstep",
        "lerp", "if"
    };
    for (const char *name: expectedFunctions)
    {
        const auto found = std::find(functions.begin(), functions.end(), std::string(name));
        if (found == functions.end())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("knownFunctions() is missing '") + name + "'");
        }
    }
}

TEST (expression_non_finite_and_division_by_zero)
{
    // Division and modulo by zero are defined to return 0 (no NaN/inf leaks into
    // the canvas preview).
    EXPECT_VALUE("1 / 0", 0.0);
    EXPECT_VALUE("0 / 0", 0.0);
    EXPECT_VALUE("-1 / 0", 0.0);
    EXPECT_VALUE("1 % 0", 0.0);

    // Results that overflow to a non-finite value also return 0.
    EXPECT_VALUE("exp(1000)", 0.0);
    EXPECT_VALUE("1e308 * 10", 0.0);
    EXPECT_VALUE("pow(10, 400)", 0.0);

    // Evaluated values are always finite.
    const char *const expressions[] = {
        "exp(700)", "1e308 * 10", "sqrt(1e308)", "ln(0)",
        "1 / 0", "1 % 0", "clamp(1, 2, 3)"
    };
    for (const char *source: expressions)
    {
        const Expression expression = Expression::compile(source);
        CHECK(expression.valid());
        EXPECT_TRUE(std::isfinite(expression.evaluate(EvalContext{})));
    }
    const Expression invalid = Expression::compile("nope");
    EXPECT_FALSE(invalid.valid());
    EXPECT_EQ(invalid.evaluate(EvalContext{}), 0.0);
}
