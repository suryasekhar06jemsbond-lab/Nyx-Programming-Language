#pragma once
#include "ast.h"
#include "../lexer/token.h"
#include <cstdint>
#include <utility>

namespace nyx {

// ── Helper structs used by expression nodes ─────────────────────────────────

/// A parameter in a lambda expression.
struct LambdaParam {
    std::string name;
    TypeAnnotationPtr type;  // nullable — type may be inferred

    LambdaParam() = default;
    LambdaParam(std::string name, TypeAnnotationPtr type)
        : name(std::move(name)), type(std::move(type)) {}
};

/// An arm in a match expression.
struct MatchArm {
    PatternPtr pattern;
    ExprPtr guard;   // nullable — optional `if` guard
    ExprPtr body;

    MatchArm() = default;
    MatchArm(PatternPtr pattern, ExprPtr guard, ExprPtr body)
        : pattern(std::move(pattern)), guard(std::move(guard)),
          body(std::move(body)) {}
};

/// A catch clause in a try expression.
struct CatchClause {
    PatternPtr pattern;
    ExprPtr body;

    CatchClause() = default;
    CatchClause(PatternPtr pattern, ExprPtr body)
        : pattern(std::move(pattern)), body(std::move(body)) {}
};

// ── Literal expressions ─────────────────────────────────────────────────────

class NumberLiteral : public Expr {
public:
    int64_t value;

