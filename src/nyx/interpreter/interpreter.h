#pragma once
#include "value.h"
#include "environment.h"
#include "../ast/ast.h"
#include "../ast/expressions.h"
#include "../ast/statements.h"
#include "../ast/declarations.h"
#include "../ast/patterns.h"
#include "../ast/types.h"
#include "../lexer/token.h"
#include "../common/source_location.h"
#include <string>
#include <vector>
#include <memory>
#include <stdexcept>

namespace nyx {

/// Tree-walking interpreter for the Nyx programming language.
/// Implements ASTVisitor with void return; uses lastResult_ to pass values.
class Interpreter : public ASTVisitor {
public:
    Interpreter();

    /// Execute a complete program.
    void execute(Program& program);

    /// Evaluate an expression and return its value.
    ValuePtr evaluate(Expr& expr);

    /// Execute a block of statements in the given environment.
    void executeBlock(std::vector<StmtPtr>& stmts, std::shared_ptr<Environment> env);

    /// The current environment (public for callable access).
    std::shared_ptr<Environment> environment;

    // ── All 53 visitor methods ──────────────────────────────────────────

    // Expressions (27)
    void visit(NumberLiteral& node) override;
    void visit(FloatLiteral& node) override;
    void visit(BoolLiteral& node) override;
    void visit(StringLiteral& node) override;
    void visit(CharLiteral& node) override;
    void visit(NilLiteral& node) override;
    void visit(IdentifierExpr& node) override;
    void visit(BinaryExpr& node) override;
    void visit(UnaryExpr& node) override;
    void visit(CallExpr& node) override;
    void visit(IndexExpr& node) override;
    void visit(MemberAccessExpr& node) override;
    void visit(MethodCallExpr& node) override;
    void visit(AssignExpr& node) override;
    void visit(CompoundAssignExpr& node) override;
    void visit(ArrayLiteral& node) override;
    void visit(MapLiteral& node) override;
    void visit(TupleLiteral& node) override;
    void visit(LambdaExpr& node) override;
    void visit(IfExpr& node) override;
    void visit(MatchExpr& node) override;
    void visit(BlockExpr& node) override;
    void visit(RangeExpr& node) override;
    void visit(SpreadExpr& node) override;
    void visit(TryExpr& node) override;
    void visit(PipeExpr& node) override;
    void visit(StructLiteral& node) override;
    void visit(CastExpr& node) override;

    // Statements (9)
    void visit(ExpressionStmt& node) override;
    void visit(LetStmt& node) override;
    void visit(ReturnStmt& node) override;
    void visit(BreakStmt& node) override;
    void visit(ContinueStmt& node) override;
    void visit(WhileStmt& node) override;
    void visit(ForStmt& node) override;
    void visit(ParForStmt& node) override;
    void visit(LoopStmt& node) override;
    void visit(ThrowStmt& node) override;

    // Declarations (9)
    void visit(FunctionDecl& node) override;
    void visit(StructDecl& node) override;
    void visit(EnumDecl& node) override;
    void visit(TraitDecl& node) override;
    void visit(ImplDecl& node) override;
    void visit(TypeAliasDecl& node) override;
    void visit(ModuleDecl& node) override;
    void visit(UseDecl& node) override;
    void visit(ConstDecl& node) override;

    // Patterns (8)
    void visit(LiteralPattern& node) override;
    void visit(IdentifierPattern& node) override;
    void visit(WildcardPattern& node) override;
    void visit(TuplePattern& node) override;
    void visit(StructPattern& node) override;
    void visit(EnumPattern& node) override;
    void visit(OrPattern& node) override;
    void visit(RangePattern& node) override;

    // Type annotations (6)
    void visit(SimpleType& node) override;
    void visit(ArrayType& node) override;
    void visit(TupleType& node) override;
    void visit(FunctionType& node) override;
    void visit(OptionalType& node) override;
    void visit(GenericType& node) override;

    // ── Control flow signal types ───────────────────────────────────────

    struct ReturnSignal {
        ValuePtr value;
    };

    struct BreakSignal {
        std::string label;
        ValuePtr value;
    };

    struct ContinueSignal {
        std::string label;
    };

    struct ThrowSignal {
        ValuePtr value;
        SourceLocation location;
    };

private:
    /// The result of the last visit() call — used by evaluate().
    ValuePtr lastResult_;

    /// Register built-in functions in the global environment.
    void registerBuiltins();

    /// Try to match a pattern against a value, binding variables in env.
    /// Returns true if the pattern matches.
    bool matchPattern(Pattern& pattern, ValuePtr value, std::shared_ptr<Environment> env);

    /// Call a callable value with the given arguments.
    ValuePtr callFunction(ValuePtr callee, std::vector<ValuePtr> args,
                          const SourceLocation& loc);

    /// Throw a runtime error with source location.
    [[noreturn]] void runtimeError(const std::string& msg, const SourceLocation& loc);
};

} // namespace nyx
