#pragma once

// =============================================================================
// Safe math expression evaluator for BulletMotion previews.
//
// BulletMotion documents (data::BulletMotion) store user-authored expressions
// such as "angle + 12*sin(t*0.08)" in speedExpression / angleExpression /
// accelExpression / xExpression / yExpression / sizeExpression. The editor must
// evaluate those formulas to plot the motion preview. Content is untrusted
// project data, so this is a small self-contained recursive-descent parser over
// a fixed grammar: no code generation, no scripting VM, no allocation-heavy AST,
// no exceptions, and no way to reach outside the whitelisted variables and
// math functions.
//
// Grammar (lowest to highest precedence):
//   expression := term (('+' | '-') term)*
//   term       := unary (('*' | '/' | '%') unary)*
//   unary      := ('+' | '-') unary | power
//   power      := primary ('^' unary)?            // right associative
//   primary    := number | identifier | '(' expression ')'
//               | function '(' [expression (',' expression)*] ')'
//
// Numbers are parsed independently of the C locale ('.' is always the decimal
// separator, optional exponent with 'e'/'E'). Identifiers are the variables in
// ExprVariables plus the constants pi/e and the functions:
//   sin cos tan asin acos atan sqrt abs floor ceil round sign exp log atan2
//   pow min max clamp
//
// Error policy: every failure is reported through ExprResult::ok/error with
// value 0; nothing throws and nothing aborts. Division (or modulo) by zero,
// unknown variables/functions, domain errors (sqrt of a negative number, log of
// a non-positive number) and non-finite intermediate results are errors.
// Empty expressions are an error as well: callers treat an empty authored
// expression as "no override" before calling this function.
// =============================================================================

#include <string>
#include <string_view>

namespace vstg::preview
{
    // Variables an authored bullet-motion expression may reference. Units follow
    // the content model: t/tick in ticks, speed in pixels/tick, angle in degrees.
    struct ExprVariables
    {
        float t{0.0f}; // ticks since the bullet spawned
        float tick{0.0f}; // absolute preview tick
        float speed{0.0f};
        float angle{0.0f}; // degrees
        float x{0.0f};
        float y{0.0f};
        float playerX{0.0f};
        float playerY{0.0f};
    };

    struct ExprResult
    {
        bool ok{false};
        float value{0.0f};
        std::string error{};
    };

    // Evaluates `expression` against `variables`. Never throws. On failure returns
    // {false, 0.0f, message}; on success {true, value, ""}.
    //
    // Note that validation and evaluation are the same operation: an expression is
    // only known-good once it produced a finite value for the supplied variables.
    [[nodiscard]] ExprResult evaluateExpression(std::string_view expression,
                                                const ExprVariables &variables);
} // namespace vstg::preview
