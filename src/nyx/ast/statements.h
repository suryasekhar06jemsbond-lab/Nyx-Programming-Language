#pragma once
#include "ast.h"
#include <utility>

namespace nyx {

// ── Statement nodes ─────────────────────────────────────────────────────────

/// A bare expression used as a statement (e.g. a function call).
class ExpressionStmt : public Stmt {
public:
    ExprPtr expression;

    ExpressionStmt(ExprPtr expression, SourceLocation loc)
        : Stmt(std::move(loc)), expression(std::move(expression)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Variable binding: `let x = 42` or `let mut (a, b): (int, int) = ...`
class LetStmt : public Stmt {
public:
    PatternPtr pattern;
    TypeAnnotationPtr type;   // nullable — type may be inferred
    ExprPtr initializer;
    bool isMutable;

    LetStmt(PatternPtr pattern, TypeAnnotationPtr type, ExprPtr initializer,
            bool isMutable, SourceLocation loc)
        : Stmt(std::move(loc)), pattern(std::move(pattern)),
          type(std::move(type)), initializer(std::move(initializer)),
          isMutable(isMutable) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `return` or `return expr`
class ReturnStmt : public Stmt {
public:
    ExprPtr value;  // nullable — bare `return` has no value

    ReturnStmt(ExprPtr value, SourceLocation loc)
        : Stmt(std::move(loc)), value(std::move(value)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `break`, `break 'label`, or `break value`
class BreakStmt : public Stmt {
public:
    std::string label;  // empty if no label
    ExprPtr value;      // nullable — for `break value` from loops

    BreakStmt(std::string label, ExprPtr value, SourceLocation loc)
        : Stmt(std::move(loc)), label(std::move(label)),
          value(std::move(value)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `continue` or `continue 'label`
class ContinueStmt : public Stmt {
public:
    std::string label;  // empty if no label

    ContinueStmt(std::string label, SourceLocation loc)
        : Stmt(std::move(loc)), label(std::move(label)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `while condition { body }`
class WhileStmt : public Stmt {
public:
    ExprPtr condition;
    StmtPtr body;

    WhileStmt(ExprPtr condition, StmtPtr body, SourceLocation loc)
        : Stmt(std::move(loc)), condition(std::move(condition)),
          body(std::move(body)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `for pattern in iterable { body }`
class ForStmt : public Stmt {
public:
    PatternPtr pattern;
    ExprPtr iterable;
    StmtPtr body;

    ForStmt(PatternPtr pattern, ExprPtr iterable, StmtPtr body,
            SourceLocation loc)
        : Stmt(std::move(loc)), pattern(std::move(pattern)),
          iterable(std::move(iterable)), body(std::move(body)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `par_for pattern in iterable { body }`
class ParForStmt : public Stmt {
public:
    PatternPtr pattern;
    ExprPtr iterable;
    StmtPtr body;

    ParForStmt(PatternPtr pattern, ExprPtr iterable, StmtPtr body,
            SourceLocation loc)
        : Stmt(std::move(loc)), pattern(std::move(pattern)),
          iterable(std::move(iterable)), body(std::move(body)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `loop { body }` or `'label: loop { body }`
class LoopStmt : public Stmt {
public:
    StmtPtr body;
    std::string label;  // empty if no label

    LoopStmt(StmtPtr body, std::string label, SourceLocation loc)
        : Stmt(std::move(loc)), body(std::move(body)),
          label(std::move(label)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `throw expr`
class ThrowStmt : public Stmt {
public:
    ExprPtr value;

    ThrowStmt(ExprPtr value, SourceLocation loc)
        : Stmt(std::move(loc)), value(std::move(value)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

// ── Error statement ───────────────────────────────────────────────────────────

/// Represents a statement that could not be parsed correctly.
/// This allows the parser to recover from errors and continue parsing.
class ErrorStmt : public Stmt {
public:
    std::string message;  // Description of the parse error

    ErrorStmt(std::string message, SourceLocation loc)
        : Stmt(std::move(loc)), message(std::move(message)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

} // namespace nyx
