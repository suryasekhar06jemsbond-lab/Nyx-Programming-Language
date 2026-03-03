#pragma once
#include "../common/source_location.h"
#include <memory>
#include <vector>
#include <string>
#include <optional>

namespace nyx {

// ── Forward declarations ────────────────────────────────────────────────────

struct Expr;
struct Stmt;
struct Decl;
struct Pattern;
struct TypeAnnotation;

// ── Convenience aliases ─────────────────────────────────────────────────────

using ExprPtr           = std::unique_ptr<Expr>;
using StmtPtr           = std::unique_ptr<Stmt>;
using DeclPtr           = std::unique_ptr<Decl>;
using PatternPtr        = std::unique_ptr<Pattern>;
using TypeAnnotationPtr = std::unique_ptr<TypeAnnotation>;

// ── Forward-declare every concrete node (for the visitor) ───────────────────

// Expressions
class NumberLiteral;
class FloatLiteral;
class BoolLiteral;
class StringLiteral;
class CharLiteral;
class NilLiteral;
class IdentifierExpr;
class BinaryExpr;
class UnaryExpr;
class CallExpr;
class IndexExpr;
class MemberAccessExpr;
class MethodCallExpr;
class AssignExpr;
class CompoundAssignExpr;
class ArrayLiteral;
class MapLiteral;
class TupleLiteral;
class LambdaExpr;
class IfExpr;
class MatchExpr;
class BlockExpr;
class RangeExpr;
class SpreadExpr;
class TryExpr;
class PipeExpr;
class StructLiteral;
class CastExpr;
class ErrorExpr;

// Statements
class ExpressionStmt;
class LetStmt;
class ReturnStmt;
class BreakStmt;
class ContinueStmt;
class WhileStmt;
class ForStmt;
class ParForStmt;
class LoopStmt;
class ThrowStmt;
class ErrorStmt;

// Declarations
class FunctionDecl;
class StructDecl;
class EnumDecl;
class TraitDecl;
class ImplDecl;
class TypeAliasDecl;
class ModuleDecl;
class UseDecl;
class ConstDecl;

// Patterns
class LiteralPattern;
class IdentifierPattern;
class WildcardPattern;
class TuplePattern;
class StructPattern;
class EnumPattern;
class OrPattern;
class RangePattern;

// Type annotations
class SimpleType;
class ArrayType;
class TupleType;
class FunctionType;
class OptionalType;
class GenericType;

// ── Visitor interface ───────────────────────────────────────────────────────

class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;

    // Expressions
    virtual void visit(NumberLiteral& node) = 0;
    virtual void visit(FloatLiteral& node) = 0;
    virtual void visit(BoolLiteral& node) = 0;
    virtual void visit(StringLiteral& node) = 0;
    virtual void visit(CharLiteral& node) = 0;
    virtual void visit(NilLiteral& node) = 0;
    virtual void visit(IdentifierExpr& node) = 0;
    virtual void visit(BinaryExpr& node) = 0;
    virtual void visit(UnaryExpr& node) = 0;
    virtual void visit(CallExpr& node) = 0;
    virtual void visit(IndexExpr& node) = 0;
    virtual void visit(MemberAccessExpr& node) = 0;
    virtual void visit(MethodCallExpr& node) = 0;
    virtual void visit(AssignExpr& node) = 0;
    virtual void visit(CompoundAssignExpr& node) = 0;
    virtual void visit(ArrayLiteral& node) = 0;
    virtual void visit(MapLiteral& node) = 0;
    virtual void visit(TupleLiteral& node) = 0;
    virtual void visit(LambdaExpr& node) = 0;
    virtual void visit(IfExpr& node) = 0;
    virtual void visit(MatchExpr& node) = 0;
    virtual void visit(BlockExpr& node) = 0;
    virtual void visit(RangeExpr& node) = 0;
    virtual void visit(SpreadExpr& node) = 0;
    virtual void visit(TryExpr& node) = 0;
    virtual void visit(PipeExpr& node) = 0;
    virtual void visit(StructLiteral& node) = 0;
    virtual void visit(CastExpr& node) = 0;

    // Error expression
    virtual void visit(ErrorExpr& node) = 0;

    // Statements
    virtual void visit(ExpressionStmt& node) = 0;
    virtual void visit(LetStmt& node) = 0;
    virtual void visit(ReturnStmt& node) = 0;
    virtual void visit(BreakStmt& node) = 0;
    virtual void visit(ContinueStmt& node) = 0;
    virtual void visit(WhileStmt& node) = 0;
    virtual void visit(ForStmt& node) = 0;
    virtual void visit(ParForStmt& node) = 0;
    virtual void visit(LoopStmt& node) = 0;
    virtual void visit(ThrowStmt& node) = 0;

    // Error statement
    virtual void visit(ErrorStmt& node) = 0;

    // Declarations
    virtual void visit(FunctionDecl& node) = 0;
    virtual void visit(StructDecl& node) = 0;
    virtual void visit(EnumDecl& node) = 0;
    virtual void visit(TraitDecl& node) = 0;
    virtual void visit(ImplDecl& node) = 0;
    virtual void visit(TypeAliasDecl& node) = 0;
    virtual void visit(ModuleDecl& node) = 0;
    virtual void visit(UseDecl& node) = 0;
    virtual void visit(ConstDecl& node) = 0;

    // Patterns
    virtual void visit(LiteralPattern& node) = 0;
    virtual void visit(IdentifierPattern& node) = 0;
    virtual void visit(WildcardPattern& node) = 0;
    virtual void visit(TuplePattern& node) = 0;
    virtual void visit(StructPattern& node) = 0;
    virtual void visit(EnumPattern& node) = 0;
    virtual void visit(OrPattern& node) = 0;
    virtual void visit(RangePattern& node) = 0;

    // Type annotations
    virtual void visit(SimpleType& node) = 0;
    virtual void visit(ArrayType& node) = 0;
    virtual void visit(TupleType& node) = 0;
    virtual void visit(FunctionType& node) = 0;
    virtual void visit(OptionalType& node) = 0;
    virtual void visit(GenericType& node) = 0;
};

// ── Base node classes ───────────────────────────────────────────────────────

struct ASTNode {
    SourceLocation location;

    virtual ~ASTNode() = default;
    virtual void accept(ASTVisitor& visitor) = 0;

protected:
    ASTNode() = default;
    explicit ASTNode(SourceLocation loc) : location(std::move(loc)) {}
};

struct Expr : ASTNode {
protected:
    Expr() = default;
    explicit Expr(SourceLocation loc) : ASTNode(std::move(loc)) {}
};

struct Stmt : ASTNode {
protected:
    Stmt() = default;
    explicit Stmt(SourceLocation loc) : ASTNode(std::move(loc)) {}
};

/// Declarations are statements — they can appear anywhere a statement can.
struct Decl : Stmt {
protected:
    Decl() = default;
    explicit Decl(SourceLocation loc) : Stmt(std::move(loc)) {}
};

struct Pattern : ASTNode {
protected:
    Pattern() = default;
    explicit Pattern(SourceLocation loc) : ASTNode(std::move(loc)) {}
};

struct TypeAnnotation : ASTNode {
protected:
    TypeAnnotation() = default;
    explicit TypeAnnotation(SourceLocation loc) : ASTNode(std::move(loc)) {}
};

// ── Program root ────────────────────────────────────────────────────────────

struct Program {
    std::vector<StmtPtr> statements;
    SourceLocation location;
};

} // namespace nyx