    NumberLiteral(int64_t value, SourceLocation loc)
        : Expr(std::move(loc)), value(value) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class FloatLiteral : public Expr {
public:
    double value;

    FloatLiteral(double value, SourceLocation loc)
        : Expr(std::move(loc)), value(value) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class BoolLiteral : public Expr {
public:
    bool value;

    BoolLiteral(bool value, SourceLocation loc)
        : Expr(std::move(loc)), value(value) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class StringLiteral : public Expr {
public:
    std::string value;
    bool isInterpolated;  // reserved for future string interpolation support

    StringLiteral(std::string value, bool isInterpolated, SourceLocation loc)
        : Expr(std::move(loc)), value(std::move(value)),
          isInterpolated(isInterpolated) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class CharLiteral : public Expr {
public:
    char value;

    CharLiteral(char value, SourceLocation loc)
        : Expr(std::move(loc)), value(value) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class NilLiteral : public Expr {
public:
    explicit NilLiteral(SourceLocation loc)
        : Expr(std::move(loc)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Identifier ──────────────────────────────────────────────────────────────

class IdentifierExpr : public Expr {
public:
    std::string name;

    IdentifierExpr(std::string name, SourceLocation loc)
        : Expr(std::move(loc)), name(std::move(name)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Operator expressions ────────────────────────────────────────────────────

class BinaryExpr : public Expr {
public:
    ExprPtr left;
    TokenType op;
    ExprPtr right;

    BinaryExpr(ExprPtr left, TokenType op, ExprPtr right, SourceLocation loc)
        : Expr(std::move(loc)), left(std::move(left)), op(op),
          right(std::move(right)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class UnaryExpr : public Expr {
public:
    TokenType op;
    ExprPtr operand;
    bool isPrefix;  // true for prefix ops; false reserved for future postfix ops

    UnaryExpr(TokenType op, ExprPtr operand, bool isPrefix, SourceLocation loc)
        : Expr(std::move(loc)), op(op), operand(std::move(operand)),
          isPrefix(isPrefix) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Access & call expressions ───────────────────────────────────────────────

class CallExpr : public Expr {
public:
    ExprPtr callee;
    std::vector<ExprPtr> arguments;
    std::vector<std::string> argumentNames;  // for named arguments (parallel to arguments)

    CallExpr(ExprPtr callee, std::vector<ExprPtr> arguments,
             std::vector<std::string> argumentNames, SourceLocation loc)
        : Expr(std::move(loc)), callee(std::move(callee)),
          arguments(std::move(arguments)),
          argumentNames(std::move(argumentNames)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class IndexExpr : public Expr {
public:
    ExprPtr object;
    ExprPtr index;

    IndexExpr(ExprPtr object, ExprPtr index, SourceLocation loc)
        : Expr(std::move(loc)), object(std::move(object)),
          index(std::move(index)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class MemberAccessExpr : public Expr {
public:
    ExprPtr object;
    std::string member;

    MemberAccessExpr(ExprPtr object, std::string member, SourceLocation loc)
        : Expr(std::move(loc)), object(std::move(object)),
          member(std::move(member)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class MethodCallExpr : public Expr {
public:
    ExprPtr object;
    std::string method;
    std::vector<ExprPtr> arguments;

    MethodCallExpr(ExprPtr object, std::string method,
                   std::vector<ExprPtr> arguments, SourceLocation loc)
        : Expr(std::move(loc)), object(std::move(object)),
          method(std::move(method)), arguments(std::move(arguments)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Assignment expressions ──────────────────────────────────────────────────

class AssignExpr : public Expr {
public:
    ExprPtr target;
    ExprPtr value;

    AssignExpr(ExprPtr target, ExprPtr value, SourceLocation loc)
        : Expr(std::move(loc)), target(std::move(target)),
          value(std::move(value)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class CompoundAssignExpr : public Expr {
public:
    ExprPtr target;
    TokenType op;  // e.g. PlusEqual, MinusEqual, etc.
    ExprPtr value;

    CompoundAssignExpr(ExprPtr target, TokenType op, ExprPtr value,
                       SourceLocation loc)
        : Expr(std::move(loc)), target(std::move(target)), op(op),
          value(std::move(value)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Compound literal expressions ────────────────────────────────────────────

class ArrayLiteral : public Expr {
public:
    std::vector<ExprPtr> elements;

    ArrayLiteral(std::vector<ExprPtr> elements, SourceLocation loc)
        : Expr(std::move(loc)), elements(std::move(elements)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class MapLiteral : public Expr {
public:
    std::vector<std::pair<ExprPtr, ExprPtr>> entries;

    MapLiteral(std::vector<std::pair<ExprPtr, ExprPtr>> entries,
               SourceLocation loc)
        : Expr(std::move(loc)), entries(std::move(entries)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class TupleLiteral : public Expr {
public:
    std::vector<ExprPtr> elements;

    TupleLiteral(std::vector<ExprPtr> elements, SourceLocation loc)
        : Expr(std::move(loc)), elements(std::move(elements)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class StructLiteral : public Expr {
public:
    std::string name;
    std::vector<std::pair<std::string, ExprPtr>> fields;

    StructLiteral(std::string name,
                  std::vector<std::pair<std::string, ExprPtr>> fields,
                  SourceLocation loc)
        : Expr(std::move(loc)), name(std::move(name)),
          fields(std::move(fields)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Functional expressions ──────────────────────────────────────────────────

class LambdaExpr : public Expr {
public:
    std::vector<LambdaParam> params;
    TypeAnnotationPtr returnType;  // nullable — may be inferred
    ExprPtr body;

    LambdaExpr(std::vector<LambdaParam> params, TypeAnnotationPtr returnType,
               ExprPtr body, SourceLocation loc)
        : Expr(std::move(loc)), params(std::move(params)),
          returnType(std::move(returnType)), body(std::move(body)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class PipeExpr : public Expr {
public:
    ExprPtr left;
    ExprPtr right;

    PipeExpr(ExprPtr left, ExprPtr right, SourceLocation loc)
        : Expr(std::move(loc)), left(std::move(left)),
          right(std::move(right)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Control flow expressions ────────────────────────────────────────────────

class IfExpr : public Expr {
public:
    ExprPtr condition;
    ExprPtr thenBranch;
    ExprPtr elseBranch;  // nullable

    IfExpr(ExprPtr condition, ExprPtr thenBranch, ExprPtr elseBranch,
           SourceLocation loc)
        : Expr(std::move(loc)), condition(std::move(condition)),
          thenBranch(std::move(thenBranch)),
          elseBranch(std::move(elseBranch)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class MatchExpr : public Expr {
public:
    ExprPtr subject;
    std::vector<MatchArm> arms;

    MatchExpr(ExprPtr subject, std::vector<MatchArm> arms, SourceLocation loc)
        : Expr(std::move(loc)), subject(std::move(subject)),
          arms(std::move(arms)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class BlockExpr : public Expr {
public:
    std::vector<StmtPtr> statements;
    ExprPtr finalExpr;  // nullable — the implicit return value of the block

    BlockExpr(std::vector<StmtPtr> statements, ExprPtr finalExpr,
              SourceLocation loc)
        : Expr(std::move(loc)), statements(std::move(statements)),
          finalExpr(std::move(finalExpr)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Other expressions ───────────────────────────────────────────────────────

class RangeExpr : public Expr {
public:
    ExprPtr start;
    ExprPtr end;
    bool inclusive;  // true for ..=, false for ..

    RangeExpr(ExprPtr start, ExprPtr end, bool inclusive, SourceLocation loc)
        : Expr(std::move(loc)), start(std::move(start)),
          end(std::move(end)), inclusive(inclusive) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class SpreadExpr : public Expr {
public:
    ExprPtr expr;

    SpreadExpr(ExprPtr expr, SourceLocation loc)
        : Expr(std::move(loc)), expr(std::move(expr)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class TryExpr : public Expr {
public:
    ExprPtr tryBody;
    std::vector<CatchClause> catches;

    TryExpr(ExprPtr tryBody, std::vector<CatchClause> catches,
            SourceLocation loc)
        : Expr(std::move(loc)), tryBody(std::move(tryBody)),
          catches(std::move(catches)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

class CastExpr : public Expr {
public:
    ExprPtr expr;
    TypeAnnotationPtr targetType;

    CastExpr(ExprPtr expr, TypeAnnotationPtr targetType, SourceLocation loc)
        : Expr(std::move(loc)), expr(std::move(expr)),
          targetType(std::move(targetType)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Error expressions ─────────────────────────────────────────────────────────

/// Represents an expression that could not be parsed correctly.
/// This allows the parser to recover from errors and continue parsing.
class ErrorExpr : public Expr {
public:
    std::string message;  // Description of the parse error

    ErrorExpr(std::string message, SourceLocation loc)
        : Expr(std::move(loc)), message(std::move(message)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

} // namespace nyx
